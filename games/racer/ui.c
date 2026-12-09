/* racer's front end and HUD: the title with a live demo race behind it, player join, vehicle and
 * map select, options, pause, results, and the HUD over the race.
 *
 * Layout of this unit:
 *   ui.c           state, input (pad, keys, mouse, touch), drawing helpers, the save, the screen flow
 *   ui_hud.inc     the HUD of each split-screen view
 *   ui_screens.inc the menu screens (drawing and input for each)
 *
 * Everything here is render-side: it reads the sim and never writes it. The menus are driven from the
 * fixed tick (ui_fixed) so a press is seen exactly once; drawing happens in ui_render over the 3D frame.
 *
 * Dev aids from the environment:
 *   RACER_UI=title|menu|join|vehicle|map|options|controls|pause|results   open that screen (with the demo race
 *                                                                          or, for pause and results, a race)
 *   RACER_RES=WxH        window size (a portrait window for example: 540x960)
 *   RACER_PLAYERS=n      humans for join / vehicle / race (1..4)
 *   RACER_UI_MAP=n      the map of a pause / results dev screen (the arena of arena / bpause)
 *   RACER_UI=around|arena  the arena rounds' first screen (the round: RACER_UI_ROUND=0..2 picks one) or the arena select for
 *                        the round RACER_UI_ROUND
 *   RACER_UI_FAKE=1      with RACER_UI=results: fill the sim with a finished race so the table can be looked at
 *   RACER_UI=trial|trialres|cup|standings|cupend|assist   the time trial's map select, a finished trial's results (RACER_UI_MEDAL=0..4
 *                        picks the medal, RACER_UI_RECORD=1 a new record), the cup select, the standings between two races, the
 *                        trophy screen (RACER_UI_CUP=0|1, RACER_UI_PLACE=1..8 where the human finished) and the assists page
 *
 * Modes (ui_modes.inc): RACE, TIME TRIAL (ghost, medals) and CUP (four races, points, trophies, unlocks); speed class and
 * assists are in the race setup (map select, cup select) and the options page. The save data is version 3 (see save_data). */
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cartwheel/debug.h"
#include "cartwheel/save.h"
#include "cartwheel/input.h"
#include "cartwheel/math.h"
#include "cartwheel/platform.h"
#include "cartwheel/prompt.h"
#include "cartwheel/quality.h"
#include "cartwheel/quality_menu.h"
#include "cartwheel/render2d.h"
#include "cartwheel/ui.h"
#include "arena.h"
#include "textures.h"
#include "ui.h"
#include "world.h"

/* ── palette: a bright junkyard comic, ink outlines, warm light ───────── */

static cw_color rgba(float r, float g, float b, float a) { return (cw_color){ r, g, b, a }; }
static cw_color alpha(cw_color c, float a) { return (cw_color){ c.r, c.g, c.b, c.a * a }; }
static cw_color mix(cw_color a, cw_color b, float t) {
  return (cw_color){ a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t };
}
static cw_color shade(cw_color c, float k) { return (cw_color){ c.r * k, c.g * k, c.b * k, c.a }; }
#define INK rgba(0.07f, 0.05f, 0.06f, 1)
#define CREAM rgba(1.0f, 0.95f, 0.82f, 1)
#define MUSTARD rgba(1.0f, 0.80f, 0.15f, 1)
#define RUST rgba(0.93f, 0.42f, 0.14f, 1)
#define TEAL rgba(0.16f, 0.78f, 0.72f, 1)
#define SKY rgba(0.35f, 0.65f, 0.95f, 1)
#define PINK rgba(0.95f, 0.30f, 0.50f, 1)
#define LIME rgba(0.55f, 0.90f, 0.30f, 1)
#define RED rgba(0.95f, 0.20f, 0.18f, 1)
#define DIM rgba(0.68f, 0.64f, 0.58f, 1)
#define PANEL rgba(0.11f, 0.08f, 0.09f, 0.88f)

static float clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float ease_out(float t) { t = clamp01(t); return 1 - (1 - t) * (1 - t) * (1 - t); }
/* overshoots a little and settles: the pop of an element arriving */
static float ease_back(float t) {
  t = clamp01(t);
  float c = 1.70158f, u = t - 1;
  return 1 + (c + 1) * u * u * u + c * u * u;
}
static float ease_io(float t) { t = clamp01(t); return t * t * (3 - 2 * t); }

/* ── state ──────────────────────────────────────────────────────────── */

enum { M_TITLE, M_JOIN, M_VEHICLE, M_MAP, M_OPTIONS, M_CONTROLS, M_RACE, M_PAUSE, M_RESULTS, M_MODES, M_CUP, M_STANDINGS, M_CUPEND, M_ARENA, M_ARENA_MODE };
/* what waits behind a fade to black */
enum { PD_NONE, PD_START_RACE, PD_TO_MENU, PD_ATTRACT, PD_RESTART, PD_NEXT_MAP, PD_CUP_NEXT };
enum { DEV_MOUSE, DEV_PAD, DEV_KEYS, DEV_TOUCH };
#define ATTRACT_SECS 40
#define N_COLOURS 8
#define MMN 240 /* points in a track's outline */

typedef struct navstate {
  int px, py, rx, ry;
} navstate;

/* a track outline for the minimaps: x,z of the centre line, height, what the road is doing there */
typedef struct mmap_t {
  bool ok;
  int n;
  float x[MMN], z[MMN], h[MMN];
  uint8_t fl[MMN]; /* 1 jump gap, 2 loop or corkscrew, 4 tunnel, 8 boost strip, 16 water */
  float minx, maxx, minz, maxz, miny, maxy;
  float length;
  int njumps, nloops, ntunnels;
  int nbr, nbp[4];   /* the branches (shortcuts): a thinner line each */
  float bx[4][40], bz[4][40];
} mmap_t;

typedef struct result_row {
  int kart, place, veh, colour, human; /* human: view index or -1 */
  bool finished;
  float time, best;
  int hits, tricks, points;
  bool record;
} result_row;

#define SAVE_MAGIC 0x52435231u /* 'RCR1': the save before the store (legacy_save) */
#define SAVE_VERSION 3
#define SAVE_V1_SIZE 76        /* the bytes a version 1 save held, its header included */
#define NCUPS 2
/* the "progress" slot of the save store (cartwheel/save.h); a field added at the END loads as 0 from an older save */
typedef struct save_data {
  uint8_t gfx[4];              /* the graphics settings (cw_quality_saved, little-endian) */
  uint8_t music, sfx;          /* 0..10 */
  uint8_t laps, skill, items, map;
  uint8_t veh[MAXV], col[MAXV];
  uint8_t text_bg, pad[3];    /* text_bg (version 3): the Text background once offered (cw_text_backdrop); now always Off, the row is gone; a pad byte before */
  uint32_t best_lap_cs[NMAPS]; /* centiseconds, 0 = none yet */
  uint32_t races, wins;
  /* version 2: everything above is a version 1 save, which loads with these empty */
  uint8_t speed_class, assist, ghost_on, cup_pick; /* the setup last used: class, assists (1 steering, 2 auto accelerate), the ghost shown, the cup picked */
  uint8_t cup_best[NCUPS];     /* the best trophy of each cup: 0 none, 1 bronze, 2 silver, 3 gold (cup 2 is open once cup 1 has one) */
  uint8_t voice_off;           /* the announcer: 0 on (what every older save holds in this byte), 1 off */
  uint8_t text_scale;          /* version 3: Text size (cw_text_scale_saved, 0 = the default); a pad byte before */
  uint32_t trial_cs[NMAPS];    /* the best time trial per map, centiseconds, 0 = none yet */
  ghost_saved ghost[NMAPS];    /* the run behind it: 24 KB a map at most */
} save_data;
_Static_assert(12 + offsetof(save_data, wins) + 4 == SAVE_V1_SIZE, "a version 1 save was 76 bytes");
_Static_assert(12 + offsetof(save_data, text_bg) == 30 && 12 + offsetof(save_data, text_scale) == 83, "the text settings sit in version 2's pad bytes");
static save_data SAVE;

static struct {
  int mode, mt, ticks;
  int title_menu;                  /* 0 the splash, 1 the menu */
  int sel;                         /* the highlighted entry of the current list */
  int from;                        /* where options / controls return to */
  /* fade to black around a heavy change */
  float fade;
  int fade_dir, pending;
  /* the demo race behind the menus */
  int attract_map, attract_ticks;
  bool attract_on;
  /* the race to start */
  race_setup setup;
  race_setup last;                 /* the race that is on (for restart) */
  int split;                       /* human players chosen */
  bool joined[MAXV];               /* by pad slot while joining */
  int slot_pad[MAXV];              /* human i -> pad slot */
  /* vehicle select, per human */
  int veh[MAXV], col[MAXV];
  bool ready[MAXV];
  int veh_anim[MAXV];              /* ticks since the vehicle last changed (slide) */
  int veh_dir[MAXV];
  navstate pnav[MAXV];
  int psel[MAXV];                  /* the highlighted control in a vehicle panel (0 vehicle, 1 colour, 2 ready) */
  /* map select */
  int map, laps, skill, items;
  int mapfocus;                    /* 0 the grid of maps, 1.. the option rows, then the start button */
  int gmode;                       /* RM_*: what the menus are setting up (race, time trial, cup) */
  int cls, assist, ghost_on;       /* speed class, assists (bits: 1 steering, 2 auto accelerate), the ghost shown in a trial */
  int auto_runs;                   /* dev/gates: trial runs the bot still retries by itself */
  struct trial_state {
    bool on, record, had_ghost, new_medal;
    int map, medal, prev_medal;
    uint32_t cs, best_cs, prev_best_cs, ghost_cs;
    int gap_cs, runs;
  } tr;
  struct cup_state {
    bool on, unlocked_now;
    int cup, race;                 /* which cup, the race it is on (0..3) */
    int humans, counted, n, best;  /* humans in the cup, the race whose points are in, karts in the standings, the best trophy won */
    int laps, nraces;              /* 0: the usual (3 laps, four races); a dev run or a gate shortens them */
    int pts[MAXK], race_pts[MAXK], last_place[MAXK];
    int order[MAXK];               /* the standings, first first */
    int trophy[MAXV];              /* each human's result */
    int final_place[MAXV];
  } cup;
  int cup_sel, cup_focus;
  struct battle_setup {
    int arena, karts, secs_i;      /* the arena, the karts in the round (2..8), the round's length (BATTLE_SECS index) */
    int mode;                      /* AM_*: battle, capture the flag, king of the mountain */
    int focus;                     /* the arena screen: 0 the arenas, 1.. the option rows, then START */
    int pick[AM_KINDS];            /* the arena last picked for each round (the map select comes back to it) */
  } bt;
  bool auto_cup;                   /* dev/gates: a cup that clicks through its own results and standings (the bot drives) */
  /* options */
  int opt_sel, opt_first, cfrom, rec_dummy, shake; /* opt_first: the options page's first row shown (it scrolls at a large Text size) */
  /* pause / results */
  int pauser;
  int res_ticks;
  result_row res[MAXK];
  int res_n;
  int res_winner_human;            /* the first human's place, for the headline */
  int rec_at_start[NMAPS];
  bool saved_this_race;
  /* input */
  cw_font f_title, f_hud, f_small;
  cw_action a_start, a_back, m_left, m_right, m_up, m_down, m_ok, a_fwd, a_brake, a_left, a_right, a_pup, a_pdn, a_drift, a_item, a_trick;
  int device;
  bool pointer_now; /* this tick: a click, a tap, a finger or the mouse moving */
  uint32_t prev_buttons;
  float prev_mx, prev_my;
  uint64_t click_frame;
  navstate nav;
  /* touch */
  int t_stick, t_gas, t_brake, t_drift, t_item, t_trick;
  bool touch_on;
  /* tracks */
  mmap_t mm[NMAPS + 1];
  float stat_lo[7], stat_hi[7];
  float time;                      /* seconds, for animation */
  bool dev_done;
} U;

/* the pointer and presses of this tick */
static struct {
  int dx, dy;
  bool ok, back, start, click, down, moved, any;
  cw_vec2 m;
} N;

static bool any_held(cw_action a) {
  for (int p = 0; p < MAXV; p++)
    if (cw_action_pressed(p, a)) return true;
  return false;
}
static bool any_pressed(cw_action a) {
  for (int p = 0; p < MAXV; p++)
    if (cw_action_just_pressed(p, a)) return true;
  return false;
}

/* a direction with key repeat: the first press at once, then after a pause every few ticks */
static void nav_step(navstate *s, int hx, int hy, int *dx, int *dy) {
  *dx = *dy = 0;
  if (hx != s->px) s->px = hx, s->rx = 0, *dx = hx;
  else if (hx && ++s->rx > 22 && (s->rx - 22) % 5 == 0) *dx = hx;
  if (hy != s->py) s->py = hy, s->ry = 0, *dy = hy;
  else if (hy && ++s->ry > 22 && (s->ry - 22) % 5 == 0) *dy = hy;
}

static bool pad_present(int slot) {
  int pd = cw_input_player_pad(slot);
  return pd >= 0 && cw_input_raw()->pads[pd].connected;
}

static void sfx_move(void) { audio_ui(AUI_MOVE); }
static void sfx_ok(void) { audio_ui(AUI_SELECT); }
static void sfx_back(void) { audio_ui(AUI_BACK); }

/* P1's device, as the engine's prompts see it (cartwheel/prompt.h), in
 * U.device (debug field ui.device: 0 mouse, 1 pad, 2 keys, 3 touch). Asked
 * once a frame from ui_render (prompts are presentation, never the fixed
 * tick). A phone starts on touch before its first tap: the hosts report pad 0
 * as connected with no pad in hand, and the engine prefers a connected pad,
 * so until P1 presses a pad button or a key a touch-first device is held on
 * touch (a tap is the engine's own touch switch). */
static void read_device(void) {
  static bool held, pressed;
  if (!pressed) {
    const cw_raw_input *in = cw_input_raw();
    for (int i = 0; i < CW_MAX_PADS; i++) pressed |= in->pads[i].pressed != 0;
    for (int k = 0; k < CW_KEY_COUNT && !pressed; k++) pressed |= in->keys_pressed[k] != 0;
    bool hold = !pressed && cw_platform_touch_primary();
    if (hold != held) cw_prompt_force_device(0, hold ? CW_PROMPT_TOUCH : CW_PROMPT_NONE);
    held = hold;
  }
  /* the game binds no keys (every host maps the keyboard to pad 1): a raw key a host passes outside its keymap draws
   * as the pad (only this game's own forcing is undone each frame, so a test's forced device stands) */
  static bool as_pad;
  if (as_pad) cw_prompt_force_device(0, CW_PROMPT_NONE), as_pad = false;
  cw_prompt_device d = cw_prompt_device_of(0);
  if (d == CW_PROMPT_KEYBOARD) cw_prompt_force_device(0, d = CW_PROMPT_PAD), as_pad = true;
  U.device = d == CW_PROMPT_PAD ? DEV_PAD : d == CW_PROMPT_TOUCH ? DEV_TOUCH : DEV_MOUSE;
}
/* the pointer and whether anything was pressed, each tick */
static void read_devices(void) {
  const cw_raw_input *in = cw_input_raw();
  bool pressed_mouse = (in->mouse_pressed & 1) != 0;
  N.moved = in->mouse_x != U.prev_mx || in->mouse_y != U.prev_my;
  U.pointer_now = pressed_mouse || in->mouse_from_touch || (N.moved && in->mouse_present && U.prev_mx + U.prev_my != 0);
  U.prev_mx = in->mouse_x;
  U.prev_my = in->mouse_y;
  bool padany = false; /* the keyboard reaches the game as pad 1 */
  for (int i = 0; i < CW_MAX_PADS; i++) {
    const cw_pad_state *p = &in->pads[i];
    if (p->connected && (p->buttons || fabsf(p->axes[CW_AXIS_LX]) > 0.4f || fabsf(p->axes[CW_AXIS_LY]) > 0.4f || p->axes[CW_AXIS_RT] > 0.4f ||
                         p->axes[CW_AXIS_LT] > 0.4f))
      padany = true;
  }
  bool touchany = false;
  for (int t = 0; t < CW_MAX_TOUCHES; t++) touchany |= in->touches[t].active || in->touches[t].tapped;
  U.pointer_now |= touchany;
  /* a click is seen once per rendered frame however many ticks that frame has */
  uint64_t fr = cw_frame_index();
  N.click = false;
  if (pressed_mouse && fr != U.click_frame) N.click = true, U.click_frame = fr;
  N.down = (in->mouse_buttons & 1) != 0;
  N.m = cw_r2d_window_to_canvas(cw_v2(in->mouse_x, in->mouse_y));
  N.any = padany || touchany || N.click;
}

/* the pointer drives the menus: P1's device is the mouse or touch, or it is being used this tick */
static bool pointer_mode(void) { return U.device == DEV_MOUSE || U.device == DEV_TOUCH || U.pointer_now; }
static bool in_rect(cw_vec2 m, cw_rect r) { return m.x >= r.x && m.x < r.x + r.w && m.y >= r.y && m.y < r.y + r.h; }

/* ── drawing helpers ────────────────────────────────────────────────── */

typedef struct txopt {
  cw_text_align align;
  float outline;       /* 0: the default for the size */
  bool no_shadow;
} txopt;

static float tx_asc(cw_font f, float size) {
  cw_text_style st = { .size = size };
  return cw_font_measure(f, " ", &st).ascent;
}
/* ── button prompts in text ─────────────────────────────────────────
 * Any text may carry {action} markup ("{m_ok} choose", "{steer_l|steer_r}
 * steer"): the words keep this UI's look (tx_o's outline and shadow) and each
 * {...} is the engine's glyph for that action's binding on the player's
 * device (cartwheel/prompt.h, cw_prompt_actions), in its light fill so it
 * reads on dark slabs and on the mustard chips alike. prompt_player picks
 * whose device and bindings (per-seat text sets it, then puts back 0). */
static int prompt_player;
static float tx_plain_w(cw_font f, const char *s, float size) {
  cw_text_style st = { .size = size };
  float w = cw_font_measure(f, s, &st).width;
  size_t n = strlen(s);
  if (n && s[n - 1] == ' ') { /* the measure drops trailing spaces */
    float sp = cw_font_measure(f, "a a", &st).width - cw_font_measure(f, "aa", &st).width;
    for (; n > 0 && s[n - 1] == ' '; n--) w += sp;
  }
  return w;
}
/* the actions of one {a|b|...} (up to 4); returns how many */
static int prompt_acts(const char *o, const char *e, cw_action *acts) {
  int na = 0;
  char nm[48];
  for (const char *q = o + 1; q < e && na < 4;) {
    const char *bar = memchr(q, '|', (size_t)(e - q));
    size_t k = bar ? (size_t)(bar - q) : (size_t)(e - q);
    snprintf(nm, sizeof nm, "%.*s", (int)k, q);
    acts[na] = cw_action_find(nm);
    if (acts[na] < 0) cw_error("racer: no action \"%s\" in the prompt \"%s\"", nm, o);
    na++;
    q += k + (bar ? 1 : 0);
  }
  return na;
}
static void tx_o(cw_font f, const char *s, float x, float cy, float size, cw_color c, txopt o);
/* lay out (and with draw, draw) text with markup from its left edge; returns its width */
static float tx_prompt_run(cw_font f, const char *s, float x, float cy, float size, cw_color c, txopt o, bool draw) {
  float w = 0, gap = size * 0.25f, gs = size * 1.05f;
  char buf[256];
  for (const char *p = s; *p;) {
    const char *op = strchr(p, '{');
    size_t n = op ? (size_t)(op - p) : strlen(p);
    if (n) {
      snprintf(buf, sizeof buf, "%.*s", (int)n, p);
      if (draw) tx_o(f, buf, x + w, cy, size, c, (txopt){ .align = CW_ALIGN_LEFT, .outline = o.outline, .no_shadow = o.no_shadow });
      w += tx_plain_w(f, buf, size);
    }
    if (!op) break;
    const char *e = strchr(op, '}');
    if (!e) break;
    cw_action acts[4];
    int na = prompt_acts(op, e, acts);
    cw_vec2 g = cw_prompt_actions_size(acts, na, prompt_player, gs);
    if (draw) cw_prompt_actions(acts, na, prompt_player, cw_v2(x + w + gap * 0.5f, cy - g.y * 0.5f), gs, rgba(1, 1, 1, c.a));
    w += g.x + gap;
    p = e + 1;
  }
  return w;
}
static float tx_width(cw_font f, const char *s, float size) {
  if (strchr(s, '{')) return tx_prompt_run(f, s, 0, 0, size, rgba(1, 1, 1, 1), (txopt){ 0 }, false);
  cw_text_style st = { .size = size };
  return cw_font_measure(f, s, &st).width;
}
/* text with its cap-height centred on cy (so rows of different fonts line up) */
static void tx_o(cw_font f, const char *s, float x, float cy, float size, cw_color c, txopt o) {
  if (strchr(s, '{')) { /* button prompts in it */
    float w = tx_prompt_run(f, s, 0, 0, size, c, o, false);
    if (o.align == CW_ALIGN_RIGHT) x -= w;
    else if (o.align == CW_ALIGN_CENTER) x -= w * 0.5f;
    tx_prompt_run(f, s, x, cy, size, c, o, true);
    return;
  }
  cw_text_style st = { .size = size, .color = c };
  st.outline_width = o.outline > 0 ? o.outline : size * 0.075f + 0.8f;
  st.outline_color = rgba(0.05f, 0.03f, 0.04f, c.a * 0.95f);
  if (!o.no_shadow) {
    st.shadow_color = rgba(0, 0, 0, 0.35f * c.a);
    st.shadow_offset = cw_v2(size * 0.04f + 1, size * 0.06f + 1.5f);
    st.shadow_spread = st.outline_width;
  }
  cw_text_metrics m = cw_font_measure(f, s, &st);
  if (o.align == CW_ALIGN_RIGHT) x -= m.width;
  else if (o.align == CW_ALIGN_CENTER) x -= m.width * 0.5f;
  cw_r2d_text(f, s, cw_v2(x, cy + 0.35f * size - m.ascent), &st);
}
static void tx(cw_font f, const char *s, float x, float cy, float size, cw_color c, cw_text_align al) { tx_o(f, s, x, cy, size, c, (txopt){ .align = al }); }
/* the body text floor in canvas units: 14 at 540 lines, 2.6% of the canvas height (the engine's is 2.4%) */
static float body_px(void) { return 14.0f * cw_r2d_canvas_size().y / 540.0f; }
/* shrunk so it fits maxw (never grown, and never under the body text floor at the player's Text size) */
static void tx_fit(cw_font f, const char *s, float x, float cy, float size, float maxw, cw_color c, cw_text_align al) {
  float w = tx_width(f, s, size);
  if (w > maxw && w > 0) size = fmaxf(size * maxw / w, fminf(size, body_px() / cw_text_scale()));
  tx(f, s, x, cy, size, c, al);
}
/* wrapped text in a box; returns the height used. Plain (no outline) so a paragraph stays calm. */
static float tx_para(cw_font f, const char *s, cw_rect r, float size, cw_color c, cw_text_align al) {
  cw_text_style st = { .size = size, .color = c, .wrap_width = r.w, .align = al, .line_spacing = 1.08f };
  st.outline_width = size * 0.045f + 0.4f;
  st.outline_color = rgba(0.05f, 0.03f, 0.04f, 0.85f * c.a);
  cw_text_metrics m = cw_r2d_text(f, s, cw_v2(r.x, r.y), &st);
  return m.height;
}
static float tx_para_h(cw_font f, const char *s, float w, float size) {
  cw_text_style st = { .size = size, .wrap_width = w, .line_spacing = 1.08f };
  return cw_font_measure(f, s, &st).height;
}

/* a parallelogram leaning right by skew (the comic slant) */
static void para_pts(cw_rect r, float skew, cw_vec2 p[4]) {
  p[0] = cw_v2(r.x + skew, r.y);
  p[1] = cw_v2(r.x + r.w, r.y);
  p[2] = cw_v2(r.x + r.w - skew, r.y + r.h);
  p[3] = cw_v2(r.x, r.y + r.h);
}
static void para(cw_rect r, float skew, cw_color c) {
  cw_vec2 p[4];
  para_pts(r, skew, p);
  cw_r2d_polygon(p, 4, c);
}
static void para_lines(cw_rect r, float skew, float w, cw_color c) {
  cw_vec2 p[4];
  para_pts(r, skew, p);
  cw_r2d_polygon_lines(p, 4, w, c);
}
/* a framed slab: hard shadow, fill, light top edge, ink outline */
static void slab(cw_rect r, float skew, cw_color fill, float s) {
  cw_rect sh = cw_rect_make(r.x + 4 * s, r.y + 5 * s, r.w, r.h);
  para(sh, skew, rgba(0, 0, 0, 0.42f * fill.a));
  para(r, skew, fill);
  para(cw_rect_make(r.x, r.y, r.w, r.h * 0.09f + 1), skew * 0.9f, rgba(1, 1, 1, 0.12f * fill.a));
  para_lines(r, skew, 2.5f * s + 0.5f, INK);
}
static void rslab(cw_rect r, float rad, cw_color fill, float s) {
  cw_r2d_round_rect(cw_rect_make(r.x + 3 * s, r.y + 4 * s, r.w, r.h), rad, 6, rgba(0, 0, 0, 0.4f * fill.a));
  cw_r2d_round_rect(r, rad, 6, fill);
  cw_r2d_round_rect_lines(r, rad, 2.5f * s + 0.5f, 6, INK);
}
/* a vertical gradient across a rect */
static void vgrad(cw_rect r, cw_color top, cw_color bot) {
  cw_vertex2d v[4] = { { { r.x, r.y }, { 0, 0 }, top }, { { r.x + r.w, r.y }, { 1, 0 }, top }, { { r.x + r.w, r.y + r.h }, { 1, 1 }, bot },
                       { { r.x, r.y + r.h }, { 0, 1 }, bot } };
  static const uint32_t idx[6] = { 0, 1, 2, 0, 2, 3 };
  cw_r2d_triangles((cw_texture){ 0 }, v, 4, idx, 6);
}
static void hgrad(cw_rect r, cw_color left, cw_color right) {
  cw_vertex2d v[4] = { { { r.x, r.y }, { 0, 0 }, left }, { { r.x + r.w, r.y }, { 1, 0 }, right }, { { r.x + r.w, r.y + r.h }, { 1, 1 }, right },
                       { { r.x, r.y + r.h }, { 0, 1 }, left } };
  static const uint32_t idx[6] = { 0, 1, 2, 0, 2, 3 };
  cw_r2d_triangles((cw_texture){ 0 }, v, 4, idx, 6);
}
/* hazard tape: diagonal yellow and ink stripes across a band, scrolling */
static void tape(cw_rect r, float s, float scroll) {
  cw_r2d_push_clip(r);
  cw_r2d_rect(r, MUSTARD);
  float period = r.h * 1.5f + 6 * s;
  for (float x = r.x - r.h - fmodf(scroll, period); x < r.x + r.w + r.h; x += period) {
    cw_vec2 p[4] = { { x, r.y + r.h }, { x + period * 0.5f, r.y + r.h }, { x + period * 0.5f + r.h, r.y }, { x + r.h, r.y } };
    cw_r2d_polygon(p, 4, INK);
  }
  cw_r2d_pop_clip();
  cw_r2d_rect_lines(r, 2 * s + 0.5f, INK);
}
static void tri(cw_vec2 c, float r, float ang, cw_color col) {
  cw_vec2 p[3];
  for (int i = 0; i < 3; i++) p[i] = cw_v2(c.x + r * cw_cos(ang + (float)i * 2.0944f), c.y + r * cw_sin(ang + (float)i * 2.0944f));
  cw_r2d_polygon(p, 3, col);
}
/* a chevron arrow pointing left (dir -1) or right (+1) */
static void arrow(cw_vec2 c, float r, int dir, cw_color col, float s) {
  tri(cw_v2(c.x + (float)dir * r * 0.18f, c.y), r, dir > 0 ? 0 : CW_PI, INK);
  tri(cw_v2(c.x + (float)dir * r * 0.18f, c.y), r * 0.78f, dir > 0 ? 0 : CW_PI, col);
  (void)s;
}

/* soft dark vignette and a vertical scrim over the 3D behind a menu */
static void scrim(float W, float H, float a) {
  vgrad(cw_rect_make(0, 0, W, H), rgba(0.02f, 0.01f, 0.03f, 0.55f * a), rgba(0.02f, 0.01f, 0.03f, 0.78f * a));
  hgrad(cw_rect_make(0, 0, W * 0.2f, H), rgba(0, 0, 0, 0.35f * a), rgba(0, 0, 0, 0));
  hgrad(cw_rect_make(W * 0.8f, 0, W * 0.2f, H), rgba(0, 0, 0, 0), rgba(0, 0, 0, 0.35f * a));
}

/* the layout scale: 1 at 960x540 (or 540x960 portrait) */
static bool is_portrait(float W, float H) { return W < H * 0.9f; }
static float lscale(float W, float H) { return is_portrait(W, H) ? fminf(W / 540.0f, H / 960.0f) : fminf(W / 960.0f, H / 540.0f); }

/* ── the save ───────────────────────────────────────────────────────── */

/* The save is the engine's save store (cartwheel/save.h) over the app's save data, with one slot, "progress", that
 * holds save_data. A field added at the end of save_data needs nothing: an older slot loads with it at 0. Change
 * PROGRESS_VERSION (and give cw_save_read a migrate hook) only for a change a prefix copy cannot follow. */
#define PROGRESS_VERSION 1
static uint8_t save_block[sizeof(save_data) + 4096]; /* room for the slot to grow and for more slots */

/* Before the store the save data was one struct, legacy_save (versions 1 to 3): the same fields after a 12 byte
 * header. A block holding one is read once, carried to version 3 and written into the "progress" slot (save_legacy). */
typedef struct legacy_save {
  uint32_t magic;
  uint16_t version, size; /* size: version 1 held the byte count; the ghosts took the block past 65535, so version 2 holds it in 4 byte units */
  uint32_t checksum;
  save_data d; /* at version 3: save_data as it was when the store came (fields added since are not in it) */
} legacy_save;
#define LEGACY_HEAD offsetof(legacy_save, d)
#define LEGACY_SIZE (LEGACY_HEAD + LEGACY_BODY)
#define LEGACY_BODY (offsetof(save_data, ghost) + NMAPS * sizeof(ghost_saved)) /* save_data at version 3: it ends at the ghosts */
_Static_assert(LEGACY_SIZE % 4 == 0, "the size field counts 4 byte units");
static legacy_save L;

static uint32_t sum_n(size_t total, uint32_t tag) {
  const uint8_t *b = (const uint8_t *)&L + LEGACY_HEAD;
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < total - LEGACY_HEAD; i++) h = (h ^ b[i]) * 16777619u;
  return h ^ tag;
}
static uint16_t legacy_size_field(void) { return (uint16_t)(LEGACY_SIZE / 4); }
static uint32_t sum_of(void) { return sum_n(LEGACY_SIZE, L.version | (uint32_t)L.size << 16); }
static int save_migrated; /* debug: the save loaded was an older version and was carried over (1: version 1, 2: version 2) */
static bool legacy_upgrade(void) {
  if (L.magic == SAVE_MAGIC && L.version == 1 && L.size == SAVE_V1_SIZE && L.checksum == sum_n(SAVE_V1_SIZE, 1u | (uint32_t)SAVE_V1_SIZE << 16)) {
    /* a version 1 save: everything it held stays (best laps, settings, the last race's choices); the new fields start empty */
    memset((uint8_t *)&L + SAVE_V1_SIZE, 0, sizeof L - SAVE_V1_SIZE);
    L.version = SAVE_VERSION;
    L.size = legacy_size_field();
    L.d.ghost_on = 1;
    L.checksum = sum_of();
    save_migrated = 1;
    cw_info("racer: save data carried over from version 1");
  }
  if (L.magic == SAVE_MAGIC && L.version == 2 && L.size == legacy_size_field() && L.checksum == sum_n(LEGACY_SIZE, 2u | (uint32_t)L.size << 16)) {
    /* a version 2 save: the same layout; the text settings were pad bytes (zero), so they load as the defaults */
    L.version = SAVE_VERSION;
    L.d.text_scale = 0, L.d.text_bg = 0;
    L.checksum = sum_of();
    save_migrated = 2;
  }
  return L.magic == SAVE_MAGIC && L.version == SAVE_VERSION && L.size == legacy_size_field() && L.checksum == sum_of();
}
static bool save_imported;
static void save_legacy(cw_save_store *st, const void *old, size_t n, void *u) {
  (void)u;
  if (getenv("CW_TEST_SAVE_NO_IMPORT")) return; /* the save gate's control: an old save is lost */
  memset(&L, 0, sizeof L);
  memcpy(&L, old, n < LEGACY_SIZE ? n : LEGACY_SIZE);
  if (!legacy_upgrade()) {
    cw_warn("racer: save data rejected (magic %08x version %u), starting fresh", L.magic, L.version);
    return;
  }
  save_imported = cw_save_write(st, "progress", PROGRESS_VERSION, &L.d, LEGACY_BODY);
}

static uint32_t gfx_saved(void) { return SAVE.gfx[0] | (uint32_t)SAVE.gfx[1] << 8 | (uint32_t)SAVE.gfx[2] << 16 | (uint32_t)SAVE.gfx[3] << 24; }
static void save_write(void) {
  uint32_t q = cw_quality_saved();
  if (q)
    for (int i = 0; i < 4; i++) SAVE.gfx[i] = (uint8_t)(q >> (8 * i));
  SAVE.laps = (uint8_t)U.laps, SAVE.skill = (uint8_t)U.skill, SAVE.items = (uint8_t)U.items, SAVE.map = (uint8_t)U.map;
  SAVE.speed_class = (uint8_t)U.cls, SAVE.assist = (uint8_t)U.assist, SAVE.ghost_on = (uint8_t)U.ghost_on, SAVE.cup_pick = (uint8_t)U.cup_sel;
  for (int i = 0; i < MAXV; i++) SAVE.veh[i] = (uint8_t)U.veh[i], SAVE.col[i] = (uint8_t)U.col[i];
  SAVE.text_scale = cw_text_scale_saved(), SAVE.text_bg = (uint8_t)cw_text_backdrop_get();
  cw_save_store *st = cw_save_app_store(NULL, NULL);
  if (st && cw_save_write(st, "progress", PROGRESS_VERSION, &SAVE, sizeof SAVE)) cw_save_commit();
}
static void save_reset(void) {
  memset(&SAVE, 0, sizeof SAVE);
  SAVE.music = 8, SAVE.sfx = 10;
  SAVE.laps = 3, SAVE.skill = 3, SAVE.items = 1;
  SAVE.ghost_on = 1;
  for (int i = 0; i < MAXV; i++) SAVE.veh[i] = (uint8_t)((i * 2 + i / 3) % NVEH), SAVE.col[i] = (uint8_t)i;
}
static void save_check(void) {
  cw_save_store *st = cw_save_app_store(save_legacy, NULL);
  cw_save_result r = st ? cw_save_read(st, "progress", PROGRESS_VERSION, &SAVE, sizeof SAVE, NULL, NULL) : CW_SAVE_NONE;
  if (r == CW_SAVE_NONE || r == CW_SAVE_DISCARDED || r == CW_SAVE_NEWER) save_reset();
  if (save_imported) cw_save_commit(); /* the old struct, now a store */
  if (SAVE.speed_class >= CLASS_COUNT) SAVE.speed_class = 0;
  if (SAVE.assist > 3) SAVE.assist = 0;
  if (SAVE.ghost_on > 1) SAVE.ghost_on = 1;
  if (SAVE.voice_off > 1) SAVE.voice_off = 0;
  if (SAVE.text_bg > CW_TEXT_BACKDROP_PANEL) SAVE.text_bg = 0;
  if (SAVE.cup_pick >= NCUPS) SAVE.cup_pick = 0;
  for (int c = 0; c < NCUPS; c++)
    if (SAVE.cup_best[c] > 3) SAVE.cup_best[c] = 0;
  for (int m = 0; m < NMAPS; m++) {
    ghost_saved *g = &SAVE.ghost[m];
    if (g->n > GH_MAX || (g->n == 0) != (g->time_cs == 0)) memset(g, 0, sizeof *g);
  }
  if (SAVE.music > 10) SAVE.music = 10;
  if (SAVE.sfx > 10) SAVE.sfx = 10;
  if (SAVE.laps < 1 || SAVE.laps > MAX_LAPS) SAVE.laps = 3;
  if (SAVE.skill > 3) SAVE.skill = 3;
  if (SAVE.map >= NMAPS) SAVE.map = 0;
  for (int i = 0; i < MAXV; i++) {
    if (SAVE.veh[i] >= NVEH) SAVE.veh[i] = 0;
    if (SAVE.col[i] >= N_COLOURS) SAVE.col[i] = (uint8_t)i;
  }
}
cw_font ui_menu_font(void) { return U.f_hud; }
void *ui_save_ptr(void) { return save_block; }
void ui_save_settings(void) { save_write(); }
size_t ui_save_size(void) { return sizeof save_block; }

bool ui_dev_resolution(int *w, int *h) {
  const char *r = getenv("RACER_RES");
  if (!r || !strchr(r, 'x')) return false;
  *w = atoi(r);
  *h = atoi(strchr(r, 'x') + 1);
  return *w > 100 && *h > 100;
}

/* ── volume ─────────────────────────────────────────────────────────── */

static void apply_volumes(void) {
  audio_set_volume(ABUS_MUSIC, (float)SAVE.music / 10.0f);
  audio_set_volume(ABUS_SFX, (float)SAVE.sfx / 10.0f);
  audio_set_announcer(SAVE.voice_off == 0);
}

/* ── names ──────────────────────────────────────────────────────────── */

static const char *const COLOUR_NAME[N_COLOURS] = { "Red", "Blue", "Yellow", "Green", "Purple", "Orange", "Cyan", "White" };
static const char *const CPU_NAME[MAXK] = { "Rusty", "Sprocket", "Grit", "Nova", "Dusty", "Cinder", "Bolt", "Mags" };
static const char *const SKILL_NAME[4] = { "Rookie", "Pro", "Ace", "Mixed" };

/* the cups: four races each, the second opens when the first is won a trophy in. The maps are grouped wide and plain first, then the
 * tight, steep and strange ones. */
#define CUP_RACES 4
typedef struct cup_def {
  const char *name, *blurb;
  int map[CUP_RACES];
} cup_def;
static const cup_def CUPS[NCUPS] = {
  { "SCRAP CUP", "Wide open roads to learn the league on: salt flats, a refinery, a dam and a drowned city.", { 0, 3, 4, 1 } },
  { "WRECKER CUP", "Coaster loops, ice, a narrow temple and a broken station in orbit. Not for the careless.", { 2, 5, 6, 7 } },
};
static int cup_nraces(void);
static const char *const TROPHY_NAME[4] = { "NO TROPHY", "BRONZE TROPHY", "SILVER TROPHY", "GOLD TROPHY" };

static cw_color kart_col(int colour) {
  const float *c = KART_RGB[colour & 7];
  return rgba(c[0], c[1], c[2], 1);
}
static const char *place_suffix(int p) {
  if (p % 100 >= 11 && p % 100 <= 13) return "th";
  switch (p % 10) {
  case 1: return "st";
  case 2: return "nd";
  case 3: return "rd";
  default: return "th";
  }
}
static void fmt_time(char *b, size_t n, float secs) {
  if (secs <= 0) {
    snprintf(b, n, "--:--.--");
    return;
  }
  int cs = (int)(secs * 100 + 0.5f);
  snprintf(b, n, "%d:%02d.%02d", cs / 6000, (cs / 100) % 60, cs % 100);
}

/* ── the track outlines ─────────────────────────────────────────────── */

static void mm_from_track(mmap_t *m, const track *t) {
  memset(m, 0, sizeof *m);
  if (!t || t->n < 8) return;
  m->length = t->length;
  m->minx = m->minz = m->miny = 1e9f;
  m->maxx = m->maxz = m->maxy = -1e9f;
  int n = MMN;
  float step = (float)(t->n - 1) / (float)n;
  for (int j = 0; j < n; j++) {
    int a = (int)((float)j * step), b = (int)((float)(j + 1) * step);
    if (b <= a) b = a + 1;
    if (b > t->n) b = t->n;
    const tsample *s = &t->s[a];
    m->x[j] = s->p.x, m->z[j] = s->p.z, m->h[j] = s->p.y;
    uint8_t fl = 0;
    for (int i = a; i < b; i++) {
      uint32_t f = t->s[i].flags;
      if (f & TF_GAP) fl |= 1;
      if (f & TF_LOOP) fl |= 2;
      if (f & TF_TUNNEL) fl |= 4;
      if (f & TF_BOOST) fl |= 8;
      if (f & TF_WATER) fl |= 16;
    }
    m->fl[j] = fl;
    m->minx = fminf(m->minx, s->p.x), m->maxx = fmaxf(m->maxx, s->p.x);
    m->minz = fminf(m->minz, s->p.z), m->maxz = fmaxf(m->maxz, s->p.z);
    m->miny = fminf(m->miny, s->p.y), m->maxy = fmaxf(m->maxy, s->p.y);
  }
  m->n = n;
  for (int b = 0; b < t->nbranch && b < 4; b++) {
    const track_branch *B = &t->br[b];
    int k = 0;
    for (int j = 0; j < 40; j++) {
      const tsample *s = &t->s[B->first + (B->n - 1) * j / 39];
      m->bx[b][k] = s->p.x, m->bz[b][k] = s->p.z, k++;
    }
    m->nbp[b] = k;
    m->nbr = b + 1;
  }
  m->njumps = t->ngaps, m->nloops = t->nloops;
  for (int j = 0; j < n; j++)
    if ((m->fl[j] & 4) && (j == 0 || !(m->fl[j - 1] & 4))) m->ntunnels++;
  m->ok = true;
}

/* builds a map's outline once (the track path only, no meshes) */
static const mmap_t *mm_get(int map) {
  if (map < 0 || map >= NMAPS) return NULL;
  mmap_t *m = &U.mm[map];
  if (m->ok) return m;
  track t;
  if (track_build(&t, MAPS[map]->spec)) {
    mm_from_track(m, &t);
    track_free(&t);
  }
  return m->ok ? m : NULL;
}

/* the outline of the race that is loaded (also the proving ground) */
static const mmap_t *mm_race(const sim *S) {
  if (S->map >= 0 && S->map < NMAPS) return mm_get(S->map);
  mmap_t *m = &U.mm[NMAPS];
  if (!m->ok && S->track) mm_from_track(m, S->track);
  return m->ok ? m : NULL;
}

/* world point -> a rect: the fit used by every minimap */
typedef struct mfit {
  float ox, oy, sc, minx, minz;
} mfit;
static mfit mm_fit(const mmap_t *m, cw_rect r, float pad) {
  float w = m->maxx - m->minx + 1e-3f, h = m->maxz - m->minz + 1e-3f;
  float sc = fminf((r.w - 2 * pad) / w, (r.h - 2 * pad) / h);
  mfit f = { r.x + r.w * 0.5f - w * sc * 0.5f, r.y + r.h * 0.5f - h * sc * 0.5f, sc, m->minx, m->minz };
  return f;
}
static cw_vec2 mm_pt(const mfit *f, float x, float z) { return cw_v2(f->ox + (x - f->minx) * f->sc, f->oy + (z - f->minz) * f->sc); }

/* the road itself: a dark casing, then the centre line coloured by height, jumps broken and
 * marked red, loops ringed in yellow, tunnels capped in grey, the line chequered */
static void mm_draw(const mmap_t *m, cw_rect r, float pad, float s, float width, bool marks) {
  if (!m || !m->ok) return;
  mfit f = mm_fit(m, r, pad);
  cw_vec2 pts[MMN];
  /* the shortcuts first, under the main line: a thinner pale line on its own casing */
  for (int b = 0; b < m->nbr; b++) {
    cw_vec2 bp[40];
    for (int i = 0; i < m->nbp[b]; i++) bp[i] = mm_pt(&f, m->bx[b][i], m->bz[b][i]);
    cw_r2d_polyline(bp, m->nbp[b], width + 4 * s, false, rgba(0.02f, 0.02f, 0.03f, 0.85f));
    cw_r2d_polyline(bp, m->nbp[b], width * 0.9f, false, rgba(0.55f, 1.0f, 0.5f, 1.0f));
  }
  for (int i = 0; i < m->n; i++) pts[i] = mm_pt(&f, m->x[i], m->z[i]);
  cw_r2d_polyline(pts, m->n, width + 4 * s, true, rgba(0.02f, 0.02f, 0.03f, 0.9f));
  float hr = m->maxy - m->miny + 1e-3f;
  for (int i = 0; i < m->n; i++) {
    int j = (i + 1) % m->n;
    float hh = clamp01((m->h[i] - m->miny) / hr);
    cw_color c = hh < 0.5f ? mix(rgba(0.30f, 0.80f, 0.95f, 1), rgba(0.95f, 0.88f, 0.35f, 1), hh * 2) : mix(rgba(0.95f, 0.88f, 0.35f, 1), rgba(1.0f, 0.45f, 0.30f, 1), (hh - 0.5f) * 2);
    if (m->fl[i] & 1) {
      if (i & 1) continue; /* a jump: dashes */
      c = rgba(1.0f, 0.22f, 0.22f, 1);
    } else if (m->fl[i] & 2 && marks) c = MUSTARD;
    cw_r2d_line(pts[i], pts[j], width, c);
    if ((m->fl[i] & 4) && marks) cw_r2d_line(pts[i], pts[j], width * 0.35f, rgba(0.12f, 0.12f, 0.14f, 0.9f));
  }
  if (!marks) return;
  /* a ring where a loop or corkscrew starts, and a bracket at a tunnel mouth */
  for (int i = 0; i < m->n; i++) {
    int p = (i + m->n - 1) % m->n;
    if ((m->fl[i] & 2) && !(m->fl[p] & 2)) {
      cw_r2d_circle_lines(pts[i], width * 1.5f + 2 * s, 2 * s + 0.5f, 14, MUSTARD);
    }
    if ((m->fl[i] & 4) && !(m->fl[p] & 4)) cw_r2d_circle(pts[i], width * 0.7f, 8, rgba(0.7f, 0.7f, 0.75f, 1));
    if ((m->fl[i] & 1) && !(m->fl[p] & 1)) cw_r2d_circle(pts[i], width * 0.8f, 8, rgba(1.0f, 0.22f, 0.22f, 1));
  }
  /* the start line */
  cw_vec2 a = pts[0], b = pts[1];
  cw_vec2 d = cw_v2_normalize(cw_v2_sub(b, a)), nrm = cw_v2(-d.y, d.x);
  float hw = width * 1.5f + 1;
  for (int k = 0; k < 4; k++) {
    float t0 = -1 + 0.5f * (float)k, t1 = t0 + 0.5f;
    cw_r2d_line(cw_v2(a.x + nrm.x * hw * t0, a.y + nrm.y * hw * t0), cw_v2(a.x + nrm.x * hw * t1, a.y + nrm.y * hw * t1), width * 0.9f + 1,
                (k & 1) ? INK : CREAM);
  }
}

/* ── prototypes between the three files ─────────────────────────────── */

static void hud_reset(void);
static void hud_tick(void);
static void hud_draw(float W, float H);
static void scr_tick(void);
static void scr_draw(float W, float H);
static void start_attract(int map);
static void goto_mode(int m);
static void begin_pending(int what);
/* ui_modes.inc: the time trial, the cups, the assists */
static void trial_retry(void);
static void trial_results_build(void);
static void cup_results_add(void);
static race_setup cup_race_setup(void);
static const ghost_saved *trial_ghost_for(int map);
static int trial_medal_of(int map, uint32_t cs);
static void draw_medal(cw_vec2 c, float r, int tier, float s, float t);
static void trial_detail(float x, float y, float ybot, float w, int map, float s);
static void assist_tag(cw_rect row, float s);
static void cup_open_standings(void);
static void tick_cup(float W, float H);
static void draw_cup(float W, float H, float s);
static void tick_standings(float W, float H);
static void draw_standings(float W, float H, float s);
static void tick_cupend(float W, float H);
static void draw_cupend(float W, float H, float s);
static bool cup_unlocked(int cup);
/* ui_battle.inc: battle mode's arena select, HUD and results */
static void battle_hud_event(int v, const struct sim_event *e, const sim *S);
static void battle_hud_tick(void);
static void hud_battle_shared(float W, float H);
static void tick_arena(float W, float H);
static void draw_arena(float W, float H, float s);
static void tick_arena_mode(float W, float H);
static void draw_arena_mode(float W, float H, float s);
static int arena_list(int mode, int out[NARENAS]);
static void battle_results_build(void);
static void tick_battle_results(float W, float H);
static void draw_battle_results(float W, float H, float s);

#include "ui_hud.inc"
#include "ui_screens.inc"
#include "ui_modes.inc"
#include "ui_battle.inc"

/* ── the screen flow ────────────────────────────────────────────────── */

/* sw idle_wait <0|1>: the newcomer gate's control (ui_screens.inc) */
/* hudhit [view]: the HUD of a view takes a hit as if its kart were hit (its edge and popup; the race is not touched): a
 * dev aid for the flash sweep, which needs hits close together that bots seldom give */
static void cmd_hudhit(int argc, const char **argv, cw_reply *r) {
  int v = argc > 1 ? CW_CLAMP(atoi(argv[1]), 0, MAXV - 1) : 0;
  HV[v].hit_t = 1, edge_kick(&HV[v], E_HIT);
  cw_reply_printf(r, "{\"hudhit\":%d}", v);
}

static void cmd_sw(int argc, const char **argv, cw_reply *r) {
  if (argc > 2 && !strcmp(argv[1], "idle_wait")) sw_idle_wait = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "dnf_any")) sim_dnf_any = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "sun_short")) world_sun_short = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "wheel_lag")) kartgfx_wheel_lag = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "contact")) kartgfx_contact = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "wheel_alias")) kartgfx_wheel_alias = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "jump_hold")) racer_jump_hold = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "blur")) racer_blur = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "amb_fade")) fx_amb_fade_on = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "kart_lens")) kartgfx_kart_lens = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "cage_soft")) orbit_cage_soft = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "sign_gap")) deco_sign_gap = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "cam_soft")) fx_cam_soft = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "splash_once")) fx_splash_once = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "shield_fade")) kartgfx_shield_fade = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "drowned_calm")) drowned_calm = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "tunnel_dash") && tunnel_dash != atoi(argv[2])) tunnel_dash = atoi(argv[2]), tex_forget(TEX_TUNNEL);
  if (argc > 2 && !strcmp(argv[1], "kerb_sat") && kerb_sat != atoi(argv[2])) kerb_sat = atoi(argv[2]), tex_forget_kerbs();
  if (argc > 2 && !strcmp(argv[1], "refinery_calm")) refinery_calm = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "refinery_bays")) refinery_bays = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "fair_calm")) fair_calm = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "frost_shade")) frost_shade = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "road_tile")) road_tile = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "arena_pads")) arena_pads = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "shop_gap")) shop_gap = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "trick_soft")) fx_trick_soft = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "cam_calm")) racer_cam_calm = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "edge_swell")) hud_edge_swell = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "blast_calm")) fx_blast_calm = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "trim_soft")) arena_trim_soft = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "wall_tile")) arena_wall_tile = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "glow_disc")) arena_glow_disc = atoi(argv[2]);
  cw_reply_printf(r, "{\"idle_wait\":%d,\"dnf_any\":%d,\"sun_short\":%d,\"wheel_lag\":%d,\"contact\":%d,\"jump_hold\":%d,\"blur\":%d,\"wheel_alias\":%d,\"amb_fade\":%d,\"kart_lens\":%d,\"cage_soft\":%d,\"sign_gap\":%d,\"tunnel_dash\":%d,\"shield_fade\":%d,\"drowned_calm\":%d,\"splash_once\":%d,\"cam_soft\":%d,\"kerb_sat\":%d,\"refinery_calm\":%d,\"refinery_bays\":%d,\"fair_calm\":%d,\"frost_shade\":%d,\"road_tile\":%d,\"arena_pads\":%d,\"shop_gap\":%d,\"trick_soft\":%d,\"cam_calm\":%d,\"edge_swell\":%d,\"blast_calm\":%d,\"trim_soft\":%d,\"wall_tile\":%d,\"glow_disc\":%d}", sw_idle_wait, sim_dnf_any, world_sun_short,
                  kartgfx_wheel_lag, kartgfx_contact, racer_jump_hold, racer_blur, kartgfx_wheel_alias, fx_amb_fade_on, kartgfx_kart_lens, orbit_cage_soft, deco_sign_gap, tunnel_dash, kartgfx_shield_fade, drowned_calm, fx_splash_once, fx_cam_soft, kerb_sat, refinery_calm, refinery_bays, fair_calm, frost_shade, road_tile, arena_pads, shop_gap, fx_trick_soft, racer_cam_calm, hud_edge_swell, fx_blast_calm, arena_trim_soft, arena_wall_tile, arena_glow_disc);
}

void ui_init(void) {
  U.device = DEV_PAD; /* until the first frame asks the engine */
  U.a_start = cw_action_find("start");
  U.a_back = cw_action_find("back");
  U.m_left = cw_action_find("m_left");
  U.m_right = cw_action_find("m_right");
  U.m_up = cw_action_find("m_up");
  U.m_down = cw_action_find("m_down");
  U.m_ok = cw_action_find("m_ok");
  U.a_fwd = cw_action_find("thr_fwd");
  U.a_brake = cw_action_find("thr_back");
  U.a_left = cw_action_find("steer_l");
  U.a_right = cw_action_find("steer_r");
  U.a_pup = cw_action_find("pitch_up");
  U.a_pdn = cw_action_find("pitch_dn");
  U.a_drift = cw_action_find("drift");
  U.a_item = cw_action_find("item");
  U.a_trick = cw_action_find("trick");
  const cw_font_desc sdf = { .mode = CW_FONT_SDF, .sdf_padding = 8 };
  U.f_title = cw_font_load("fonts/Bungee-Regular.ttf", &sdf);
  U.f_hud = cw_font_load("fonts/Fredoka-Bold.ttf", &sdf);
  U.f_small = cw_font_load("fonts/Oswald-VF.ttf", &sdf);

  save_check();
  cw_quality_restore(gfx_saved()); /* the player's graphics settings if they chose any; else Auto */
  cw_text_scale_restore(SAVE.text_scale); /* the player's Text size */
  cw_text_backdrop_set(CW_TEXT_BACKDROP_OFF); /* every line is outlined and shadowed already (tx_o): no Text background row */
  cw_quality_auto(true, 17.5f); /* a steady 60: the default budget, 19 ms, sat happily at 53 fps on a Vega 8 */
  U.laps = SAVE.laps, U.skill = SAVE.skill, U.items = SAVE.items, U.map = SAVE.map;
  if (getenv("RACER_UI_ITEMS")) U.items = atoi(getenv("RACER_UI_ITEMS")) % 3; /* dev aid: the item-box setting the screens show */
  U.cls = SAVE.speed_class, U.assist = SAVE.assist, U.ghost_on = SAVE.ghost_on, U.cup_sel = SAVE.cup_pick;
  U.gmode = RM_RACE;
  U.bt.karts = MAXK, U.bt.secs_i = 2;
  for (int i = 0; i < MAXV; i++) U.veh[i] = SAVE.veh[i], U.col[i] = SAVE.col[i];
  apply_volumes();
  const char *pl = getenv("RACER_PLAYERS");
  U.split = pl ? CW_CLAMP(atoi(pl), 1, MAXV) : 1;
  const char *lp = getenv("RACER_LAPS");
  if (lp) U.laps = CW_CLAMP(atoi(lp), 1, MAX_LAPS);

  /* the ranges the stat bars span: the vehicles' own, padded, so a retune keeps the bars sensible */
  float lo[7], hi[7];
  for (int k = 0; k < 7; k++) lo[k] = 1e9f, hi[k] = -1e9f;
  for (int v = 0; v < NVEH; v++) {
    float x[7] = { VEH[v].top, VEH[v].accel, VEH[v].turn, VEH[v].grip, VEH[v].mass, VEH[v].drift, VEH[v].boost };
    for (int k = 0; k < 7; k++) lo[k] = fminf(lo[k], x[k]), hi[k] = fmaxf(hi[k], x[k]);
  }
  for (int k = 0; k < 7; k++) {
    float pad = (hi[k] - lo[k]) * 0.25f + 1e-3f;
    U.stat_lo[k] = lo[k] - pad, U.stat_hi[k] = hi[k] + pad * 0.4f;
  }
  scr_init();
  cw_debug_i32("ui.mode", &U.mode);
  cw_debug_i32("ui.device", &U.device); /* 0 mouse, 1 pad, 2 keys, 3 touch */
  cw_debug_i32("ui.pending", &U.pending);
  cw_debug_i32("ui.sel", &U.sel);
  cw_debug_i32("ui.humans", &U.setup.humans);
  cw_debug_i32("ui.map", &U.map); /* the map the map pick has selected (a save remembers the last one) */
  cw_debug_command("hudhit", "hudhit [view]: that view's HUD takes a hit (its edge and popup) with the race untouched", cmd_hudhit);
  cw_debug_command("sw", "sw idle_wait <0|1>: 1 = the ride pick waits for every seat, an idle one too (control); sw dnf_any <0|1>: 1 = a race ends 40 s after the first kart home, a computer one too (control); sw sun_short <0|1>: 1 = below High the sun throws no shadow on the play (control); sw wheel_lag <0|1>: 1 = the karts' wheels drawn a tick behind their chassis (control); sw contact <0|1>: 0 = no dark under the karts where they meet the road (control); sw jump_hold <0|1>: 1 = a jump's flight holds the chase camera at the lip (control); sw blur <0|1>: 0 = no motion blur under a boost (control); sw wheel_alias <0|1>: 1 = the wheels drawn crisp at their true turn every frame (control); sw amb_fade <0|1>: 0 = temple's bird flocks and butterfly swarms on at any distance (control); sw kart_lens <0|1>: 0 = another kart drawn whole however close it comes to a camera (control); sw cage_soft <0|1>: 0 = Wreck Orbit's corkscrew rings as bright as before, set before the race loads (control); sw sign_gap <0|1>: 0 = a corner's chevron boards 10 m apart as before, set before the race loads (control); sw tunnel_dash <0|1>: 1 = a tunnel's lamp strip in dashes 4 m apart as before, set before the race loads (control); sw shield_fade <0|1>: 0 = a shield bubble switched on and off in a frame (control); sw drowned_calm <0|1>: 0 = Drowned Downtown's neon stutters, its holograms flicker, its lightning echoes and its wall signs stand a bay apart, set before the race loads (control); sw splash_once <0|1>: 0 = a splash and a cloud under a kart in water every 8 ticks (control); sw cam_soft <0|1>: 0 = a boost flares, sparks and lights full size at a camera and a missile's light stays whole there (control); sw kerb_sat <0|1>: 1 = kerb stripes in full saturated red, set before the race loads (control); sw refinery_calm <0|1>: 0 = Cinder Refinery's lightning, weld light, torches, fire lamps and beacons snap and flicker as before (control); sw refinery_bays <0|1>: 0 = Cinder Refinery's tunnel band changes colour every frame and the pipe tunnel's slits stand 11 m apart, set before the race loads (control); sw fair_calm <0|1>: 0 = the haunted house's lights snap dark and lit at random (control); sw frost_shade <0|1>: 0 = Frostbite Pass's moon shadows full dark (control); sw road_tile <0|1>: 0 = the ice road's texture and Frostbite Pass's packed snow repeat every 8 m, set before the race loads (control); sw arena_pads <0|1>: 0 = an arena's boost strips a near-black plate under blazing chevrons, set before the round loads (control); sw wall_tile <0|1>: 0 = an arena's concrete walls repeat their texture at the map's size, set before the round loads (control); sw glow_disc <0|1>: 0 = the glowing rings round an assault objective's foot at full glow (set before the round loads) and its gold marker ring whole by a camera (control); sw shop_gap <0|1>: 0 = Drowned Downtown's shops each carry a lit name sign and are all lit inside, set before the race loads (control); sw trick_soft <0|1>: 0 = a trick's sparkles at a camera too (control); sw cam_calm <0|1>: 0 = an arena's chase camera turns and rolls with a spinning or tumbling kart and sits in walls and cover (control); sw edge_swell <0|1>: 0 = the HUD's hit, spin, shield, fall and boost edges snap on at each event, the hit edge saturated red, and a view's own kart and screen blink while it comes back (control); sw blast_calm <0|1>: 0 = a blast orange-red, born whole and as big and bright at a camera however many go off there (control); sw trim_soft <0|1>: 0 = an arena's hazard trims yellow on near-black, set before the round loads (control); sw sign_gap <n>, n of 2 or more: seven chevron boards n m apart (control); sw cage_soft <n>, n of 2 or more: Wreck Orbit's rings glow at n tenths (control)", cmd_sw);
  cw_debug_bytes("save.progress", &SAVE, sizeof SAVE);
  cw_debug_i32("save.migrated", &save_migrated);
  cw_debug_field("save.text", &SAVE.text_scale, CW_DBG_U8, 1);
  cw_debug_field("save.text_bg", &SAVE.text_bg, CW_DBG_U8, 1);
  cw_debug_field("save.races", &SAVE.races, CW_DBG_U32, 1);
  cw_debug_field("save.best_lap0", &SAVE.best_lap_cs[0], CW_DBG_U32, 1);
  cw_debug_field("save.trial_cs", SAVE.trial_cs, CW_DBG_U32, NMAPS);
  cw_debug_i32("trial.runs", &U.tr.runs);
  cw_debug_i32("trial.medal", &U.tr.medal);
  cw_debug_i32("trial.gap_cs", &U.tr.gap_cs);
  cw_debug_u32("trial.last_cs", &U.tr.cs);
  cw_debug_u32("trial.best_cs", &U.tr.best_cs);
  cw_debug_i32("cup.race", &U.cup.race);
  cw_debug_field("cup.pts", U.cup.pts, CW_DBG_I32, MAXK);
  cw_debug_i32("cup.best", &U.cup.best);
  U.mode = M_TITLE;
  U.attract_map = 0;
  U.t_stick = U.t_gas = U.t_brake = U.t_drift = U.t_item = U.t_trick = -1;
  touch_setup();
}

/* The three fonts' printable ASCII made up front (about 2 ms a glyph), a few glyphs a call under the loading screen
 * (the warm-up's), in the order one cw_font_preload_range a font made them: true once all are made */
static unsigned font_f;
static uint32_t font_cp = 32;
float ui_fonts_share(void) { return ((float)font_f + (float)(font_cp - 32) / 95.0f) / 3.0f; }
bool ui_fonts_step(void) {
  unsigned f = font_f;
  uint32_t cp = font_cp;
  const cw_font fonts[] = { U.f_title, U.f_hud, U.f_small };
  for (int n = 0; f < sizeof fonts / sizeof fonts[0]; n++) {
    if (n && load_slice_over()) return false;
    cw_font_preload_range(fonts[f], cp, cp);
    if (++cp > 126) cp = 32, f++;
    font_f = f, font_cp = cp;
  }
  return true;
}

void ui_shutdown(void) {}

static void goto_mode(int m) {
  U.mode = m;
  U.mt = 0;
  U.sel = 0;
}

static race_setup attract_setup(int map) {
  U.tr.on = false;
  U.cup.on = false;
  return (race_setup){ .map = map, .laps = 3, .humans = 0, .cpu_skill = 3, .items = true, .attract = true };
}
static void attract_started(int map) {
  game_set_camera(1);
  U.attract_on = game_loaded();
  U.attract_ticks = 0;
  U.attract_map = map;
}
static void start_attract(int map) {
  race_setup rs = attract_setup(map);
  game_start_race(&rs);
  attract_started(map);
}
/* the demo race behind the front end in play (the next map of the rotation, back to the title), loaded a stage a frame
 * under the loading screen (game_load_race) */
static void attract_loaded(void) { attract_started(U.attract_map); }
static void load_attract(int map) {
  race_setup rs = attract_setup(map);
  U.attract_map = map;
  game_load_race(&rs, attract_loaded);
}

/* the first demo race, loaded by main.c's warm-up under the loading screen; a dev run that starts somewhere else
 * (RACER_MAP, RACER_UI) leaves it to the second tick as before */
bool ui_attract_setup(race_setup *rs) {
  if (getenv("RACER_MAP") || getenv("RACER_UI")) return false;
  *rs = attract_setup(U.attract_map);
  return true;
}
void ui_attract_loaded(void) { attract_started(U.attract_map); }

static int next_attract_map(void) { return (U.attract_map + 3) % NMAPS; }

/* what follows a race's load (ui_enter_race at once, enter_race_loading under the loading screen) */
static race_setup entering;
static void entered_race(void) {
  const race_setup *rs = &entering;
  U.attract_on = false;
  goto_mode(M_RACE);
  hud_reset();
  U.saved_this_race = false;
  U.tr.on = rs->mode == RM_TRIAL && !rs->attract && game_is_trial();
  U.tr.map = rs->map;
  U.tr.runs = 0;
  for (int m = 0; m < NMAPS; m++) U.rec_at_start[m] = (int)SAVE.best_lap_cs[m];
  U.fade = 1;
  U.fade_dir = -1;
  /* the humans' input players: human i is read from player i (join may have remapped the pads) */
}

void ui_enter_race(const race_setup *rs) {
  entering = *rs;
  U.setup = *rs;
  U.last = *rs;
  game_start_race(rs);
  entered_race();
}

/* a race the player picked, loaded a stage a frame under the loading screen (game_load_race) */
static void enter_race_loading(const race_setup *rs) {
  entering = *rs;
  U.setup = *rs;
  U.last = *rs;
  game_load_race(rs, entered_race);
}

bool ui_race_runs(void) {
  /* the map is still settling behind the black (world_ready): the race waits for it */
  if (game_loaded() && !world_ready()) return false;
  switch (U.mode) {
  case M_PAUSE: return false;
  case M_RACE: return true;
  case M_RESULTS: return U.tr.on || U.res_ticks < 15 * 60; /* the winner's lap of honour, then the scene holds still (a trial's kart cruises on) */
  case M_STANDINGS:
  case M_CUPEND: return U.mt < 30 * 60;
  default: return game_loaded() && U.attract_on;
  }
}

void ui_race_over(void) {
  if (U.mode == M_RACE) results_build();
  else if (U.attract_on && U.mode != M_RESULTS) begin_pending(PD_ATTRACT);
}

static void begin_pending(int what) {
  if (U.pending != PD_NONE) return;
  U.pending = what;
  U.fade_dir = 1;
}

/* the heavy change that waited for the screen to go black */
static void run_pending(void) {
  int what = U.pending;
  U.pending = PD_NONE;
  switch (what) {
  case PD_START_RACE: {
    race_setup rs = U.setup;
    enter_race_loading(&rs);
    break;
  }
  case PD_RESTART: {
    race_setup rs = U.last;
    enter_race_loading(&rs);
    break;
  }
  case PD_NEXT_MAP: {
    race_setup rs = U.last;
    if (rs.mode == RM_BATTLE) {
      /* the next arena made for the same round */
      int list[NARENAS], n = arena_list(rs.arena_mode, list), at = 0;
      for (int i = 0; i < n; i++)
        if (list[i] == rs.map) at = i;
      rs.map = n > 0 ? list[(at + 1) % n] : 0;
      U.bt.arena = rs.map;
      enter_race_loading(&rs);
      break;
    }
    rs.map = (rs.map + 1) % NMAPS;
    U.map = rs.map;
    if (rs.mode == RM_TRIAL) rs.ghost = trial_ghost_for(rs.map);
    enter_race_loading(&rs);
    break;
  }
  case PD_CUP_NEXT: {
    race_setup rs = cup_race_setup();
    enter_race_loading(&rs);
    break;
  }
  case PD_TO_MENU:
    U.cup.on = false;
    U.tr.on = false;
    game_end_race();
    restore_pads();
    goto_mode(M_TITLE);
    U.title_menu = 1;
    U.sel = 0;
    load_attract(next_attract_map());
    audio_music(0);
    break;
  case PD_ATTRACT:
    load_attract(next_attract_map());
    break;
  default: break;
  }
  U.fade_dir = -1;
}

static void fade_tick(void) {
  if (U.fade_dir > 0) {
    U.fade += 1.0f / 14.0f;
    if (U.fade >= 1) {
      U.fade = 1;
      run_pending();
    }
  } else if (U.fade_dir < 0) {
    /* the loading screen: the black holds until the new map is ready (its scenery cleared from the lanes) */
    if (game_loaded() && !world_ready()) return;
    U.fade -= 1.0f / 22.0f;
    if (U.fade <= 0) U.fade = 0, U.fade_dir = 0;
  }
}

static void dev_screen(void) {
  const char *d = getenv("RACER_UI");
  if (!d || U.dev_done) return;
  U.dev_done = true;
  int n = U.split;
  if (!strcmp(d, "title")) return;
  if (!strcmp(d, "menu")) U.title_menu = 1;
  else if (!strcmp(d, "join")) {
    goto_mode(M_JOIN);
    for (int i = 0; i < n; i++) U.joined[i] = true;
  } else if (!strcmp(d, "vehicle")) {
    U.setup.humans = n;
    goto_mode(M_VEHICLE);
  } else if (!strcmp(d, "map")) goto_mode(M_MAP);
  else if (!strcmp(d, "arena")) {
    /* the battle's arena select (RACER_UI_MAP picks the arena) */
    U.gmode = RM_BATTLE;
    U.setup.humans = n;
    if (getenv("RACER_UI_MAP")) U.bt.arena = atoi(getenv("RACER_UI_MAP")) % NARENAS;
    if (getenv("RACER_UI_ROUND")) U.bt.mode = atoi(getenv("RACER_UI_ROUND")) % AM_KINDS; /* dev aid: 0 battle, 1 capture the flag, 2 king of the mountain */
    goto_mode(M_ARENA);
  } else if (!strcmp(d, "around")) {
    /* the arena rounds' first screen: battle, capture the flag or king of the mountain (RACER_UI_ROUND picks one) */
    U.gmode = RM_BATTLE;
    U.setup.humans = n;
    if (getenv("RACER_UI_ROUND")) U.bt.mode = atoi(getenv("RACER_UI_ROUND")) % AM_KINDS;
    goto_mode(M_ARENA_MODE);
  } else if (!strcmp(d, "bpause")) {
    /* a battle paused (RACER_UI_MAP picks the arena, RACER_UI_ROUND the round) */
    race_setup rs = { .map = getenv("RACER_UI_MAP") ? atoi(getenv("RACER_UI_MAP")) % NARENAS : 0, .laps = 1, .humans = n, .cpu_skill = 3, .items = true, .mode = RM_BATTLE,
                      .arena_mode = getenv("RACER_UI_ROUND") ? atoi(getenv("RACER_UI_ROUND")) % AM_KINDS : 0 };
    for (int i = 0; i < MAXV; i++) rs.vehicle[i] = U.veh[i], rs.colour[i] = U.col[i];
    ui_enter_race(&rs);
    U.fade = 0;
    U.fade_dir = 0;
    goto_mode(M_PAUSE);
  }
  else if (!strcmp(d, "options")) U.from = M_TITLE, goto_mode(M_OPTIONS);
  else if (!strcmp(d, "controls")) U.from = M_TITLE, goto_mode(M_CONTROLS);
  else if (!strcmp(d, "trial")) {
    U.gmode = RM_TRIAL;
    U.setup.humans = 1;
    if (getenv("RACER_UI_MAP")) U.map = atoi(getenv("RACER_UI_MAP")) % NMAPS;
    goto_mode(M_MAP);
    /* the medals of a few maps, so the cards show them */
    SAVE.trial_cs[0] = medal_time(0, MEDAL_GOLD) - 10, SAVE.trial_cs[1] = medal_time(1, MEDAL_SILVER) - 10, SAVE.trial_cs[2] = medal_time(2, MEDAL_AUTHOR) - 10;
    SAVE.trial_cs[3] = medal_time(3, MEDAL_BRONZE) - 10, SAVE.trial_cs[4] = medal_time(4, MEDAL_BRONZE) + 500;
  } else if (!strcmp(d, "cup")) {
    U.gmode = RM_CUP;
    U.setup.humans = n;
    if (getenv("RACER_UI_CUP")) U.cup_sel = atoi(getenv("RACER_UI_CUP")) % NCUPS;
    if (getenv("RACER_UI_UNLOCK")) SAVE.cup_best[0] = (uint8_t)atoi(getenv("RACER_UI_UNLOCK"));
    goto_mode(M_CUP);
  } else if (!strcmp(d, "assist")) {
    U.from = M_TITLE;
    U.opt_sel = OI_ASSIST_STEER;
    goto_mode(M_OPTIONS);
  } else if (!strcmp(d, "trialres")) {
    int map = getenv("RACER_UI_MAP") ? atoi(getenv("RACER_UI_MAP")) % NMAPS : 0;
    race_setup rs = { .map = map, .laps = 1, .humans = 1, .cpu_skill = 3, .mode = RM_TRIAL };
    for (int i = 0; i < MAXV; i++) rs.vehicle[i] = U.veh[i], rs.colour[i] = U.col[i];
    ui_enter_race(&rs);
    U.fade = 0;
    U.fade_dir = 0;
    int tier = getenv("RACER_UI_MEDAL") ? atoi(getenv("RACER_UI_MEDAL")) : 3;
    uint32_t cs = tier >= MEDAL_BRONZE ? medal_time(map, tier) - 20 : medal_time(map, MEDAL_BRONZE) + 900;
    sim *S = (sim *)game_sim();
    S->k[0].finished = true;
    S->k[0].finish_tick = (int)(cs * TICK_HZ / 100);
    S->phase = PH_DONE;
    bool rec = !getenv("RACER_UI_RECORD") || atoi(getenv("RACER_UI_RECORD"));
    SAVE.trial_cs[map] = rec ? 0 : cs - 137;
    trial_results_build();
    if (getenv("RACER_UI_GHOST")) U.tr.had_ghost = true, U.tr.ghost_cs = (uint32_t)((int)cs - atoi(getenv("RACER_UI_GHOST"))), U.tr.gap_cs = atoi(getenv("RACER_UI_GHOST"));
    U.res_ticks = 200;
  } else if (!strcmp(d, "standings") || !strcmp(d, "cupend")) {
    memset(&U.cup, 0, sizeof U.cup);
    U.cup.on = true;
    U.cup.cup = getenv("RACER_UI_CUP") ? atoi(getenv("RACER_UI_CUP")) % NCUPS : 0;
    U.cup.race = !strcmp(d, "cupend") ? CUP_RACES - 1 : getenv("RACER_UI_RACE") ? atoi(getenv("RACER_UI_RACE")) : 1;
    U.cup.humans = n;
    U.cup.counted = U.cup.race;
    int want = getenv("RACER_UI_PLACE") ? CW_CLAMP(atoi(getenv("RACER_UI_PLACE")), 1, 8) : 2;
    /* kart 0 ends where asked; the others take the other places in kart order */
    int rank_of[MAXK], r = 1;
    for (int i = 0; i < MAXK; i++) {
      if (i == 0) rank_of[i] = want;
      else {
        if (r == want) r++;
        rank_of[i] = r++;
      }
    }
    for (int i = 0; i < MAXK; i++) {
      U.cup.pts[i] = 90 - 10 * rank_of[i] + (i * 3) % 4;
      U.cup.race_pts[i] = POINTS[(rank_of[i] + (i % 3)) % MAXK];
      U.cup.last_place[i] = rank_of[i];
    }
    for (int i = 0; i < MAXV; i++) U.col[i] = U.col[i] & 7;
    if (!strcmp(d, "cupend")) {
      if (getenv("RACER_UI_UNLOCK_NOW")) SAVE.cup_best[0] = 0;
      cup_finish();
      U.res_ticks = 200;
    } else cup_open_standings();
    U.mt = 120;
  } else if (!strcmp(d, "pause") || !strcmp(d, "results")) {
    race_setup rs = { .map = getenv("RACER_UI_MAP") ? atoi(getenv("RACER_UI_MAP")) % NMAPS : 0, .laps = getenv("RACER_LAPS") ? atoi(getenv("RACER_LAPS")) : 1,
                      .humans = n, .cpu_skill = 3, .items = true };
    for (int i = 0; i < MAXV; i++) rs.vehicle[i] = U.veh[i], rs.colour[i] = U.col[i];
    ui_enter_race(&rs);
    U.fade = 0;
    U.fade_dir = 0;
    if (!strcmp(d, "pause")) goto_mode(M_PAUSE);
    else if (getenv("RACER_UI_FAKE")) fake_results();
  }
}

void ui_fixed(void) {
  U.ticks++;
  U.mt++;
  U.time = (float)U.ticks / 60.0f;
  read_devices();
  fade_tick();
  /* the dev screen is chosen before the demo race loads */
  if (U.ticks == 1 && getenv("RACER_UI")) dev_screen();
  /* the demo race behind the front end (not when a dev run starts a race by itself) */
  if (U.ticks == 2 && !getenv("RACER_MAP") && U.mode != M_RACE && U.mode != M_PAUSE && U.mode != M_RESULTS) {
    /* (the warm-up has loaded it already, unless a dev run skipped that or the load failed) */
    bool fresh = !game_loaded();
    if (fresh) start_attract(U.attract_map);
    if (fresh || U.attract_on) audio_music(0);
  }
  if (U.attract_on && game_loaded() && U.mode != M_RACE) {
    if (++U.attract_ticks > ATTRACT_SECS * 60 && U.pending == PD_NONE && U.fade_dir == 0) begin_pending(PD_ATTRACT);
  }
  if (cw_quality_menu_is_open()) {
    /* the graphics page has the presses */
    cw_quality_menu_update();
    if (!cw_quality_menu_is_open()) {
      sfx_back();
      if (cw_quality_menu_changed()) save_write();
    }
    return;
  }
  touch_tick();
  hud_tick();
  scr_tick();
}

void ui_render(float W, float H) {
  read_device();
  U.time = (float)U.ticks / 60.0f;
  hud_draw(W, H);
  scr_draw(W, H);
  if (U.fade > 0) cw_r2d_rect(cw_rect_make(0, 0, W, H), rgba(0.01f, 0.01f, 0.02f, ease_io(U.fade)));
  /* the map settling behind the black (world_ready: its scenery cleared from the lanes, a bite a frame): a bar, so the
   * wait after the loading screen reads as more of it */
  if (U.fade >= 1 && game_loaded() && !world_ready()) {
    float s = H / 540.0f, bw = fminf(W * 0.6f, 420 * s), x = (W - bw) * 0.5f, y = H * 0.5f, p = world_settle_progress();
    cw_r2d_rect(cw_rect_make(x, y, bw, 6 * s), rgba(0.165f, 0.188f, 0.271f, 1));
    cw_r2d_rect(cw_rect_make(x, y, bw * p, 6 * s), rgba(1, 0.698f, 0.243f, 1));
    char label[64];
    snprintf(label, sizeof label, "Preparing the track\xe2\x80\xa6 %d%%", (int)(p * 100));
    cw_r2d_text(cw_ui_font_sans(), label, cw_v2(x, y + 14 * s), &(cw_text_style){ .size = 16 * s, .color = rgba(0.604f, 0.631f, 0.714f, 1) });
  }
}
