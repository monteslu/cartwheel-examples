/* BikeMesa: a downhill bike game on cartwheel and three.c (three.js r186). A
 * 2D Box2D bicycle and rider ride hand-shaped lines through 3D worlds:
 * killer jumps, rollers, drops, flips and ridiculous crashes.
 *
 *   flow      title (the rider riding by) -> player select (a rider and a
 *             bike each; pads 2-4 join here) -> track select -> 3-2-1 -> ride
 *             (crash: the rider tumbles, back at the last checkpoint) ->
 *             finish: time, medal, tricks, best
 *   input     gamepad first, nothing past a d-pad, four face buttons, Start
 *             and Back needed (south pedal, east brake / back-pedal, west hop,
 *             left / right lean, north + a direction poses, Back checkpoint,
 *             Start pause; assets/input.cfg), the keyboard through the host
 *             (every wasmcart host maps it to pad 0 with its keymap: the game
 *             binds and names no keys), on-screen touch
 *             controls from the first frame on phones (a floating lean stick;
 *             PEDAL / BRAKE / HOP and the three held poses in an arc for the
 *             right thumb; RESET and pause apart at the top; a buzz on each
 *             press, cw_platform_vibrate; cw_platform_touch_primary), menus by
 *             mouse or tap
 *   scoring   time against the track's par (gold, silver, bronze), tricks
 *             (flips, big air, wheelies, clean landings) as points; bests
 *             persist in cw_app_desc.save, tracks open in order
 *
 * Determinism: the whole run replays identically from the input stream
 * (fixed ticks, cartwheel/math.h, Box2D). The camera eases in the fixed tick
 * and is interpolated for drawing; the debug fields name the state the
 * gates compare across hosts. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cartwheel/debug.h"
#include "cartwheel/environment.h"
#include "cartwheel/pipeline.h"
#include "cartwheel/save.h"
#include "cartwheel/decals.h"
#include "cartwheel/platform.h"
#include "cartwheel/prompt.h"
#include "cartwheel/quality.h"
#include "cartwheel/quality_menu.h"
#include "cartwheel/render2d.h"
#include "cartwheel/resource.h"
#include "cartwheel/splats.h"
#include "game.h"

#include "tracks.inc"

static struct cw_splats *contact_set; /* the bikes' contact blobs (contact_add) */
static void contact_free(void);
/* the tracks a player sees: the tuned ones in order (a dev build with
 * BIKEMESA_ALL_TRACKS set shows every track) */
static int visible_tracks(void) {
  int n = 0;
  bool all = getenv("BIKEMESA_ALL_TRACKS") != NULL;
  while (n < (int)CW_ARRAY_LEN(TRACKS) && (all || TRACKS[n].ready)) n++;
  return n;
}
#define RIDER_CHARACTER_COUNT 3
#define RIDER_BIKE_COUNT BIKE_MODEL_COUNT
static bool person_preview_build;
static const char *const BIKE_NAMES[RIDER_BIKE_COUNT] = { "FOLDING 16\"", "CRUISER 26\"", "E-BIKE 27.5\"", "DJ CARGO 26/20\"", "PENNY FARTHING 60/16\"", "BMX 20\"", "ADULT BIG WHEEL 26/12\"" };
static const char *const COLOR_NAMES[BIKE_COLOR_COUNT] = { "GREEN", "RED", "BLUE", "YELLOW", "ORANGE", "PURPLE", "BLACK", "WHITE" };
int TRACK_COUNT;
const track_desc *track_get(int i) { return i >= 0 && i < (int)CW_ARRAY_LEN(TRACKS) ? &TRACKS[i] : NULL; }

#define COUNT_TICKS 180
#define CRASH_TICKS 140     /* the rider tumbles this long before the replay (2.3 s: the ragdolls are worth watching) */
#define REPLAY_BEFORE 24    /* ticks replayed before the crash */
#define REPLAY_TICKS (REPLAY_BEFORE + CRASH_TICKS) /* ticks replayed in all: the run in, and the whole crash to the respawn */
#define REPLAY_SPEED 0.33f  /* slow motion */
#define RING 256
#define LANE_TICKS 18      /* a lane change: 0.3 s across */
#define RACE_GRACE (10 * TICK_HZ) /* the race ends this long after the first rider is home */
/* tricks: points pend in the air and bank on the landing (a crash loses
 * them): a frontflip 800, a backflip 500, a double x2.5, a triple x4, a
 * quad x5.5 (an air counts at most MAX_FLIPS: the bike's spin is capped,
 * bike.c AIR_SPIN_MAX, and a long low-gravity air cannot farm more); a pose held at least POSE_MIN ticks: no-hander
 * 300, no-footer 300, superman 600 (more the longer); a pose and a flip
 * together x1.5 more. The landing scales it: PERFECT x1.5 (the frame within
 * LAND_PERFECT of the slope), CLEAN x1, SKETCHY x0.5 (past LAND_CLEAN). */
#define MAX_FLIPS 4
#define LOOP_RUN_IN 40.0f /* m: a boost strip ending this close before a loop is its run-in */
#define FRONT_POINTS 800
#define BACK_POINTS 500
#define POSE_MIN 12
#define LAND_PERFECT 0.12f
#define LAND_CLEAN 0.35f
#define STAR2 3000 /* a run's score for the second star */
#define STAR3 8000

save_data SAVE;

/* a rider's own race: one per player (local multiplayer); solo rides RD[0] */
typedef struct rider_t {
  int32_t crashes, checkpoint, score, flips, tricks, finished;
  uint32_t cork_done;
  bool hoop_done, hoop_award;
  int32_t hoop_hits;
  int32_t landings, air_max, resets, combo, combo_max;
  /* landings by quality, landings in a pose, the trick the third star wants, this air's points, the air tricks' points banked */
  int32_t perfects, sketchy, bails, star3_trick, pending, banked;
  int32_t high_lines;         /* debug field: high routes ridden out */
  uint32_t high_done;
  float respawn_pos[2];       /* debug field: where the last respawn put the bike */
  int combo_ticks;           /* a trick inside this window chains the combo */
  float check_x, check_y;    /* where a respawn puts the bike */
  int next_check;
  int shake;
  int boost_ticks;
  /* camera: eased in the fixed tick, interpolated for the frame */
  t3_vec3 cam_prev_at, cam_at;
  float cam_prev_dist, cam_dist;
  bool cam_snap;
  cw_node cam;               /* this rider's camera (a view of its own in multiplayer) */
  /* multiplayer */
  int down_ticks;            /* crashed: ticks till the replay (or the respawn) */
  /* the wipeout replay: the ring of this rider's poses (ring_n recorded), the
   * crash's index in it, frames into the replay (0: none playing) */
  int ring_n, crash_rec, replay_t;
  bool oof, deer_crash;
  int32_t finish_ticks, place; /* the race clock at the line; 1st, 2nd... (0: still riding) */
  int lane_from, lane_to, lane_t; /* a lane change under way: lane_t counts up to LANE_TICKS */
  int prev_ly;
  bool lean_lock;            /* a lean held through the wipeout: ignored on the new bike till let go */
  /* render only */
  bike_pose live, replay;    /* split screen: the frame's pose, and the replay's (its own view shows that) */
  popup popups[MAX_POPUPS];
  int popup_count;
  int banner_ticks;
  char banner[48];
} rider_t;
static rider_t RD[MAX_RIDERS];
static rider_t *P = RD;
/* cam.jolts: frames whose camera, as drawn (the camera node's global transform), stood off the follow camera the
 * game placed it at by over a millimetre: a shake is exactly that offset. Never, unless BIKEMESA_SHAKE_BUG, the camera
 * gate's control: the camera never shakes, a crash and a hard landing are felt in the rider's pad */
static int cam_jolts;
static void jolt_check(cw_node cam, t3_vec3 follow, bool live) { /* live: riding (the replay and other screens place the camera elsewhere) */
  static cw_node last_cam;
  static t3_vec3 last_follow;
  static bool have;
  if (have && live && last_cam.id == cam.id) { /* last frame's placement, now that the tree has drawn it */
    const t3_mat4 *m = cw_node3d_global_transform(cam);
    if (m) {
      float dx = m->e[12] - last_follow.x, dy = m->e[13] - last_follow.y, dz = m->e[14] - last_follow.z;
      if (dx * dx + dy * dy + dz * dz > 1e-6f) cam_jolts++;
    }
  }
  last_cam = cam, last_follow = follow, have = live;
}
static bool shake_bug(void) {
  static int bug = -1;
  if (bug < 0) bug = getenv("BIKEMESA_SHAKE_BUG") != NULL;
  return bug;
}
static int PL; /* the player whose controls are read (rider P's) */
static int NRID = 1; /* riders in this race (1: solo) */
static void use_rider(int i);
static float rider_z(int i);
static void set_lane_now(int lane);
static void views_setup(void);
static void camera_tick(void);
static void gfx_input(void);
static uint64_t gfx_frame = UINT64_MAX; /* the last frame the graphics page had the presses (gfx_input) */
static void rider_finish(void);

static struct {
  /* debug fields */
  int32_t state, track, ticks, state_ticks, ride_ticks, medal, new_best;
  int32_t ride_start; /* the tick the ride starts on (GO): set when the countdown begins, 0 off a race */
  int32_t stars, locked_bumps;
  int bump_tile, bump_ticks;  /* a locked tile shaking */
  int32_t replays;            /* debug field: wipeout replays shown */
  int32_t replay_ticks;       /* debug field replay.ticks: the run's ticks the last replay played (REPLAY_TICKS unless skipped) */
  float bike_pos[2], bike_velocity[2], cam_pos[3];
  uint32_t state_hash;
  /* local multiplayer: pads 2-4 join on the player select */
  int32_t players;           /* riders in the next race (1 = solo) */
  int32_t slot[MAX_RIDERS];  /* each player's place in the player select (SLOT_*); P1 is always in */
  int32_t chr[MAX_RIDERS], bike[MAX_RIDERS], color[MAX_RIDERS]; /* rider, frame, paint */
  int slot_ticks[MAX_RIDERS]; /* ticks since the slot last changed */
  int32_t finish_count, race_over_ticks;
  int32_t places[MAX_RIDERS]; /* debug field: each rider's place at the line (0: not finished) */
  /* flow */
  cw_node scene, camera, sun, post;
  const track_desc *t;
  bool attract;              /* the title's ride-by: the autopilot rides */
  int select_cursor;
  bool paused;
  int pause_cursor;
  /* render only */
  /* actions */
  cw_action a_up, a_down, a_pedal, a_brake, a_back, a_fwd, a_reset, a_pause, a_hop, a_pose, a_pose_hands, a_pose_feet, a_pose_super, m_left, m_right, m_up, m_down, m_ok, m_back, a_retry, a_settings;
} G;

/* the replay rings: each rider's every ride / crash tick's pose (presentation only) */
static bike_pose ring[MAX_RIDERS][RING];
static deer_pose deer_ring[MAX_RIDERS][RING][DEER_CROSSINGS];
enum { SLOT_OUT, SLOT_RIDER, SLOT_BIKE, SLOT_COLOR, SLOT_READY };
static int TOUCH_HOP = -1, TOUCH_PEDAL = -1, TOUCH_BRAKE = -1, TOUCH_STICK = -1, TOUCH_RESET = -1, TOUCH_PAUSE = -1, TOUCH_POSE[3] = { -1, -1, -1 };

/* ── autopilot (bikemesa_auto): a session played with no one at the pads ──
 * It presses south through each screen as it comes up, however many frames a
 * host spends loading first, and pedals the race. BIKEMESA_PLAYERS (2-4, a
 * native run's environment) has pads 2-4 join on the player select and race
 * too: the split screen without anyone at the pads. */
#ifdef BIKEMESA_AUTOPILOT
static int auto_players(void) {
  const char *e = getenv("BIKEMESA_PLAYERS");
  return e ? CW_CLAMP(atoi(e), 1, MAX_RIDERS) : 1;
}
static void autopilot_filter(cw_raw_input *in, uint64_t frame, void *user) {
  (void)user, (void)frame;
  memset(in->pads, 0, sizeof in->pads);
  memset(in->keys, 0, sizeof in->keys);
  memset(in->keys_pressed, 0, sizeof in->keys_pressed);
  in->mouse_buttons = in->mouse_pressed = 0;
  int phase = G.state_ticks % 20;
  uint32_t tap = phase == 12 || phase == 13 ? 1u << CW_PAD_SOUTH : 0; /* south down for two ticks every 20 */
  for (int p = 0; p < auto_players(); p++) {
    in->pads[p].connected = true;
    switch (G.state) {
    case GS_TITLE:
    case GS_SELECT: in->pads[p].buttons = p == 0 ? tap : 0; break; /* P1 starts and picks the first track */
    case GS_CHARACTER: in->pads[p].buttons = tap; break;          /* everyone joins, picks and is ready */
    case GS_COUNT:
    case GS_RIDE:
    case GS_CRASH:
    case GS_REPLAY:
    case GS_FINISH: in->pads[p].buttons = 1u << CW_PAD_SOUTH; break; /* pedal (held: it skips no replay) */
    default: break;
    }
  }
}
#endif

/* ── audio ──────────────────────────────────────────────────────────── */

static const char *const SFX_FILES[SFX_COUNT] = {
  "audio/pedal.wav", "audio/land.wav", "audio/crash.wav", "audio/thud.wav", "audio/check.wav", "audio/finish.wav",
  "audio/trick.wav", "audio/select.wav", "audio/locked.wav", "audio/count.wav", "audio/go.wav", "audio/boost.wav",
  "audio/whoosh.wav", "audio/star.wav", "audio/slowcrash.wav", "audio/toy-ball.wav", "audio/toy-block.wav", "audio/toy-chicken.wav" };
static struct {
  bool on;
  cw_bus music_bus, sfx_bus;
  cw_res sfx_res[SFX_COUNT], music_res;
  cw_sound sfx[SFX_COUNT];
  int cooldown[SFX_COUNT];
  cw_voice music;
  const char *music_name;
} A;

void game_sfx(sfx_id id, float volume) {
  if (!A.on || A.cooldown[id] > 0) return;
  A.cooldown[id] = id==SFX_CHICKEN?24:id>=SFX_BALL?8:5;
  cw_audio_play(A.sfx[id], &(cw_play_desc){ .bus = A.sfx_bus, .volume = volume });
}

static void audio_init(void) {
  A.on = getenv("BIKEMESA_NO_AUDIO") == NULL && cw_audio_init(&(cw_audio_desc){ 0 });
  if (!A.on) return;
  A.music_bus = cw_bus_create("music", CW_AUDIO_MASTER);
  A.sfx_bus = cw_bus_create("sfx", CW_AUDIO_MASTER);
  cw_bus_set_volume(A.music_bus, 0.38f);
  cw_bus_add_fx(CW_AUDIO_MASTER, &(cw_fx_desc){ .type = CW_FX_LIMITER, .limiter = { -1, 0.1f } });
  for (int i = 0; i < SFX_COUNT; i++) {
    A.sfx_res[i] = cw_res_load(SFX_FILES[i], 0);
    A.sfx[i] = cw_res_audio_sound(A.sfx_res[i], &(cw_sound_desc){ .mode = CW_SOUND_SAMPLE, .max_voices = 3, .bus = A.sfx_bus });
  }
}

/* each track's own loop (audio/<name>.ogg), crossfaded when it changes */
static void music_play(const char *name) {
  if (!A.on || (A.music_name && !strcmp(A.music_name, name))) return;
  if (A.music_name) cw_voice_stop(A.music, 1.0f);
  if (A.music_res.id) cw_res_release(A.music_res);
  char path[64];
  snprintf(path, sizeof path, "audio/%s.ogg", name);
  A.music_res = cw_res_load(path, 0);
  cw_sound s = cw_res_audio_sound(A.music_res, &(cw_sound_desc){ .mode = CW_SOUND_STREAM, .bus = A.music_bus });
  A.music = cw_audio_play(s, &(cw_play_desc){ .loop = true, .fade_in = 1.5f, .bus = A.music_bus });
  A.music_name = name;
}

/* ── input devices: the engine says which one each player used last ── */

/* P1's device, as the engine's prompts see it (cartwheel/prompt.h): it picks
 * the prompts and whether the touch controls show. Asked once a frame in
 * update (prompts are presentation, never the fixed tick) and kept here for
 * the touch buzz and the debug field input.mode (0 mouse, 1 pad, 3 touch).
 * The game binds no keys: the host maps the keyboard to pad 0, so a keyboard
 * player reads the pad's glyphs. A raw key a host still passes (one outside
 * its keymap) or the mouse in a ride would leave the engine on a device with
 * no bindings, so those draw as the pad. */
static cw_prompt_device p1_device = CW_PROMPT_MOUSE;
static int32_t input_mode;
static uint32_t prev_mouse_buttons;
static bool mouse_clicked;

static void read_mouse(void) {
  const cw_raw_input *in = cw_input_raw();
  mouse_clicked = (in->mouse_buttons & 1) && !(prev_mouse_buttons & 1);
  prev_mouse_buttons = in->mouse_buttons;
}
static void read_device(void) {
  /* a phone starts on touch before its first tap. The hosts report pad 0 as
   * connected with no pad in hand, and the engine prefers a connected pad, so
   * until P1 presses a pad button or a key a touch-first device is held on
   * touch (a tap is the engine's own touch switch) */
  static bool held, pressed;
  if (!pressed) {
    const cw_raw_input *in = cw_input_raw();
    for (int i = 0; i < CW_MAX_PADS; i++) pressed |= in->pads[i].pressed != 0;
    for (int k = 0; k < CW_KEY_COUNT && !pressed; k++) pressed |= in->keys_pressed[k] != 0;
    bool hold = !pressed && cw_platform_touch_primary();
    if (hold != held) cw_prompt_force_device(0, hold ? CW_PROMPT_TOUCH : CW_PROMPT_NONE);
    held = hold;
  }
  /* the keyboard (a raw key outside a host's keymap) and the mouse in a ride draw as the pad: only this game's own
   * forcing is undone each frame, so a test's forced device stands */
  static bool as_pad;
  if (as_pad) cw_prompt_force_device(0, CW_PROMPT_NONE), as_pad = false;
  cw_prompt_device d = cw_prompt_device_of(0);
  bool riding = G.state == GS_RIDE || G.state == GS_COUNT;
  if (d == CW_PROMPT_KEYBOARD || (d == CW_PROMPT_MOUSE && riding)) cw_prompt_force_device(0, d = CW_PROMPT_PAD), as_pad = true;
  p1_device = d;
  input_mode = p1_device == CW_PROMPT_PAD ? 1 : p1_device == CW_PROMPT_TOUCH ? 3 : 0;
}
static bool on_touch(void) { return p1_device == CW_PROMPT_TOUCH; }
/* a player on a pad (the keyboard is pad 0) reads glyphs; the mouse and touch click or tap what they see */
static bool shows_glyphs(int player) {
  cw_prompt_device d = player == 0 ? p1_device : cw_prompt_device_of(player);
  return d == CW_PROMPT_PAD;
}

static cw_vec2 mouse_canvas(void) {
  const cw_raw_input *in = cw_input_raw();
  return cw_r2d_window_to_canvas(cw_v2(in->mouse_x, in->mouse_y));
}
static bool in_rect(cw_vec2 m, cw_rect r) { return m.x >= r.x && m.x < r.x + r.w && m.y >= r.y && m.y < r.y + r.h; }
enum { PAUSE_RESUME, PAUSE_CHECKPOINT, PAUSE_RESTART, PAUSE_BIKES, PAUSE_TRACKS, PAUSE_GRAPHICS, PAUSE_TEXT_SIZE, PAUSE_TEXT_BG, PAUSE_ITEMS };
/* the pause menu's layout, from the size its words draw at (drawn in the HUD section; the pointer here shares it):
 * a long menu shows the rows that fit and scrolls with the choice */
typedef struct pause_geo { float x, w, y0, h, pitch, title_y; int first, n; bool card; float card_y; } pause_geo;
static pause_geo pause_layout(float W, float H, float s);
static pause_geo pause_drawn; /* the last drawn layouts: the pointer reads them (prompts are measured only while drawing) */
static cw_rect pause_rect(int i, float W, float H, float s) {
  (void)W, (void)H, (void)s;
  pause_geo g = pause_drawn;
  int k = i - g.first;
  if (k < 0 || k >= g.n) return cw_rect_make(-1e4f, -1e4f, 0, 0); /* scrolled away */
  return cw_rect_make(g.x, g.y0 + k * g.pitch, g.w, g.h);
}
/* the track select's CHANGE BIKE button, bottom left, sized from its word */
static cw_rect change_bike_rect(float W, float H, float s);
/* the finish card (solo), from the size its words draw at; its three buttons take the pointer */
typedef struct finish_geo { cw_rect card, btn[3]; float time_y, medal_y, medal_h, stats_y, score_y, hint_y; } finish_geo;
static finish_geo finish_layout(float W, float H, float s);
static finish_geo finish_drawn;
static cw_rect finish_action_rect(int i, float W, float H, float s) { (void)W, (void)H, (void)s; return finish_drawn.btn[i]; }

/* ── save data ──────────────────────────────────────────────────────── */

/* The save is the engine's save store (cartwheel/save.h) over the app's save data, with one slot, "progress", that
 * holds save_data. A field added at the end of save_data needs nothing: an older slot loads with it at 0. Change
 * PROGRESS_VERSION (and give cw_save_read a migrate hook) only for a change a prefix copy cannot follow. */
#define PROGRESS_VERSION 1
static uint8_t save_block[sizeof(save_data) + 4096]; /* room for the slot to grow and for more slots */

/* Before the store the save data was one struct, legacy_save: versions 3 to 12. A block holding one is read once,
 * carried to version 12 by the steps below and written into the "progress" slot (save_legacy). */
#define LEGACY_MAGIC 0x534D4B42u /* 'BKMS' */
#define LEGACY_VERSION 12
#define SAVE_V11_SIZE 244 /* version 11: no text settings */
#define SAVE_V3_SIZE 204
#define SAVE_V8_SIZE 208
#define SAVE_V9_SIZE 220
typedef struct legacy_save {
  uint32_t magic;
  uint16_t version, size;
  uint32_t checksum;
  save_track tr[BIKEMESA_TRACKS_MAX];
  uint32_t quality;
  uint8_t text_size, text_bg, pad[2];
} legacy_save;
#define LEGACY_HEAD offsetof(legacy_save, tr) /* what follows the header is save_data's start, byte for byte */
_Static_assert(offsetof(legacy_save, text_size) == SAVE_V11_SIZE, "version 11 ended where the text settings start");
_Static_assert(sizeof(save_data) >= sizeof(legacy_save) - LEGACY_HEAD, "save_data only grows");
static legacy_save L;

static uint32_t legacy_sum(void) {
  const uint8_t *b = (const uint8_t *)&L.tr;
  uint32_t h = 2166136261u;
  /* Legacy saves are shorter; hash their original payload before moving quality. */
  size_t n = L.size >= 12 && L.size <= sizeof L ? L.size - 12 : 0;
  for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u;
  return h ^ (L.version | (uint32_t)L.size << 16);
}
/* L, as loaded: carried to version 12, or false when it is not a save this game wrote */
static bool legacy_upgrade(void) {
  if (L.magic == LEGACY_MAGIC && L.version == 3 && L.size == SAVE_V3_SIZE && L.checksum == legacy_sum()) {
    L.quality = L.tr[15].best_ticks ? (uint32_t)L.tr[15].best_ticks : L.tr[15].stars;
    memset(&L.tr[13], 0, 3 * sizeof L.tr[0]);
    memcpy((uint8_t *)&L + 204, &L.quality, sizeof L.quality);
    L.version = 4;
    L.size = SAVE_V8_SIZE;
    L.checksum = legacy_sum();
  }
  /* Downtown now finishes at 873 m instead of 289/385/729 m. Retain unlocks,
   * trick achievements and other tracks; the old time/medal is incomparable. */
  if (L.magic == LEGACY_MAGIC && (L.version == 4 || L.version == 5 || L.version == 6) && L.size == SAVE_V8_SIZE && L.checksum == legacy_sum()) {
    L.tr[2].best_ticks = 0;
    L.tr[2].medal = 0;
    L.tr[13].best_ticks = 0; L.tr[13].medal = 0;
    L.version = 8;
    L.checksum = legacy_sum();
  }
  /* Giant circus loop changes only track 14's time/medal comparison. */
  if (L.magic == LEGACY_MAGIC && L.version == 7 && L.size == SAVE_V8_SIZE && L.checksum == legacy_sum()) {
    L.tr[13].best_ticks = 0; L.tr[13].medal = 0;
    L.version = 8; L.checksum = legacy_sum();
  }
  if (L.magic == LEGACY_MAGIC && L.version == 8 && L.size == SAVE_V8_SIZE && L.checksum == legacy_sum()) {
    uint32_t old_quality;
    memcpy(&old_quality, (const uint8_t *)&L + 204, sizeof old_quality);
    memset(&L.tr[16], 0, 3 * sizeof L.tr[16]);
    L.quality = old_quality;
    L.version = LEGACY_VERSION;
    L.size = (uint16_t)sizeof L;
    L.checksum = legacy_sum();
  }
  if (L.magic == LEGACY_MAGIC && L.version == 9 && L.size == SAVE_V9_SIZE && L.checksum == legacy_sum()) {
    uint32_t old_quality;
    memcpy(&old_quality, (const uint8_t *)&L + 216, sizeof old_quality);
    memset(&L.tr[17], 0, 2 * sizeof L.tr[17]);
    L.quality = old_quality;
    L.version = LEGACY_VERSION;
    L.size = (uint16_t)sizeof L;
    L.checksum = legacy_sum();
  }
  if (L.magic == LEGACY_MAGIC && L.version == 10 && L.size == 232 && L.checksum == legacy_sum()) {
    uint32_t old_quality;
    memcpy(&old_quality, (const uint8_t *)&L + 228, sizeof old_quality);
    memset(&L.tr[18], 0, sizeof L.tr[18]);
    L.quality = old_quality;
    L.version = LEGACY_VERSION;
    L.size = (uint16_t)sizeof L;
    L.checksum = legacy_sum();
  }
  /* version 11 ended at the graphics word: the text settings start at their defaults (legacy_sum hashes by the saved size) */
  if (L.magic == LEGACY_MAGIC && L.version == 11 && L.size == SAVE_V11_SIZE && L.checksum == legacy_sum()) {
    L.text_size = L.text_bg = L.pad[0] = L.pad[1] = 0;
    L.version = LEGACY_VERSION;
    L.size = (uint16_t)sizeof L;
    L.checksum = legacy_sum();
  }
  return L.magic == LEGACY_MAGIC && L.version == LEGACY_VERSION && L.size == sizeof L && L.checksum == legacy_sum();
}
/* the store found the old struct in the block: keep its progress in the slot */
static bool save_imported;
static void save_legacy(cw_save_store *st, const void *old, size_t n, void *u) {
  (void)u;
  if (getenv("CW_TEST_SAVE_NO_IMPORT")) return; /* the save gate's control: an old save is lost */
  memset(&L, 0, sizeof L);
  memcpy(&L, old, n < sizeof L ? n : sizeof L);
  if (!legacy_upgrade()) {
    cw_warn("bikemesa: save data rejected (magic %08x version %u), starting fresh", L.magic, L.version);
    return;
  }
  save_imported = cw_save_write(st, "progress", PROGRESS_VERSION, (const uint8_t *)&L + LEGACY_HEAD, sizeof L - LEGACY_HEAD);
}

static void save_reset(void) {
  memset(&SAVE, 0, sizeof SAVE);
  SAVE.tr[0].shown = 1;
}
/* Graphics settings have their own field; version 3 used the unused last track. */
#define QUALITY_SAVE SAVE.quality
static void save_write(void) {
  uint32_t q = cw_quality_saved();
  if (q) {
    QUALITY_SAVE = (int32_t)q;
  }
  SAVE.text_size = cw_text_scale_saved();
  SAVE.text_bg = (uint8_t)cw_text_backdrop_get();
  cw_save_store *st = cw_save_app_store(NULL, NULL);
  if (st && cw_save_write(st, "progress", PROGRESS_VERSION, &SAVE, sizeof SAVE)) cw_save_commit();
}
static void save_check(void) {
  cw_save_store *st = cw_save_app_store(save_legacy, NULL);
  cw_save_result r = st ? cw_save_read(st, "progress", PROGRESS_VERSION, &SAVE, sizeof SAVE, NULL, NULL) : CW_SAVE_NONE;
  if (r == CW_SAVE_NONE || r == CW_SAVE_DISCARDED || r == CW_SAVE_NEWER) save_reset();
  if (save_imported) cw_save_commit(); /* the old struct, now a store */
  for (int i = 0; i < BIKEMESA_TRACKS_MAX; i++)
    if (SAVE.tr[i].medal > 3) SAVE.tr[i].medal = 3;
}
static bool track_open(int i) { return i == 0 || (i < TRACK_COUNT && SAVE.tr[i - 1].cleared); }
static void save_preset(int n) {
  save_reset();
  for (int i = 0; i < n && i < BIKEMESA_TRACKS_MAX; i++) {
    SAVE.tr[i].cleared = 1;
    SAVE.tr[i].medal = 1;
    SAVE.tr[i].shown = 1;
  }
  save_write();
}
static int32_t dbg_unlocked;
static void save_fields(void) {
  dbg_unlocked = 0;
  for (int i = 0; i < TRACK_COUNT; i++) dbg_unlocked += track_open(i);
}

/* ── popups and banners ─────────────────────────────────────────────── */

static void popup_add(const char *text, int points) {
  if (P->popup_count == MAX_POPUPS) {
    memmove(P->popups, P->popups + 1, sizeof P->popups[0] * (MAX_POPUPS - 1));
    P->popup_count--;
  }
  popup *p = &P->popups[P->popup_count++];
  snprintf(p->text, sizeof p->text, "%s", text);
  p->points = points;
  p->age = 0;
  p->x = bike_get()->x;
  p->y = bike_get()->y + 2.2f;
  if (points > 0 && !G.attract) P->score += points;
}
/* a trick: tricks landed within 3 s of each other chain a combo
 * multiplier (x2 .. x5); a crash breaks it */
#define COMBO_WINDOW 180
static void trick(const char *text, int base) {
  P->combo = P->combo_ticks > 0 ? (P->combo < 5 ? P->combo + 1 : 5) : 1;
  P->combo_ticks = COMBO_WINDOW;
  if (P->combo > P->combo_max && !G.attract) P->combo_max = P->combo;
  P->tricks += !G.attract;
  char s[40];
  if (P->combo > 1) snprintf(s, sizeof s, "%s  x%d", text, P->combo);
  else snprintf(s, sizeof s, "%s", text);
  popup_add(s, base * P->combo);
}
/* the flips an air counts: whole turns (within 0.9 rad), at most MAX_FLIPS */
static int count_flips(float rot) { return CW_MIN((int)((fabsf(rot) + 0.9f) / 6.2831853f), MAX_FLIPS); }
/* an air's points so far (and its name): rot the rotation (+ back), pose ticks per POSE_* */
static int air_points(float rot, const int pose[4], char *name, size_t n) {
  int flips = count_flips(rot);
  float mult = flips == 1 ? 1 : flips == 2 ? 2.5f : flips == 3 ? 4 : 5.5f;
  int fp = flips ? (int)((rot < 0 ? FRONT_POINTS : BACK_POINTS) * mult) : 0, pp = 0, best = 0;
  static const int POSE_PTS[4] = { 0, 300, 300, 600 };
  static const char *const POSE_NAME[4] = { "", "NO-HANDER", "NO-FOOTER", "SUPERMAN" };
  for (int k = 1; k < 4; k++)
    if (pose[k] >= POSE_MIN) {
      pp += (int)(POSE_PTS[k] * cw_clampf(pose[k] / 30.0f, 1, 2));
      if (!best || pose[k] > pose[best]) best = k;
    }
  int total = fp + pp;
  if (fp && pp) total = (int)(total * 1.5f);
  if (name) {
    char flip[24] = "";
    if (flips == 1) snprintf(flip, sizeof flip, "%s", rot < 0 ? "FRONTFLIP" : "BACKFLIP");
    else if (flips > 1) snprintf(flip, sizeof flip, "%s %s", flips == 2 ? "DOUBLE" : flips == 3 ? "TRIPLE" : "QUAD", rot < 0 ? "FRONTFLIP" : "BACKFLIP");
    snprintf(name, n, "%s%s%s", best ? POSE_NAME[best] : "", best && flips ? " " : "", flip);
  }
  return total;
}
static void banner(const char *s, int ticks) {
  snprintf(P->banner, sizeof P->banner, "%s", s);
  P->banner_ticks = ticks;
}

/* ── tracks ─────────────────────────────────────────────────────────── */

static bool find_nodes(cw_node n, void *user) {
  (void)user;
  if (CW_HANDLE_IS_NULL(G.camera) && cw_node_is(n, "Camera3D")) G.camera = n;
  if (CW_HANDLE_IS_NULL(G.sun) && cw_node_is(n, "DirectionalLight3D")) G.sun = n;
  if (CW_HANDLE_IS_NULL(G.post) && cw_node_is(n, "PostProcess")) G.post = n;
  return true;
}

/* what the engine holds, by tag, and how big the cart's memory has grown (it never shrinks, and the cart dies at its cap) */
static void mem_line(char *out, size_t n) {
  cw_mem_stats st;
  cw_mem_get_stats(&st);
  size_t at = 0;
  at += (size_t)snprintf(out + at, n - at, "total %d MB, peak %d MB", (int)(st.total_bytes >> 20), (int)(st.peak_bytes >> 20));
#ifdef __wasm__
  at += (size_t)snprintf(out + at, n - at, ", heap %d MB", (int)(__builtin_wasm_memory_size(0) >> 4));
#endif
  for (int i = 0; i < CW_MEM_TAG_COUNT && at + 32 < n; i++) at += (size_t)snprintf(out + at, n - at, ", %s %d MB", cw_mem_tag_name((cw_mem_tag)i), (int)(st.bytes[i] >> 20));
}

static void minimap_build(void);
static float sun_extent, sun_shown; /* the scene's sun's shadow_extent, and the one split screen widened it to (to take in the field) */
/* index: the track; attract: no scoring (the title's ride-by, the previews);
 * riders: a bike each (local multiplayer), 1 solo */
/* A track loads in stages (load_track_stage: stage LT_BEGIN first, each returns the next, LT_DONE once loaded,
 * LT_FAILED when its scene would not load), in the same order as one call, so it can load under the engine's loading
 * screen with the bar moving (start_track_at, the warm-up) instead of in one frozen frame; load_track runs them all. */
static int load_track_riders(bool attract, int riders);
enum { LT_FAILED = -2, LT_DONE = -1, LT_BEGIN = 0, LT_PREFETCH, LT_VIEW, LT_CRASH = LT_VIEW + 16, LT_RIDERS };
static int load_track_stage(int index, bool attract, int riders, int stage) {
  if (stage == LT_PREFETCH) return view_prefetch_step(G.t, 20) ? LT_VIEW : LT_PREFETCH; /* (a deterministic run waits for all) */
  if (stage >= LT_VIEW && stage < LT_CRASH) {
    int next = view_build_stage(G.scene, G.t, index, stage - LT_VIEW);
    return next >= 0 ? LT_VIEW + next : LT_CRASH;
  }
  if (stage == LT_CRASH) {
    crash_world_build(G.t); /* after the scenery: a crash tumbles against the bank and the rocks it placed */
    return LT_RIDERS;
  }
  if (stage == LT_RIDERS) return load_track_riders(attract, riders);
  const track_desc *next_track = track_get(index);
  cw_node next_scene = cw_scene_instance_path(next_track->scene);
  if (CW_HANDLE_IS_NULL(next_scene)) {
    cw_error("bikemesa: scene '%s' failed to load", next_track->scene);
    return LT_FAILED;
  }
  cw_tree *t = cw_scene_app_tree();
  models_unbind();
  contact_free();
  if (cw_node_valid(G.scene)) cw_node_free(G.scene);
  view_forget();
  models_forget();
  bike_world_destroy();
  G.camera = G.sun = G.post = (cw_node){ 0 };
  G.t = next_track;
  models_set_track(G.t);
  G.track = index + 1;
  G.scene = next_scene;
  cw_node_add_child(cw_tree_root(t), G.scene);
  cw_node_walk(G.scene, find_nodes, NULL);
  music_play(G.t->music);
  bike_world_create(G.t); /* first: the scenery asks it for the ground's height */
  return LT_PREFETCH;
}
/* the last stage: the riders, their bikes and views */
static int load_track_riders(bool attract, int riders) {
  for (int i = 0; i < MAX_RIDERS; i++) {
    models_set_selection(i, G.chr[i], G.bike[i], G.color[i]);
    models_person_only(i,person_preview_build&&G.slot[i]==SLOT_RIDER);
  }
  models_build(G.scene);
  contact_set = cw_splats_new(G.scene, "BikeContact", CW_SPLATS_SHADOW, MAX_RIDERS);
  NRID = CW_CLAMP(riders, 1, MAX_RIDERS);
  memset(RD, 0, sizeof RD);
  memset(G.places, 0, sizeof G.places);
  G.finish_count = G.race_over_ticks = 0;
  bike_set_riders(NRID);
  for (int i = 0; i < NRID; i++) {
    use_rider(i);
    bike_set_model(G.bike[i]);
    if (i) models_build_rider(G.scene, i);
    P->check_x = 2;
    P->check_y = 0;
    P->next_check = 0;
    set_lane_now(NRID > 1 ? i : getenv("BIKEMESA_LANE") ? atoi(getenv("BIKEMESA_LANE")) : 1); /* solo: the second lane from the back */
    bike_spawn(P->check_x, P->check_y, attract ? 4 : 0);
    P->cam_snap = true;
  }
  use_rider(0);
  G.attract = attract;
  G.ride_ticks = 0;
  G.medal = G.new_best = 0;
  G.stars = 0;
  G.paused = false;
  sun_extent = 0;
  cw_value ext;
  if (cw_node_valid(G.sun) && cw_node_get_prop(G.sun, "shadow_extent", &ext)) sun_extent = (float)ext.f;
  sun_shown = sun_extent;
  minimap_build();
  views_setup();
  if (NRID > 1) { /* each view's camera on its rider from the first frame */
    for (int i = 0; i < NRID; i++) use_rider(i), camera_tick();
    use_rider(0);
  }
  char mem[256];
  mem_line(mem, sizeof mem);
  cw_info("bikemesa: track %d %s (%s): %s", G.track, G.t->name, G.t->theme, mem);
  return LT_DONE;
}
static bool load_track(int index, bool attract, int riders) {
  int st = LT_BEGIN;
  while (st >= 0) st = load_track_stage(index, attract, riders, st);
  return st == LT_DONE;
}

static void enter(int state) {
  G.state = state;
  G.state_ticks = 0;
  if (state == GS_COUNT) G.ride_start = G.ticks + COUNT_TICKS;
  else if (state != GS_RIDE && state != GS_CRASH && state != GS_REPLAY && state != GS_FINISH) G.ride_start = 0;
}

static int joined_count(void) {
  int n = 0;
  for (int p = 0; p < MAX_RIDERS; p++) n += p == 0 || G.slot[p] != SLOT_OUT;
  return n;
}
/* the player select's preview: each player's rider and bike standing on the
 * start straight, a few metres apart, a view each when more than one plays */
#define PREVIEW_GAP 7.0f
static void preview_load(void) {
  person_preview_build=true;
  load_track(0, true, joined_count());
  person_preview_build=false;
  for (int i = 0; i < NRID; i++) {
    use_rider(i);
    bike_spawn(2 + i * PREVIEW_GAP, 0, 0);
    const bike_state *b = bike_get();
    P->cam_at = P->cam_prev_at = (t3_vec3){ b->x + 0.1f, b->y + (NRID > 1 ? 0.55f : 0.9f), rider_z(i) };
    P->cam_dist = P->cam_prev_dist = G.bike[i] == BIKE_DJ ? 5.4f : G.bike[i] == BIKE_PENNY ? 5.2f : 4.2f;
    if(G.slot[i]==SLOT_RIDER) {
      P->cam_at=P->cam_prev_at=(t3_vec3){b->x,track_height_at(b->x,NULL)+1,rider_z(i)};
      P->cam_dist=P->cam_prev_dist=3.7f;
    }
    P->cam_snap = true;
  }
  use_rider(0);
}

static void return_to_bikes(void) {
  G.slot[0] = SLOT_BIKE;
  G.slot_ticks[0] = 0;
  for (int p = 0; p < MAX_RIDERS; p++)
    if (p > 0 && G.slot[p] == SLOT_READY) G.slot[p] = SLOT_BIKE, G.slot_ticks[p] = 0;
  G.paused = false;
  enter(GS_CHARACTER);
  preview_load();
}

/* A race's track loads in play under the loading screen (cw_loading_begin), a stage a frame: the rest of the tick
 * that asked for it, and that frame's picture, still have the old track; what followed the load (the countdown, a dev
 * checkpoint) runs once it is in. In the start-up's warm-up (already a loading screen) it loads at once. */
static struct { int index, riders, stage, checkpoint; bool hold_then, then_due; } LT;
static bool warming;
static void respawn(void);
static void track_loaded(void) {
  enter(GS_COUNT);
  int c = LT.checkpoint;
  if (c > 0 && c <= G.t->check_count) {
    P->checkpoint = P->next_check = c;
    P->check_x = G.t->checks[(c - 1) * 2];
    P->check_y = G.t->checks[(c - 1) * 2 + 1];
    respawn();
    enter(GS_RIDE);
  }
}
static bool track_load_step(void *u) {
  (void)u;
  LT.stage = load_track_stage(LT.index, false, LT.riders, LT.stage);
  /* the bar (of 100): the signs' images, the scenery's stages, the crash world and the riders */
  int bar = LT.stage == LT_PREFETCH ? 5 : LT.stage >= LT_VIEW && LT.stage < LT_CRASH ? 15 + 8 * (LT.stage - LT_VIEW) : LT.stage == LT_RIDERS ? 90 : 100;
  cw_loading_set(bar, 100, LT.stage == LT_PREFETCH ? CW_LOAD_TEXTURES : CW_LOAD_SCENE);
  if (LT.stage >= 0) return false;
  if (LT.stage == LT_DONE) {
    if (LT.hold_then) LT.then_due = true; /* (the tick runs it: see track_load_now) */
    else track_loaded();
  }
  return true;
}
static void start_track_at(int index, int checkpoint) {
  LT.index = index, LT.riders = G.players, LT.stage = LT_BEGIN, LT.checkpoint = checkpoint, LT.hold_then = LT.then_due = false;
  if (warming) {
    if (load_track(index, false, G.players)) track_loaded();
    return;
  }
  cw_loading_begin(track_load_step, NULL);
}
static void start_track(int index) { start_track_at(index, 0); }
/* The debug request `track` loads its track from the request itself, before the frame's tick, and leaves the
 * countdown to the tick's usual place (fixed, pending_track): a test run then gets the same ticks, in the same
 * order, as the load in that tick it replaced (the rides gates time their presses from the countdown). */
static void track_load_now(int index, int checkpoint) {
  start_track_at(index, checkpoint);
  LT.hold_then = true;
}

static bool lane_free(int lane, float x, float room);
/* a lane a bike can be put down in at x: open from just behind it on past the next narrow's taper */
static bool lane_spawnable(int lane, float x) {
  for (float ax = -1; ax <= NARROW_TAPER; ax += 0.5f) /* nor closing ahead (the cones' fair warning is behind it) */
    if (!track_lane_open(G.t, x + ax, lane)) return false;
  return true;
}
static void respawn(void) {
  /* back on in the rider's lane, or the nearest one that is open there (a
   * lane that has closed behind a pinch ends in a barrier) and, in a race,
   * free of other riders */
  int pick = -1;
  for (int pass = 0; pass < 2 && pick < 0; pass++)
    for (int d = 0; d < LANES && pick < 0; d++)
      for (int sg = 1; sg >= -1 && pick < 0; sg -= 2) {
        int l = P->lane_to + d * sg;
        if (l < 0 || l >= LANES || !lane_spawnable(l, P->check_x)) continue;
        if (pass == 0 && NRID > 1 && !lane_free(l, P->check_x, 2.5f)) continue;
        pick = l;
      }
  if (pick >= 0 && pick != P->lane_to) set_lane_now(pick);
  P->lean_lock = true;
  bike_spawn(P->check_x, P->check_y, 4);
  P->respawn_pos[0] = P->check_x;
  P->respawn_pos[1] = P->check_y;
  P->cam_snap = false;
}

static float dbg_crank, dbg_steering, dbg_bike_angle;
static int32_t dbg_hops, dbg_loops, dbg_pose, dbg_poses, dbg_quality;

/* ── local multiplayer: the riders, their lanes and views ────────────────
 * Pads 2-4 join on the player select with south and leave with east; the
 * keyboard (and touch) is P1's. Each rider has a bike in the one
 * world on a lane of its own across the track (a collision layer: riders in
 * one lane bump, in different lanes pass through), a camera and a view of
 * the screen, a HUD in it, and an audio listener. Up / down change lane on
 * the ground (a short slide across); not in the air. */
static int32_t dbg_lanes[MAX_RIDERS], dbg_bumps, dbg_lane_changes;
static float dbg_race_x[MAX_RIDERS];
static float dbg_race_z[MAX_RIDERS];
static int32_t dbg_race_crashes[MAX_RIDERS];
static void use_rider(int i) {
  P = &RD[i];
  bike_select(i);
  PL = i;
}
static int lane_ticks(int i) { return G.bike[i] == BIKE_DJ ? 48 : LANE_TICKS; }
static float rider_steering(int i) {
  const rider_t *r=&RD[i];
  if((G.bike[i]!=BIKE_DJ && G.bike[i]!=BIKE_PENNY && G.bike[i]!=BIKE_BIGWHEEL) || r->lane_t<=0) return 0;
  float u=r->lane_t/(float)lane_ticks(i);
  return -(r->lane_to-r->lane_from)*.40f*cw_sin(6.2831853f*u);
}
/* where rider i is drawn across the track: its lane, or between two while changing */
static float rider_z(int i);
/* A soft blob under each bike while the Shadows setting is Minimal (Very Low): there the sun's single small cascade
 * and the caster culling leave the rider almost no shadow of its own, and a bike with nothing dark under it looks as if
 * it hovers. Straight under the wheels on the ground of its lane (a ramp included), fading as it leaves the ground;
 * none while it is far off upright (round a loop), none for a ragdoll. Render only. */
static cw_splats *contact_set;
static void contact_free(void) {
  cw_splats_free(contact_set);
  contact_set = NULL;
}
static bool contact_on(void) {
  static int no_shadows = -1; /* the engine's test switch for a frame with no shadows (quality-grounding) takes these too */
  if (no_shadows < 0) no_shadows = getenv("CW_TEST_NO_SHADOWS") != NULL;
  return contact_set && !no_shadows && cw_gfx_get(CW_GFX_SHADOWS) <= CW_GFX_SHADOWS_MINIMAL;
}
static void contact_begin(void) {
  if (contact_set) cw_splats_begin(contact_set);
}
static void contact_add(int i, const bike_pose *p, float z) {
  if (!contact_on() || p->ragdoll || p->frame.q.c < 0.8f) return;
  bike_fit f = bike_fit_for(G.bike[i]);
  float rr = f.wheel_r, fr = f.front_r > 0 ? f.front_r : f.wheel_r;
  float x0 = p->rear.p.x, x1 = p->front.p.x, xm = (x0 + x1) * 0.5f;
  int lane = RD[i].lane_to;
  float g0 = track_height_at(x0, NULL) + track_ramp_h(G.t, x0, lane), g1 = track_height_at(x1, NULL) + track_ramp_h(G.t, x1, lane);
  float gm = track_height_at(xm, NULL) + track_ramp_h(G.t, xm, lane);
  float h = fminf(p->rear.p.y - rr - g0, p->front.p.y - fr - g1); /* the lower tyre over its ground */
  float k = 1 - cw_clampf(h / 2.5f, 0, 1);
  if (k <= 0) return;
  float len = fabsf(x1 - x0) + rr + fr + 0.5f;
  cw_splats_add(contact_set, (t3_vec3){ xm, gm, z }, len * (0.85f + 0.15f * k), 0.75f, 1.5707963f, 0, (t3_color){ 0, 0, 0 }, 0.6f * k);
}
static void contact_end(void) {
  if (!contact_set) return;
  cw_splats_end(contact_set);
  cw_splats_mesh(contact_set)->mesh.base.visible = cw_splats_count(contact_set) > 0; /* no draw at all above Very Low */
}
static float rider_z(int i) {
  const rider_t *r = &RD[i];
  int keep = (int)(P - RD);
  bike_select(i);
  float shift = bike_loop_shift(); /* round a loop: two lanes across, with the loop */
  bike_select(keep);
  if (shift > 0) return lane_z(r->lane_to + 2 * shift);
  if (r->lane_t <= 0) return lane_z((float)r->lane_to);
  float u = cw_smoothstep(0, 1, r->lane_t / (float)lane_ticks(i));
  return lane_z(r->lane_from + (r->lane_to - r->lane_from) * u);
}
static float rider_x(int i) {
  int keep = (int)(P - RD);
  bike_select(i);
  float x = bike_get()->x;
  bike_select(keep);
  return x;
}
/* no other rider in the lane within room metres of x */
static bool lane_free(int lane, float x, float room) {
  for (int j = 0; j < NRID; j++)
    if (&RD[j] != P && RD[j].lane_to == lane && fabsf(rider_x(j) - x) < room) return false;
  return true;
}
static void set_lane_now(int lane) {
  P->lane_from = P->lane_to = lane;
  P->lane_t = 0;
  bike_set_lane(lane);
}
/* up / down: the next lane back / forward, on the ground, with room there */
static void lane_input(void) {
  const bike_state *b = bike_get();
  int ly = cw_action_pressed(PL, G.a_up) ? -1 : cw_action_pressed(PL, G.a_down) ? 1 : 0; /* up: a lane further back */
  if (cw_action_pressed(PL, G.a_pose)) ly = 0; /* north + up is a pose */
  if (!ly) { P->prev_ly = 0; return; }
  if (ly == P->prev_ly || P->lane_t > 0 || !b->alive) return;
  /* Keep a press made during a jump or the previous lane change pending until
   * the bike can move. Consuming it here made up/down appear unresponsive. */
  if (!b->grounded_rear && !b->grounded_front) return;
  P->prev_ly = ly;
  int to = P->lane_to + ly;
  bool closed = false; /* a lane that is shut here, or shuts just ahead */
  for (float ax = 0; ax <= 3; ax += 1) closed |= !track_lane_open(G.t, b->x + ax, to);
  for (float dx = -0.6f; dx <= 0.8f; dx += 0.35f) /* not sideways into a ramp's flank: onto it only at its foot (off it is fine: you drop) */
    if (track_ramp_h(G.t, b->x + dx, to) > track_ramp_h(G.t, b->x + dx, P->lane_to) + 0.12f) closed = true;
  for (int l = 0; l < G.t->loop_count; l++) /* not round a loop */
    if (fabsf(b->x - G.t->loops[l * 3]) < G.t->loops[l * 3 + 2] + 1) closed = true;
  if (to < 0 || to >= LANES || closed || !lane_free(to, b->x, 1.6f)) {
    game_sfx(SFX_LOCKED, 0.4f);
    return;
  }
  P->lane_from = P->lane_to;
  P->lane_to = to;
  P->lane_t = 1;
  bike_set_lane(to);
  dbg_lane_changes++;
  game_sfx(SFX_WHOOSH, 0.5f);
}

/* a rider whose lane shuts ahead moves toward an open one in time: the
 * autopilot's riders (bikemesa_auto), and a dev aid (BIKEMESA_AUTOLANE) */
static void auto_lane(void) {
#ifndef BIKEMESA_AUTOPILOT
  if (!getenv("BIKEMESA_AUTOLANE")) return;
#endif
  if (P->lane_t > 0) return;
  const bike_state *b = bike_get();
  if (!b->alive || (!b->grounded_rear && !b->grounded_front)) return;
  int l = P->lane_to;
  bool shut = false;
  for (float ax = 0; ax <= 30; ax += 2) shut |= !track_lane_open(G.t, b->x + ax, l);
  for (int k = 0; k < G.t->loop_count; k++)
    if (fabsf(b->x - G.t->loops[k * 3]) < G.t->loops[k * 3 + 2] + 2) shut = false; /* round the loop: stay */
  if (!shut) return;
  for (int d = 1; d < LANES; d++)
    for (int sg = -1; sg <= 1; sg += 2) {
      int to = l + d * sg;
      if (to < 0 || to >= LANES) continue;
      bool ok = true;
      for (float ax = 0; ax <= 30; ax += 2) ok &= track_lane_open(G.t, b->x + ax, to);
      if (!ok) continue;
      int step = sg;
      if (!lane_free(l + step, b->x, 1.6f) || !track_lane_open(G.t, b->x, l + step)) continue;
      P->lane_from = l;
      P->lane_to = l + step;
      P->lane_t = 1;
      bike_set_lane(l + step);
      return;
    }
}

/* the race order: home riders by place, then the rest by distance along the track */
static int race_order(int *order) {
  for (int i = 0; i < NRID; i++) order[i] = i;
  for (int a = 1; a < NRID; a++)
    for (int k = a; k > 0; k--) {
      int i = order[k], j = order[k - 1];
      bool before = RD[i].place && RD[j].place ? RD[i].place < RD[j].place
                  : RD[i].place || RD[j].place  ? RD[i].place != 0
                                                 : rider_x(i) > rider_x(j) + 1e-4f;
      if (!before) break;
      order[k] = j, order[k - 1] = i;
    }
  return NRID;
}
static const char *ordinal(int n) { return n == 1 ? "1ST" : n == 2 ? "2ND" : n == 3 ? "3RD" : "4TH"; }

static void rider_finish(void) {
  P->finished = 1;
  P->finish_ticks = G.ride_ticks;
  P->place = ++G.finish_count;
  G.places[P - RD] = P->place;
  char b[32];
  snprintf(b, sizeof b, "%s!", ordinal(P->place));
  banner(b, 120);
  game_sfx(P->place == 1 ? SFX_FINISH : SFX_CHECK, 1);
}

/* the race ends once every rider is home, or RACE_GRACE after the first; the rest are placed by distance */
static void race_check_end(void) {
  if (G.state != GS_RIDE || G.finish_count == 0) return;
  if (G.finish_count < NRID && ++G.race_over_ticks < RACE_GRACE) return;
  int order[MAX_RIDERS];
  race_order(order);
  for (int k = 0; k < NRID; k++)
    if (!RD[order[k]].place) RD[order[k]].place = G.places[order[k]] = ++G.finish_count;
  enter(GS_FINISH);
}

/* a view per rider: two stacked (the track runs across, so wide views),
 * four as quadrants; three take the left two and the bottom right, leaving
 * the top right to the race's shared HUD and the mini map */
static void views_setup(void) {
  cw_pipeline *pl = cw_pipeline_of(cw_scene_app_tree());
  view_fx(NRID);
  RD[0].cam = G.camera;
  /* split screen: the post chain past the views' own passes (bloom, tone
   * mapping, the grade, anti-aliasing) runs once over the whole screen */
  cw_pipeline_set_views_shared_post(pl, NRID > 1);
  if (NRID > 1 && cw_node_valid(G.post)) { /* and what is left per view, scaled to small views (each track load sets the scene's own again) */
    cw_node_set(G.post, "ssao", cw_val_bool(false)); /* contact shadows too fine to see at this size */
    static const char *const LENS[] = { "vignette", "grain", "chromatic_aberration" }; /* a lens darkens a screen's corners, not a view's */
    for (int k = 0; k < 3; k++) cw_node_set(G.post, LENS[k], cw_val_bool(false));
  }
  if (NRID < 2 || !cw_node_valid(G.camera)) {
    cw_pipeline_set_views(pl, NULL, 0);
    return;
  }
  cw_view v[CW_MAX_VIEWS];
  for (int i = 0; i < NRID; i++) {
    if (i) {
      char name[24];
      snprintf(name, sizeof name, "Camera%d", i + 1);
      cw_node c = cw_node_new("Camera3D", name);
      cw_node_add_child(G.scene, c);
      static const char *const PROPS[] = { "fov", "near", "far" };
      for (int k = 0; k < 3; k++) {
        cw_value val;
        if (cw_node_get_prop(G.camera, PROPS[k], &val)) cw_node_set(c, PROPS[k], val);
      }
      RD[i].cam = c;
    }
    v[i].camera = RD[i].cam;
    static const float Q3[3][2] = { { 0, 0 }, { 0, 0.5f }, { 0.5f, 0.5f } };
    if (NRID == 2) v[i] = (cw_view){ RD[i].cam, 0, i * 0.5f, 1, 0.5f };
    else if (NRID == 3) v[i] = (cw_view){ RD[i].cam, Q3[i][0], Q3[i][1], 0.5f, 0.5f };
    else v[i] = (cw_view){ RD[i].cam, (i & 1) * 0.5f, (i >> 1) * 0.5f, 0.5f, 0.5f };
  }
  cw_pipeline_set_views(pl, v, NRID);
}

static bool players_set; /* the players command chose the riders: the pads' joins stand aside */

/* ── debug channel ──────────────────────────────────────────────────── */

/* Explicit debug camera for visual inspection; never changes the rider. */
static bool inspect_camera;
static t3_vec3 inspect_eye,inspect_at;
static void cmd_inspect(int argc,const char **argv,cw_reply *r) {
  if(argc==2&&!strcmp(argv[1],"off")) {inspect_camera=false;cw_reply_printf(r,"{\"inspect\":false}");return;}
  if(argc!=7){cw_reply_error(r,"usage: inspect off | inspect eyeX eyeY eyeZ targetX targetY targetZ");return;}
  inspect_eye=(t3_vec3){atof(argv[1]),atof(argv[2]),atof(argv[3])};
  inspect_at=(t3_vec3){atof(argv[4]),atof(argv[5]),atof(argv[6])};
  inspect_camera=true;cw_reply_printf(r,"{\"inspect\":true}");
}
static int pending_track = -1;
static int pending_checkpoint;
/* respawn_sweep [ticks] [raw]: a test's check that no checkpoint loops a respawn */
static bool sweeping;         /* the sweep is riding: no dust, no wind (presentation) */
static int pending_sweep = 0; /* ticks each respawn must ride clean (0: none asked) */
static bool sweep_raw;        /* held leans reach the new bike (the gate's control) */
static int32_t dbg_sweep_cases, dbg_sweep_fails, dbg_sweep_fail[5]; /* the first failure: track, checkpoint, lane, inputs, tick */
static void cmd_respawn_sweep(int argc, const char **argv, cw_reply *r) {
  pending_sweep = argc > 1 ? CW_CLAMP(atoi(argv[1]), 1, 600) : 120;
  sweep_raw = argc > 2 && !strcmp(argv[2], "raw");
  cw_reply_printf(r, "{\"ticks\":%d}", pending_sweep);
}
static void cmd_mem(int argc, const char **argv, cw_reply *r) {
  (void)argc, (void)argv;
  char mem[256];
  mem_line(mem, sizeof mem);
  if (r) cw_reply_printf(r, "{\"mem\":\"%s\"}", mem);
}

static void cmd_track(int argc, const char **argv, cw_reply *r) {
  int n = argc > 1 ? atoi(argv[1]) : 0;
  if (n < 1 || n > TRACK_COUNT) {
    cw_reply_error(r, "usage: track <1..n>");
    return;
  }
  pending_track = n - 1;
  pending_checkpoint = argc > 2 ? atoi(argv[2]) : 0;
  track_load_now(pending_track, pending_checkpoint);
  cw_reply_printf(r, "{\"track\":%d}", n);
}
/* Repeatable inspection aid; no scoring special case in normal gameplay. */
static void cmd_chocolate(int argc,const char **argv,cw_reply *r) {
  if(argc>1&&(!strcmp(argv[1],"crash")||!strcmp(argv[1],"ride"))&&!strcmp(G.t->theme,"candy")) {
    float x=G.t->finish_x*((argc>2&&atoi(argv[2])==2)?.73f:.34f);
    bike_spawn(x,track_height_at(x,NULL),0);
    if(!strcmp(argv[1],"crash"))bike_finish_tumble();
    P->cam_snap=true;
  }
  cw_decal_stats st;cw_decals_get_stats(cw_scene_app_tree(),&st);
  cw_reply_printf(r,"{\"decals\":%d,\"mesh_decals\":%d,\"triangles\":%d,\"pieces\":%d}",st.decals,st.mesh_decals,st.mesh_triangles,st.mesh_pieces);
}
/* bind <action> <bindings>: replace an action's bindings (cartwheel/input.h
 * binding text, "pad:north, pad:west"), as a player rebinding a control would;
 * every prompt shows the new binding from that frame (tests of the prompts) */
static void cmd_bind(int argc, const char **argv, cw_reply *r) {
  if (argc < 3) {
    cw_reply_error(r, "usage: bind <action> <bindings>");
    return;
  }
  cw_action a = cw_action_find(argv[1]);
  char list[160] = "";
  for (int i = 2; i < argc; i++) snprintf(list + strlen(list), sizeof list - strlen(list), "%s%s", i > 2 ? " " : "", argv[i]);
  cw_action_clear_bindings(a);
  if (!cw_action_bind_text(a, list)) {
    cw_reply_error(r, "bind: no action %s or bad bindings \"%s\"", argv[1], list);
    return;
  }
  cw_reply_printf(r, "{\"action\":\"%s\",\"bindings\":", argv[1]);
  cw_reply_str(r, list);
  cw_reply_raw(r, "}");
}
/* sw idle_wait 1: a seat that joined and never readies holds the race back
 * until it does, as the game once did (the newcomer gate's control) */
static int sw_idle_wait;
static void cmd_sw(int argc, const char **argv, cw_reply *r) {
  static int still_grass;
  if (argc > 2 && !strcmp(argv[1], "idle_wait")) sw_idle_wait = atoi(argv[2]);
  if (argc > 2 && !strcmp(argv[1], "still_grass")) view_grass_still((still_grass = atoi(argv[2])) != 0);
  cw_reply_printf(r, "{\"idle_wait\":%d,\"still_grass\":%d}", sw_idle_wait, still_grass);
}
/* players n: riders in the next race (a test's way in to 3 and 4; riders without a pad idle) */
static void cmd_players(int argc, const char **argv, cw_reply *r) {
  if (argc > 1) {
    int n = CW_CLAMP(atoi(argv[1]), 1, MAX_RIDERS);
    for (int p = 1; p < MAX_RIDERS; p++) G.slot[p] = p < n ? SLOT_READY : SLOT_OUT;
    G.players = n;
    players_set = true;
  }
  cw_reply_printf(r, "{\"players\":%d}", G.players);
}
/* Inspection hook: same selection and reload path as the player carousel. */
static void cmd_bike_pick(int argc, const char **argv, cw_reply *r) {
  if (argc > 1) {
    G.bike[0] = CW_CLAMP(atoi(argv[1]), 0, BIKE_MODEL_COUNT - 1);
    G.color[0] = bike_default_color(G.bike[0]);
  }
  if (argc > 2) G.color[0] = CW_CLAMP(atoi(argv[2]), 0, BIKE_COLOR_COUNT - 1);
  if (argc > 1) {
    int st = G.state;
    load_track(G.track > 0 ? G.track - 1 : 0, false, NRID);
    if (st == GS_CHARACTER) enter(GS_CHARACTER);
    else if (st == GS_RIDE || st == GS_COUNT) start_track(G.track - 1);
  }
  cw_reply_printf(r, "{\"model\":%d,\"color\":%d}", G.bike[0], G.color[0]);
}
/* rider_pick <0..2> [seat]: a seat (0 the default) takes a rider: on the pick screen its preview is built again on the
 * next tick, anywhere else the next track loaded has it */
static bool pending_preview;
static void cmd_rider_pick(int argc, const char **argv, cw_reply *r) {
  int seat = argc > 2 ? CW_CLAMP(atoi(argv[2]), 0, MAX_RIDERS - 1) : 0;
  if (argc > 1) {
    G.chr[seat] = CW_CLAMP(atoi(argv[1]), 0, RIDER_CHARACTER_COUNT - 1);
    pending_preview = true;
  }
  cw_reply_printf(r, "{\"seat\":%d,\"rider\":%d}", seat, G.chr[seat]);
}
static void cmd_progress(int argc, const char **argv, cw_reply *r) {
  if (argc >= 3 && !strcmp(argv[1], "preset")) save_preset(atoi(argv[2]));
  save_fields();
  cw_reply_printf(r, "{\"unlocked\":%d,\"checksum\":%u}", dbg_unlocked, cw_hash32(&SAVE, sizeof SAVE, CW_HASH32_INIT));
}

/* ── the camera ─────────────────────────────────────────────────────── */

/* Frame the center of the road's roll before entry and through the exit.
 * The rider travels around this fixed axis; the lens stays outside it. */
static float corkscrew_camera_weight(const track_desc *t, float x, float *axis_y) {
  float weight = 0;
  if (!t) return 0;
  for (int i = 0; i < t->corkscrew_count; i++) {
    const float *c = t->corkscrews + i * 5;
    float w = cw_smoothstep(c[0] - 16, c[0] + 10, x) *
              (1 - cw_smoothstep(c[1] - 10, c[1] + 16, x));
    if (w > weight) { weight = w; if (axis_y) *axis_y = c[2] + c[3]; }
  }
  return weight;
}

/* Keep the buses and the rider in one shot while the launch carries the bike
 * several metres above the stunt arena floor. */
static float stunt_camera_weight(const track_desc *t, float x, float *target_y) {
  if (!t || strcmp(t->theme, "stuntshow")) return 0;
  float weight = 0;
  for (int i = 0; i + 1 < t->piece_count; i++) {
    const track_piece *a = &t->pieces[i], *b = &t->pieces[i + 1];
    float x0 = a->pts[(a->count - 1) * 2], x1 = b->pts[0];
    if (x1 - x0 < 12) continue;
    float w = cw_smoothstep(x0 - 32, x0 - 10, x) * (1 - cw_smoothstep(x1 + 12, x1 + 38, x));
    if (w > weight) {
      weight = w;
      if (target_y) *target_y = a->pts[(a->count - 1) * 2 + 1] + 4;
    }
  }
  return weight;
}

static void camera_tick(void) {
  const bike_state *b = bike_get();
  float speed = sqrtf(b->vx * b->vx + b->vy * b->vy);
  bool air = !b->grounded_rear && !b->grounded_front;
  /* look ahead along the motion, pull back with speed and in big air */
  t3_vec3 at = { b->x + cw_clampf(b->vx * 0.32f, -3, 6), b->y + 1.1f + cw_clampf(b->vy * 0.08f, -1.5f, 1.5f), 0 };
  /* a crash: the camera follows the tumbling rider, across the track and off it too */
  t3_vec3 down_at;
  if (bike_crash_focus(&down_at, NULL)) at.z = down_at.z;
  float dist = 7.2f + cw_clampf(speed * 0.22f, 0, 4.5f) + (air ? cw_clampf(b->air_ticks * 0.025f, 0, 3.0f) : 0);
  /* Frame giant stunts early enough to read the entry, crest and exit.
   * The existing camera easing keeps the pullback continuous. */
  if (G.t && b->alive) for (int l = 0; l < G.t->loop_count; l++) {
    float cx = G.t->loops[l*3], r = G.t->loops[l*3+2];
    if (r < 10) continue;
    float near = 1-cw_smoothstep(r+4, r+22, fabsf(b->x-cx));
    if (near <= 0) continue;
    at.x += (cx-at.x)*near*.8f;
    at.y += (G.t->loops[l*3+1]+r-at.y)*near*.8f;
    dist += (fmaxf(dist, r*3.2f)-dist)*near;
  }
  if (G.t && b->alive) {
    float axis_y = 0;
    float near = corkscrew_camera_weight(G.t, b->x, &axis_y);
    at.y += (axis_y - at.y) * near;
    dist += (fmaxf(dist, 16.0f) - dist) * near;
    float stunt_y = 0;
    near = stunt_camera_weight(G.t, b->x, &stunt_y);
    at.y += (stunt_y - at.y) * near;
    dist += (fmaxf(dist, 24.0f) - dist) * near;
  }
  if (getenv("BIKEMESA_CAM_CLOSE")) { /* dev aid: a close look at the bike */
    dist = 2.6f;
    at = (t3_vec3){ b->x + 0.1f, b->y + 0.95f, 0 };
  }
  if (G.state == GS_TITLE || G.state == GS_SELECT) {
    at.y += 0.4f;
    dist = 8.5f;
  }
  if (G.state == GS_CHARACTER) {
    at = (t3_vec3){ b->x + (G.bike[(int)(P-RD)]==BIKE_DJ?.40f:.1f), b->y + (NRID > 1 ? 0.55f : 0.9f), rider_z((int)(P - RD)) }; /* split: the rider higher, clear of the labels */
    dist = G.bike[(int)(P-RD)] == BIKE_DJ ? 5.4f : G.bike[(int)(P-RD)] == BIKE_PENNY ? 5.2f : 4.2f;
  }
  if(G.state==GS_CHARACTER&&G.bike[(int)(P-RD)]==BIKE_BIGWHEEL) {at.x=b->x-.35f;at.y=b->y+.35f;dist=3.8f;}
  if(G.state==GS_CHARACTER&&G.slot[(int)(P-RD)]==SLOT_RIDER) {
    at=(t3_vec3){b->x,track_height_at(b->x,NULL)+1,rider_z((int)(P-RD))};dist=3.7f;
  }
  if(G.t&&!strcmp(G.t->theme,"nightburbs")&&(G.state==GS_RIDE||G.state==GS_COUNT)) {
    at.y=b->y+.6f;dist=fmaxf(dist,air?19:13);
  }
  if (G.state == GS_FINISH) dist = 8;
  if(P->finished&&!strcmp(G.t->theme,"toybox")) {
    at=(t3_vec3){G.t->finish_x+9,G.t->finish_y+1.3f,0};dist=11;
  }
  P->cam_prev_at = P->cam_at;
  P->cam_prev_dist = P->cam_dist;
  if (P->cam_snap) {
    P->cam_at = at;
    P->cam_dist = dist;
    P->cam_prev_at = at;
    P->cam_prev_dist = dist;
    P->cam_snap = false;
  } else {
    P->cam_at.x += (at.x - P->cam_at.x) * 0.12f;
    P->cam_at.y += (at.y - P->cam_at.y) * 0.08f;
    P->cam_at.z += (at.z - P->cam_at.z) * 0.08f;
    P->cam_dist += (dist - P->cam_dist) * 0.04f;
  }
  if (P->shake > 0) P->shake--;
  if (P != RD) return; /* the first rider's camera is the debug field; the race places the sun itself */
  G.cam_pos[0] = P->cam_at.x;
  G.cam_pos[1] = P->cam_at.y;
  G.cam_pos[2] = P->cam_dist;
  if (NRID > 1) return;
  /* the sun's shadow camera follows the rider: its light runs along the node's
   * -Z, so it sits back up the sunbeam from the rider */
  if (cw_node_valid(G.sun)) {
    const t3_mat4 *m = cw_node3d_global_transform(G.sun);
    t3_vec3 z = { m->e[8], m->e[9], m->e[10] };
    cw_node3d_set_position(G.sun, (t3_vec3){ b->x + 4 + z.x * 60, b->y + z.y * 60, z.z * 60 });
  }
}

/* drawing: the eased camera between the last two ticks (it never shakes) */
static void camera_frame(double alpha) {
  cw_node cam = NRID > 1 ? P->cam : G.camera;
  if (!cw_node_valid(cam)) return;
  if(inspect_camera) {
    cw_node3d_set_position(cam,inspect_eye);
    cw_node3d_look_at(cam,inspect_at,(t3_vec3){0,1,0});
    /* Keep the real shadow map at the inspected scenery, including while paused. */
    if(cw_node_valid(G.sun)) {
      const t3_mat4 *m=cw_node3d_global_transform(G.sun);
      cw_node3d_set_position(G.sun,(t3_vec3){inspect_at.x+m->e[8]*60,inspect_at.y+m->e[9]*60,inspect_at.z+m->e[10]*60});
    }
    return;
  }
  float a = (float)alpha;
  t3_vec3 at = { P->cam_prev_at.x + (P->cam_at.x - P->cam_prev_at.x) * a, P->cam_prev_at.y + (P->cam_at.y - P->cam_prev_at.y) * a,
                 P->cam_prev_at.z + (P->cam_at.z - P->cam_prev_at.z) * a };
  float d = P->cam_prev_dist + (P->cam_dist - P->cam_prev_dist) * a;
  /* A shallower city view keeps two-story facades and rooftop signs visible.
   * Retain the steeper lane view in split-screen where rider separation matters. */
  bool city_view = NRID == 1 && G.t && !strcmp(G.t->theme, "neon");
  if (city_view) { d += 1.2f; at.y += .5f; }
  if (NRID == 1 && G.t && !strcmp(G.t->theme,"candy")) { d += 3; at.y += .7f; }
  float cork_view = G.state == GS_RIDE ? corkscrew_camera_weight(G.t, at.x, NULL) : 0;
  float stunt_view = G.state == GS_RIDE ? stunt_camera_weight(G.t, at.x, NULL) : 0;
  float pitch = city_view ? .18f : .36f - .18f*cork_view - .13f*stunt_view;
  if (NRID == 1 && G.t && !city_view && strcmp(G.t->theme,"nightburbs") &&
      (G.state == GS_RIDE || G.state == GS_COUNT)) {
    /* Frame the ridge behind the rider. Keep the original overview
     * through big jumps, where reading the landing comes first. */
    float overview = fmaxf(fmaxf(cork_view,stunt_view),cw_smoothstep(12,18,d));
    pitch += (.145f-pitch)*(1-overview);
    at.y += .24f*(1-overview);
  }
  t3_vec3 eye = { at.x - d * .16f, at.y + d * pitch, at.z + d };
  if(NRID==1&&G.t&&!strcmp(G.t->theme,"nightburbs")&&(G.state==GS_RIDE||G.state==GS_COUNT))eye.y=at.y+d*(.12f-.195f*cw_smoothstep(13,18,d));
  if (G.state == GS_CHARACTER && NRID == 1 && G.slot[0] == SLOT_RIDER) eye.y = at.y + d*.16f;
  if (getenv("BIKEMESA_CAM_34")) eye = (t3_vec3){ at.x - d * 0.75f, at.y + d * 0.5f, d * 0.7f }; /* dev aid: a three-quarter view from ahead */
  if (getenv("BIKEMESA_CAM_TOP")) eye = (t3_vec3){ at.x, at.y + 16, 0.5f }; /* dev aid: from above */
  if (getenv("BIKEMESA_CAM_WIDE")) { /* dev aid: pulled back and level, the distant land in view */
    eye = (t3_vec3){ at.x - 6, at.y + 9, 34 };
    at = (t3_vec3){ at.x, at.y + 6, -60 };
  }
#ifdef BIKEMESA_AUTOPILOT
  { /* art captures: "dx dy dz atY" from the bike, looking at it */
    const char *ac = getenv("BIKEMESA_ART_CAM");
    float dx, dy, dz, ay;
    if (ac && sscanf(ac, "%f %f %f %f", &dx, &dy, &dz, &ay) == 4) {
      const bike_state *bs = bike_get();
      at = (t3_vec3){ bs->x, bs->y + ay, at.z };
      eye = (t3_vec3){ at.x + dx, at.y + dy, at.z + dz };
    }
  }
#endif
  t3_vec3 follow = eye;
  if (P->shake > 0 && shake_bug()) { /* the old shake, for the camera gate's control only */
    float k = 0.01f * P->shake;
    eye.x += k * cw_sin(G.ticks * 1.9f);
    eye.y += k * cw_sin(G.ticks * 2.7f + 1);
  }
  jolt_check(cam, follow, G.state == GS_RIDE && P->down_ticks == 0);
  cw_node3d_set_position(cam, eye);
  cw_node3d_look_at(cam, at, (t3_vec3){ 0, 1, 0 });
}

/* the replay: rider i's ring of poses at a fractional tick */
static void replay_pose(int i, float f, bike_pose *out) {
  const rider_t *r = &RD[i];
  int lo = CW_MAX(r->crash_rec - REPLAY_BEFORE, 0), hi = r->ring_n - 1;
  float c = cw_clampf(f, (float)lo, (float)hi);
  int k = (int)floorf(c);
  float t = c - k;
  const bike_pose *a = &ring[i][k % RING], *b = &ring[i][(k + 1 <= hi ? k + 1 : k) % RING];
  *out = *b;
  out->frame = cw_xform2_lerp(a->frame, b->frame, t);
  out->rear = cw_xform2_lerp(a->rear, b->rear, t);
  out->front = cw_xform2_lerp(a->front, b->front, t);
  out->cap = cw_xform2_lerp(a->cap, b->cap, t);
  out->z = a->z + (b->z - a->z) * t;
  if(a->alien_gone==b->alien_gone)for(int j=0;j<ALIEN_PARTS;j++)out->alien[j]=cw_xform3_lerp(a->alien[j],b->alien[j],t);
  out->steering = a->steering + (b->steering-a->steering)*t;
  if (a->ragdoll != b->ragdoll) return;
  out->crank = a->crank + cw_wrap_angle(b->crank - a->crank) * t;
  out->drive = a->drive + (b->drive - a->drive) * t;
  out->lean = a->lean + (b->lean - a->lean) * t;
  for (int side = 0; side < 2; side++)
    out->ankle[side] = a->ankle[side] + (b->ankle[side] - a->ankle[side]) * t;
  if (b->ragdoll) {
    for (int k2 = 0; k2 < RAG_COUNT; k2++) out->limb3[k2] = cw_xform3_lerp(a->limb3[k2], b->limb3[k2], t);
    out->frame3 = cw_xform3_lerp(a->frame3, b->frame3, t);
    out->rear3 = cw_xform3_lerp(a->rear3, b->rear3, t);
    out->front3 = cw_xform3_lerp(a->front3, b->front3, t);
    out->cap3 = cw_xform3_lerp(a->cap3, b->cap3, t);
  } else
    for (int k2 = 0; k2 < RAG_COUNT; k2++) out->limb[k2] = cw_xform2_lerp(a->limb[k2], b->limb[k2], t);
}
static void replay_deer(int i,float f,deer_pose out[DEER_CROSSINGS]) {
  const rider_t *r=&RD[i];
  int lo=CW_MAX(r->crash_rec-REPLAY_BEFORE,0),hi=r->ring_n-1;
  float c=cw_clampf(f,(float)lo,(float)hi);
  int k=(int)floorf(c);float t=c-k;
  const deer_pose *a=deer_ring[i][k%RING],*b=deer_ring[i][(k+1<=hi?k+1:k)%RING];
  for(int d=0;d<DEER_CROSSINGS;d++) {
    out[d]=t<.5f?a[d]:b[d];
    if(a[d].visible&&b[d].visible) {
      out[d].p=(t3_vec3){a[d].p.x+(b[d].p.x-a[d].p.x)*t,
        a[d].p.y+(b[d].p.y-a[d].p.y)*t,a[d].p.z+(b[d].p.z-a[d].p.z)*t};
      out[d].roll=a[d].roll+(b[d].roll-a[d].roll)*t;
      out[d].gait=a[d].gait+(b[d].gait-a[d].gait)*t;
      out[d].wreck=a[d].wreck+(b[d].wreck-a[d].wreck)*t;
    }
  }
}
/* where the replay is: the run's tick, and how far through it is (0..1) */
static float replay_tick(const rider_t *r, double alpha) {
  return (float)(r->crash_rec - REPLAY_BEFORE) + ((float)r->replay_t + (float)alpha) * REPLAY_SPEED;
}
static float replay_u(const rider_t *r, double alpha) {
  return cw_clampf(((float)r->replay_t + (float)alpha) * REPLAY_SPEED / REPLAY_TICKS, 0, 1);
}
/* a low dolly beside the tumble, a short orbit, then a quick push in on the
 * head at the worst moment */
static void replay_camera(cw_node cam, const bike_pose *p, float u,
                          const deer_pose deer[DEER_CROSSINGS],bool deer_crash) {
  if (!cw_node_valid(cam)) return;
  /* the torso and the head: in the crash world once the rider is off, else the riding pose at its depth */
  t3_vec3 c = p->ragdoll ? p->limb3[RAG_TORSO].p : (t3_vec3){ p->limb[RAG_TORSO].p.x, p->limb[RAG_TORSO].p.y, p->z };
  t3_vec3 h = p->ragdoll ? p->limb3[RAG_HEAD].p : (t3_vec3){ p->limb[RAG_HEAD].p.x, p->limb[RAG_HEAD].p.y, p->z };
  bool cork = !p->ragdoll && track_corkscrew_pose(G.t,p->frame.p.x,c.y,p->z,&c,NULL);
  if (cork) {
    c.x=p->limb[RAG_TORSO].p.x;
    t3_vec3 hh;
    track_corkscrew_pose(G.t,p->frame.p.x,h.y,p->z,&hh,NULL);
    h.y=hh.y; h.z=hh.z;
  }
  float push = cw_smoothstep(0.55f, 0.75f, u) * (1 - cw_smoothstep(0.9f, 1.0f, u));
  float yaw = -0.7f + 1.3f * cw_smoothstep(0, 0.6f, u);
  float d = 3.6f - 1.3f * push;
  t3_vec3 at = { c.x + (h.x - c.x) * push, c.y + (h.y - c.y) * push, c.z + (h.z - c.z) * push };
  if(deer_crash) {
    for(int i=0;i<DEER_CROSSINGS;i++)if(deer[i].visible) {
      /* Keep both participants in the shot throughout the slow motion. */
      at.x=(at.x+deer[i].p.x)*.5f;
      at.y=(at.y+deer[i].p.y+1.0f)*.5f;
      at.z=(at.z+deer[i].p.z)*.5f;
      d=fmaxf(11.0f,fabsf(c.x-deer[i].p.x)*1.65f+5.0f);
      break;
    }
  }
  float sy, cy;
  cw_sincos(yaw, &sy, &cy);
  t3_vec3 eye = { at.x + sy * d, at.y + 0.25f - 0.15f * push, at.z + cy * d };
  cw_node3d_set_position(cam, eye);
  cw_node3d_look_at(cam, at, (t3_vec3){ 0, 1, 0 });
}

/* split screen, once a frame: every view draws every rider in its far look (one draw each keeps it cheap), but for
 * the view's own rider close up, in the player select's preview or its wipeout replay (cw_object_set_views: the frame
 * stays one pass) */
static void views_riders(void) {
#ifdef BIKEMESA_AUTOPILOT
  static int art_close = -1; /* art captures put the camera on the rider: the close meshes there too */
  if (art_close < 0) art_close = getenv("BIKEMESA_ART_CAM") != NULL;
  models_close(G.state == GS_CHARACTER || art_close);
#else
  models_close(G.state == GS_CHARACTER); /* the pick screen shows each rider up close, in every triangle */
#endif
  for (int i = 0; i < NRID; i++)
    models_views(i, NRID < 2 ? CW_VIEWS_ALL : G.state == GS_CHARACTER || RD[i].replay_t > 0 ? 1u << i : 0);
}

/* split screen while a rider's replay plays: before each view draws, that rider is posed in its replay in its own
 * view and where it really is in the others (posed again after the scene's matrices were updated for the frame, so it
 * updates its own), and the deer as the view's replay or the race has them. Set only on those frames: a frame with a
 * view hook is drawn view by view */
static void view_hook(int view, void *u) {
  (void)u;
  deer_pose deer[DEER_CROSSINGS];
  if (RD[view].replay_t > 0) replay_deer(view, replay_tick(&RD[view], 0), deer);
  else bike_deer_visual_poses(1, deer);
  view_deer_poses(deer);
  for (int i = 0; i < NRID; i++)
    if (RD[i].replay_t > 0) {
      models_sync_rider(i, i == view ? &RD[i].replay : &RD[i].live, i == view ? RD[i].replay.z : RD[i].live.z);
      models_refresh(i);
    }
}

static float preview_angle(int i, float tick) {
  /* Hold the rider near face-on through the first button press. */
  return G.slot[i] == SLOT_RIDER ? -1.77f + tick*.011f : -1.45f + tick*.014f;
}

/* A relaxed standing pose for the rider-only selection step. */
static void person_preview_pose(int i, bike_pose *p, float tick) {
  if (G.state != GS_CHARACTER || G.slot[i] != SLOT_RIDER) return;
  int rider = G.chr[i];
  float x = p->frame.p.x, y = track_height_at(x,NULL), leg = bike_leg_length(G.bike[i]);
  float breath = cw_sin(tick * (.027f + .003f*rider) + 1.8f*rider);
  float shift = cw_sin(tick*.018f + rider);
  float hx = x - .024f + .012f*shift, foot = y + .096f;
  float hip = foot + 2*leg - .019f + .002f*shift;
  cw_rot2 back = cw_rot2_from_angle(1.54f + .022f*rider + .016f*breath);
  float sx = hx + .52f*back.c, sy = hip + .52f*back.s + .005f*breath;
  cw_rot2 chin = cw_rot2_from_angle(.036f - .03f*rider - .025f*breath + .021f*shift);
  p->ragdoll = false;
  p->steering = p->lean = 0;
  p->frame = (cw_xform2){{x,y}, cw_rot2_from_angle(0)};
  p->limb[RAG_TORSO] = (cw_xform2){{hx,hip}, back};
  p->limb[RAG_HEAD] = (cw_xform2){{sx+.026f,sy+.22f}, chin};
  p->cap = (cw_xform2){{sx+.026f-.005f*chin.c-.025f*chin.s,sy+.22f-.005f*chin.s+.025f*chin.c}, chin};
  for (int side=0; side<2; side++) {
    int ua = side ? RAG_UARM_R : RAG_UARM_L, fa = side ? RAG_FARM_R : RAG_FARM_L;
    int th = side ? RAG_THIGH_R : RAG_THIGH_L, sn = side ? RAG_SHIN_R : RAG_SHIN_L;
    float lead = (side == (rider == 1)) ? 1 : -1;
    cw_rot2 upper = cw_rot2_from_angle(-1.68f - lead*(.115f+.025f*shift) - .02f*breath);
    cw_rot2 lower = cw_rot2_from_angle(-1.32f - .16f*lead - .044f*breath);
    p->limb[ua] = (cw_xform2){{sx,sy}, upper};
    p->limb[fa] = (cw_xform2){{sx+.30f*upper.c,sy+.30f*upper.s}, lower};

    /* Keep the soles still as the rider shifts weight. The knee is the
     * forward intersection of two circles centred on hip and ankle. */
    float fx = x + lead*(rider == 1 ? .088f : .115f);
    float dx = fx - hx, drop = hip - foot, d2 = dx*dx + drop*drop;
    float k = sqrtf(fmaxf(0, leg*leg/d2 - .25f));
    float kx = (hx+fx)*.5f + drop*k, ky = (hip+foot)*.5f + dx*k;
    p->limb[th] = (cw_xform2){{hx,hip}, cw_rot2_from_angle(cw_atan2(ky-hip,kx-hx))};
    p->limb[sn] = (cw_xform2){{kx,ky}, cw_rot2_from_angle(cw_atan2(foot-ky,fx-kx))};
    p->ankle[side] = 0;
  }
}

static void frame_hook(cw_tree *t, double alpha, void *u) {
  (void)t;
  (void)u;
  bike_pose p;
  float preview_tick = (float)G.state_ticks + (float)alpha;
  views_riders(); /* one rider too: its play meshes in a race, its close ones on the pick screen, never both at once */
  if (G.state == GS_REPLAY) {
    contact_begin(); /* none in a replay */
    contact_end();
    replay_pose(0, replay_tick(P, alpha), &p);
    models_sync(&p);
    view_frame((float)alpha);
    deer_pose deer[DEER_CROSSINGS];
    replay_deer(0,replay_tick(P,alpha),deer);
    view_deer_poses(deer);
    replay_camera(G.camera, &p, replay_u(P, alpha),deer,P->deer_crash);
    view_stream(&G.camera,1);
    view_grass(&G.camera, 1);
    return;
  }
  if (NRID > 1) {
    cw_node cams[MAX_RIDERS];
    contact_begin();
    for (int i = 0; i < NRID; i++) {
      use_rider(i);
      bike_pose_get((float)alpha, &P->live);
      if(i==0) dbg_crank=P->live.crank;
      P->live.z = rider_z(i);
      P->live.steering = rider_steering(i);
      if(i==0) dbg_steering=P->live.steering;
      person_preview_pose(i,&P->live,preview_tick);
      models_sync_rider(i, &P->live, P->live.z);
      if (P->replay_t <= 0 && G.state != GS_CHARACTER) contact_add(i, &P->live, P->live.z);
      if (G.state == GS_CHARACTER) models_turntable(i, preview_angle(i, preview_tick), P->live.frame.p.x + (G.slot[i]==SLOT_RIDER?0:G.bike[i]==BIKE_DJ?.40f:G.bike[i]==BIKE_BIGWHEEL?-.35f:.05f));
      if (P->replay_t > 0) {
        replay_pose(i, replay_tick(P, alpha), &P->replay);
        deer_pose deer[DEER_CROSSINGS];
        replay_deer(i,replay_tick(P,alpha),deer);
        replay_camera(P->cam, &P->replay, replay_u(P, alpha),deer,P->deer_crash);
      } else camera_frame(alpha);
      cams[i] = P->cam;
    }
    contact_end();
    use_rider(0);
    view_frame((float)alpha);
    deer_pose deer[DEER_CROSSINGS]; /* the race's deer, as every view not in a replay draws them */
    bike_deer_visual_poses(1, deer);
    view_deer_poses(deer);
    views_riders();
    bool replay = false;
    for (int i = 0; i < NRID; i++) replay |= RD[i].replay_t > 0;
    cw_pipeline_set_view_hook(cw_pipeline_of(cw_scene_app_tree()), replay ? view_hook : NULL, NULL);
    view_stream(cams,NRID);
    view_grass(cams, NRID > 2 ? 0 : NRID); /* a quarter of the screen: no grass (its blades are a pixel wide there; three draws a view) */
    return;
  }
  bike_pose_get((float)alpha, &p);
  dbg_crank=p.crank;
  p.steering = rider_steering(0);
  dbg_steering=p.steering;
  person_preview_pose(0,&p,preview_tick);
  models_sync_rider(0, &p, rider_z(0));
  contact_begin();
  if (G.state != GS_CHARACTER) contact_add(0, &p, rider_z(0));
  contact_end();
  if (G.state == GS_CHARACTER) models_turntable(0, preview_angle(0, preview_tick), p.frame.p.x + (G.slot[0]==SLOT_RIDER?0:G.bike[0]==BIKE_DJ?.40f:G.bike[0]==BIKE_BIGWHEEL?-.35f:.05f));
  view_frame((float)alpha);
  camera_frame(alpha);
  view_stream(&G.camera,1);
  view_grass(&G.camera, 1);
}

/* ── the app ────────────────────────────────────────────────────────── */

static cw_font font_ui, font_ui_bold, font_title, font_num;

static void bind_touch(cw_action a, int id) {
  char b[24];
  snprintf(b, sizeof b, "touch:%d", id);
  cw_action_bind_text(a, b);
}

static cw_color rgba(float r, float g, float b, float a) { return (cw_color){ r, g, b, a }; }

/* the touch controls, in window coordinates. Left thumb: a floating lean
 * stick anywhere in the lower left. Right thumb, in an arc round its rest:
 * a big PEDAL in the corner, BRAKE inside it, a big HOP above it and the
 * three poses (held) further round; RESET small and apart at the top right,
 * PAUSE at the top left. Nothing smaller than 56 px, and the small ones are 82 or more so a
 * phone held sideways (the 960 x 540 canvas at ~0.7x) still shows 56. */
typedef struct touch_btn { int *id; const char *label; int dir; float x, y, w, h; cw_color c; } touch_btn;
static int touch_table(float W, float H, touch_btn *out) {
  float k = H / 540.0f;
#define SZ(v) fmaxf((v) * k, 56.0f)
  float pw = SZ(160), ph = SZ(168), bw = SZ(124), bh = SZ(112), hw = SZ(160), hh = SZ(104), ps = SZ(84), sm = SZ(82);
  float px = W - pw - 16 * k, py = H - ph - 16 * k;
  touch_btn t[] = {
    { &TOUCH_PEDAL, "PEDAL", 0, px, py, pw, ph, rgba(0.35f, 0.95f, 0.45f, 1) },
    { &TOUCH_BRAKE, "BRAKE", 1, px - bw - 12 * k, H - bh - 16 * k, bw, bh, rgba(1, 0.35f, 0.3f, 1) },
    { &TOUCH_HOP, "HOP", 2, px, py - hh - 12 * k, hw, hh, rgba(1, 0.85f, 0.3f, 1) },
    /* the poses round the arc, from above BRAKE up to the left of HOP */
    { &TOUCH_POSE[2], "SUPER", -2, px - ps - 14 * k, py - hh - 12 * k, ps, ps, rgba(0.75f, 0.5f, 1, 1) },
    { &TOUCH_POSE[0], "NO HANDS", -2, px - 2 * ps - 24 * k, py - ps * 0.85f, ps, ps, rgba(0.75f, 0.5f, 1, 1) },
    { &TOUCH_POSE[1], "NO FEET", -2, px - bw - ps - 26 * k, H - bh - 16 * k - ps * 0.45f, ps, ps, rgba(0.75f, 0.5f, 1, 1) },
    { &TOUCH_RESET, "RESET", -1, W - sm - 16 * k, 16 * k, sm, sm, rgba(1, 0.8f, 0.3f, 1) },
    { &TOUCH_PAUSE, "II", -1, 16 * k, 16 * k, sm, sm, rgba(1, 1, 1, 1) },
  };
#undef SZ
  memcpy(out, t, sizeof t);
  return (int)CW_ARRAY_LEN(t);
}

static void touch_layout(void) {
  int ww, wh;
  cw_window_size(&ww, &wh);
  float W = (float)ww, H = (float)wh, k = H / 540.0f;
  if (TOUCH_PEDAL < 0) {
    TOUCH_STICK = cw_touch_add_stick(0, 0, 1, 1, 60 * k, true);
    TOUCH_BRAKE = cw_touch_add_button(0, 0, 1, 1);
    TOUCH_PEDAL = cw_touch_add_button(0, 0, 1, 1);
    TOUCH_RESET = cw_touch_add_button(0, 0, 1, 1);
    TOUCH_PAUSE = cw_touch_add_button(0, 0, 1, 1);
    TOUCH_HOP = cw_touch_add_button(0, 0, 1, 1);
    for (int i = 0; i < 3; i++) TOUCH_POSE[i] = cw_touch_add_button(0, 0, 1, 1);
    bind_touch(G.a_hop, TOUCH_HOP);
    char b[48];
    /* a small dead zone round the stick's centre: a resting thumb does not lean */
    snprintf(b, sizeof b, "touch:%d.left, deadzone:0.18", TOUCH_STICK);
    cw_action_bind_text(G.a_back, b);
    snprintf(b, sizeof b, "touch:%d.right, deadzone:0.18", TOUCH_STICK);
    cw_action_bind_text(G.a_fwd, b);
    /* and up / down on it change lane */
    snprintf(b, sizeof b, "touch:%d.up, deadzone:0.55", TOUCH_STICK);
    cw_action_bind_text(G.a_up, b);
    snprintf(b, sizeof b, "touch:%d.down, deadzone:0.55", TOUCH_STICK);
    cw_action_bind_text(G.a_down, b);
    bind_touch(G.a_brake, TOUCH_BRAKE);
    bind_touch(G.a_pedal, TOUCH_PEDAL);
    bind_touch(G.a_reset, TOUCH_RESET);
    bind_touch(G.a_pose_hands, TOUCH_POSE[0]);
    bind_touch(G.a_pose_feet, TOUCH_POSE[1]);
    bind_touch(G.a_pose_super, TOUCH_POSE[2]);
  }
  /* the stick takes a touch anywhere in the lower left (it centres where the thumb lands) */
  cw_touch_set_rect(TOUCH_STICK, 0, H * 0.3f, W * 0.42f, H * 0.7f);
  touch_btn t[12];
  int n = touch_table(W, H, t);
  for (int i = 0; i < n; i++) cw_touch_set_rect(*t[i].id, t[i].x, t[i].y, t[i].w, t[i].h);
}

/* a short buzz as a touch button goes down (navigator.vibrate on a phone) */
static void touch_haptics(void) {
  static bool was[12];
  touch_btn t[12];
  int ww, wh;
  cw_window_size(&ww, &wh);
  int n = touch_table((float)ww, (float)wh, t);
  for (int i = 0; i < n; i++) {
    bool on = cw_touch_control_active(*t[i].id);
    if (on && !was[i] && on_touch()) cw_platform_vibrate(12);
    was[i] = on;
  }
}

/* BikeMesa's own graphics setting: the distant ground's material (view_ground_detail) */
static int ground_setting = -1;
static const char *const GROUND_DETAIL[] = { "Simple", "Full" };

/* a graphics setting changed: thin or thicken the grass, the distant ground's maps */
static void quality_changed(cw_quality q, void *u) {
  (void)q, (void)u;
  view_density(cw_quality_density());
  view_ground_detail(cw_gfx_get(ground_setting) == 1);
  view_fx(0);
}

static void init(void *u) {
  (void)u;
  TRACK_COUNT = visible_tracks();
  save_check();
  ground_setting = cw_quality_lever_add("Distant ground", GROUND_DETAIL, 2, (cw_quality_lever_presets){ .very_low = 0, .low = 0, .medium = 0, .high = 1, .ultra = 1 });
  cw_quality_on_change(quality_changed, NULL);
  /* the player's graphics settings, if they chose any; else Auto */
  cw_quality_full_resolution(true); /* Auto gives up detail, never pixels */
  cw_quality_restore(QUALITY_SAVE);
  cw_quality_auto(true, 0);
  cw_text_scale_restore(SAVE.text_size); /* the player's text size and text background */
  cw_text_backdrop_set(SAVE.text_bg <= CW_TEXT_BACKDROP_PANEL ? (cw_text_backdrop)SAVE.text_bg : CW_TEXT_BACKDROP_OFF);
  /* Native benchmark runs must not inherit a save or adapt mid-measurement. */
  const char *bench_quality = getenv("BIKEMESA_BENCH_QUALITY");
  if (bench_quality) {
    int q = atoi(bench_quality);
    if (q >= 0 && q < CW_QUALITY_COUNT) {
      cw_quality_auto(false, 0);
      cw_quality_set((cw_quality)q, false);
    }
  }
  quality_changed(cw_quality_get(), NULL);
#ifdef BIKEMESA_PRESET
  save_preset(BIKEMESA_PRESET);
#endif
  save_fields();
  if (!cw_input_load_bindings_asset("input.cfg")) cw_warn("bikemesa: input.cfg had errors (see above)");
  cw_input_commit_defaults();
  G.a_pedal = cw_action_find("pedal");
  G.a_brake = cw_action_find("brake");
  G.a_back = cw_action_find("lean_back");
  G.a_fwd = cw_action_find("lean_fwd");
  G.a_reset = cw_action_find("reset");
  G.a_hop = cw_action_find("hop");
  G.a_pose = cw_action_find("pose");
  G.a_pose_hands = cw_action_find("pose_hands");
  G.a_pose_feet = cw_action_find("pose_feet");
  G.a_pose_super = cw_action_add("pose_superman", 0.5f); /* no pad binding: north + up, both shoulders, or its touch button */
  G.a_up = cw_action_find("dir_up");
  G.a_down = cw_action_find("dir_down");
  G.a_pause = cw_action_find("pause");
  G.a_retry = cw_action_find("retry");
  G.a_settings = cw_action_find("settings");
  G.m_left = cw_action_find("m_left");
  G.m_right = cw_action_find("m_right");
  G.m_up = cw_action_find("m_up");
  G.m_down = cw_action_find("m_down");
  G.m_ok = cw_action_find("m_ok");
  G.m_back = cw_action_find("m_back");
  touch_layout();
  audio_init();
  /* a 10 px distance range at the 48 px bake: room for the HUD's outlines
   * (up to 0.11 of the size on small text) and the titles' shadow */
  const cw_font_desc fd = { .mode = CW_FONT_SDF, .sdf_padding = 10 };
  font_ui = cw_font_load("fonts/Fredoka-SemiBold.ttf", &fd);
  font_ui_bold = cw_font_load("fonts/Fredoka-Bold.ttf", &fd);
  font_title = cw_font_load("fonts/Bungee-Regular.ttf", &fd);
  font_num = cw_font_load("fonts/LilitaOne-Regular.ttf", &fd);


  cw_debug_i32("game.state", &G.state);
  cw_debug_i32("game.track", &G.track);
  cw_debug_i32("bike.model", &G.bike[0]);
  cw_debug_i32("bike.color", &G.color[0]);
  cw_debug_f32("bike.crank", &dbg_crank);
  cw_debug_f32("bike.steering", &dbg_steering);
  cw_debug_f32("bike.angle", &dbg_bike_angle);
  cw_debug_field("race.models", G.bike, CW_DBG_I32, MAX_RIDERS);
  cw_debug_field("race.colors", G.color, CW_DBG_I32, MAX_RIDERS);
  cw_debug_i32("bike.lane_ticks", &RD[0].lane_t);
  cw_debug_i32("ticks", &G.ticks);
  cw_debug_i32("cam.jolts", &cam_jolts);
  cw_debug_i32("ride.ticks", &G.ride_ticks);
  cw_debug_i32("ride.start", &G.ride_start); /* gates wait on it: the ride's first tick, known from the countdown on */
  cw_debug_i32("crashes", &P->crashes);
  cw_debug_i32("checkpoint", &P->checkpoint);
  cw_debug_i32("score", &P->score);
  cw_debug_i32("flips", &P->flips);
  cw_debug_i32("tricks", &P->tricks);
  cw_debug_i32("hoop.hits", &P->hoop_hits);
  cw_debug_i32("landings", &P->landings);
  cw_debug_i32("air.max", &P->air_max);
  cw_debug_i32("resets", &P->resets);
  cw_debug_i32("combo.max", &P->combo_max);
  cw_debug_i32("perfects", &P->perfects);
  cw_debug_i32("sketchy", &P->sketchy);
  cw_debug_i32("bails", &P->bails);
  cw_debug_i32("trick.banked", &P->banked);
  cw_debug_i32("star3.trick", &P->star3_trick);
  cw_debug_i32("stars", &G.stars);
  cw_debug_i32("select.locked_bumps", &G.locked_bumps);
  cw_debug_i32("replays", &G.replays);
  cw_debug_i32("replay.ticks", &G.replay_ticks);
  cw_debug_i32("high.lines", &P->high_lines);
  cw_debug_i32("hops", &dbg_hops);
  cw_debug_i32("loops", &dbg_loops);
  cw_debug_i32("pose", &dbg_pose);
  cw_debug_i32("poses", &dbg_poses);
  cw_debug_i32("players", &G.players);
  cw_debug_i32("gfx.quality", &dbg_quality);
  cw_debug_field("race.places", G.places, CW_DBG_I32, MAX_RIDERS);
  cw_debug_field("race.lanes", dbg_lanes, CW_DBG_I32, MAX_RIDERS);
  cw_debug_i32("race.bumps", &dbg_bumps);
  cw_debug_f32_array("race.x", dbg_race_x, MAX_RIDERS);
  cw_debug_f32_array("race.z", dbg_race_z, MAX_RIDERS);
  cw_debug_field("race.crashes", dbg_race_crashes, CW_DBG_I32, MAX_RIDERS);
  cw_debug_i32("race.lane_changes", &dbg_lane_changes);

  cw_debug_f32_array("respawn.pos", P->respawn_pos, 2);
  cw_debug_i32("medal", &G.medal);
  cw_debug_i32("new_best", &G.new_best);
  cw_debug_i32("finished", &P->finished);
  cw_debug_i32("input.mode", &input_mode);
  cw_debug_f32_array("bike.pos", G.bike_pos, 2);
  cw_debug_f32_array("bike.velocity", G.bike_velocity, 2);
  cw_debug_f32_array("cam.pos", G.cam_pos, 3);
  cw_debug_u32("state.hash", &G.state_hash);
  cw_debug_u32("tex.hash", &tex_hash);
  cw_debug_u32("wind.hash", &wind_hash);
  cw_debug_i32("save.unlocked", &dbg_unlocked);
  cw_debug_bytes("save.progress", &SAVE, sizeof SAVE);
  cw_debug_command("inspect", "inspect off | inspect eyeX eyeY eyeZ targetX targetY targetZ: inspection camera", cmd_inspect);
  cw_debug_command("mem", "mem: the engine's live memory by tag and the cart's heap", cmd_mem);
  cw_debug_command("track", "track <1..n> [checkpoint]: ride a track or resume at a checkpoint", cmd_track);
  cw_debug_command("respawn_sweep", "respawn_sweep [ticks] [raw]: respawn at every checkpoint of every track, in every lane, with inputs held through the wipeout; each must ride clean for ticks (sweep.*)", cmd_respawn_sweep);
  cw_debug_i32("sweep.cases", &dbg_sweep_cases);
  cw_debug_i32("sweep.fails", &dbg_sweep_fails);
  cw_debug_field("sweep.fail", dbg_sweep_fail, CW_DBG_I32, 5);
  cw_debug_command("chocolate", "chocolate [crash|ride [1|2]]: inspect decals or exercise either river",cmd_chocolate);
  cw_debug_command("players", "players <1..4>: riders in the next race (split screen)", cmd_players);
  cw_debug_command("sw", "sw idle_wait <0|1>: 1 = a joined seat that never readies holds the start (control); sw still_grass <0|1>: 1 = no wind in the grass (control)", cmd_sw);
  cw_debug_command("bind", "bind <action> <bindings>: replace an action's bindings (binding text, as input.cfg writes it)", cmd_bind);
  cw_debug_command("bike_pick", "bike_pick <0..6> <0..7>: inspect a frame and paint", cmd_bike_pick);
  cw_debug_command("rider_pick", "rider_pick <0..2> [seat]: a seat takes a rider (the pick screen shows it; else the next track loaded has it)", cmd_rider_pick);
  cw_debug_command("progress", "progress [show | preset <n>]: the save data", cmd_progress);
  cw_tree_add_hook(cw_scene_app_tree(), 2, 0, frame_hook, NULL);
  G.state_hash = CW_HASH32_INIT;
  G.players = 1;
  for (int p = 0; p < MAX_RIDERS; p++) G.bike[p] = 0, G.color[p] = bike_default_color(0);
}

/* the start-up's work, a piece a frame under the engine's loading screen (cw_app_desc.warmup) before the first tick:
 * the fonts' glyphs, then the title's track a stage at a time. A deterministic run (a test) does it all inside the
 * first frame, in the same order as one long init did. */
enum { WARM_FONT_PIECES = 4 * 3 }; /* each font's printable ASCII in three pieces */
static bool warmup(void *u) {
  (void)u;
  static int piece, stage = LT_BEGIN;
  if (piece < WARM_FONT_PIECES) {
    /* SDF glyphs bake on first use. Populate the small English UI repertoire
     * during loading: finish/results must not bake a dozen letters mid-frame.
     * One bake serves all text sizes (including split-screen HUDs). */
    const cw_font ui_fonts[] = { font_ui, font_ui_bold, font_title, font_num };
    int lo = 32 + (piece % 3) * 32, hi = piece % 3 == 2 ? 126 : lo + 31;
    cw_font_preload_range(ui_fonts[piece / 3], lo, hi);
    piece++;
    cw_loading_set(piece * 30 / WARM_FONT_PIECES, 100, CW_LOAD_ASSETS);
    return false;
  }
  if (stage >= 0) {
    stage = load_track_stage(0, true, 1, stage);
    int bar = stage == LT_PREFETCH ? 32 : stage >= LT_VIEW && stage < LT_CRASH ? 35 + 6 * (stage - LT_VIEW) : stage == LT_RIDERS ? 95 : 100;
    cw_loading_set(bar, 100, CW_LOAD_SCENE);
    if (stage >= 0) return false;
  }
  enter(GS_TITLE);
  warming = true; /* (a dev start track loads here, in this frame: start_track_at) */
  const char *st = getenv("BIKEMESA_START_TRACK"); /* dev aid; the gates go through the menus */
  if (st && atoi(st) >= 1 && atoi(st) <= (int)CW_ARRAY_LEN(TRACKS)) start_track(atoi(st) - 1);
  warming = false;
  return true;
}

/* the title's autopilot: pedal steadily, keep the frame level */
static bike_input autopilot(void) {
  const bike_state *b = bike_get();
  bike_input in = { .pedal = 0.7f };
  float slope = 0;
  bool f1, f2;
  float y1 = track_height_at(b->x + 0.6f, &f1), y0 = track_height_at(b->x - 0.4f, &f2);
  if (f1 && f2) slope = cw_atan2(y1 - y0, 1.0f);
  float err = cw_wrap_angle(b->angle - slope);
  in.lean = fabsf(err) < 0.15f ? 0 : cw_clampf(err * 2.5f, -1, 1);
  if (b->speed > 9) in.pedal = 0, in.brake = 0.3f;
  return in;
}

static float act(cw_action a) { return cw_action_strength(PL, a); }

/* the pose held: north + a direction pressed picks it (left no-hands, right
 * no-feet, up superman) and it holds while north does; the shoulders, one or
 * both (and the touch pose buttons), pick and hold it directly */
static int pose_held_p[MAX_RIDERS];
#define pose_held pose_held_p[PL]
static int read_pose(void) {
  bool hands = cw_action_pressed(PL, G.a_pose_hands), feet = cw_action_pressed(PL, G.a_pose_feet);
  if (cw_action_pressed(PL, G.a_pose_super) || (hands && feet)) return POSE_SUPERMAN;
  if (hands) return POSE_NO_HANDS;
  if (feet) return POSE_NO_FEET;
  if (!cw_action_pressed(PL, G.a_pose)) return pose_held = POSE_NONE;
  if (!pose_held) { /* the direction pressed with north, or already held as north goes down */
    bool fresh = cw_action_just_pressed(PL, G.a_pose);
    if (cw_action_just_pressed(PL, G.m_left) || (fresh && cw_action_pressed(PL, G.m_left))) pose_held = POSE_NO_HANDS;
    else if (cw_action_just_pressed(PL, G.m_right) || (fresh && cw_action_pressed(PL, G.m_right))) pose_held = POSE_NO_FEET;
    else if (cw_action_just_pressed(PL, G.a_up) || (fresh && cw_action_pressed(PL, G.a_up))) pose_held = POSE_SUPERMAN;
  }
  return pose_held;
}

/* south pedals, east brakes, left / right lean on the ground and in the air alike */
static bike_input player_input(void) {
  bike_input in = { 0 };
  in.pedal = act(G.a_pedal);
  in.brake = act(G.a_brake);
  in.lean = act(G.a_fwd) - act(G.a_back);
  in.hop = cw_action_just_pressed(PL, G.a_hop);
  in.pose = (uint8_t)read_pose();
  if (PL == 0) {
    if (in.pose && !dbg_pose) dbg_poses++;
    dbg_pose = in.pose;
  }
  return in;
}
#undef pose_held

/* the controls on a bike just put back on: a lean still held from before the
 * wipeout (a stick or d-pad never let go through the replay) does nothing till
 * it is let go, so the new bike is not leaned straight over again */
static bike_input held_through(bike_input in) {
  if (P->lean_lock) {
    if (fabsf(in.lean) < 0.1f) P->lean_lock = false;
    else in.lean = 0;
  }
  return in;
}

static void finish_track(void) {
  P->finished = 1;
  int idx = G.track - 1;
  float secs = G.ride_ticks / (float)TICK_HZ;
  int par = G.t->par;
  G.medal = secs <= par ? 3 : secs <= par * 1.25f ? 2 : 1;
  /* the time bonus: every second under twice the par is 100 */
  int bonus = (int)cw_clampf((par * 2 - secs) * 100, 0, 1e6f);
  P->score += bonus;
  save_track *s = &SAVE.tr[idx];
  G.new_best = s->best_ticks == 0 || G.ride_ticks < s->best_ticks;
  if (G.new_best) s->best_ticks = G.ride_ticks;
  if (P->score > s->best_score) s->best_score = P->score;
  if (G.medal > s->medal) s->medal = (uint8_t)G.medal;
  /* the third star wants the score and a PERFECT frontflip or a pose and a flip in one air */
  G.stars = 1 + (P->score >= STAR2) + (P->score >= STAR3 && P->star3_trick);
  if (G.stars > s->stars) s->stars = (uint8_t)G.stars;
  s->cleared = 1;
  save_write();
  save_fields();
  game_sfx(SFX_FINISH, 1);
  enter(GS_FINISH);
}


/* the selected rider's part of a tick before the world steps: the high routes, the boost */
static bool ride_pre(const bike_input *inp) {
  bike_input in = *inp;
  const bike_state *before = bike_get();
  bool boosting = false;
  /* the high routes: a bonus for riding the deck out */
  for (int i = 0; i < G.t->high_count; i++) {
    const float *h = &G.t->highs[i * 4];
    float x0 = h[0], x1 = h[1], hy = h[2] + (h[3] - h[2]) * cw_clampf((before->x - x0) / (x1 - x0), 0, 1);
    bool on = before->alive && before->x > x0 && before->x < x1 && before->y > hy - 0.3f;
    if (on && before->x > x1 - 0.6f && !(P->high_done & (1u << i)) && !G.attract) {
      P->high_done |= 1u << i;
      P->high_lines++;
      trick("HIGH LINE", 1500);
    }
  }
  for (int i = 0; i < G.t->boost_count; i++)
    if (before->x >= G.t->boosts[i * 2] && before->x <= G.t->boosts[i * 2 + 1] && before->alive) {
      /* A loop's approach and powered footprint only boost pedalling: it wants a
       * committed run-up (coasting or braking into it drops off the top) */
      bool run_in = false;
      for (int l = 0; l < G.t->loop_count; l++)
        if (G.t->loops[l * 3] - G.t->boosts[i * 2 + 1] < LOOP_RUN_IN &&
            G.t->loops[l * 3] + G.t->loops[l * 3 + 2] >= G.t->boosts[i * 2]) run_in = true;
      for (int c = 0; c < G.t->corkscrew_count; c++) {
        const float *v = G.t->corkscrews + 5*c;
        if (G.t->boosts[i*2] <= v[1] && G.t->boosts[i*2+1] >= v[0]) run_in = true;
      }
      if (!run_in || in.pedal > 0.05f) boosting = true;
    }
  if (boosting && P->boost_ticks == 0) game_sfx(SFX_BOOST, 0.8f);
  P->boost_ticks = boosting ? P->boost_ticks + 1 : 0;
  return boosting;
}

/* and after: crashes, landings and their tricks, checkpoints, the line */
static void ride_post(void) {
  const bike_state *b = bike_get();
  if (bike_lane() != P->lane_to) { /* a loop moved the rider across */
    P->lane_from = P->lane_to = bike_lane();
    P->lane_t = 0;
  }
  if (bike_crashed_this_tick() && !P->finished) {
    P->crashes += !G.attract;
    if (bike_bailed_this_tick() && !G.attract) P->bails++;
    if (P->pending > 0 && !G.attract) popup_add("LOST", 0);
    P->combo = P->combo_ticks = 0;
    game_sfx(SFX_CRASH, 1);
    P->shake = 24;
    if (!G.attract) cw_input_rumble((int)(P - RD), 0.8f, 0.5f, 320); /* the crash in the hands, never in the camera */
    fx_burst(b->x, b->y, 0);
    if (!G.attract) banner("WIPEOUT!", 90);
    P->crash_rec = P->ring_n;
    P->deer_crash = bike_deer_hit_this_tick();
    if (NRID > 1) P->down_ticks = CRASH_TICKS; /* split screen: the tumble, then the replay in the rider's own view */
    else if (G.state == GS_RIDE) enter(GS_CRASH);
  }
  if(P->finished)return; /* finish celebrations cannot change saved scores */
  float rot;
  int air;
  if (bike_landed_this_tick(&rot, &air)) {
    P->landings++;
    if (air > P->air_max) P->air_max = air;
    int flips = count_flips(rot);
    if (air > 12) {
      game_sfx(SFX_LAND, cw_clampf(air / 60.0f, 0.3f, 1));
      fx_burst(b->x - 0.4f, b->y - 0.3f, 1);
      P->shake = air > 50 ? 10 : 4;
      if (!G.attract) cw_input_rumble((int)(P - RD), air > 50 ? 0.5f : 0.25f, 0.2f, air > 50 ? 160 : 90); /* a hard landing thumps the pad */
    }
    float err;
    int pose[4];
    bike_landing_more(&err, pose);
    int pts = air_points(rot, pose, NULL, 0);
    if (pts > 0) {
      /* the landing: the frame against the slope as it came down */
      float e = fabsf(err), q = e < LAND_PERFECT ? 1.5f : e < LAND_CLEAN ? 1 : 0.5f;
      const char *how = e < LAND_PERFECT ? "PERFECT" : e < LAND_CLEAN ? "CLEAN" : "SKETCHY";
      char name[48], s[64];
      air_points(rot, pose, name, sizeof name);
      snprintf(s, sizeof s, "%s  %s", name, how);
      int before = P->score;
      trick(s, (int)(pts * q));
      P->banked += P->score - before;
      P->flips += flips;
      P->perfects += e < LAND_PERFECT && !G.attract;
      P->sketchy += e >= LAND_CLEAN && !G.attract;
      bool posed = pose[1] + pose[2] + pose[3] >= POSE_MIN;
      if (!G.attract && ((flips > 0 && rot < 0 && e < LAND_PERFECT) || (flips > 0 && posed))) P->star3_trick = 1;
      game_sfx(SFX_TRICK, e < LAND_CLEAN ? 1 : 0.6f);
    } else if (air > 70) {
      trick("BIG AIR", 250 + (air - 70) * 5);
      game_sfx(SFX_TRICK, 0.7f);
    }
  }
  /* this air's points so far, pending till the landing */
  if (b->alive && !b->grounded_rear && !b->grounded_front) {
    int pose[4];
    bike_air_poses(pose);
    P->pending = air_points(b->air_rot, pose, NULL, 0);
  } else P->pending = 0;
  if (b->wheelie_ticks == 90) {
    trick("WHEELIE", 300);
  }
  if (b->wheelie_ticks > 90 && b->wheelie_ticks % 60 == 0) trick("WHEELIE+", 150);
  if (b->alive && !G.attract) for (int i = 0; i < G.t->corkscrew_count && i < 32; i++) {
    const float *c = G.t->corkscrews + 5*i;
    if (b->x >= c[1] && !(P->cork_done & (1u << i))) {
      P->cork_done |= 1u << i;
      trick(c[4] > 0 ? "CORKSCREW" : "REVERSE CORKSCREW", 800);
      game_sfx(SFX_TRICK, .9f);
    }
  }
  if (b->alive && !G.attract && !strcmp(G.t->theme, "stuntshow") && G.t->piece_count > 2) {
    const track_piece *before_hoop = &G.t->pieces[1], *after_hoop = &G.t->pieces[2];
    float lip_x = before_hoop->pts[(before_hoop->count - 1) * 2];
    float hoop_x = (lip_x + after_hoop->pts[0]) * .5f;
    float hoop_y = before_hoop->pts[(before_hoop->count - 1) * 2 + 1] + 8.6f;
    if (!P->hoop_done && b->x >= hoop_x) {
      P->hoop_done = true;
      P->hoop_award = b->x < hoop_x + 2 && fabsf(b->y - hoop_y) < 2.15f;
    }
    /* Announce it after the bike clears the ring, so the popup does not hide
     * the stunt itself. */
    if (P->hoop_award && b->x >= hoop_x + 4) {
      P->hoop_award = false;
      P->hoop_hits++;
      trick("FLAMING HOOP", 1200);
      game_sfx(SFX_TRICK, 1);
    }
  }
  if (P->combo_ticks > 0 && --P->combo_ticks == 0) P->combo = 0;
  /* checkpoints and the line */
  if (b->alive)
    while (P->next_check < G.t->check_count && b->x >= G.t->checks[P->next_check * 2]) {
      P->check_x = G.t->checks[P->next_check * 2];
      P->check_y = G.t->checks[P->next_check * 2 + 1];
      P->next_check++;
      if (!G.attract) {
        P->checkpoint = P->next_check;
        banner("CHECKPOINT", 70);
        game_sfx(SFX_CHECK, 0.9f);
      }
    }
  if (b->alive && b->x >= G.t->finish_x) {
    if (G.attract) {
      P->check_x = 2, P->check_y = 0, P->next_check = 0;
      respawn();
      P->cam_snap = true;
    } else if (NRID > 1) {
      if (!P->finished && G.state == GS_RIDE) rider_finish();
    } else if (G.state == GS_RIDE) finish_track();
  }
  if (P != RD || sweeping) return; /* the dust and the scenery's wind follow the first rider (not a test's sweep: nothing is drawn) */
  bool ground = b->grounded_rear;
  fx_dust(b->x - 0.42f, track_height_at(b->x - 0.42f, NULL), b->speed);
  view_tick(b->x, b->y, fabsf(b->speed), ground && b->alive);
}

/* each rider's drawn depth (its lane, easing across, or round a loop) to the
 * sim: a crash starts from where the rider is drawn */
static void bike_depths(void) {
  int keep = (int)(P - RD);
  for (int i = 0; i < NRID; i++) {
    float z = rider_z(i);
    bike_select(i);
    bike_set_z(z);
  }
  bike_select(keep);
}

static void ride_tick(bike_input in) {
  bool boosting = ride_pre(&in);
  bike_depths();
  bike_step(&in, boosting);
  ride_post();
}

/* every track, every checkpoint (the start too), every lane the rider could
 * have been in, and the inputs a player may still be holding as the replay
 * ends (pedal, brake, a lean, together): back on the bike, the rider must ride
 * `ticks` without a crash. Then the title again. */
static void respawn_sweep(int ticks, bool raw) {
  static const bike_input held[] = {
    { 0 }, { .pedal = 1 }, { .brake = 1 }, { .lean = -1 }, { .lean = 1 },
    { .pedal = 1, .lean = -1 }, { .pedal = 1, .lean = 1 }, { .brake = 1, .lean = -1 },
  };
  dbg_sweep_cases = dbg_sweep_fails = 0;
  sweeping = true;
  memset(dbg_sweep_fail, 0, sizeof dbg_sweep_fail);
  for (int t = 0; t < TRACK_COUNT; t++) {
    load_track(t, false, G.players);
    enter(GS_RIDE);
    for (int c = 0; c <= G.t->check_count; c++)
      for (int l = 0; l < LANES; l++)
        for (int k = 0; k < (int)CW_ARRAY_LEN(held); k++) {
          P->check_x = c ? G.t->checks[(c - 1) * 2] : 2;
          P->check_y = c ? G.t->checks[(c - 1) * 2 + 1] : 0;
          P->next_check = c;
          set_lane_now(l);
          respawn();
          enter(GS_RIDE);
          int crash = -1;
          for (int i = 0; i < ticks && crash < 0; i++) {
            ride_tick(raw ? held[k] : held_through(held[k]));
            if (bike_crashed_this_tick()) crash = i;
          }
          dbg_sweep_cases++;
          if (crash < 0) continue;
          if (!dbg_sweep_fails++) {
            int32_t f[5] = { t + 1, c, l, k, crash };
            memcpy(dbg_sweep_fail, f, sizeof f);
          }
          cw_info("bikemesa: respawn sweep: track %d checkpoint %d lane %d inputs %d: crashed after %d ticks at x %.2f", t + 1, c, l, k, crash, bike_get()->x);
        }
  }
  sweeping = false;
  cw_info("bikemesa: respawn sweep: %d respawns, %d crashed", dbg_sweep_cases, dbg_sweep_fails);
  load_track(0, true, 1);
  enter(GS_TITLE);
}

static void menu_select(void) {
  int n = TRACK_COUNT, cols = 5;
  int c = G.select_cursor;
  if (cw_action_just_pressed(0, G.m_left) && c % cols > 0) c--;
  if (cw_action_just_pressed(0, G.m_right) && c % cols < cols - 1 && c + 1 < n) c++;
  if (cw_action_just_pressed(0, G.m_up) && c >= cols) c -= cols;
  if (cw_action_just_pressed(0, G.m_down) && c + cols < n) c += cols;
  if (c != G.select_cursor) game_sfx(SFX_SELECT, 0.5f);
  G.select_cursor = c;
}

/* a larger text size than a tile holds (its number, its name and its time):
 * the tiles keep the number, the stars and the medal, and the chosen track's
 * name and time go on a line under the grid */
static float tile_num_h(float s) { return cw_font_measure(font_num, "19", &(cw_text_style){ .size = 28 * s }).height; }
static float tile_line_h(float size) { return cw_font_measure(size < 20 ? font_ui_bold : font_ui, "Ag", &(cw_text_style){ .size = size }).height; }
static bool tiles_compact(float s) {
  if (cw_text_scale() < 1.01f) return false;
  return 4 * s + 0.85f * tile_num_h(s) + 2 * tile_line_h(15 * s) + 6 * s > 78 * s;
}
static cw_rect tile_rect(int i, float W, float H) {
  float s = H / 540.0f, tw = 166 * s, th = 78 * s, gap = 8 * s;
  if (tiles_compact(s)) th = fmaxf(44 * s, tile_num_h(s) + 10 * s);
  int cols = 5;
  float x0 = (W - cols * tw - (cols - 1) * gap) * 0.5f, y0 = H * 0.17f;
  return cw_rect_make(x0 + (i % cols) * (tw + gap), y0 + (i / cols) * (th + gap), tw, th);
}

/* the rider / bike / colour choice's buttons, sized from their words */
static cw_rect choice_rect(int i, float W, float H) {
  float s = H / 540.0f;
  cw_text_metrics m = cw_font_measure(font_ui, "<  PREVIOUS", &(cw_text_style){ .size = 22 * s });
  float w = fmaxf(240 * s, m.width + 30 * s), h = fmaxf(56 * s, m.height + 24 * s);
  float x = i ? fminf(W * 0.5f + 220 * s, W - 12 * s - w) : fmaxf(12 * s, W * 0.5f - 460 * s);
  return cw_rect_make(x, H * 0.48f, w, h);
}

static cw_rect confirm_rect(float W, float H) {
  float s = H / 540.0f;
  cw_text_metrics m = cw_font_measure(font_ui, "SELECT", &(cw_text_style){ .size = 24 * s });
  float w = fmaxf(180 * s, m.width + 40 * s), h = fmaxf(50 * s, m.height + 20 * s);
  cw_rect c1 = choice_rect(1, W, H);
  return cw_rect_make(fminf(W * 0.5f + 240 * s, W - 12 * s - w), fmaxf(H * 0.67f, c1.y + c1.h + 12 * s), w, h);
}

static void pick_track(int i) {
  if (!track_open(i)) {
    game_sfx(SFX_LOCKED, 1);
    G.locked_bumps++;
    G.bump_tile = i;
    G.bump_ticks = 24;
    return;
  }
  game_sfx(SFX_SELECT, 1);
  start_track(i);
}

/* split screen: the rider down. The tumble (down_ticks), then its slow
 * motion replay in the rider's own view while the others ride on (any of
 * south, pedal or checkpoint skips it), then back on at the checkpoint */
static void rider_replay(void) {
  if (P->down_ticks > 0) {
    if (--P->down_ticks > 0) return;
    if (G.attract || P->ring_n - (P->crash_rec - REPLAY_BEFORE) > RING) {
      respawn();
      return;
    }
    P->replay_t = 1;
    P->oof = false;
    game_sfx(SFX_SLOWCRASH, 0.7f);
    return;
  }
  if (P->replay_t <= 0) return;
  P->replay_t++;
  bool skip = P->replay_t > 6 && (cw_action_just_pressed(PL, G.m_ok) || cw_action_just_pressed(PL, G.a_reset) || cw_action_just_pressed(PL, G.a_pedal));
  if (!P->oof && P->replay_t * REPLAY_SPEED >= REPLAY_BEFORE) {
    P->oof = true;
    banner("OOF!", 80);
    game_sfx(SFX_THUD, 0.8f);
  }
  if (skip || P->replay_t * REPLAY_SPEED >= REPLAY_TICKS) {
    G.replays++;
    P->replay_t = 0;
    P->banner_ticks = 0;
    respawn();
    P->cam_snap = true;
  }
}

/* a multiplayer tick: every rider's controls (or the count's feet down, or
 * coasting home), one world step for all, then each rider's tricks,
 * checkpoints, line, respawn, lane slide and camera */
static void mp_tick(void) {
  bike_input in[MAX_RIDERS];
  bool boost[MAX_RIDERS];
  if (G.state == GS_RIDE) G.ride_ticks++;
  for (int i = 0; i < NRID; i++) {
    use_rider(i);
    const bike_state *b = bike_get();
    if (G.state == GS_COUNT) in[i] = (bike_input){ .hold = true };
    else if(P->finished&&!strcmp(G.t->theme,"toybox")) {
      in[i]=(bike_input){.pedal=b->alive?1:0};
      if(b->alive&&b->x>G.t->finish_x+1)bike_finish_tumble();
    }
    else if (P->finished || G.state != GS_RIDE) in[i] = (bike_input){ .brake = 1, .hold = b->speed < 0.6f };
    else if (!b->alive) in[i] = (bike_input){ 0 };
    else {
      in[i] = held_through(player_input());
      lane_input();
      auto_lane();
      if (cw_action_just_pressed(PL, G.a_reset)) {
        P->resets++;
        respawn();
      }
    }
    boost[i] = ride_pre(&in[i]);
  }
  bike_depths();
  bike_step_all(in, boost);
  float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
  for (int i = 0; i < NRID; i++) {
    use_rider(i);
    ride_post();
    if (P->replay_t == 0) { /* the replay ring: every tick but the replay's own */
      bike_pose_get(1, &ring[i][P->ring_n % RING]);
      ring[i][P->ring_n % RING].steering=rider_steering(i);
      bike_deer_visual_poses(1,deer_ring[i][P->ring_n % RING]);
      P->ring_n++;
    }
    rider_replay();
    if (P->lane_t > 0 && ++P->lane_t > lane_ticks((int)(P-RD))) P->lane_t = 0;
    camera_tick();
    dbg_lanes[i] = P->lane_to;
    dbg_race_x[i] = bike_get()->x;
    dbg_race_z[i] = rider_z(i);
    dbg_race_crashes[i] = P->crashes;
    x0 = fminf(x0, bike_get()->x), x1 = fmaxf(x1, bike_get()->x);
    y0 = fminf(y0, bike_get()->y), y1 = fmaxf(y1, bike_get()->y);
  }
  use_rider(0);
  race_check_end();
  dbg_bumps = bike_bumps();
  /* one shadow map for every view (drawn once a frame): the sun's shadow
   * camera sits over the middle of the field and widens to take it all in,
   * in steps so the map is not redrawn at a new size every tick */
  if (cw_node_valid(G.sun)) {
    const t3_mat4 *m = cw_node3d_global_transform(G.sun);
    t3_vec3 z = { m->e[8], m->e[9], m->e[10] };
    float sx = (x0 + x1) * 0.5f, sy = (y0 + y1) * 0.5f;
    cw_node3d_set_position(G.sun, (t3_vec3){ sx + 4 + z.x * 60, sy + z.y * 60, z.z * 60 });
    if (sun_extent > 0) {
      float want = fmaxf(sun_extent, ceilf((fmaxf(x1 - x0, y1 - y0) * 0.5f + 10) / 4) * 4);
      want = fminf(want, sun_extent * 3);
      if (want != sun_shown) cw_node_set(G.sun, "shadow_extent", cw_val_float(want)), sun_shown = want;
    }
  }
}

/* the player select: each player picks a rider, then a bike, then is ready;
 * pads 2-4 join with south and leave with east from the rider pick, P1's east
 * there goes back to the title. P1 has the keyboard, and alone on the
 * screen the mouse and taps too. Everyone ready: P1 picks the track. */
static cw_rect color_swatch_rect(int i,float x,float y,float width,float scale) {
  float size=30*scale,gap=10*scale,total=BIKE_COLOR_COUNT*(size+gap)-gap;
  return cw_rect_make(x+(width-total)*.5f+i*(size+gap),y,size,size);
}
static void slot_set(int p, int st) {
  G.slot[p] = st;
  G.slot_ticks[p] = 0;
}
/* a joined seat still choosing whose pad has done nothing for five seconds:
 * once P1 is ready, P1's (A) starts without it (it sits this race out), so a
 * pad that joined and was never played cannot hold the race back. A seat
 * still picking is waited for. */
#define SEAT_IDLE_TICKS 300
static int seat_active[MAX_RIDERS]; /* G.ticks of the seat's last press */
static bool seat_idle(int p) {
  return p > 0 && G.slot[p] != SLOT_OUT && G.slot[p] != SLOT_READY && G.ticks - seat_active[p] > SEAT_IDLE_TICKS;
}
static bool idle_seats(void) {
  for (int p = 1; p < MAX_RIDERS; p++)
    if (seat_idle(p)) return true;
  return false;
}
static void players_tick(cw_vec2 m, cw_vec2 cs, bool ok1) {
  bool changed = false, go_now = false;
  for (int p = 0; p < MAX_RIDERS; p++) {
    G.slot_ticks[p]++;
    if (p > 0) {
      if (players_set) continue; /* the players command chose them */
      int pad = cw_input_player_pad(p);
      if (pad < 0 || !cw_input_raw()->pads[pad].connected) {
        if (G.slot[p] != SLOT_OUT) slot_set(p, SLOT_OUT), changed = true;
        continue;
      }
    }
    bool ok = p == 0 ? ok1 : cw_action_just_pressed(p, G.m_ok), back = cw_action_just_pressed(p, G.m_back);
    int step = cw_action_just_pressed(p, G.m_right) - cw_action_just_pressed(p, G.m_left);
    if (p == 0 && NRID == 1 && mouse_clicked) {
      if (in_rect(m, choice_rect(0, cs.x, cs.y))) step = -1;
      else if (in_rect(m, choice_rect(1, cs.x, cs.y))) step = 1;
      else if (in_rect(m, confirm_rect(cs.x, cs.y))) ok = true;
      else if(G.slot[p]==SLOT_COLOR)for(int c=0;c<BIKE_COLOR_COUNT;c++) {
        if(in_rect(m,color_swatch_rect(c,0,cs.y*.055f+58*(cs.y/540),cs.x,cs.y/540))) {
          G.color[p]=c;changed=true;game_sfx(SFX_SELECT,.5f);break;
        }
      }
    }
    ok = ok && G.slot_ticks[p] > 10;
    if (ok || back || step) seat_active[p] = G.ticks;
    switch (G.slot[p]) {
    case SLOT_OUT:
      if (ok) {
        slot_set(p, SLOT_RIDER);
        G.color[p] = bike_default_color(G.bike[p]);
        changed = true;
        game_sfx(SFX_SELECT, 0.7f);
      }
      break;
    case SLOT_RIDER:
      if (step) {
        G.chr[p] = (G.chr[p] + step + RIDER_CHARACTER_COUNT) % RIDER_CHARACTER_COUNT;
        changed = true;
        game_sfx(SFX_SELECT, 0.5f);
      } else if (ok) {
        slot_set(p, SLOT_BIKE);
        G.color[p] = bike_default_color(G.bike[p]);
        changed = true;
        game_sfx(SFX_SELECT, 1);
      } else if (back && p == 0) {
        for (int q = 1; q < MAX_RIDERS; q++)
          if (!players_set) G.slot[q] = SLOT_OUT;
        load_track(0, true, 1);
        enter(GS_TITLE);
        return;
      } else if (back) {
        slot_set(p, SLOT_OUT);
        changed = true;
        game_sfx(SFX_LOCKED, 0.5f);
      }
      break;
    case SLOT_BIKE:
      if (step) {
        G.bike[p] = (G.bike[p] + step + RIDER_BIKE_COUNT) % RIDER_BIKE_COUNT;
        G.color[p] = bike_default_color(G.bike[p]);
        changed = true;
        game_sfx(SFX_SELECT, 0.5f);
      } else if (ok) {
        slot_set(p, SLOT_COLOR);
        game_sfx(SFX_SELECT, 1);
      } else if (back) {slot_set(p, SLOT_RIDER);changed=true;}
      break;
    case SLOT_COLOR:
      if (step) {
        G.color[p] = (G.color[p] + step + BIKE_COLOR_COUNT) % BIKE_COLOR_COUNT;
        changed = true;
        game_sfx(SFX_SELECT, 0.5f);
      } else if (ok) {
        slot_set(p, SLOT_READY);
        game_sfx(SFX_SELECT, 1);
      } else if (back) slot_set(p, SLOT_BIKE);
      break;
    case SLOT_READY:
      if (back) slot_set(p, SLOT_COLOR);
      else if (ok && p == 0 && !sw_idle_wait && idle_seats()) go_now = true;
      break;
    }
  }
  if (go_now)
    for (int p = 1; p < MAX_RIDERS; p++)
      if (seat_idle(p)) slot_set(p, SLOT_OUT);
  if (!players_set) G.players = joined_count();
  bool ready = true;
  for (int p = 0; p < MAX_RIDERS; p++) ready &= G.slot[p] == SLOT_OUT || G.slot[p] == SLOT_READY;
  if (ready) {
    load_track(0, true, 1);
    enter(GS_SELECT);
  } else if (changed) preview_load();
}


static void fixed(void *u, double dt) {
  (void)u;
  (void)dt;
  G.ticks++;
  G.state_ticks++;
  read_mouse();
  touch_layout();
  touch_haptics();
  gfx_input();
  for (int i = 0; i < SFX_COUNT; i++)
    if (A.cooldown[i] > 0) A.cooldown[i]--;
  for (int r = 0; r < NRID; r++) {
    rider_t *q = &RD[r];
    for (int i = 0; i < q->popup_count; i++) q->popups[i].age++;
    while (q->popup_count > 0 && q->popups[0].age > 100) {
      memmove(q->popups, q->popups + 1, sizeof q->popups[0] * (size_t)(q->popup_count - 1));
      q->popup_count--;
    }
    if (q->banner_ticks > 0) q->banner_ticks--;
  }
  if (G.bump_ticks > 0) G.bump_ticks--;
  if (pending_preview) {
    pending_preview = false;
    if (G.state == GS_CHARACTER) preview_load();
  }
  if (pending_track >= 0) {
    if (LT.then_due) LT.then_due = false, track_loaded(); /* loaded by the request (track_load_now) */
    else if (!LT.hold_then) start_track_at(pending_track, pending_checkpoint);
    pending_checkpoint = 0;
    pending_track = -1;
  }
  if (pending_sweep > 0) {
    respawn_sweep(pending_sweep, sweep_raw);
    pending_sweep = 0;
  }
  cw_vec2 cs = cw_r2d_canvas_size(), m = mouse_canvas();
  bool ok = cw_action_just_pressed(0, G.m_ok);
  switch (G.state) {
  case GS_TITLE:
    ride_tick(autopilot());
    if (G.state_ticks > 20 && (ok || mouse_clicked || cw_action_just_pressed(0, G.a_pause))) {
      game_sfx(SFX_SELECT, 1);
      for (int p = 0; p < MAX_RIDERS; p++) { /* P1 picks; the other pads join here */
        if (p == 0 || !players_set) G.slot[p] = p == 0 ? SLOT_RIDER : SLOT_OUT;
        G.slot_ticks[p] = 0;
      }
      if (!players_set) G.players = 1;
      enter(GS_CHARACTER);
      preview_load();
    }
    break;
  case GS_CHARACTER:
    if (NRID > 1) mp_tick();
    else ride_tick((bike_input){ .hold = true });
    players_tick(m, cs, ok);
    break;
  case GS_SELECT: {
    ride_tick(autopilot());
    menu_select();
    if (mouse_clicked && in_rect(m, change_bike_rect(cs.x, cs.y, cs.y / 540.0f))) {
      return_to_bikes();
      return;
    }
    if (mouse_clicked)
      for (int i = 0; i < TRACK_COUNT; i++)
        if (in_rect(m, tile_rect(i, cs.x, cs.y))) {
          G.select_cursor = i;
          pick_track(i);
          return;
        }
    if (G.state_ticks > 10 && ok) {
      pick_track(G.select_cursor);
      return;
    }
    if (cw_action_just_pressed(0, G.m_back)) return_to_bikes();
    break;
  }
  case GS_COUNT: {
    bike_input hold = { .hold = true }; /* feet down on the line */
    if (NRID > 1) mp_tick();
    else ride_tick(hold);
    if (G.state_ticks % 60 == 1 && G.state_ticks < COUNT_TICKS) game_sfx(SFX_COUNTDOWN, 0.8f);
    if (G.state_ticks >= COUNT_TICKS) {
      game_sfx(SFX_GO, 1);
      banner("GO!", 45);
      enter(GS_RIDE);
    }
    break;
  }
  case GS_RIDE:
  case GS_CRASH: {
    bool pause_hit = cw_action_just_pressed(0, G.a_pause) || cw_action_just_pressed(0, cw_action_find("pause"));
    const cw_raw_input *in = cw_input_raw();
    (void)in;
    { /* the on-screen pause button: a press on it (a finger on a touch control is not a mouse click) */
      static bool was;
      bool on = cw_touch_control_active(TOUCH_PAUSE);
      if (on && !was && G.state_ticks > 5) pause_hit = true;
      was = on;
    }
    if (G.paused) {
      if (cw_quality_menu_is_open() || gfx_frame == cw_frame_index()) break; /* the graphics page has the presses */
      int dir = cw_action_just_pressed(0, G.m_down) - cw_action_just_pressed(0, G.m_up);
      G.pause_cursor = (G.pause_cursor + dir + PAUSE_ITEMS) % PAUSE_ITEMS;
      float W = cs.x, H = cs.y, s = H / 540.0f;
      int clicked = -1;
      if (mouse_clicked)
        for (int i = 0; i < PAUSE_ITEMS; i++)
          if (in_rect(m, pause_rect(i, W, H, s))) clicked = i;
      if (clicked >= 0) G.pause_cursor = clicked;
      /* the settings rows stay in the menu: graphics opens its page, the text rows step (left / right too) */
      int step = cw_action_just_pressed(0, G.m_right) - cw_action_just_pressed(0, G.m_left);
      if ((ok || clicked >= 0) && G.pause_cursor >= PAUSE_GRAPHICS) step = 1;
      if (G.pause_cursor == PAUSE_GRAPHICS && (ok || clicked >= 0)) {
        game_sfx(SFX_SELECT, 1);
        cw_quality_menu_open();
        gfx_frame = cw_frame_index();
        break;
      }
      if (G.pause_cursor >= PAUSE_TEXT_SIZE && step) {
        if (G.pause_cursor == PAUSE_TEXT_SIZE) step > 0 ? cw_text_scale_cycle() : cw_text_scale_cycle_back();
        else {
          cw_text_backdrop_cycle();
          if (step < 0) cw_text_backdrop_cycle(); /* three settings: twice forward is one back */
        }
        game_sfx(SFX_SELECT, 1);
        save_write();
        break;
      }
      if (G.pause_cursor >= PAUSE_GRAPHICS) ok = false, clicked = -1;
      if (ok || clicked >= 0) {
        game_sfx(SFX_SELECT, 1);
        G.paused = false;
        if (G.pause_cursor == PAUSE_CHECKPOINT && G.state == GS_RIDE) {
          P->resets++;
          respawn();
        } else if (G.pause_cursor == PAUSE_RESTART) start_track(G.track - 1);
        else if (G.pause_cursor == PAUSE_BIKES) return_to_bikes();
        else if (G.pause_cursor == PAUSE_TRACKS) {
          load_track(0, true, 1);
          enter(GS_SELECT);
        }
      } else if (pause_hit || cw_action_just_pressed(0, G.m_back)) G.paused = false;
      break;
    }
    if (pause_hit) {
      G.paused = true;
      G.pause_cursor = 0;
      break;
    }
    if (NRID > 1) {
      mp_tick();
      break;
    }
    G.ride_ticks++;
    bike_input in2 = G.state == GS_RIDE ? held_through(player_input()) : (bike_input){ 0 };
    if (G.state == GS_RIDE && getenv("BIKEMESA_AUTORIDE")) { /* dev aid: the title's autopilot rides the track */
      in2 = (bike_input){ .pedal = 1 }; /* pedal only: what a first-time player does */
      if (!strcmp(getenv("BIKEMESA_AUTORIDE"), "brake")) /* ...or a nervous one: brakes hard before every take-off
                                                         (and so may fall off a loop: its sweep rides clean but for the loops) */
        for (int k = 0; k < G.t->kicker_count; k++) {
          float x0 = G.t->kickers[k * 3], bx = bike_get()->x;
          if (G.t->kickers[k * 3 + 2] > 0 && bx > x0 - 14 && bx < x0 - 6 && bike_get()->vx > 3) in2 = (bike_input){ .brake = 1 };
        }
      if (!strcmp(getenv("BIKEMESA_AUTORIDE"), "hop")) /* ...or one who hops off every lip */
        for (int k = 0; k < G.t->kicker_count; k++) {
          float x1 = G.t->kickers[k * 3 + 1], bx = bike_get()->x;
          if (G.t->kickers[k * 3 + 2] > 0 && bx > x1 - 1.6f && bx < x1 - 0.2f) in2.hop = true;
        }
      if (!strcmp(getenv("BIKEMESA_AUTORIDE"), "low")) /* ...or one who rolls gently off every take-off (the low routes) */
        for (int k = 0; k < G.t->kicker_count; k++) {
          float x0 = G.t->kickers[k * 3], x1 = G.t->kickers[k * 3 + 1], bx = bike_get()->x;
          if (G.t->kickers[k * 3 + 2] > 0 && bx > x0 - 30 && bx < x1 && bike_get()->vx > 5) in2 = (bike_input){ .brake = 1 };
        }
    }
    if (G.state == GS_RIDE && cw_action_just_pressed(0, G.a_reset) && G.state_ticks > 10) {
      P->resets++;
      respawn();
    }
    if (G.state == GS_RIDE) lane_input(), auto_lane();
    ride_tick(in2);
    if (P->lane_t > 0 && ++P->lane_t > lane_ticks((int)(P-RD))) P->lane_t = 0;
    dbg_lanes[0] = P->lane_to;
    dbg_race_x[0] = bike_get()->x;
    dbg_race_z[0] = rider_z(0);
    dbg_race_crashes[0] = P->crashes;
    bike_pose_get(1, &ring[0][P->ring_n % RING]);
    ring[0][P->ring_n % RING].steering=rider_steering(0);
    bike_deer_visual_poses(1,deer_ring[0][P->ring_n % RING]);
    P->ring_n++;
    if (G.state == GS_CRASH && G.state_ticks >= CRASH_TICKS) {
      if (G.attract || P->ring_n - (P->crash_rec - REPLAY_BEFORE) > RING) {
        respawn();
        enter(GS_RIDE);
      } else {
        enter(GS_REPLAY); /* the sim waits while the wipeout replays */
        P->replay_t = 0;
        P->oof = false;
        game_sfx(SFX_SLOWCRASH, 1);
      }
    }
    break;
  }
  case GS_REPLAY: {
    P->replay_t++;
    bool skip = P->replay_t > 6 && (ok || mouse_clicked || cw_action_just_pressed(0, G.a_reset) || cw_action_just_pressed(0, G.a_pedal) ||
                                    cw_action_just_pressed(0, G.a_pause));
    if (!P->oof && P->replay_t * REPLAY_SPEED >= REPLAY_BEFORE) {
      P->oof = true;
      banner("OOF!", 80);
      game_sfx(SFX_THUD, 1);
    }
    if (skip || P->replay_t * REPLAY_SPEED >= REPLAY_TICKS) {
      G.replays++;
      G.replay_ticks = (int32_t)fminf(P->replay_t * REPLAY_SPEED, REPLAY_TICKS);
      P->replay_t = 0;
      P->banner_ticks = 0;
      respawn();
      enter(GS_RIDE);
      P->cam_snap = true;
    }
    break;
  }
  case GS_FINISH: {
    bike_input coast = { .brake = 1, .hold = bike_get()->speed < 0.6f }; /* stopped: feet down, no rolling back */
    bool pit=!strcmp(G.t->theme,"toybox");
    if(pit) {
      coast=(bike_input){.pedal=bike_get()->alive?1:0};
      if(bike_get()->alive&&bike_get()->x>G.t->finish_x+1)bike_finish_tumble();
    }
    if (NRID > 1) mp_tick();
    else ride_tick(coast);
    if (G.state_ticks > (pit?420:60)) {
      float W = cs.x, H = cs.y, s = H / 540.0f;
      bool retry_hit = mouse_clicked && in_rect(m, finish_action_rect(0, W, H, s));
      bool bike_hit = mouse_clicked && in_rect(m, finish_action_rect(1, W, H, s));
      bool next_hit = mouse_clicked && in_rect(m, finish_action_rect(2, W, H, s));
      if (retry_hit || cw_action_just_pressed(0, G.a_retry)) {
        start_track(G.track - 1);
        return;
      }
      if (bike_hit || cw_action_just_pressed(0, G.m_back)) {
        return_to_bikes();
        return;
      }
      if (next_hit || ok) {
        int nx = G.track < TRACK_COUNT ? G.track : 0;
        load_track(0, true, 1);
        G.select_cursor = nx;
        enter(GS_SELECT);
        return;
      }
    }
    break;
  }
  default:
    break;
  }
  if (NRID == 1) camera_tick();
  const bike_state *b = bike_get();
  static FILE *trace;
  if (!trace && getenv("BIKEMESA_TRACE")) trace = fopen(getenv("BIKEMESA_TRACE"), "w"); /* dev aid (native): a tick log */
  if (trace && (G.ticks % 6 == 0 || bike_crashed_this_tick()))
    fprintf(trace, "t=%d st=%d x=%.2f y=%.2f a=%.2f v=%.1f,%.1f gr=%d%d air=%d rot=%.2f alive=%d%s", G.ticks, G.state, b->x, b->y, b->angle, b->vx,
            b->vy, b->grounded_rear, b->grounded_front, b->air_ticks, b->air_rot, b->alive, bike_crashed_this_tick() ? " CRASH\n" : "\n");
  dbg_bike_angle=b->angle;
  dbg_hops = b->hops;
  dbg_loops = b->loops;
  G.bike_pos[0] = b->x;
  G.bike_pos[1] = b->y;
  G.bike_velocity[0] = b->vx;
  G.bike_velocity[1] = b->vy;
  int32_t ints[] = { G.state, G.track, G.ride_ticks, P->crashes, P->checkpoint, P->score, P->flips };
  G.state_hash = cw_hash32(ints, sizeof ints, G.state_hash);
  for (int i = 1; i < NRID; i++) { /* every other rider's race too */
    int32_t more[] = { RD[i].crashes, RD[i].checkpoint, RD[i].score, RD[i].place, RD[i].lane_to };
    G.state_hash = cw_hash32(more, sizeof more, G.state_hash);
  }
  G.state_hash = bike_hash(G.state_hash);
}

static void update(void *u, double dt) {
  read_device();
  dbg_quality = (int32_t)cw_quality_get();
  cw_quality_auto_measure(G.state == GS_RIDE && !G.paused); /* the preset steps down when play runs slow */
  (void)u;
  (void)dt;
  if (A.on && NRID > 1) { /* a listener per view: each sound heard from the nearest rider's camera */
    for (int v = 0; v < NRID; v++) {
      if (!cw_node_valid(RD[v].cam)) continue;
      const t3_mat4 *mm = cw_node3d_global_transform(RD[v].cam);
      t3_vec3 p = { mm->e[12], mm->e[13], mm->e[14] }, f = { -mm->e[8], -mm->e[9], -mm->e[10] }, up = { mm->e[4], mm->e[5], mm->e[6] };
      cw_audio_set_listener_at(v, p, (t3_vec3){ 0, 0, 0 }, f, up);
    }
    cw_audio_set_listener_count(NRID);
    cw_audio_update();
  } else if (A.on) {
    cw_audio_set_listener_count(1);
    cw_node cam = cw_render3d_camera(cw_scene_app_tree());
    if (cw_node_valid(cam)) {
      const t3_mat4 *mm = cw_node3d_global_transform(cam);
      t3_vec3 p = { mm->e[12], mm->e[13], mm->e[14] }, f = { -mm->e[8], -mm->e[9], -mm->e[10] }, up = { mm->e[4], mm->e[5], mm->e[6] };
      cw_audio_set_listener(p, (t3_vec3){ 0, 0, 0 }, f, up);
    }
    cw_audio_update();
  }
}

/* ── HUD (render2d over the 3D frame; render-only) ───────────────────── */


/* the outline alpha: the 12 offset stamps these outlines started as
 * overlapped about twice over each spot, so they read denser than one */
static float line_alpha(float a) { return 1 - (1 - a) * (1 - a); }
/* text with an outline of `radius` px in `line`: one layout, one draw */
static void outlined(cw_font f, const char *s, float x, float y, float size, cw_color c, cw_color line, float radius,
                     cw_text_align align, float wrap) {
  line.a = line_alpha(line.a);
  cw_text_style st = { .size = size, .color = c, .align = align, .wrap_width = wrap, .outline_color = line, .outline_width = radius };
  cw_r2d_text(f, s, cw_v2(x, y), &st);
}
static void text(const char *s, float x, float y, float size, cw_color c, cw_text_align align, float wrap) {
  cw_font f = size < 20 ? font_ui_bold : font_ui;
  outlined(f, s, x, y, size, c, rgba(0.05f, 0.04f, 0.06f, 0.85f * c.a), size * 0.08f + 0.6f, align, wrap);
}
static void num(const char *s, float x, float y, float size, cw_color c, cw_text_align align, float wrap) {
  outlined(font_num, s, x, y, size, c, rgba(0.05f, 0.03f, 0.04f, 0.9f * c.a), size * 0.07f + 0.6f, align, wrap);
}
/* display text: an outline and a soft shadow below */
static void title_text(const char *s, float x, float y, float size, cw_color c, cw_text_align align, float wrap) {
  cw_text_style st = { .size = size, .color = c, .align = align, .wrap_width = wrap,
                       .outline_width = size * 0.055f, .outline_color = rgba(0.08f, 0.04f, 0.06f, c.a),
                       .shadow_color = rgba(0, 0, 0, line_alpha(0.45f * c.a)), .shadow_offset = cw_v2(0, size * 0.06f),
                       .shadow_spread = size * 0.09f };
  cw_r2d_text(font_title, s, cw_v2(x, y), &st);
}

static void round_rect(cw_rect r, float rad, cw_color c) { cw_r2d_round_rect(r, rad, 8, c); }
static void panel(cw_rect r, float alpha) {
  float rad = fminf(r.h * 0.2f, 16);
  round_rect(cw_rect_make(r.x + 3, r.y + 6, r.w, r.h), rad, rgba(0, 0, 0, 0.3f * alpha));
  round_rect(cw_rect_make(r.x - 3, r.y - 3, r.w + 6, r.h + 6), rad + 3, rgba(1, 0.5f, 0.12f, 0.95f * alpha));
  round_rect(r, rad, rgba(0.07f, 0.07f, 0.1f, 0.88f * alpha));
}
static void chip(const char *s, float cx, float y, float size, float alpha) {
  cw_text_style st = { .size = size };
  cw_text_metrics mm = cw_font_measure(font_ui_bold, s, &st);
  float padx = size * 0.8f, pady = size * 0.32f;
  round_rect(cw_rect_make(cx - mm.width * 0.5f - padx, y - pady, mm.width + 2 * padx, mm.height + 2 * pady), size * 0.7f,
             rgba(0.04f, 0.04f, 0.06f, 0.55f * alpha));
}

/* text with button prompts in it ({pedal}, {m_ok}: cartwheel/prompt.h), for
 * `player`'s device, placed as text() places it (x the box's left; centred or
 * right-aligned within wrap) */
static cw_vec2 ptext(const char *s, int player, float x, float y, float size, cw_color c, cw_text_align align, float wrap) {
  float px = align == CW_ALIGN_CENTER ? x + wrap * 0.5f : align == CW_ALIGN_RIGHT ? x + wrap : x;
  return cw_prompt_text(size < 20 ? font_ui_bold : font_ui, s, player, cw_v2(px, y), size, c, align);
}
/* a dark chip behind a centred prompt line */
static void pchip(const char *s, int player, float cx, float y, float size, float alpha) {
  cw_vec2 m = cw_prompt_text_size(size < 20 ? font_ui_bold : font_ui, s, player, size);
  float padx = size * 0.8f, pady = size * 0.32f;
  round_rect(cw_rect_make(cx - m.x * 0.5f - padx, y - pady, m.x + 2 * padx, m.y + 2 * pady), size * 0.7f,
             rgba(0.04f, 0.04f, 0.06f, 0.55f * alpha));
}

static cw_font ui_font(float size) { return size < 20 ? font_ui_bold : font_ui; }
/* a line's size as drawn (the player's text size included), wrapped at wrap when wrap > 0 */
static cw_vec2 text_box(const char *s, float size, float wrap) {
  cw_text_metrics m = cw_font_measure(ui_font(size), s, &(cw_text_style){ .size = size, .wrap_width = wrap });
  return cw_v2(m.width, m.height);
}
static float line_h(float size) { return text_box("Ag", size, 0).y; }
static float title_h(const char *s, float size) { return cw_font_measure(font_title, s, &(cw_text_style){ .size = size }).height; }
static float num_h(const char *s, float size) { return cw_font_measure(font_num, s, &(cw_text_style){ .size = size }).height; }
/* a prompt line broken at its gaps (two spaces or more) into as many centred
 * lines as it needs to fit [x, x + wrap]; returns its height (its widest line in *wout) */
static float pblock(const char *s, int player, float x, float y, float size, cw_color c, float wrap, bool draw, float *wout) {
  char line[256] = "", cand[256];
  float h = 0, widest = 0, gap = size * 0.15f;
  int gap_n = 0; /* the gap before this piece, kept when the line holds both */
  for (const char *p = s; *p;) {
    const char *g = strstr(p, "  ");
    size_t n = g ? (size_t)(g - p) : strlen(p);
    snprintf(cand, sizeof cand, "%s%.*s%.*s", line, line[0] ? gap_n : 0, "                ", (int)n, p);
    if (line[0] && cw_prompt_text_size(ui_font(size), cand, player, size).x > wrap) {
      cw_vec2 m = cw_prompt_text_size(ui_font(size), line, player, size);
      widest = fmaxf(widest, m.x);
      if (draw) ptext(line, player, x, y + h, size, c, CW_ALIGN_CENTER, wrap);
      h += m.y + gap;
      snprintf(line, sizeof line, "%.*s", (int)n, p);
    } else
      memcpy(line, cand, sizeof line);
    p += n;
    for (gap_n = 0; *p == ' '; p++) gap_n += gap_n < 16;
  }
  if (line[0]) {
    cw_vec2 m = cw_prompt_text_size(ui_font(size), line, player, size);
    widest = fmaxf(widest, m.x);
    if (draw) ptext(line, player, x, y + h, size, c, CW_ALIGN_CENTER, wrap);
    h += m.y;
  }
  if (wout) *wout = widest;
  return h;
}
/* a centred prompt block on its dark chip */
static float pblock_chip(const char *s, int player, float x, float y, float size, cw_color c, float wrap, float alpha) {
  float w, h = pblock(s, player, x, y, size, c, wrap, false, &w);
  if (!*s) return 0;
  float padx = size * 0.8f, pady = size * 0.32f, cx = x + wrap * 0.5f;
  round_rect(cw_rect_make(cx - w * 0.5f - padx, y - pady, w + 2 * padx, h + 2 * pady), size * 0.7f, rgba(0.04f, 0.04f, 0.06f, 0.55f * alpha));
  pblock(s, player, x, y, size, c, wrap, true, NULL);
  return h;
}

static void fmt_time(char *out, size_t n, int ticks) {
  int cs = ticks * 100 / TICK_HZ;
  snprintf(out, n, "%d:%02d.%02d", cs / 6000, cs / 100 % 60, cs % 100);
}

/* P1's prompt line for the screen. A pad (and the keyboard, which the host
 * maps to pad 0) shows its glyphs; the mouse and touch say what to click or
 * tap. */
static const char *prompt(void) {
  bool glyphs = shows_glyphs(0), touch = on_touch();
  if (G.state == GS_TITLE) return glyphs ? "press {m_ok} to ride" : touch ? "tap to ride" : "click to ride";
  if (G.state == GS_CHARACTER)
    return glyphs ? "{m_left|m_right} choose   {m_ok} select   {m_back} back" : touch ? "tap the arrows, then select" : "click the arrows, then select";
  if (G.state == GS_SELECT)
    return glyphs ? "{m_left|m_right|m_up|m_down} choose   {m_ok} ride   {m_back} change bike"
         : touch  ? "tap a track or change bike"
                  : "click a track or change bike";
  if ((G.state == GS_RIDE || G.state == GS_COUNT) && !G.paused) {
    if (touch) return "";
    return "{pedal} pedal  {brake} brake  {lean_back|lean_fwd} lean  {hop} hop  {pose} + a direction: pose  {reset} checkpoint";
  }
  return "";
}

/* the controls for the device in use, two lines on a panel (each wraps if it
 * must); returns the card's height, drawn when draw */
static float controls_card(float x, float y, float w, float s, bool draw) {
  const char *a, *b;
  if (on_touch()) {
    a = "left thumb: drag left / right to lean, up / down to change lane";
    b = "right thumb: PEDAL   BRAKE (stopped: back-pedal)   HOP   hold a pose";
  } else {
    a = "{pedal} pedal   {brake} brake / back-pedal   {hop} hop   {lean_back|lean_fwd} lean, flip   {dir_up|dir_down} lane";
    b = "hold {pose} + a direction, or {pose_hands} {pose_feet} or both: the poses   {reset} checkpoint";
  }
  float ha = pblock(a, 0, 0, 0, 16 * s, rgba(1, 1, 1, 1), w - 20 * s, false, NULL);
  float hb = pblock(b, 0, 0, 0, 16 * s, rgba(1, 1, 1, 1), w - 20 * s, false, NULL);
  float h = 8 * s + ha + 3 * s + hb + 7 * s;
  if (!draw) return h;
  round_rect(cw_rect_make(x, y, w, h), 12 * s, rgba(0.05f, 0.05f, 0.08f, 0.72f));
  pblock(a, 0, x + 10 * s, y + 8 * s, 16 * s, rgba(1, 1, 1, 0.95f), w - 20 * s, true, NULL);
  pblock(b, 0, x + 10 * s, y + 8 * s + ha + 3 * s, 16 * s, rgba(1, 0.85f, 0.6f, 0.95f), w - 20 * s, true, NULL);
  return h;
}

/* each rider's colour (as their bike's paint) */
static cw_color rider_col(int i, float a) {
  static const float C[MAX_RIDERS][3] = { { 0.35f, 0.9f, 0.45f }, { 1, 0.35f, 0.3f }, { 0.4f, 0.65f, 1 }, { 1, 0.85f, 0.25f } };
  return rgba(C[i][0], C[i][1], C[i][2], a);
}
/* the player select: a tag per connected pad that has not joined, how to
 * join, stacked down from (x, y) */
static void draw_joins(float x, float y, float s) {
  float W = cw_r2d_canvas_size().x;
  for (int p = 1; p < MAX_RIDERS; p++) {
    int pad = cw_input_player_pad(p);
    if (pad < 0 || !cw_input_raw()->pads[pad].connected || G.slot[p] != SLOT_OUT || players_set) continue;
    char b[40];
    snprintf(b, sizeof b, "P%d: {m_ok} to join", p + 1);
    cw_vec2 m = cw_prompt_text_size(ui_font(16 * s), b, p, 16 * s);
    float w = fmaxf(186 * s, m.x + 20 * s), h = fmaxf(28 * s, m.y + 8 * s), tx = fminf(x, W - 8 * s - w);
    round_rect(cw_rect_make(tx, y, w, h), 8 * s, rgba(0.05f, 0.05f, 0.08f, 0.75f));
    ptext(b, p, tx, y + (h - m.y) * 0.5f, 16 * s, rider_col(p, 1), CW_ALIGN_CENTER, w);
    y += h + 6 * s;
  }
}

static void draw_title(float W, float H, float s) {
  float bob = 4 * s * cw_sin(G.ticks * 0.05f);
  cw_text_style ts = { .size = 112 * s, .color = rgba(1, 0.62f, 0.15f, 1), .align = CW_ALIGN_CENTER, .wrap_width = W, .fixed_size = true, /* the logo: art */
                       .outline_width = 112 * s * 0.055f, .outline_color = rgba(0.08f, 0.04f, 0.06f, 1),
                       .shadow_color = rgba(0, 0, 0, line_alpha(0.45f)), .shadow_offset = cw_v2(0, 112 * s * 0.06f), .shadow_spread = 112 * s * 0.09f };
  cw_r2d_text(font_title, GAME_TITLE, cw_v2(0, H * 0.12f + bob), &ts);
  text("ride hard. land clean. fly further.", 16 * s, H * 0.12f + 128 * s, 22 * s, rgba(1, 0.95f, 0.88f, 0.95f), CW_ALIGN_CENTER, W - 32 * s);
  float pulse = 0.65f + 0.35f * cw_sin(G.ticks * 0.08f);
  /* from the bottom up: the controls card, then the prompt above it */
  float cw = fminf(W - 24 * s, 680 * s), ch = controls_card(0, 0, cw, s, false), cy = fminf(H * 0.885f, H - 6 * s - ch);
  const char *p = prompt();
  float ph = pblock(p, 0, 0, 0, 24 * s, rgba(1, 1, 1, 1), W - 64 * s, false, NULL);
  pblock_chip(p, 0, 32 * s, fminf(H * 0.82f, cy - 16 * s - ph), 24 * s, rgba(1, 1, 1, pulse), W - 64 * s, pulse);
  controls_card(W * 0.5f - cw * 0.5f, cy, cw, s, true);
}

static void draw_color_swatches(int selected,float x,float y,float width,float scale) {
  for(int i=0;i<BIKE_COLOR_COUNT;i++) {
    cw_rect r=color_swatch_rect(i,x,y,width,scale);
    bool on=i==selected;
    if(on)round_rect(cw_rect_make(r.x-5*scale,r.y-5*scale,r.w+10*scale,r.h+10*scale),5*scale,rgba(1,.78f,.16f,1));
    round_rect(cw_rect_make(r.x-2*scale,r.y-2*scale,r.w+4*scale,r.h+4*scale),3*scale,rgba(.12f,.13f,.15f,1));
    cw_r2d_rect(r,rgba(BIKE_PAINT[i][0],BIKE_PAINT[i][1],BIKE_PAINT[i][2],1));
    if(on)text("v",r.x,r.y-24*scale,18*scale,rgba(1,1,1,1),CW_ALIGN_CENTER,r.w);
  }
}

static void draw_carousel(float W, float H, float s) {
  bool rider = G.slot[0] == SLOT_RIDER;
  bool paint = G.slot[0] == SLOT_COLOR;
  const char *name = paint ? COLOR_NAMES[G.color[0]] : BIKE_NAMES[G.bike[0]];
  title_text(rider ? "CHOOSE YOUR RIDER" : paint ? "PICK COLOR" : "CHOOSE YOUR BIKE", 0, H * 0.055f, 44 * s,
             rgba(1, 0.67f, 0.22f, 1), CW_ALIGN_CENTER, W);
  if(paint)draw_color_swatches(G.color[0],0,H*.055f+58*s,W,s);
  const char *p = prompt();
  float ph = pblock(p, 0, 0, 0, 18 * s, rgba(1, 1, 1, 1), W - 48 * s, false, NULL), py = H - 8 * s - ph;
  if (!rider) { /* a rider slot shows the rider alone, no label */
    chip(name, W * 0.18f, H * 0.26f, 28 * s, 1);
    text(name, W * 0.02f, H * 0.26f, 28 * s, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, W * 0.32f);
  }
  cw_rect confirm = confirm_rect(W, H);
  round_rect(confirm, 14 * s, rgba(1, 0.5f, 0.12f, 0.95f));
  text("SELECT", confirm.x, confirm.y + (confirm.h - line_h(24 * s)) * 0.5f, 24 * s, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, confirm.w);
  for (int i = 0; i < 2; i++) {
    cw_rect r = choice_rect(i, W, H);
    round_rect(r, 13 * s, rgba(0.07f, 0.075f, 0.1f, 0.88f));
    text(i ? "NEXT  >" : "<  PREVIOUS", r.x, r.y + (r.h - line_h(22 * s)) * 0.5f, 22 * s,
         rgba(1, 0.8f, 0.43f, 1), CW_ALIGN_CENTER, r.w);
  }
  pblock_chip(p, 0, 24 * s, py, 18 * s, rgba(1, 1, 1, 1), W - 48 * s, 1);
  draw_joins(W - 200 * s, 14 * s, s);
}

/* the player select with more than one player: in each player's view their
 * rider turning, what they are choosing and how far they are */
static void draw_player_views(float W, float H, float s) {
  const cw_view *views;
  int nv = cw_pipeline_views(cw_pipeline_of(cw_scene_app_tree()), &views);
  float k = s * (NRID == 2 ? 0.8f : 0.66f);
  for (int v = 0; v < nv && v < NRID; v++) {
    cw_rect r = cw_rect_make(views[v].x * W, views[v].y * H, views[v].w * W, views[v].h * H);
    int st = G.slot[v];
    char b[48];
    snprintf(b, sizeof b, "P%d", v + 1);
    title_text(b, r.x + 14 * k, r.y + 10 * k, 40 * k, rider_col(v, 1), CW_ALIGN_LEFT, 0);
    const char *head = st == SLOT_RIDER ? "CHOOSE YOUR RIDER" : st == SLOT_BIKE ? "CHOOSE YOUR BIKE" : st == SLOT_COLOR ? "PICK COLOR" : "READY!";
    title_text(head, r.x, r.y + 14 * k, 30 * k, st == SLOT_READY ? rgba(0.45f, 1, 0.5f, 1) : rgba(1, 0.67f, 0.22f, 1), CW_ALIGN_CENTER, r.w);
    if(st==SLOT_COLOR)draw_color_swatches(G.color[v],r.x,r.y+64*k,r.w,k);
    const char *name = st == SLOT_COLOR ? COLOR_NAMES[G.color[v]] : BIKE_NAMES[G.bike[v]];
    if (st == SLOT_READY) snprintf(b, sizeof b, "%s %s", COLOR_NAMES[G.color[v]], BIKE_NAMES[G.bike[v]]);
    else snprintf(b, sizeof b, "<   %s   >", name);
    if (st != SLOT_RIDER) { /* a rider slot shows the rider alone, no label */
      chip(b, r.x + r.w * 0.5f, r.y + r.h - 76 * k, 24 * k, 1);
      text(b, r.x, r.y + r.h - 76 * k, 24 * k, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, r.w);
    }
    const char *hint = st == SLOT_READY ? (v == 0 && !sw_idle_wait && idle_seats() ? "{m_ok} start now   {m_back} change" : "{m_back} change") : v == 0 ? "{m_ok} select   {m_back} back" : st == SLOT_RIDER ? "{m_ok} select   {m_back} leave" : "{m_ok} select   {m_back} back";
    if (v == 0 && on_touch()) hint = ""; /* a phone plays alone: this screen is for pads */
    ptext(hint, v, r.x, r.y + r.h - 36 * k, fmaxf(18 * k, 16 * s), rgba(1, 0.85f, 0.6f, 0.95f), CW_ALIGN_CENTER, r.w);
  }
  if (NRID == 3) { /* the free quadrant */
    cw_rect q = cw_rect_make(W * 0.5f, 0, W * 0.5f, H * 0.5f);
    cw_r2d_rect(q, rgba(0.04f, 0.04f, 0.06f, 1));
    title_text("CHOOSE YOUR RIDERS", q.x, q.y + 30 * s, 30 * s, rgba(1, 0.62f, 0.15f, 1), CW_ALIGN_CENTER, q.w);
    text("everyone ready: P1 picks the track", q.x, q.y + 80 * s, 17 * s, rgba(1, 1, 1, 0.85f), CW_ALIGN_CENTER, q.w);
    draw_joins(q.x + q.w * 0.5f - 93 * s, q.y + 130 * s, s);
  } else if (NRID == 2) draw_joins(W - 200 * s, H * 0.5f + 14 * s, s);
}

static void medal_dot(float x, float y, float r, int medal, float a) {
  static const float C[4][3] = { { 0.3f, 0.3f, 0.32f }, { 0.8f, 0.5f, 0.25f }, { 0.78f, 0.8f, 0.85f }, { 1, 0.8f, 0.2f } };
  cw_r2d_arc(cw_v2(x, y), 0, r, 0, 6.2831853f, 24, rgba(0.05f, 0.03f, 0.02f, 0.7f * a));
  cw_r2d_arc(cw_v2(x, y), 0, r * 0.8f, 0, 6.2831853f, 24, rgba(C[medal][0], C[medal][1], C[medal][2], a));
}

static void star(float x, float y, float r, bool on, float a) {
  cw_vec2 p[10];
  for (int i = 0; i < 10; i++) {
    float ang = -1.5707963f + i * 0.6283185f, rr = i & 1 ? r * 0.45f : r;
    p[i] = cw_v2(x + rr * cw_cos(ang), y + rr * cw_sin(ang));
  }
  cw_r2d_fan(cw_v2(x, y), p, 10, true, on ? rgba(1, 0.82f, 0.2f, a) : rgba(0.25f, 0.25f, 0.3f, 0.8f * a));
}
static void padlock(float x, float y, float sz, float a) {
  cw_vec2 arc[13];
  for (int i = 0; i <= 12; i++) {
    float ang = 3.1415927f * i / 12;
    arc[i] = cw_v2(x + sz * 0.3f * cw_cos(ang), y - sz * 0.15f - sz * 0.32f * cw_sin(ang));
  }
  cw_r2d_polyline(arc, 13, sz * 0.12f, false, rgba(0.85f, 0.85f, 0.9f, a));
  round_rect(cw_rect_make(x - sz * 0.45f, y - sz * 0.18f, sz * 0.9f, sz * 0.7f), sz * 0.12f, rgba(0.85f, 0.85f, 0.9f, a));
  round_rect(cw_rect_make(x - sz * 0.06f, y + sz * 0.02f, sz * 0.12f, sz * 0.26f), sz * 0.05f, rgba(0.2f, 0.2f, 0.25f, a));
}

static cw_rect change_bike_rect(float W, float H, float s) {
  (void)W;
  cw_vec2 m = text_box("CHANGE BIKE", 19 * s, 0);
  float w = fmaxf(180 * s, m.x + 24 * s), h = fmaxf(38 * s, m.y + 12 * s);
  return cw_rect_make(20 * s, H - 10 * s - h, w, h);
}

static void draw_select(float W, float H, float s) {
  for (int p = 0; p < G.players && G.players > 1; p++) { /* who is racing */
    char b[8];
    snprintf(b, sizeof b, "P%d", p + 1);
    float cw = fmaxf(50 * s, cw_font_measure(font_title, "P4", &(cw_text_style){ .size = 22 * s }).width + 12 * s);
    float chh = fmaxf(30 * s, title_h("P4", 22 * s) + 4 * s);
    float x = W - (G.players - p) * (cw + 8 * s) - 8 * s;
    round_rect(cw_rect_make(x, 14 * s, cw, chh), 8 * s, rider_col(p, 0.9f));
    title_text(b, x, 14 * s + (chh - title_h(b, 22 * s)) * 0.5f, 22 * s, rgba(0.05f, 0.05f, 0.06f, 1), CW_ALIGN_CENTER, cw);
  }
  title_text("PICK A TRACK", 0, H * 0.06f, 42 * s, rgba(1, 0.62f, 0.15f, 1), CW_ALIGN_CENTER, W);
  bool compact = tiles_compact(s);
  for (int i = 0; i < TRACK_COUNT; i++) {
    cw_rect r = tile_rect(i, W, H);
    if (i == G.bump_tile && G.bump_ticks > 0) r.x += 6 * s * cw_sin(G.bump_ticks * 1.6f) * G.bump_ticks / 24.0f;
    bool open = track_open(i), on = i == G.select_cursor;
    if (on) {
      /* Constant bright core: the pulse never makes keyboard focus disappear. */
      round_rect(cw_rect_make(r.x-12*s,r.y-12*s,r.w+24*s,r.h+24*s),23*s,rgba(1,.65f,.08f,.28f+.08f*cw_sin(G.ticks*.06f)));
      round_rect(cw_rect_make(r.x-8*s,r.y-8*s,r.w+16*s,r.h+16*s),19*s,rgba(1,.85f,.18f,1));
      round_rect(cw_rect_make(r.x-3*s,r.y-3*s,r.w+6*s,r.h+6*s),14*s,rgba(1,1,.88f,1));
    }
    panel(r, open ? 1 : 0.6f);
    char b[48];
    snprintf(b, sizeof b, "%d", i + 1);
    num(b, r.x + 10 * s, r.y + 4 * s, 28 * s, open ? rgba(1, 0.65f, 0.2f, 1) : rgba(0.5f, 0.5f, 0.5f, 1), CW_ALIGN_LEFT, 0);
    if (!compact) text(TRACKS[i].name, r.x + 10 * s, r.y + fmaxf(38 * s, 4 * s + 0.85f * tile_num_h(s)), 15 * s, open ? rgba(1, 1, 1, 1) : rgba(0.6f, 0.6f, 0.6f, 1),
                       CW_ALIGN_LEFT, r.w - 20 * s);
    if (!open) padlock(r.x + r.w - 26 * s, r.y + 22 * s, 28 * s, 1);
    else {
      for (int k = 0; k < 3; k++) star(r.x + r.w - 70 * s + k * 22 * s, r.y + 18 * s, 9 * s, SAVE.tr[i].stars > k, 1);
      if (SAVE.tr[i].best_ticks) {
        float ty = r.y + r.h - fmaxf(24 * s, line_h(15 * s) + 4 * s);
        fmt_time(b, sizeof b, SAVE.tr[i].best_ticks);
        if (!compact) text(b, r.x + 10 * s, ty, 15 * s, rgba(0.85f, 0.95f, 1, 1), CW_ALIGN_LEFT, 0);
        medal_dot(r.x + r.w - 22 * s, compact ? r.y + r.h - 12 * s : r.y + r.h - 16 * s, compact ? 7 * s : 10 * s, SAVE.tr[i].medal, 1);
      } else if (!compact) text("new", r.x + 10 * s, r.y + r.h - fmaxf(24 * s, line_h(14 * s) + 4 * s), 14 * s, rgba(0.7f, 1, 0.7f, 1), CW_ALIGN_LEFT, 0);
    }
  }
  const char *p = prompt();
  cw_rect bikes = change_bike_rect(W, H, s);
  if (!compact) {
    float ph = pblock(p, 0, 0, 0, 20 * s, rgba(1, 1, 1, 1), W - 32 * s, false, NULL);
    pblock_chip(p, 0, 16 * s, fminf(H * 0.88f, bikes.y - 8 * s - ph), 20 * s, rgba(1, 1, 1, 1), W - 32 * s, 1);
  } else {
    /* the prompt beside the button, the chosen track's name and time above them */
    float px = bikes.x + bikes.w + 20 * s, pw = W - 16 * s - px;
    float ph = pblock(p, 0, 0, 0, 20 * s, rgba(1, 1, 1, 1), pw, false, NULL), py = bikes.y + bikes.h - ph - 4 * s;
    pblock_chip(p, 0, px, py, 20 * s, rgba(1, 1, 1, 1), pw, 1);
    int c = G.select_cursor;
    char d[96], t[32] = "";
    if (track_open(c) && SAVE.tr[c].best_ticks) fmt_time(t, sizeof t, SAVE.tr[c].best_ticks);
    snprintf(d, sizeof d, "%d  %s%s%s%s", c + 1, TRACKS[c].name, track_open(c) ? "" : "  (locked)", *t ? "   best " : "", t);
    float dh = text_box(d, 20 * s, W - 32 * s).y, dy = fminf(py, bikes.y) - 12 * s - dh;
    cw_rect last = tile_rect(TRACK_COUNT - 1, W, H);
    dy = fmaxf(dy, last.y + last.h + 14 * s);
    chip(d, W * 0.5f, dy, 20 * s, 1);
    text(d, 16 * s, dy, 20 * s, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, W - 32 * s);
  }
  round_rect(bikes, 10 * s, rgba(0.15f, 0.19f, 0.24f, 0.94f));
  text("CHANGE BIKE", bikes.x, bikes.y + (bikes.h - line_h(19 * s)) * 0.5f, 19 * s, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, bikes.w);
}

static bool project(t3_vec3 p, float W, float H, cw_vec2 *out) {
  cw_node cam = NRID > 1 ? P->cam : cw_render3d_camera(cw_scene_app_tree());
  if (!cw_node_valid(cam)) return false;
  t3_camera *c = (t3_camera *)cw_node3d_object(cam);
  if (!c) return false;
  t3_vec3 v = t3_vec3_apply_mat4(p, &c->matrix_world_inverse);
  if (v.z > -0.1f) return false;
  t3_vec3 n = t3_vec3_apply_mat4(v, &c->projection_matrix);
  *out = cw_v2((n.x * 0.5f + 0.5f) * W, (0.5f - n.y * 0.5f) * H);
  return true;
}

/* a filled arrow (dir 0 right, 1 left, 2 up, 3 down) centred at (x, y) */
static void arrow(float x, float y, float r, int dir, cw_color c) {
  static const float D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, -1 }, { 0, 1 } };
  float dx = D[dir][0], dy = D[dir][1], px = -dy, py = dx;
  cw_vec2 t[3] = { cw_v2(x + dx * r, y + dy * r), cw_v2(x - dx * r * 0.6f + px * r * 0.85f, y - dy * r * 0.6f + py * r * 0.85f),
                   cw_v2(x - dx * r * 0.6f - px * r * 0.85f, y - dy * r * 0.6f - py * r * 0.85f) };
  cw_r2d_polygon(t, 3, c);
}

/* a touch control's name: part of the control and sized to it (over the body floor), so it keeps its size */
static void touch_label(const char *s, float x, float y, float size, cw_color c, float wrap) {
  cw_text_style st = { .size = size, .color = c, .align = CW_ALIGN_CENTER, .wrap_width = wrap, .fixed_size = true,
                       .outline_color = rgba(0.05f, 0.04f, 0.06f, line_alpha(0.85f * c.a)), .outline_width = size * 0.08f + 0.6f };
  cw_r2d_text(ui_font(size), s, cw_v2(x, y), &st);
}
static void draw_touch(float W, float H, float s) {
  if (!on_touch() || !cw_touch_controls_on()) return; /* in a cart the host draws the on-screen pad */
  int ww, wh;
  cw_window_size(&ww, &wh);
  float kx = W / (float)ww, ky = H / (float)wh, k = (float)wh / 540.0f;
  touch_btn B[12];
  int n = touch_table((float)ww, (float)wh, B);
  { /* the lean stick: a ring where the thumb landed (a resting ring bottom left), the knob where it is */
    bool on = cw_touch_control_active(TOUCH_STICK);
    cw_vec2 c = cw_touch_stick_center(TOUCH_STICK), v = cw_touch_stick_value(TOUCH_STICK); /* the engine keeps the ring at its home */
    float R = 60 * k;
    cw_vec2 ring[32];
    for (int j = 0; j < 32; j++) ring[j] = cw_v2((c.x + R * cw_cos(j * 0.19635f)) * kx, (c.y + R * cw_sin(j * 0.19635f)) * ky);
    cw_r2d_polygon(ring, 32, rgba(0.3f, 0.65f, 1, on ? 0.22f : 0.12f));
    for (int j = 0; j < 32; j++) /* the dead zone */
      ring[j] = cw_v2((c.x + R * 0.18f * cw_cos(j * 0.19635f)) * kx, (c.y + R * 0.18f * cw_sin(j * 0.19635f)) * ky);
    cw_r2d_polygon(ring, 32, rgba(1, 1, 1, on ? 0.12f : 0.06f));
    for (int j = 0; j < 32; j++)
      ring[j] = cw_v2((c.x + v.x * R + R * 0.45f * cw_cos(j * 0.19635f)) * kx, (c.y + v.y * R + R * 0.45f * cw_sin(j * 0.19635f)) * ky);
    cw_r2d_polygon(ring, 32, rgba(0.3f, 0.65f, 1, on ? 0.75f : 0.4f));
    arrow((c.x - R * 0.7f) * kx, c.y * ky, R * 0.2f * kx, 1, rgba(1, 1, 1, 0.7f));
    arrow((c.x + R * 0.7f) * kx, c.y * ky, R * 0.2f * kx, 0, rgba(1, 1, 1, 0.7f));
    arrow(c.x * kx, (c.y - R * 0.7f) * ky, R * 0.14f * kx, 2, rgba(1, 1, 1, 0.5f)); /* up / down: lanes */
    arrow(c.x * kx, (c.y + R * 0.7f) * ky, R * 0.14f * kx, 3, rgba(1, 1, 1, 0.5f));
    if (!on) touch_label("LEAN", (c.x - R) * kx, (c.y + R + 6 * k) * ky, 16 * s, rgba(1, 1, 1, 0.75f), 2 * R * kx);
  }
  for (int i = 0; i < n; i++) {
    bool on = cw_touch_control_active(*B[i].id);
    float shrink = on ? 0.06f : 0; /* pressed: it sinks a little and lights up */
    cw_rect r = cw_rect_make((B[i].x + B[i].w * shrink * 0.5f) * kx, (B[i].y + B[i].h * shrink * 0.5f) * ky, B[i].w * (1 - shrink) * kx,
                             B[i].h * (1 - shrink) * ky);
    cw_color c = B[i].c;
    round_rect(r, fminf(r.w, r.h) * 0.3f, rgba(c.r * 0.25f, c.g * 0.25f, c.b * 0.25f, on ? 0.8f : 0.45f));
    round_rect(cw_rect_make(r.x + 3 * s, r.y + 3 * s, r.w - 6 * s, r.h - 6 * s), fminf(r.w, r.h) * 0.27f,
               rgba(c.r, c.g, c.b, on ? 0.65f : 0.18f));
    if (B[i].dir >= 0) {
      arrow(r.x + r.w * 0.5f, r.y + r.h * 0.42f, fminf(r.w, r.h) * 0.22f, B[i].dir, rgba(1, 1, 1, on ? 1 : 0.85f));
      touch_label(B[i].label, r.x, r.y + r.h - 34 * s, 16 * s, rgba(1, 1, 1, on ? 1 : 0.8f), r.w);
    } else touch_label(B[i].label, r.x, r.y + r.h * 0.5f - (B[i].dir == -2 ? 8 : 10) * s, (B[i].dir == -2 ? 14 : 18) * s, rgba(1, 1, 1, on ? 1 : 0.85f), r.w);
  }
}

/* a race view's tag: the rider's number and place, bottom left */
static void draw_race_tag(float W, float H, float s) {
  int i = (int)(P - RD), order[MAX_RIDERS], pos = 0;
  race_order(order);
  for (int k = 0; k < NRID; k++)
    if (order[k] == i) pos = k + 1;
  char b[64];
  round_rect(cw_rect_make(14 * s, H - 70 * s, 150 * s, 56 * s), 12 * s, rgba(0.05f, 0.05f, 0.08f, 0.7f));
  snprintf(b, sizeof b, "P%d", i + 1);
  title_text(b, 24 * s, H - 64 * s, 30 * s, rider_col(i, 1), CW_ALIGN_LEFT, 0);
  title_text(P->place ? ordinal(P->place) : ordinal(pos), 78 * s, H - 64 * s, 30 * s, rgba(1, 1, 1, 1), CW_ALIGN_LEFT, 0);
  if (P->finished && G.state == GS_RIDE) {
    char t[32];
    fmt_time(t, sizeof t, P->finish_ticks);
    snprintf(b, sizeof b, "HOME %s  %s", ordinal(P->place), t);
    chip(b, W * 0.5f, H * 0.42f, 22 * s, 1);
    text(b, 0, H * 0.42f, 22 * s, rgba(1, 0.9f, 0.5f, 1), CW_ALIGN_CENTER, W);
  }
}
/* the results: place, rider, time home (or not home), score, wipeouts; the
 * panel sized from its rows, centred from y; returns its bottom */
static float draw_results(float W, float y0, float s, float a) {
  int order[MAX_RIDERS];
  race_order(order);
  float fs = 26 * s, row = fmaxf(46 * s, title_h("1ST", fs) + 10 * s), top = fmaxf(70 * s, 16 * s + title_h("RESULTS", 40 * s));
  char nums[MAX_RIDERS][64];
  float place_w = cw_font_measure(font_title, "4TH", &(cw_text_style){ .size = fs }).width;
  float p_w = cw_font_measure(font_title, "P4", &(cw_text_style){ .size = fs }).width, nw = 0;
  for (int k = 0; k < NRID; k++) {
    const rider_t *q = &RD[order[k]];
    char t[32];
    if (q->finished) fmt_time(t, sizeof t, q->finish_ticks);
    else snprintf(t, sizeof t, "--");
    snprintf(nums[k], sizeof nums[k], "%s   %d   %dx", t, q->score, q->crashes);
    nw = fmaxf(nw, cw_font_measure(font_num, nums[k], &(cw_text_style){ .size = fs * 0.9f }).width);
  }
  float w = fminf(W - 16 * s, fmaxf(500 * s, 20 * s + place_w + 24 * s + p_w + 30 * s + nw + 20 * s));
  float lab = line_h(14 * s), h = top + NRID * row + lab + 14 * s;
  cw_rect r = cw_rect_make(W * 0.5f - w * 0.5f, y0, w, h);
  panel(r, a);
  title_text("RESULTS", r.x, r.y + 10 * s, 40 * s, rgba(1, 0.65f, 0.2f, a), CW_ALIGN_CENTER, r.w);
  float y = r.y + top, px = r.x + fmaxf(r.w * 0.24f, 20 * s + place_w + 24 * s);
  for (int k = 0; k < NRID; k++) {
    int i = order[k];
    const rider_t *q = &RD[i];
    char b[16];
    title_text(ordinal(q->place ? q->place : k + 1), r.x + 20 * s, y, fs, rgba(1, 1, 1, a), CW_ALIGN_LEFT, 0);
    snprintf(b, sizeof b, "P%d", i + 1);
    title_text(b, px, y, fs, rider_col(i, a), CW_ALIGN_LEFT, 0);
    num(nums[k], r.x, y + 2 * s, fs * 0.9f, rgba(1, 0.9f, 0.7f, a), CW_ALIGN_RIGHT, r.w - 20 * s);
    y += row;
  }
  text("time   score   wipeouts", r.x, y, 14 * s, rgba(1, 1, 1, 0.6f * a), CW_ALIGN_RIGHT, r.w - 20 * s);
  return r.y + r.h;
}

/* ── the mini map: the course's line seen side on, the riders on it ──── */
#define MM_N 192
static float mm_y[MM_N];   /* the ground's height at each sample (NAN: none there, a gap) */
static float mm_x0, mm_x1, mm_lo, mm_hi;
static void minimap_build(void) {
  mm_x0 = 0;
  mm_x1 = G.t->finish_x + 6;
  mm_lo = 1e9f, mm_hi = -1e9f;
  for (int i = 0; i < MM_N; i++) {
    bool found;
    float y = track_height_at(mm_x0 + (mm_x1 - mm_x0) * i / (MM_N - 1), &found);
    mm_y[i] = found ? y : NAN;
    if (found) mm_lo = fminf(mm_lo, y), mm_hi = fmaxf(mm_hi, y);
  }
  if (mm_hi <= mm_lo) mm_hi = mm_lo + 1;
}
static cw_vec2 mm_at(cw_rect r, float x, float y) {
  return cw_v2(r.x + (x - mm_x0) / (mm_x1 - mm_x0) * r.w, r.y + r.h - (y - mm_lo) / (mm_hi - mm_lo) * r.h);
}
static void draw_minimap(cw_rect r, float s) {
  cw_vec2 pts[MM_N];
  int n = 0;
  for (int i = 0; i <= MM_N; i++) { /* the line, broken at the gaps */
    if (i < MM_N && !isnan(mm_y[i])) {
      pts[n++] = mm_at(r, mm_x0 + (mm_x1 - mm_x0) * i / (MM_N - 1), mm_y[i]);
      continue;
    }
    if (n > 1) cw_r2d_polyline(pts, n, 3 * s, false, rgba(0.85f, 0.8f, 0.72f, 0.9f));
    n = 0;
  }
  for (int c = 0; c < G.t->check_count; c++) { /* the checkpoints: a post */
    cw_vec2 at = mm_at(r, G.t->checks[c * 2], G.t->checks[c * 2 + 1]);
    cw_r2d_rect(cw_rect_make(at.x - 1.5f * s, at.y - 14 * s, 3 * s, 14 * s), rgba(1, 0.85f, 0.4f, 1));
  }
  cw_vec2 f = mm_at(r, G.t->finish_x, G.t->finish_y); /* the finish: a chequered flag */
  cw_r2d_rect(cw_rect_make(f.x - 1.5f * s, f.y - 22 * s, 3 * s, 22 * s), rgba(1, 1, 1, 1));
  for (int k = 0; k < 6; k++)
    cw_r2d_rect(cw_rect_make(f.x + 1.5f * s + (k % 3) * 5 * s, f.y - 22 * s + (k / 3) * 5 * s, 5 * s, 5 * s),
                (k + k / 3) & 1 ? rgba(0.05f, 0.05f, 0.06f, 1) : rgba(1, 1, 1, 1));
  for (int i = NRID - 1; i >= 0; i--) { /* the riders, P1 on top */
    int keep = (int)(P - RD);
    bike_select(i);
    const bike_state *b = bike_get();
    cw_vec2 at = mm_at(r, cw_clampf(b->x, mm_x0, mm_x1), b->y);
    bool up = b->alive;
    bike_select(keep);
    cw_r2d_arc(at, 0, 8 * s, 0, 6.2831853f, 20, rgba(0.03f, 0.03f, 0.04f, 0.9f));
    cw_r2d_arc(at, 0, 6 * s, 0, 6.2831853f, 20, rider_col(i, up ? 1 : 0.45f));
    char b2[12];
    snprintf(b2, sizeof b2, "%d", i + 1);
    text(b2, at.x - 20 * s, at.y - 26 * s, 15 * s, rider_col(i, 1), CW_ALIGN_CENTER, 40 * s);
  }
}

/* three players: the top right quadrant is the race's own. The clock, the
 * track, the mini map and the standings */
static void draw_shared(cw_rect q, float s) {
  cw_r2d_rect(q, rgba(0.04f, 0.04f, 0.06f, 1));
  char b[64], t[32];
  fmt_time(b, sizeof b, G.ride_ticks);
  num(b, q.x, q.y + 8 * s, 40 * s, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, q.w);
  text(G.t ? G.t->name : "", q.x, q.y + 52 * s, 15 * s, rgba(1, 0.9f, 0.75f, 0.9f), CW_ALIGN_CENTER, q.w);
  draw_minimap(cw_rect_make(q.x + 28 * s, q.y + 96 * s, q.w - 56 * s, 64 * s), s);
  int order[MAX_RIDERS];
  race_order(order);
  float y = q.y + 178 * s;
  for (int k = 0; k < NRID; k++, y += 28 * s) {
    int i = order[k];
    const rider_t *r = &RD[i];
    title_text(ordinal(r->place ? r->place : k + 1), q.x + 40 * s, y, 20 * s, rgba(1, 1, 1, 1), CW_ALIGN_LEFT, 0);
    snprintf(b, sizeof b, "P%d", i + 1);
    title_text(b, q.x + 120 * s, y, 20 * s, rider_col(i, 1), CW_ALIGN_LEFT, 0);
    if (r->finished) fmt_time(t, sizeof t, r->finish_ticks);
    else snprintf(t, sizeof t, "%s", r->replay_t > 0 || r->down_ticks > 0 ? "down" : "riding");
    num(t, q.x, y + 2 * s, 18 * s, rgba(1, 0.9f, 0.7f, 1), CW_ALIGN_RIGHT, q.w - 40 * s);
  }
}

/* shared: the race clock and the track's name are on the shared quadrant (three players) */
static void draw_hud(float W, float H, float s, bool shared) {
  char b[64];
  /* s is the view's scale (smaller in a split screen); body text never goes under the body size */
  float bs = fmaxf(s, 0.82f * cw_r2d_canvas_size().y / 540.0f);
  float top = 0; /* the bottom of the top centre's lines */
  /* the clock, top centre */
  if (!shared) {
    fmt_time(b, sizeof b, G.ride_ticks);
    num(b, 0, 12 * s, 44 * s, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, W);
    float ny = 12 * s + fmaxf(50 * s, num_h(b, 44 * s));
    snprintf(b, sizeof b, "%s", G.t ? G.t->name : "");
    text(b, 0, ny, 16 * bs, rgba(1, 0.9f, 0.75f, 0.9f), CW_ALIGN_CENTER, W);
    top = ny + line_h(16 * bs);
  }
  /* left: checkpoints, crashes; right: score */
  bool checkpoint_notice=P->banner_ticks>0&&!strcmp(P->banner,"CHECKPOINT");
  float notice_alpha=checkpoint_notice?fminf(1,P->banner_ticks/15.f):0;
  float checkpoint_x=(on_touch()?112:18)*s;
  snprintf(b, sizeof b, "CHECKPOINT %d/%d", P->checkpoint, G.t ? G.t->check_count : 0);
  /* Confirm progress where its counter already lives, leaving the riding view
   * clear. Keep the same duration and each rider's own notification state. */
  float lh = line_h(17 * bs);
  if(checkpoint_notice) {
    float width=text_box(b,17*bs,0).x;
    round_rect(cw_rect_make(checkpoint_x-6*s,13*s,width+12*s,lh+3*s),5*s,rgba(.13f,.08f,.025f,.92f*notice_alpha));
    round_rect(cw_rect_make(checkpoint_x-9*s,14*s,3*s,lh+1*s),1.5f*s,rgba(1,.72f,.2f,notice_alpha));
  }
  text(b, checkpoint_x, 16*s, 17*bs, rgba(1,.85f+.15f*notice_alpha,.4f+.4f*notice_alpha,1),CW_ALIGN_LEFT,0);
  snprintf(b, sizeof b, "WIPEOUTS %d", P->crashes);
  text(b, checkpoint_x, 16 * s + fmaxf(24 * s, lh + 4 * s), 17 * bs, rgba(1, 0.6f, 0.55f, 1), CW_ALIGN_LEFT, 0);
  snprintf(b, sizeof b, "%d", P->score);
  num(b, 0, 14 * s, 34 * s, rgba(1, 0.75f, 0.25f, 1), CW_ALIGN_RIGHT, W - (on_touch() ? 120 : 20) * s);
  /* the combo: its multiplier and the window running out */
  if (P->combo > 1 && P->combo_ticks > 0) {
    float k = P->combo_ticks / (float)COMBO_WINDOW;
    snprintf(b, sizeof b, "COMBO x%d", P->combo);
    float cy = fmaxf(86 * s, top + 6 * s), by = cy + fmaxf(32 * s, title_h(b, 24 * s) + 2 * s);
    title_text(b, 0, cy, 24 * s, rgba(1, 0.55f + 0.1f * P->combo, 0.2f, 1), CW_ALIGN_CENTER, W);
    round_rect(cw_rect_make(W * 0.5f - 90 * s, by, 180 * s, 7 * s), 3.5f * s, rgba(0, 0, 0, 0.45f));
    round_rect(cw_rect_make(W * 0.5f - 90 * s, by, 180 * s * k, 7 * s), 3.5f * s, rgba(1, 0.7f, 0.2f, 0.95f));
  }
  /* the air's trick so far: its name and the points riding on the landing */
  if (P->pending > 0 && G.state == GS_RIDE) {
    const bike_state *bs = bike_get();
    int pose[4];
    char name[48];
    bike_air_poses(pose);
    air_points(bs->air_rot, pose, name, sizeof name);
    snprintf(b, sizeof b, "%s  %d", name, P->pending);
    chip(b, W * 0.5f, H * 0.27f, 22 * s, 1);
    text(b, 0, H * 0.27f, 22 * s, rgba(1, 0.9f, 0.5f, 1), CW_ALIGN_CENTER, W);
  }
  /* speed */
  const bike_state *bk = bike_get();
  snprintf(b, sizeof b, "%d km/h", (int)(fabsf(bk->speed) * 3.6f));
  float speed_y = fminf(H - 44 * s, H - 8 * s - line_h(18 * bs));
  text(b, 0, speed_y, 18 * bs, rgba(1, 1, 1, 0.85f), CW_ALIGN_CENTER, W);
  /* trick popups over the rider */
  for (int i = 0; i < P->popup_count; i++) {
    const popup *p = &P->popups[i];
    cw_vec2 at;
    if (!project((t3_vec3){ p->x, p->y + p->age * 0.02f, 0 }, W, H, &at)) continue;
    float a = p->age < 70 ? 1 : 1 - (p->age - 70) / 30.0f;
    float pop = p->age < 8 ? 0.6f + 0.05f * p->age : 1;
    title_text(p->text, at.x - 200 * s, at.y, 30 * s * pop, rgba(1, 0.85f, 0.2f, a), CW_ALIGN_CENTER, 400 * s);
    if (p->points > 0) {
      snprintf(b, sizeof b, "+%d", p->points);
      num(b, at.x - 200 * s, at.y + 34 * s, 24 * s, rgba(1, 1, 1, a), CW_ALIGN_CENTER, 400 * s);
    }
  }
  /* countdown */
  if (G.state == GS_COUNT) {
    int n = 3 - G.state_ticks / 60;
    float f = (G.state_ticks % 60) / 60.0f;
    snprintf(b, sizeof b, "%d", n < 1 ? 1 : n);
    title_text(b, 0, H * 0.14f, (140 - 40 * f) * s, rgba(1, 0.75f, 0.2f, 1 - f * 0.6f), CW_ALIGN_CENTER, W);
  }
  /* the flags' words, on the cloth: START in white on green; FINISH on a white band over the checks */
  if (G.t) {
    const float fx[2] = { -1.0f + 0.95f, G.t->finish_x + 0.6f + 1.15f }, fyo[2] = { 3.95f, 3.82f };
    for (int i = 0; i < 2; i++) {
      cw_vec2 at, at2;
      float gy = (i ? G.t->finish_y : track_height_at(0, NULL)) + fyo[i];
      if (!project((t3_vec3){ fx[i], gy, -TRACK_HALF_W - 0.45f }, W, H, &at) || at.x < -200 || at.x > W + 200) continue;
      if (!project((t3_vec3){ fx[i] + 1, gy, -TRACK_HALF_W - 0.45f }, W, H, &at2)) continue;
      float px = fabsf(at2.x - at.x), fs = cw_clampf(px * (i ? 0.4f : 0.42f), 12, 60);
      if (i) round_rect(cw_rect_make(at.x - fs * 2.0f, at.y - fs * 0.62f, fs * 4.0f, fs * 1.24f), fs * 0.2f, rgba(1, 1, 1, 0.95f));
      cw_color line = i ? rgba(1, 1, 1, 1) : rgba(0.02f, 0.2f, 0.06f, 1);
      line.a = line_alpha(line.a);
      cw_text_style fst = { .size = fs, .color = i ? rgba(0.05f, 0.05f, 0.06f, 1) : rgba(1, 1, 1, 1), .align = CW_ALIGN_CENTER, .wrap_width = 300 * s,
                            .outline_color = line, .outline_width = fs * 0.06f, .fixed_size = true }; /* the word painted on the flag: art */
      cw_r2d_text(font_title, i ? "FINISH" : "START", cw_v2(at.x - 150 * s, at.y - fs * 0.55f), &fst);
    }
  }
  if (P->banner_ticks > 0 && !checkpoint_notice) {
    float a = P->banner_ticks > 15 ? 1 : P->banner_ticks / 15.0f;
    title_text(P->banner, 0, H * 0.16f, 64 * s, rgba(1, 0.5f, 0.2f, a), CW_ALIGN_CENTER, W);
  }
  const char *p = prompt();
  if (NRID > 1) {
    draw_race_tag(W, H, s);
    return;
  }
  if (*p && G.ride_ticks < 600) {
    float ph = pblock(p, 0, 0, 0, 16 * bs, rgba(1, 1, 1, 1), W - 40 * s, false, NULL);
    pblock_chip(p, 0, 20 * s, fminf(H - 80 * s, speed_y - 12 * s - ph), 16 * bs, rgba(1, 1, 1, 0.9f), W - 40 * s, 1);
  }
  draw_touch(W, H, s);

}

static const char *finish_label(int i) {
  bool g = shows_glyphs(0);
  return i == 0 ? (g ? "{retry} RETRY" : "RETRY") : i == 1 ? (g ? "{m_back} BIKES" : "BIKES") : (g ? "{m_ok} TRACKS" : "TRACKS");
}
static void finish_lines(char *time, char *stats, char *score, size_t n) {
  char t[32];
  fmt_time(t, sizeof t, G.ride_ticks);
  snprintf(time, n, "%s%s", t, G.new_best ? "   NEW BEST!" : "");
  snprintf(stats, n, "par %d s   tricks %d   flips %d   wipeouts %d", G.t ? G.t->par : 0, P->tricks, P->flips, P->crashes);
  snprintf(score, n, "SCORE %d", P->score);
}
static const char *const FINISH_HINT = "third star: land a PERFECT frontflip, or a pose and a flip in one air";
static bool finish_hint_on(void) { return G.stars < 3 && P->score >= STAR3 && !P->star3_trick; } /* the score is there; the trick is not */
static finish_geo finish_layout(float W, float H, float s) {
  finish_geo g;
  char time[64], stats[64], score[64];
  finish_lines(time, stats, score, sizeof time);
  /* the buttons: each sized from its label, centred in a row */
  float bw[3], bh = 50 * s, total = 0;
  for (int i = 0; i < 3; i++) {
    cw_vec2 m = cw_prompt_text_size(ui_font(17 * s), finish_label(i), 0, 17 * s);
    bw[i] = fmaxf(140 * s, m.x + 24 * s), bh = fmaxf(bh, m.y + 24 * s), total += bw[i];
  }
  total += 20 * s;
  float w = fminf(W - 16 * s, fmaxf(fmaxf(460 * s, total + 40 * s), text_box(time, 34 * s, 0).x + 40 * s));
  float wrap = w - 20 * s;
  float y = 14 * s + fmaxf(70 * s, title_h("FINISH!", 54 * s) + 4 * s);
  g.time_y = y, y += fmaxf(52 * s, num_h(time, 34 * s) + 8 * s);
  g.medal_h = fmaxf(40 * s, line_h(26 * s));
  g.medal_y = y, y += g.medal_h + 10 * s;
  g.stats_y = y, y += text_box(stats, 16 * s, wrap).y + 8 * s;
  g.score_y = y, y += num_h(score, 32 * s) + 6 * s;
  g.hint_y = y;
  if (finish_hint_on()) y += text_box(FINISH_HINT, 14 * s, wrap).y;
  float by = fmaxf(y + 12 * s, 0.52f * H), h = by + bh + 6 * s;
  float top = fmaxf(8 * s, fminf(H * 0.2f, H - 8 * s - h));
  g.card = cw_rect_make(W * 0.5f - w * 0.5f, top, w, fmaxf(h, H * 0.62f));
  if (g.card.y + g.card.h > H - 8 * s) g.card.h = h;
  g.time_y += top, g.medal_y += top, g.stats_y += top, g.score_y += top, g.hint_y += top;
  float x = W * 0.5f - (total - 20 * s) * 0.5f - 10 * s;
  for (int i = 0; i < 3; i++) g.btn[i] = cw_rect_make(x, top + by, bw[i], bh), x += bw[i] + 10 * s;
  return g;
}
static void draw_finish(float W, float H, float s) {
  float a = cw_clampf(G.state_ticks / 30.0f, 0, 1);
  finish_geo g = finish_layout(W, H, s);
  finish_drawn = g;
  cw_rect r = g.card;
  char time[64], stats[64], score[64];
  finish_lines(time, stats, score, sizeof time);
  panel(r, a);
  title_text("FINISH!", r.x, r.y + 14 * s, 54 * s, rgba(1, 0.65f, 0.2f, a), CW_ALIGN_CENTER, r.w);
  num(time, r.x, g.time_y, 34 * s, rgba(1, 1, 1, a), CW_ALIGN_CENTER, r.w);
  static const char *const MED[4] = { "", "BRONZE", "SILVER", "GOLD" };
  /* the medal row: the medal, its name and the stars, centred as one */
  float mw = text_box(MED[G.medal], 26 * s, 0).x, row = 40 * s + 10 * s + mw + 20 * s + 3 * 30 * s;
  float mx = r.x + r.w * 0.5f - row * 0.5f, mc = g.medal_y + g.medal_h * 0.5f;
  medal_dot(mx + 20 * s, mc, 20 * s, G.medal, a);
  text(MED[G.medal], mx + 50 * s, mc - line_h(26 * s) * 0.5f, 26 * s, rgba(1, 0.9f, 0.6f, a), CW_ALIGN_LEFT, 0);
  for (int k = 0; k < 3; k++) star(mx + 50 * s + mw + 20 * s + 15 * s + k * 30 * s, mc, 13 * s, G.stars > k, a);
  text(stats, r.x + 10 * s, g.stats_y, 16 * s, rgba(0.85f, 0.9f, 1, a), CW_ALIGN_CENTER, r.w - 20 * s);
  num(score, r.x, g.score_y, 32 * s, rgba(1, 0.75f, 0.25f, a), CW_ALIGN_CENTER, r.w);
  if (finish_hint_on()) text(FINISH_HINT, r.x + 10 * s, g.hint_y, 14 * s, rgba(1, 0.85f, 0.5f, a), CW_ALIGN_CENTER, r.w - 20 * s);
  if (G.state_ticks > 60) {
    static const float C[3][3] = { { 0.25f, 0.25f, 0.3f }, { 0.22f, 0.30f, 0.38f }, { 1, 0.5f, 0.12f } };
    for (int i = 0; i < 3; i++) {
      cw_rect b = g.btn[i];
      round_rect(b, 14 * s, rgba(C[i][0], C[i][1], C[i][2], 0.95f));
      cw_vec2 m = cw_prompt_text_size(ui_font(17 * s), finish_label(i), 0, 17 * s);
      ptext(finish_label(i), 0, b.x, b.y + (b.h - m.y) * 0.5f, 17 * s, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, b.w);
    }
  }
}

/* the graphics settings from the pause menu (cartwheel/quality_menu.h): the
 * settings action or the GRAPHICS row opens the page; it owns the frame's presses while it is open
 * (gfx_frame: the pause menu leaves them alone). Render-only: nothing it
 * changes reaches the simulation. Kept in the save (QUALITY_SAVE). */
static void gfx_input(void) {
  /* read in the fixed tick (the raw presses are there), once per frame however many ticks it runs */
  static uint64_t last_frame = UINT64_MAX;
  if (!G.paused) {
    cw_quality_menu_close();
    return;
  }
  if (cw_frame_index() == last_frame) return;
  last_frame = cw_frame_index();
  if (cw_quality_menu_is_open()) {
    gfx_frame = last_frame;
    cw_quality_menu_update();
    if (!cw_quality_menu_is_open()) {
      game_sfx(SFX_SELECT, 1);
      if (cw_quality_menu_changed()) save_write();
    }
    return;
  }
  bool hit = false;
  for (int p = 0; p < MAX_RIDERS; p++) hit |= cw_action_just_pressed(p, G.a_settings); /* any player's */
  if (!hit) return;
  cw_quality_menu_open();
  gfx_frame = last_frame;
  game_sfx(SFX_SELECT, 1);
}
/* " · 1080p": the render resolution beside the graphics preset (the host
 * sets it, RetroArch's Internal Resolution; read-only here) */
static void gfx_res_suffix(char *buf, size_t cap) {
  size_t n = strlen(buf);
  snprintf(buf + n, cap > n ? cap - n : 0, " \xC2\xB7 %s", cw_render_res_label());
}
static void pause_item(int i, char *b, size_t n) {
  static const char *const items[PAUSE_GRAPHICS] = { "RESUME", "CHECKPOINT", "RESTART", "CHANGE BIKE", "TRACKS" };
  if (i < PAUSE_GRAPHICS) snprintf(b, n, "%s", items[i]);
  else if (i == PAUSE_GRAPHICS) {
    snprintf(b, n, "GRAPHICS: %s", cw_quality_label());
    gfx_res_suffix(b, n); /* the render resolution: the host sets it */
  } else if (i == PAUSE_TEXT_SIZE) snprintf(b, n, "TEXT SIZE: %s", cw_text_scale_label());
  else snprintf(b, n, "TEXT BACKGROUND: %s", cw_text_backdrop_label());
  for (char *c = b; *c; c++) *c = (char)(*c >= 'a' && *c <= 'z' ? *c - 32 : *c);
}
static pause_geo pause_layout(float W, float H, float s) {
  pause_geo g;
  float lh = line_h(22 * s), maxw = 0;
  char b[64];
  for (int i = 0; i < PAUSE_ITEMS; i++) pause_item(i, b, sizeof b), maxw = fmaxf(maxw, text_box(b, 22 * s, 0).x);
  g.w = fminf(W - 16 * s, fmaxf(300 * s, maxw + 40 * s));
  g.x = W * 0.5f - g.w * 0.5f;
  g.h = fmaxf(34 * s, lh + 8 * s);
  g.pitch = g.h + 6 * s;
  g.title_y = H * 0.12f;
  g.y0 = fmaxf(H * 0.24f, g.title_y + title_h("PAUSED", 56 * s) + 6 * s);
  float bottom = H - 8 * s;
  g.n = (int)((bottom - g.y0 + 6 * s) / g.pitch);
  if (g.n < PAUSE_ITEMS) { /* move up under a higher title first */
    g.title_y = 8 * s;
    g.y0 = g.title_y + title_h("PAUSED", 56 * s) + 6 * s;
    g.n = (int)((bottom - g.y0 + 6 * s) / g.pitch);
  }
  g.n = g.n < 1 ? 1 : g.n > PAUSE_ITEMS ? PAUSE_ITEMS : g.n;
  g.first = G.pause_cursor - g.n + 1;
  g.first = g.first < 0 ? 0 : g.first > PAUSE_ITEMS - g.n ? PAUSE_ITEMS - g.n : g.first;
  /* the controls card under the menu, when there is room for it */
  float cw = fminf(W - 24 * s, 640 * s);
  g.card_y = g.y0 + g.n * g.pitch + 4 * s;
  g.card = g.n == PAUSE_ITEMS && g.card_y + controls_card(0, 0, cw, s, false) <= bottom;
  return g;
}

static void draw_pause(float W, float H, float s) {
  pause_geo g = pause_layout(W, H, s);
  pause_drawn = g;
  cw_r2d_rect(cw_rect_make(0, 0, W, H), rgba(0, 0, 0, 0.45f));
  title_text("PAUSED", 0, g.title_y, 56 * s, rgba(1, 0.65f, 0.2f, 1), CW_ALIGN_CENTER, W);
  float lh = line_h(22 * s);
  char b[64];
  for (int k = 0; k < g.n; k++) {
    int i = g.first + k;
    cw_rect r = cw_rect_make(g.x, g.y0 + k * g.pitch, g.w, g.h);
    round_rect(r, 14 * s, i == G.pause_cursor ? rgba(1, 0.5f, 0.12f, 0.95f) : i >= PAUSE_GRAPHICS ? rgba(0.1f, 0.14f, 0.2f, 0.9f) : rgba(0.12f, 0.12f, 0.16f, 0.9f));
    pause_item(i, b, sizeof b);
    text(b, r.x, r.y + (r.h - lh) * 0.5f, 22 * s, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, r.w);
  }
  /* more rows above or below: an arrow at the menu's edge */
  if (g.first > 0) arrow(g.x + g.w + 16 * s, g.y0 + g.h * 0.5f, 9 * s, 2, rgba(1, 0.65f, 0.2f, 1));
  if (g.first + g.n < PAUSE_ITEMS) arrow(g.x + g.w + 16 * s, g.y0 + (g.n - 1) * g.pitch + g.h * 0.5f, 9 * s, 3, rgba(1, 0.65f, 0.2f, 1));
  float cw = fminf(W - 24 * s, 640 * s);
  if (g.card) controls_card(W * 0.5f - cw * 0.5f, g.card_y, cw, s, true);
}

static void render(void *u, double alpha) {
  (void)u;
  (void)alpha;
  char b[16];
  cw_r2d_begin(&(cw_r2d_pass_desc){ .clear = false });
  cw_vec2 cs = cw_r2d_canvas_size();
  float W = cs.x, H = cs.y, s = H / 540.0f;
#ifdef BIKEMESA_AUTOPILOT
  if (getenv("BIKEMESA_NO_HUD")) { /* art captures: the 3D alone */
    cw_r2d_end();
    return;
  }
#endif
  if (G.state == GS_TITLE) draw_title(W, H, s);
  else if (G.state == GS_CHARACTER && NRID > 1) draw_player_views(W, H, s);
  else if (G.state == GS_CHARACTER) draw_carousel(W, H, s);
  else if (G.state == GS_SELECT) draw_select(W, H, s);
  else {
    if (G.state == GS_REPLAY) {
      cw_r2d_rect(cw_rect_make(0, 0, W, H * 0.11f), rgba(0, 0, 0, 0.85f));
      cw_r2d_rect(cw_rect_make(0, H * 0.89f, W, H * 0.11f), rgba(0, 0, 0, 0.85f));
      if ((P->replay_t / 20) & 1) title_text("REPLAY", 24 * s, 14 * s, 26 * s, rgba(1, 0.3f, 0.25f, 1), CW_ALIGN_LEFT, 0);
      text(on_touch() ? "tap to skip" : "any button to skip", 0, H * 0.91f, 16 * s, rgba(1, 1, 1, 0.8f), CW_ALIGN_CENTER, W);
      if (P->banner_ticks > 0) title_text(P->banner, 0, H * 0.3f, 84 * s, rgba(1, 0.75f, 0.2f, 1), CW_ALIGN_CENTER, W);
    } else if (NRID > 1) {
      /* a HUD in each rider's view */
      const cw_view *views;
      int nv = cw_pipeline_views(cw_pipeline_of(cw_scene_app_tree()), &views);
      for (int v = 0; v < nv && v < NRID; v++) {
        cw_rect r = cw_rect_make(views[v].x * W, views[v].y * H, views[v].w * W, views[v].h * H);
        cw_xform2d m = { 1, 0, 0, 1, r.x, r.y };
        cw_r2d_set_transform(&m);
        cw_r2d_push_clip(r);
        use_rider(v);
        float k = s * (NRID == 2 ? 0.72f : 0.62f);
        if (P->replay_t > 0) { /* this rider's wipeout replaying in its view */
          cw_r2d_rect(cw_rect_make(0, 0, r.w, r.h * 0.11f), rgba(0, 0, 0, 0.85f));
          cw_r2d_rect(cw_rect_make(0, r.h * 0.89f, r.w, r.h * 0.11f), rgba(0, 0, 0, 0.85f));
          if ((P->replay_t / 20) & 1) title_text("REPLAY", 24 * k, 8 * k, 26 * k, rgba(1, 0.3f, 0.25f, 1), CW_ALIGN_LEFT, 0);
          snprintf(b, sizeof b, "P%d", v + 1);
          title_text(b, 0, 8 * k, 26 * k, rider_col(v, 1), CW_ALIGN_RIGHT, r.w - 24 * k);
          ptext("{m_ok} to skip", v, 0, r.h * 0.91f, fmaxf(16 * k, 16 * s), rgba(1, 1, 1, 0.8f), CW_ALIGN_CENTER, r.w);
          if (P->banner_ticks > 0) title_text(P->banner, 0, r.h * 0.3f, 84 * k, rgba(1, 0.75f, 0.2f, 1), CW_ALIGN_CENTER, r.w);
        } else draw_hud(r.w, r.h, k, NRID == 3);
        cw_r2d_pop_clip();
        cw_r2d_set_transform(NULL);
        /* the splits' seams */
        cw_r2d_rect(cw_rect_make(r.x, r.y + r.h - 1.5f * s, r.w, 3 * s), rgba(0, 0, 0, 1));
        cw_r2d_rect(cw_rect_make(r.x + r.w - 1.5f * s, r.y, 3 * s, r.h), rgba(0, 0, 0, 1));
      }
      use_rider(0);
      if (NRID == 3) draw_shared(cw_rect_make(W * 0.5f, 0, W * 0.5f, H * 0.5f), s);
    } else draw_hud(W, H, s, false);
    if (G.state == GS_FINISH && NRID > 1 && (strcmp(G.t->theme,"toybox") || G.state_ticks>=420)) {
      float a = cw_clampf(G.state_ticks / 30.0f, 0, 1);
      const char *rl = "{retry} RETRY      {m_ok} TRACKS";
      float ph = pblock(rl, 0, 0, 0, 20 * s, rgba(1, 1, 1, 1), W - 32 * s, false, NULL);
      float bottom = draw_results(W, fminf(H * 0.16f, H - 8 * s - ph - 30 * s - (110 + NRID * 46) * s), s, a);
      if (G.state_ticks > 60) pblock_chip(rl, 0, 16 * s, fminf(bottom + 20 * s, H - 8 * s - ph), 20 * s, rgba(1, 1, 1, a), W - 32 * s, a);
    } else if (G.state == GS_FINISH && NRID==1 && (strcmp(G.t->theme,"toybox") || G.state_ticks>=420)) draw_finish(W, H, s);
    if (G.paused) draw_pause(W, H, s);
    cw_quality_menu_draw(&(cw_quality_menu_style){ .font = font_ui, .accent = rgba(1, 0.65f, 0.2f, 1) });
  }
  cw_r2d_end();
}

static void shutdown(void *u) {
  (void)u;
  if (A.on) cw_audio_shutdown();
}

cw_app_desc cw_main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  cw_scene_register_builtin_types();
#ifdef BIKEMESA_AUTOPILOT
  cw_set_raw_input_filter(autopilot_filter, NULL);
#endif
  static cw_app_desc base = { .title = GAME_TITLE, .width = 960, .height = 540, .debug = true, .init = init, .warmup = warmup,
                              .fixed_update = fixed, .update = update, .render = render, .shutdown = shutdown,
                              .save = save_block, .save_size = sizeof save_block, .touch_pointer = true };
  const char *res = getenv("BIKEMESA_RES");
  if (res && strchr(res, 'x')) {
    base.width = atoi(res);
    base.height = atoi(strchr(res, 'x') + 1);
  }
  return cw_scene_app(NULL, &base);
}
