/* pugball: car-soccer with pugs for cars and a round, furious cat for a
 * ball, on cartwheel and three.c (three.js r186).
 *
 *   flow      title -> Exhibition: the team sheet (1v1 to 3v3, each slot a
 *             player or a CPU, every pug's coat, hat and boost trail) ->
 *             stadium (locked until the Pug Cup opens it) -> the match ->
 *             full time (score, MVP, stats)
 *             title -> Pug Cup: five fixtures in order, one per stadium,
 *             each opening the next and a cosmetic for your pug
 *   rules     sim.c (car-ball on Box3D, arena.c its static arena; deterministic); ai.c the CPUs
 *   input     gamepad first (triggers throttle, stick steer / air control,
 *             A jump, B boost, X powerslide / air roll, Y ball cam), the
 *             keyboard through the host (mapped to pad 1) and the mouse
 *             (menus; left boost, right jump on the pitch). Up to four
 *             pads; a pad pressing south on the team sheet takes a slot.
 *   look      per-stadium ProceduralSky (PMREM environment), three.c
 *             shadows following the play, HeightFog, GTAO, bloom, SMAA,
 *             AgX and a LUT grade; Physical materials (sheen fur on the
 *             pugs and the cat, clearcoat lacquer, iridescent boost orbs,
 *             glass walls); GPU particles; Lilita One / Bungee / Fredoka
 *             HUD with soft outlines
 *
 * Determinism: the match replays from the input stream (fixed ticks, the
 * tick action snapshot, quantised inputs); the debug fields name the state
 * the gates compare across hosts.
 *
 * Built twice: `pugball` reads devices; `pugball_auto` plays a pad script
 * itself through cw_set_raw_input_filter, so input-free hosts run it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "cartwheel/audio.h"
#include "cartwheel/debug.h"
#include "cartwheel/save.h"
#include "cartwheel/gl.h"
#include "cartwheel/gpu.h"
#include "cartwheel/pipeline.h"
#include "cartwheel/quality.h"
#include "cartwheel/quality_menu.h"
#include "cartwheel/input.h"
#include "cartwheel/lighting.h"
static int32_t dbg_ies; /* lights.ies (ies_count) */
#include "cartwheel/math.h"
#include "cartwheel/platform.h"
#include "cartwheel/prompt.h"
#include "cartwheel/render2d.h"
#include "cartwheel/resource.h"
#include "world.h"

#define STADIUMS 5
static int cam_jolts; /* see jolt_track */
static const char *const STADIUM_TITLES[STADIUMS] = { "Barkley Park", "Neon Kennel Bowl", "Sunset Sands", "Frosty Backyard",
                                                      "Royal Rose Garden" };
static const float THEME_RGB[TH_KINDS][3] = { { 0.45f, 0.85f, 0.35f }, { 0.7f, 0.4f, 1 }, { 1, 0.65f, 0.35f }, { 0.6f, 0.85f, 1 },
                                              { 1, 0.45f, 0.6f } };
static const char *const PUG_NAMES[MAXP] = { "Biscuit", "Pickles", "Waffles", "Noodle", "Peanut", "Gizmo" };
static const char *const TEAM_NAMES[2] = { "BISCUITS", "SAUSAGES" };
/* the Pug Cup: your team size per fixture */
static const int CUP_SIZE[STADIUMS] = { 1, 2, 2, 3, 3 };

/* ── the Stadium node: every stadium scene's root ──────────────────── */

typedef struct stadium_info {
  int index;           /* 1..5; 0 = the title backdrop */
  const char *title, *blurb;
  int theme, seed, cpu_level, match_secs;
} stadium_info;

static const char *const THEME_NAMES[] = { "PARK", "NEON", "BEACH", "SNOW", "GARDEN", NULL };
static const cw_prop stadium_props[] = {
  CW_PROP_FIELD(stadium_info, index, CW_T_INT, CW_PROP_DEFAULT, "Stadium number 1..5 (0: the title backdrop)."),
  CW_PROP_FIELD(stadium_info, title, CW_T_STRING, CW_PROP_DEFAULT, "Its name."),
  CW_PROP_FIELD(stadium_info, blurb, CW_T_STRING, CW_PROP_DEFAULT, "One line about it."),
  { .name = "theme", .type = CW_T_ENUM, .flags = CW_PROP_DEFAULT, .offset = offsetof(stadium_info, theme), .size = sizeof(int),
    .enum_names = THEME_NAMES, .doc = "Look and scenery." },
  CW_PROP_FIELD(stadium_info, seed, CW_T_INT, CW_PROP_DEFAULT, "Scenery and crowd."),
  CW_PROP_FIELD(stadium_info, cpu_level, CW_T_INT, CW_PROP_DEFAULT, "Pug Cup: 0 rookie, 1 pro, 2 all-star."),
  CW_PROP_FIELD(stadium_info, match_secs, CW_T_INT, CW_PROP_DEFAULT, "The match clock."),
  CW_PROP_END,
};
/* every frame before the scene draws: the goal nets that moved, blended between their last two steps */
static void stadium_pre_render(cw_node n, void *data, double alpha) {
  (void)n, (void)data;
  net_frame((float)alpha);
}
static cw_node_type stadium_type = { .name = "Stadium", .parent = "Node3D", .data_size = sizeof(stadium_info), .props = stadium_props,
                                     .pre_render = stadium_pre_render,
                                     .doc = "Root of a pugball stadium: its name, theme and the Cup's opposition." };

/* ── state ──────────────────────────────────────────────────────────── */

typedef enum { GS_TITLE, GS_SHEET, GS_STADIUM, GS_MATCH, GS_PAUSE, GS_FULLTIME, GS_LOCKER, GS_REPLAY } game_state;
enum { MODE_EXHIBITION, MODE_CUP };
enum { SLOT_OFF, SLOT_HUMAN, SLOT_ROOKIE, SLOT_PRO, SLOT_ALLSTAR, SLOT_KINDS };
static const char *const SLOT_NAME[SLOT_KINDS] = { "Empty", "Player", "CPU Rookie", "CPU Pro", "CPU All-Star" };

typedef enum {
  SFX_HIT, SFX_HIT_BIG, SFX_MEOW, SFX_YOWL, SFX_HISS, SFX_PURR, SFX_BARK, SFX_BOOST, SFX_PAD, SFX_PAD_BIG, SFX_JUMP, SFX_DODGE,
  SFX_LAND, SFX_BUMP, SFX_DEMO, SFX_HORN, SFX_CROWD, SFX_CHEER, SFX_BEEP, SFX_GO, SFX_WHISTLE, SFX_MOVE, SFX_SELECT, SFX_LOCKED,
  SFX_UNLOCK, SFX_BOING, SFX_COUNT
} sfx_id;

/* progress: the "progress" slot of the save store (cartwheel/save.h); a field added at the END loads as 0 from an older save */
typedef struct save_data {
  uint8_t won[STADIUMS];   /* Cup fixtures won */
  uint8_t shown[STADIUMS]; /* its unlock has played on the select screen */
  uint8_t slot[MAXP], coat[MAXP], hat[MAXP], trail[MAXP];
  uint8_t secs_i, cup_next, pad[2]; /* pad: the graphics settings (cw_quality_saved, 16 bits little-endian) */
  uint8_t sound, spare;    /* sound: 0 speakers, 1 headphones (HRTF); the bytes that were the padding before best_margin */
  int32_t best_margin[STADIUMS];
  /* version 2: the text size and background (cw_text_scale_saved: one byte holds both) */
  uint8_t text_scale, spare2[3];
} save_data;
_Static_assert(offsetof(save_data, best_margin) == 40, "the save keeps its layout (the old struct's 52 less its 12 byte header)");
static save_data SAVE;

static const int MATCH_SECS[3] = { 120, 180, 300 };

static struct {
  /* debug fields */
  int32_t state, mode, stadium, phase, clock, winner, ticks, state_ticks, ballcam;
  int32_t score[2], ball_pos[3], pos[MAXP * 3], slots[MAXP], goals[MAXP], points[MAXP], boost[MAXP];
  int32_t hits, demos, jumps, dodges, pads, bounces, mvp;
  uint32_t hash, state_hash;
  /* the match */
  int slot[MAXP];
  pug_look look[MAXP];
  int secs_i;
  int rules; /* RULES_*: the party rules the next match plays by (the team sheet's KICK OFF row; not saved) */
  int menu, cursor, col;
  int unlock_tile, unlock_ticks, bump_tile, bump_ticks;
  cw_node scene, camera, sun;
  float sun_extent, sun_extent_set; /* the scene's shadow box half size; the one set now */
  int sun_cascades;     /* the scene's cascaded sun shadows (split screen draws one shadow box instead) */
  float sun_far;        /* the scene's shadow box depth (the one box split screen draws) */
  stadium_info *info;
  sim S;
  ai_mem ai[MAXP];
  int human_of[MAXP]; /* cw player index (the pad) for a human slot, -1 */
  int pad_of[MAXP];   /* the team sheet: the pad that plays a human slot (0..3) */
  t3_vec3 cam_at, cam_eye;
  bool cam_snap;
  /* the chase camera's springs (critically damped): eye, look point, yaw */
  t3_vec3 ch_eye, ch_eye_v, ch_look, ch_look_v;
  float ch_yaw, ch_yaw_v;
  bool ch_live;
  /* the per-frame chase camera (cam_frame): the human pug and the cat
   * between the last two ticks, and the camera's own smoothed state */
  bool chase_on;
  t3_vec3 ip_prev[MAXP], ip_cur[MAXP], ib_prev, ib_cur;
  float cf_yaw[4], cf_dist[4], cf_high[4], cf_lift[4], cf_ground[4];
  float cf_fov[4], cf_fov_base[4]; /* the view's field of view: its own, opened up with speed (the FOV kick) */
  double cf_last;
  bool cf_live[4];
  int ballcam_h[4]; /* each pad's ball cam */
  cw_node cams[4];  /* each view's camera (cams[0] is the scene's) */
  int nviews;       /* split screen: one view per human (0 = one camera) */
  int view_slot[4]; /* the slot each view follows, in pad order */
  int camtrace;
  int feed_ticks;
  char feed[96];
  int cup_unlock_hat;
  cw_action a_fwd, a_back, a_left, a_right, a_pfwd, a_pback, a_jump, a_boost, a_slide, a_ballcam, a_start, a_esc, a_settings, a_sound;
  cw_action m_left, m_right, m_up, m_down, m_ok, m_alt, m_team, m_leave;
} G;

/* ── self-timing: what a frame costs, on every host (wall clock) ──────
 * frame = render end to render end; fixed = the ticks' CPU in that frame;
 * steps = ticks that frame ran. pugball_perf waits for the GPU after each
 * frame (a 1-pixel read), so its frame time is all of the frame's work.
 * One stderr line per 120 frames: "pugball-perf ..." */
static double wall_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec * 1e-6;
}
static double render_t0; /* when the frame's render began (the end of update) */
static struct {
  double last, fixed_acc, tick_t0;
  int steps, frames;
  float sum, max, fixed_sum, fixed_max, render_sum, steps_max;
  int over;
  float frame_ms, fixed_ms, render_ms, gpu_ms, max_rep; /* debug fields */
  int32_t over_rep;
} PERF;
static void perf_tick_begin(void) { PERF.tick_t0 = wall_ms(); }
static void perf_tick_end(void) {
  PERF.fixed_acc += wall_ms() - PERF.tick_t0;
  PERF.steps++;
}
/* the graphics preset (cartwheel/quality.h): the engine caps the post and
 * shadows and steps down on a slow machine (never in a deterministic run,
 * where every host must draw the same frame); the game thins its grass and
 * crowd by the preset's density. perf.tier: 0 at High, 1 Medium, 2 Low, 3 Very Low */
static cw_node find_type(cw_node n, const char *type);
static int quality_tier;
static float night(void);
static void apply_quality(void) {
  quality_tier = CW_QUALITY_HIGH - (int)cw_quality_get();
  float k = cw_quality_density();
  /* split screen draws the scene in each view: thinner grass (the crowd
   * keeps its fans, drawn as the light ones) */
  scenery_quality(k, G.nviews && k > 0.66f ? 0.66f : k);
  scenery_light_crowd(G.nviews >= 2); /* and its views are small: the light fans */
  if (!G.nviews) { /* one camera: every pug in full, every grass band whole */
    world_view_detail((t3_vec3){ 0, 0, 0 }, true);
    scenery_views_detail(NULL, 0);
  }
  if (!cw_node_valid(G.scene)) return;
  cw_node post = find_type(G.scene, "PostProcess");

  if (cw_node_valid(G.sun)) {
    cw_node_set(G.sun, "shadow_size", cw_val_int(2048));
    /* one view: cascades fitted to its camera, crisp shadows near and far.
     * Split screen keeps the one shadow box round every human (sun_follow):
     * the views share the scene, and cascades fitted to each view would be
     * redrawn once per view */
    bool cascades = G.nviews < 2 && G.sun_cascades > 0;
    cw_node_set(G.sun, "shadow_cascades", cw_val_int(cascades ? G.sun_cascades : 0));
    /* a cascade's camera stands 200 m up the light from its slice (r186's
     * lightMargin): its depth range has to reach past that */
    cw_node_set(G.sun, "shadow_far", cw_val_float(cascades ? 420 : G.sun_far));
  }
  scenery_flood_quality();
  /* a night stadium: the floodlights' beams in the haze (volumetric fog from Medium effects, one view; split screen and
   * the lower presets keep the plain height fog, the engine draws it so on Low and Very Low anyway) */
  cw_node fog = find_type(G.scene, "HeightFog");
  if (cw_node_valid(fog)) cw_node_set(fog, "volumetric", cw_val_bool(night() > 0 && cw_gfx_get(CW_GFX_EFFECTS) >= CW_QUALITY_MEDIUM && G.nviews < 2));
}
static void sound_apply(void);
static void quality_changed(cw_quality q, void *u) {
  (void)q, (void)u;
  apply_quality();
  sound_apply();
}

static void perf_frame(double render_t0) {
  cw_quality_auto_measure(G.state == GS_MATCH); /* the preset steps down when play runs slow */
#ifdef PUGBALL_PERF
  if (cw_gpu_backend() != CW_GPU_WEBGPU) {
    uint8_t px[4];
    glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
  }
#endif
  double now = wall_ms();
  if (PERF.last > 0) {
    float d = (float)(now - PERF.last), f = (float)PERF.fixed_acc, r = (float)(now - render_t0);
    PERF.sum += d, PERF.fixed_sum += f, PERF.render_sum += r;
    if (d > PERF.max) PERF.max = d;
    if (f > PERF.fixed_max) PERF.fixed_max = f;
    if (PERF.steps > PERF.steps_max) PERF.steps_max = (float)PERF.steps;
    PERF.over += d > 17.5f;
    PERF.frames++;
    if (PERF.frames == 120) {
      PERF.frame_ms = PERF.sum / 120, PERF.fixed_ms = PERF.fixed_sum / 120, PERF.render_ms = PERF.render_sum / 120;
      PERF.gpu_ms = cw_pipeline_gpu_ms(cw_pipeline_of(cw_scene_app_tree()));
      PERF.max_rep = PERF.max;
      PERF.over_rep = PERF.over;
      char line[900];
      int o = snprintf(line, sizeof line,
                       "pugball-perf state=%d frame_ms=%.2f max_ms=%.2f over16=%d fixed_ms=%.2f fixed_max=%.2f steps_max=%d render_cpu_ms=%.2f gpu_ms=%.2f",
                       G.state, PERF.frame_ms, PERF.max, PERF.over, PERF.fixed_ms, PERF.fixed_max, (int)PERF.steps_max, PERF.render_ms, PERF.gpu_ms);
      const cw_pass_stat *ps;
      int n = cw_pipeline_pass_stats(cw_pipeline_of(cw_scene_app_tree()), &ps);
      for (int i = 0; i < n && o < (int)sizeof line - 40; i++)
        if (ps[i].ran && ps[i].gpu_ms_avg > 0.2f) o += snprintf(line + o, sizeof line - (size_t)o, " %s=%.2f", ps[i].name, ps[i].gpu_ms_avg);
      fprintf(stderr, "%s\n", line);
      PERF.sum = PERF.max = PERF.fixed_sum = PERF.fixed_max = PERF.render_sum = PERF.steps_max = 0;
      PERF.over = PERF.frames = 0;
    }
  }
  PERF.last = now;
  PERF.fixed_acc = 0;
  PERF.steps = 0;
}

static struct { int32_t clustered, shadowed, cascades; } LIT; /* debug: the last frame's lighting */

/* ── autopilot: a gate's pad script compiled in ───────────────────── */

#ifdef PUGBALL_AUTOPILOT
static const struct { int frame, pad; uint32_t buttons; float lx, ly, lt, rt; } SCRIPT[] = {
#include "script.inc"
};
static void autopilot(cw_raw_input *in, uint64_t frame, void *user) {
  (void)user;
  memset(in->pads, 0, sizeof in->pads);
  memset(in->keys, 0, sizeof in->keys);
  memset(in->keys_pressed, 0, sizeof in->keys_pressed);
  in->mouse_buttons = in->mouse_pressed = 0;
  if (getenv("PUG_ART_HOLD")) return; /* art captures: stay on the title */
  for (int p = 0; p < 2; p++) {
    in->pads[p].connected = true;
    int cur = -1;
    for (int i = 0; i < (int)CW_ARRAY_LEN(SCRIPT) && (uint64_t)(SCRIPT[i].frame - 1) <= frame; i++)
      if (SCRIPT[i].pad == p) cur = i;
    if (cur < 0) continue;
    in->pads[p].buttons = SCRIPT[cur].buttons;
    in->pads[p].axes[CW_AXIS_LX] = SCRIPT[cur].lx;
    in->pads[p].axes[CW_AXIS_LY] = SCRIPT[cur].ly;
    in->pads[p].axes[CW_AXIS_LT] = SCRIPT[cur].lt;
    in->pads[p].axes[CW_AXIS_RT] = SCRIPT[cur].rt;
  }
}
#endif

/* ── audio ──────────────────────────────────────────────────────────── */

static const char *const SFX_FILES[SFX_COUNT] = {
  "audio/hit.wav", "audio/hit_big.wav", "audio/meow.wav", "audio/yowl.wav", "audio/hiss.wav", "audio/purr.wav", "audio/bark.wav",
  "audio/boost.wav", "audio/pad.wav", "audio/pad_big.wav", "audio/jump.wav", "audio/dodge.wav", "audio/land.wav", "audio/bump.wav",
  "audio/demo.wav", "audio/horn.wav", "audio/crowd.wav", "audio/cheer.wav", "audio/beep.wav", "audio/go.wav", "audio/whistle.wav",
  "audio/move.wav", "audio/select.wav", "audio/locked.wav", "audio/unlock.wav", "audio/boing.wav" };
static const char *const MUSIC[TH_KINDS + 1] = { "audio/music_park.ogg", "audio/music_neon.ogg", "audio/music_beach.ogg",
  "audio/music_snow.ogg", "audio/music_garden.ogg", "audio/music_title.ogg" };
static struct {
  bool on;
  cw_bus music_bus, sfx_bus, crowd_bus;
  cw_res sfx_res[SFX_COUNT], music_res;
  cw_sound sfx[SFX_COUNT];
  cw_voice music, crowd, purr;
  int music_now;
  int cooldown[SFX_COUNT];
  FILE *wav;
  uint32_t wav_frames;
} A = { .music_now = -1 };

/* how long each sound waits before it can play again (ticks): a short
 * thump retriggered every few ticks reads as a buzz */
static const uint8_t COOL[SFX_COUNT] = { 8, 10, 25, 40, 30, 120, 20, 10, 4, 8, 6, 8, 8, 12, 10, 60, 1, 60, 10, 30, 30, 3, 5, 8, 30, 12 };
static void sfx_v(sfx_id id, float volume, float pitch) {
  if (!A.on || A.cooldown[id] > 0) return;
  A.cooldown[id] = COOL[id];
  cw_audio_play(A.sfx[id], &(cw_play_desc){ .bus = A.sfx_bus, .volume = volume, .pitch = pitch });
}
static void sfx(sfx_id id, float volume) { sfx_v(id, volume, 1); }
static void sfx_at(sfx_id id, t3_vec3 at, float volume, float pitch) {
  if (!A.on || A.cooldown[id] > 0) return;
  A.cooldown[id] = COOL[id];
  cw_play_desc d = { .bus = A.sfx_bus, .volume = volume, .pitch = pitch, .spatial = true };
  d.space = (cw_voice_3d){ .position = at, .model = CW_ATTEN_INVERSE, .ref_distance = 14, .max_distance = 140, .rolloff = 0.5f };
  cw_audio_play(A.sfx[id], &d);
}

static void music(int which) {
  if (!A.on || which == A.music_now) return;
  if (A.music_now >= 0) cw_voice_stop(A.music, 0.6f);
  A.music_now = which;
  A.music_res = cw_res_load(MUSIC[which], 0);
  cw_sound s = cw_res_audio_sound(A.music_res, &(cw_sound_desc){ .mode = CW_SOUND_STREAM, .bus = A.music_bus });
  A.music = cw_audio_play(s, &(cw_play_desc){ .loop = true, .fade_in = 1.0f, .bus = A.music_bus });
}

/* the player's output from the pause screen: headphones filter the nearest
 * spatial voices with the HRTF (a hit behind you is heard behind you),
 * speakers pan them. The HRTF's voice limit follows effects detail. */
static void sound_apply(void) {
  if (!A.on) return;
  cw_audio_set_hrtf_voice_limit(cw_quality_count(16, "hrtf_voices"));
  cw_audio_set_output(SAVE.sound ? CW_AUDIO_HEADPHONES : CW_AUDIO_SPEAKERS);
}

static void audio_init(void) {
  /* dev aid: PUG_AUDIO_WAV=file renders the mix offline, one frame of
   * samples per rendered frame, into a WAV (deterministic runs: checking the
   * game's own sound without a device or a browser in the way) */
  const char *wav = getenv("PUG_AUDIO_WAV");
  A.on = getenv("PUG_NO_AUDIO") == NULL && cw_audio_init(&(cw_audio_desc){ .offline = wav != NULL });
  if (A.on && wav) {
    A.wav = fopen(wav, "wb");
    if (A.wav) fwrite((uint8_t[44]){ 0 }, 1, 44, A.wav); /* the header is written at shutdown */
  }
  if (!A.on) return;
  A.music_bus = cw_bus_create("music", CW_AUDIO_MASTER);
  A.sfx_bus = cw_bus_create("sfx", CW_AUDIO_MASTER);
  A.crowd_bus = cw_bus_create("crowd", CW_AUDIO_MASTER);
  cw_bus_set_volume(A.music_bus, 0.3f);
  cw_bus_set_volume(A.crowd_bus, 0.45f);
  const char *mute = getenv("PUG_MUTE"); /* dev aid: music, sfx and/or crowd, to listen to the rest */
  if (mute && strstr(mute, "music")) cw_bus_set_volume(A.music_bus, 0);
  if (mute && strstr(mute, "sfx")) cw_bus_set_volume(A.sfx_bus, 0);
  if (mute && strstr(mute, "crowd")) cw_bus_set_volume(A.crowd_bus, 0);
  cw_bus_add_fx(CW_AUDIO_MASTER, &(cw_fx_desc){ .type = CW_FX_LIMITER, .limiter = { -1, 0.1f } });
  for (int i = 0; i < SFX_COUNT; i++) {
    A.sfx_res[i] = cw_res_load(SFX_FILES[i], 0);
    A.sfx[i] = cw_res_audio_sound(A.sfx_res[i], &(cw_sound_desc){ .mode = CW_SOUND_SAMPLE, .max_voices = 4, .bus = A.sfx_bus });
  }
  sound_apply();
}

static void crowd_bed(bool on) {
  if (!A.on) return;
  if (on && CW_HANDLE_IS_NULL(A.crowd)) A.crowd = cw_audio_play(A.sfx[SFX_CROWD], &(cw_play_desc){ .loop = true, .fade_in = 1.5f, .bus = A.crowd_bus });
  if (!on && !CW_HANDLE_IS_NULL(A.crowd)) {
    cw_voice_stop(A.crowd, 0.8f);
    A.crowd = (cw_voice){ 0 };
  }
}

/* ── devices: the engine says which one each player used last ──────── */

/* P1's device, as the engine's prompts see it (cartwheel/prompt.h): it picks
 * the prompts, the touch controls and whether the pointer drives the menus.
 * Asked once a frame in update (prompts are presentation, never the fixed
 * tick); input.mode publishes it (0 mouse, 1 pad, 2 keys, 3 touch). */
static cw_prompt_device p1_device = CW_PROMPT_PAD;
static int32_t input_mode = 1;
/* the one switch for the game's own on-screen touch controls (a host that
 * draws its own overlay, wasmcart's doctrine, would turn this off) */
static bool touch_controls = true;
static int TOUCH_STICK = -1, TOUCH_JUMP = -1, TOUCH_BOOST = -1, TOUCH_SLIDE = -1, TOUCH_CAM = -1;
static uint32_t prev_mouse_buttons;
static float prev_mx, prev_my;
static bool mouse_clicked, mouse_moved, pointer_now;

static void read_mouse(void) {
  const cw_raw_input *in = cw_input_raw();
  /* the engine turns the primary finger into the mouse (cw_app_desc.touch_pointer):
   * a tap is a click in the menus */
  mouse_clicked = (in->mouse_buttons & 1) && !(prev_mouse_buttons & 1);
  mouse_moved = (in->mouse_x != prev_mx || in->mouse_y != prev_my) && in->mouse_present && prev_mx + prev_my != 0;
  prev_mouse_buttons = in->mouse_buttons;
  prev_mx = in->mouse_x;
  prev_my = in->mouse_y;
  pointer_now = mouse_clicked || in->mouse_from_touch;
  for (int t = 0; t < CW_MAX_TOUCHES; t++) pointer_now |= in->touches[t].active || in->touches[t].tapped;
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
  /* the game binds no keys: a raw key a host passes outside its keymap draws as the pad (only this game's own
   * forcing is undone each frame, so a test's forced device stands) */
  static bool as_pad;
  if (as_pad) cw_prompt_force_device(0, CW_PROMPT_NONE), as_pad = false;
  p1_device = cw_prompt_device_of(0);
  if (p1_device == CW_PROMPT_KEYBOARD) cw_prompt_force_device(0, p1_device = CW_PROMPT_PAD), as_pad = true;
  input_mode = p1_device == CW_PROMPT_PAD ? 1 : p1_device == CW_PROMPT_TOUCH ? 3 : 0;
}
static bool on_touch(void) { return p1_device == CW_PROMPT_TOUCH; }
/* a pad (the keyboard is pad 1 through the host) reads glyphs; the mouse and touch click or tap what they see */
static bool shows_glyphs(void) { return p1_device == CW_PROMPT_PAD; }
/* the pointer drives the menus: P1 clicks or taps (now, or as the device in use), or the mouse just moved */
static bool pointer_menus(void) { return !shows_glyphs() || mouse_moved || pointer_now; }
static cw_vec2 mouse_canvas(void) {
  const cw_raw_input *in = cw_input_raw();
  return cw_r2d_window_to_canvas(cw_v2(in->mouse_x, in->mouse_y));
}

static bool any_pressed(cw_action a) {
  for (int p = 0; p < 4; p++)
    if (cw_action_just_pressed(p, a)) return true;
  return false;
}
static bool m_confirm(void) { return any_pressed(G.m_ok); }
static bool m_back(void) { return any_pressed(G.a_esc); }
static int m_dx(void) { return (any_pressed(G.m_right) ? 1 : 0) - (any_pressed(G.m_left) ? 1 : 0); }
static int m_dy(void) { return (any_pressed(G.m_down) ? 1 : 0) - (any_pressed(G.m_up) ? 1 : 0); }

/* ── save data ──────────────────────────────────────────────────────── */

/* The save is the engine's save store (cartwheel/save.h) over the app's save data, with one slot, "progress", that
 * holds save_data. A field added at the end of save_data needs nothing: an older slot loads with it at 0. Change
 * PROGRESS_VERSION (and give cw_save_read a migrate hook) only for a change a prefix copy cannot follow. */
#define PROGRESS_VERSION 1
static uint8_t save_block[sizeof(save_data) + 4096]; /* room for the slot to grow and for more slots */

/* Before the store the save data was one struct, legacy_save (versions 1 and 2). A block holding one is read once,
 * carried to version 2 and written into the "progress" slot (save_legacy). */
#define LEGACY_MAGIC 0x42475550u /* 'PUGB' */
#define LEGACY_VERSION 2
typedef struct legacy_save {
  uint32_t magic;
  uint16_t version, size;
  uint32_t checksum; /* FNV-1a over everything after this field */
  uint8_t won[STADIUMS], shown[STADIUMS];
  uint8_t slot[MAXP], coat[MAXP], hat[MAXP], trail[MAXP];
  uint8_t secs_i, cup_next, pad[2];
  uint8_t sound, spare;
  int32_t best_margin[STADIUMS];
  uint8_t text_scale, spare2[3]; /* version 2 */
} legacy_save;
#define LEGACY_HEAD offsetof(legacy_save, won) /* what follows the header is save_data's start, byte for byte */
#define SAVE_V1_SIZE offsetof(legacy_save, text_scale) /* a version 1 save ends before the text settings */
_Static_assert(sizeof(save_data) >= sizeof(legacy_save) - LEGACY_HEAD, "save_data only grows");
static legacy_save L;
/* FNV-1a over the first n bytes after the checksum, xor the version and size */
static uint32_t legacy_sum(size_t n) {
  const uint8_t *b = (const uint8_t *)&L + LEGACY_HEAD;
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n - LEGACY_HEAD; i++) h = (h ^ b[i]) * 16777619u;
  return h ^ (L.version | (uint32_t)L.size << 16);
}
static int32_t dbg_migrated;
static bool legacy_upgrade(void) {
  /* a version 1 save (no text settings) carries over with the defaults */
  if (L.magic == LEGACY_MAGIC && L.version == 1 && L.size == SAVE_V1_SIZE && L.checksum == legacy_sum(SAVE_V1_SIZE)) {
    memset((uint8_t *)&L + SAVE_V1_SIZE, 0, sizeof L - SAVE_V1_SIZE);
    L.version = LEGACY_VERSION;
    L.size = (uint16_t)sizeof L;
    L.checksum = legacy_sum(sizeof L);
    dbg_migrated = 1;
  }
  return L.magic == LEGACY_MAGIC && L.version == LEGACY_VERSION && L.size == sizeof L && L.checksum == legacy_sum(sizeof L);
}
static bool save_imported;
static void save_legacy(cw_save_store *st, const void *old, size_t n, void *u) {
  (void)u;
  if (getenv("CW_TEST_SAVE_NO_IMPORT")) return; /* the save gate's control: an old save is lost */
  memset(&L, 0, sizeof L);
  memcpy(&L, old, n < sizeof L ? n : sizeof L);
  if (!legacy_upgrade()) {
    cw_warn("pugball: save data rejected (magic %08x version %u), starting fresh", L.magic, L.version);
    return;
  }
  save_imported = cw_save_write(st, "progress", PROGRESS_VERSION, (const uint8_t *)&L + LEGACY_HEAD, sizeof L - LEGACY_HEAD);
}

static uint32_t gfx_saved(void) { return SAVE.pad[0] | (uint32_t)SAVE.pad[1] << 8; }
static void save_write(void) {
  uint32_t q = cw_quality_saved();
  if (q) {
    SAVE.pad[0] = (uint8_t)q;
    SAVE.pad[1] = (uint8_t)(q >> 8);
  }
  SAVE.text_scale = cw_text_scale_saved();
  cw_save_store *st = cw_save_app_store(NULL, NULL);
  if (st && cw_save_write(st, "progress", PROGRESS_VERSION, &SAVE, sizeof SAVE)) cw_save_commit();
}
static void save_reset(void) {
  memset(&SAVE, 0, sizeof SAVE);
  SAVE.shown[0] = 1;
  SAVE.secs_i = 2;
  static const uint8_t SL[MAXP] = { SLOT_HUMAN, SLOT_PRO, SLOT_PRO, SLOT_PRO, SLOT_OFF, SLOT_OFF };
  for (int i = 0; i < MAXP; i++) {
    SAVE.slot[i] = SL[i];
    SAVE.coat[i] = (uint8_t)(i % PUG_KINDS);
    SAVE.hat[i] = (uint8_t)(i == 0 ? HAT_CAP : (i % 3 == 1 ? HAT_BEANIE : HAT_NONE));
    SAVE.trail[i] = TRAIL_FIRE;
  }
}
static void save_check(void) {
  cw_save_store *st = cw_save_app_store(save_legacy, NULL);
  cw_save_result r = st ? cw_save_read(st, "progress", PROGRESS_VERSION, &SAVE, sizeof SAVE, NULL, NULL) : CW_SAVE_NONE;
  if (r == CW_SAVE_NONE || r == CW_SAVE_DISCARDED || r == CW_SAVE_NEWER) save_reset();
  if (save_imported) cw_save_commit(); /* the old struct, now a store */
  for (int i = 0; i < MAXP; i++) {
    if (SAVE.slot[i] >= SLOT_KINDS) SAVE.slot[i] = SLOT_PRO;
    if (SAVE.coat[i] >= PUG_KINDS) SAVE.coat[i] = 0;
    if (SAVE.hat[i] >= HAT_KINDS) SAVE.hat[i] = 0;
    if (SAVE.trail[i] >= TRAIL_KINDS) SAVE.trail[i] = 0;
  }
  if (SAVE.secs_i > 2) SAVE.secs_i = 2;
}
static bool stadium_open(int i) { return i == 0 || (i < STADIUMS && SAVE.won[i - 1]); }
/* the select's tiles: the Exhibition plays any stadium from the first day (a party game is not gated); the Pug Cup
 * still opens its fixtures one by one, and its wins unlock the hats and trails. sw exhibition_locked 1 brings the old
 * padlocks back to the Exhibition (a gate's control) */
static int sw_exhibition_locked;
static bool tile_open(int i) { return (G.mode == MODE_EXHIBITION && !sw_exhibition_locked) || stadium_open(i); }
/* hats unlock with the Cup: cap and beanie from the start, then one per fixture won */
static bool hat_open(int h) {
  static const int NEED[HAT_KINDS] = { 0, 0, 5, 1, 0, 3 }; /* fixtures won */
  int won = 0;
  for (int i = 0; i < STADIUMS; i++) won += SAVE.won[i];
  return won >= NEED[h];
}
static bool trail_open(int t) {
  int won = 0;
  for (int i = 0; i < STADIUMS; i++) won += SAVE.won[i];
  return t <= won;
}
static void save_preset(int n) {
  save_reset();
  for (int i = 0; i < n && i < STADIUMS; i++) SAVE.won[i] = SAVE.shown[i] = 1;
  if (n < STADIUMS) SAVE.shown[n] = 1;
  save_write();
}
static int32_t dbg_unlocked, dbg_won;
static void save_fields(void) {
  dbg_unlocked = dbg_won = 0;
  for (int i = 0; i < STADIUMS; i++) {
    dbg_unlocked += stadium_open(i);
    if (SAVE.won[i]) dbg_won |= 1 << i;
  }
}
static void cmd_progress(int argc, const char **argv, cw_reply *r) {
  if (argc >= 3 && !strcmp(argv[1], "preset")) {
    int n = atoi(argv[2]);
    if (n < 0 || n > STADIUMS) {
      cw_reply_raw(r, "{\"error\":\"progress preset <0..5>\"}");
      return;
    }
    save_preset(n);
  }
  save_fields();
  cw_reply_printf(r, "{\"unlocked\":%d,\"won\":%d,\"checksum\":%u}", dbg_unlocked, dbg_won, cw_hash32(&SAVE, sizeof SAVE, CW_HASH32_INIT));
}

/* ── scenes and matches ─────────────────────────────────────────────── */

static cw_node find_type(cw_node n, const char *type) {
  if (cw_node_is(n, type)) return n;
  for (int i = 0;; i++) {
    cw_node c = cw_node_child(n, i);
    if (!cw_node_valid(c)) return (cw_node){ 0 };
    cw_node r = find_type(c, type);
    if (cw_node_valid(r)) return r;
  }
}

static void load_scene(int index) {
  cw_tree *t = cw_scene_app_tree();
  fx_reset();
  scenery_reset();
  world_reset();
  if (cw_node_valid(G.scene)) cw_node_free(G.scene);
  char path[64];
  if (index) snprintf(path, sizeof path, "scenes/stadium%d.cwscene", index);
  else snprintf(path, sizeof path, "scenes/title.cwscene");
  G.scene = cw_scene_instance_path(path);
  if (CW_HANDLE_IS_NULL(G.scene)) {
    cw_error("pugball: %s failed to load", path);
    return;
  }
  cw_node_add_child(cw_tree_root(t), G.scene);
  G.info = cw_node_data(G.scene, "Stadium");
  G.camera = find_type(G.scene, "Camera3D");
  /* The replacement camera starts with tick interpolation enabled. Re-enter
   * chase mode so render-time poses are not overwritten by that snapshot. */
  G.chase_on = false;
  memset(G.cf_live, 0, sizeof G.cf_live);
  for (int k = 0; k < 4; k++) G.cams[k] = (cw_node){ 0 };
  if (G.nviews) {
    cw_pipeline_set_views(cw_pipeline_of(cw_scene_app_tree()), NULL, 0);
    G.nviews = 0;
  }
  if (cw_node_valid(G.camera)) cw_node_set(G.camera, "interpolate", cw_val_bool(true));
  G.sun = cw_node_get(G.scene, "Sun");
  cw_value ext = { 0 };
  G.sun_extent = G.sun_extent_set = cw_node_valid(G.sun) && cw_node_get_prop(G.sun, "shadow_extent", &ext) ? (float)ext.f : 28;
  G.sun_cascades = cw_node_valid(G.sun) && cw_node_get_prop(G.sun, "shadow_cascades", &ext) ? (int)ext.i : 0;
  G.sun_far = cw_node_valid(G.sun) && cw_node_get_prop(G.sun, "shadow_far", &ext) ? (float)ext.f : 140;
  G.stadium = index;
  G.cam_snap = true;
}

/* how dark the stadium's sky is (its ProceduralSky's hour): 1 at night, when
 * the floodlights carry the pitch; 0 by day */
static float night(void) {
  cw_node sky = find_type(G.scene, "ProceduralSky");
  cw_value h = { 0 };
  if (!cw_node_valid(sky) || !cw_node_get_prop(sky, "time_of_day", &h)) return 0;
  return h.f >= 19.5 || h.f < 5.5 ? 1 : 0;
}

static int sheet_pad[MAXP]; /* the team sheet's pads, kept through a Cup fixture */
static void assign_humans(void) {
  for (int i = 0; i < MAXP; i++) G.human_of[i] = G.slot[i] == SLOT_HUMAN ? G.pad_of[i] : -1;
}
/* the team sheet's pads: a slot made a player takes the lowest free pad */
static int free_pad(void) {
  for (int p = 0; p < 4; p++) {
    bool used = false;
    for (int i = 0; i < MAXP; i++) used |= G.slot[i] == SLOT_HUMAN && G.pad_of[i] == p;
    if (!used) return p;
  }
  return -1;
}
static int slot_of_pad(int p) {
  for (int i = 0; i < MAXP; i++)
    if (G.slot[i] == SLOT_HUMAN && G.pad_of[i] == p) return i;
  return -1;
}
/* pads in slot order (a save from before pads had slots, and the Cup) */
static void pads_in_order(void) {
  int k = 0;
  for (int i = 0; i < MAXP; i++) {
    G.pad_of[i] = -1;
    if (G.slot[i] == SLOT_HUMAN) {
      if (k < 4) G.pad_of[i] = k++;
      else G.slot[i] = SLOT_PRO; /* four pads at most */
    }
  }
}
static int humans(void) {
  int n = 0;
  for (int i = 0; i < MAXP; i++) n += G.human_of[i] >= 0;
  return n;
}

/* ── the goal replay ────────────────────────────────────────────────────
 * The last 3 s before a goal (and a beat after), kept as whole sim states
 * and shown again at under half speed from cinematic cameras once the
 * celebration is over. It is presentation only: the match (G.S) is not
 * touched, the states are copies, and the in-between ticks are blended for
 * the slow motion. Any button skips it. */
#define REPLAY_N 220      /* ticks kept: 180 before the goal, 40 after */
#define REPLAY_AFTER 40
#define REPLAY_AT 170     /* PH_GOAL tick it starts on (the goal cam has had its say) */
#define REPLAY_SPEED 0.45f
static struct {
  sim hist[REPLAY_N];
  int n, head;
  sim view;              /* the state being shown */
  float t;               /* playback position in kept ticks */
  int shown;             /* the last kept tick whose events went out */
  int count;             /* replays shown this match (a gate field) */
} RP;

static const sim *replay_at(int k) { return &RP.hist[(RP.head - RP.n + k + REPLAY_N) % REPLAY_N]; }
static void replay_record(const sim *s) {
  if (s->phase == PH_KICKOFF && s->phase_ticks <= 1) RP.n = 0; /* never blend across a kickoff */
  if (s->phase == PH_GOAL && s->phase_ticks > REPLAY_AFTER) return;
  RP.hist[RP.head] = *s;
  RP.head = (RP.head + 1) % REPLAY_N;
  if (RP.n < REPLAY_N) RP.n++;
}
static t3_vec3 v3lerp(t3_vec3 a, t3_vec3 b, float t) { return v3add(a, v3mul(v3sub(b, a), t)); }
static t3_quat qnlerp(t3_quat a, t3_quat b, float t) {
  if (a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0) b = (t3_quat){ -b.x, -b.y, -b.z, -b.w };
  t3_quat q = { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t };
  float l = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
  return l > 0 ? (t3_quat){ q.x / l, q.y / l, q.z / l, q.w / l } : a;
}
/* the shown state at the playback position: kept tick k blended toward k+1;
 * a tick's events go out once, when playback reaches it */
static void replay_view(void) {
  int k = (int)RP.t;
  float f = RP.t - (float)k;
  const sim *a = replay_at(k), *b = replay_at(k + 1 < RP.n ? k + 1 : k);
  RP.view = *a;
  for (int i = 0; i < MAXP; i++) {
    RP.view.p[i].p = v3lerp(a->p[i].p, b->p[i].p, f);
    RP.view.p[i].v = v3lerp(a->p[i].v, b->p[i].v, f);
    RP.view.p[i].q = qnlerp(a->p[i].q, b->p[i].q, f);
  }
  RP.view.ball = v3lerp(a->ball, b->ball, f);
  RP.view.ball_v = v3lerp(a->ball_v, b->ball_v, f);
  if (k == RP.shown) RP.view.ev_n = 0;
  RP.shown = k;
}
static void replay_start(void) {
  G.state = GS_REPLAY;
  G.state_ticks = 0;
  RP.t = 0;
  RP.shown = -1;
  RP.count++;
  replay_view();
  G.cam_snap = true;
}
static void replay_end(void) {
  G.state = GS_MATCH;
  G.state_ticks = 0;
  G.cam_snap = true;
  RP.n = 0;
}

/* hit-stop: a hard touch or a demolition holds the whole match (both teams, the cat, the clock, the particles) for 2
 * to 4 ticks, so the hit lands. The match only pauses: every tick of it is the same, so a replay is unchanged */
#define HIT_STOP_K 0.7f
static int32_t hitstop_on = 1, hitstop_hold, hitstop_cool, hitstops, hitstop_held; /* sw hitstop 0: none (the control); holds this match, and the ticks held */
static int32_t ball_r_cm; /* the cat's radius, cm (debug ball.radius: BIG CAT) */
static bool hitstop_frame;                     /* this tick is held */
static void start_match(int stadium) {
  load_scene(stadium);
  bool on[MAXP];
  for (int i = 0; i < MAXP; i++) on[i] = G.slot[i] != SLOT_OFF;
  assign_humans();
  int secs = MATCH_SECS[G.secs_i];
  const char *ps = getenv("PUG_SECS");
  if (ps && atoi(ps) > 0) secs = atoi(ps);
#ifdef PUGBALL_CUP_TEST
  if (G.mode == MODE_CUP) secs = 6;
#endif
  sim_rules_size(G.mode == MODE_CUP ? RULES_NORMAL : G.rules);
  hitstops = hitstop_hold = hitstop_cool = hitstop_held = 0;
  if (getenv("PUG_HITSTOP")) hitstop_on = atoi(getenv("PUG_HITSTOP")) != 0; /* PUG_HITSTOP=0: the match never holds (a gate's control) */
  sim_init(&G.S, on, secs, 1000u + (uint32_t)stadium * 7919u);
  sim_set_rules(&G.S, G.mode == MODE_CUP ? RULES_NORMAL : G.rules); /* (the Cup plays straight) */
  RP.n = RP.head = RP.count = 0;
  for (int i = 0; i < MAXP; i++) ai_reset(&G.ai[i], i, (uint32_t)stadium + 1);
#ifdef PUGBALL_DEMO_TEST
  /* the demolition gate's stage: the red pug parked 16 m dead ahead of blue 1,
   * the cat well out of the way */
  {
    const pug *a = &G.S.p[0];
    t3_vec3 f = pug_fwd(a);
    sim_place_pug(&G.S, 1, a->p.x + f.x * 16, a->p.z + f.z * 16, 0);
    sim_place_ball(&G.S, (t3_vec3){ -15, RB, 22 });
  }
#endif
  int theme = G.info ? G.info->theme : 0;
  world_build(G.scene, &G.S, theme, G.look);
  fx_init(G.scene, theme);
  for (int i = 0; i < MAXP; i++) fx_set_trail(i, G.look[i].trail);
  scenery_build(G.scene, theme, G.info ? (uint32_t)G.info->seed : 1u);
  scenery_floodlights(night());
  G.state = GS_MATCH;
  G.state_ticks = 0;
  G.mvp = -1;
  apply_quality();
  music(theme);
  crowd_bed(true);
  /* A stadium's first match brings programs nothing drew yet (its sky and its surfaces), and
   * their first render compiled them all in one frame: over a second of a frozen window on a laptop. The engine's
   * loading phase compiles them a few a frame under its loading screen instead, from the next frame; no tick runs
   * meanwhile and a test does it inside one frame, so the match is the same tick for tick. (The match itself builds
   * in tens of milliseconds, here.) Inside the start-up warm-up its own shader phase does it. */
  if (!cw_loading_active()) cw_loading_begin(NULL, NULL);
}

/* the title backdrop: the park, the pugs on parade. It builds in TITLE_STAGES stages (0 first, in order), so the
 * start-up warm-up can run one a frame under the engine's loading screen; enter_title runs them all at once. The
 * stages do the same work in the same order either way. */
enum { TITLE_STAGES = WORLD_PARTS + 3 };
static pug_look title_looks[MAXP];
static void enter_title_stage(int stage) {
  if (stage == 0) { /* the scene and the sim (the first sim builds the arena's collision world) */
    load_scene(0);
    bool on[MAXP] = { true, true, true, true, true, true };
    sim_rules_size(RULES_NORMAL);
    sim_init(&G.S, on, 300, 5);
    for (int i = 0; i < MAXP; i++) title_looks[i] = G.look[i];
  } else if (stage <= WORLD_PARTS) world_build_part(G.scene, &G.S, TH_PARK, title_looks, stage - 1);
  else if (stage == WORLD_PARTS + 1) fx_init(G.scene, TH_PARK);
  else {
    scenery_build(G.scene, TH_PARK, 7);
    apply_quality(); /* the sun's cascades */
    G.state = GS_TITLE;
    G.state_ticks = 0;
    music(TH_KINDS);
    crowd_bed(false);
  }
}
static void enter_title(void) {
  for (int k = 0; k < TITLE_STAGES; k++) enter_title_stage(k);
}

static void enter_stadium_select(void) {
  G.state = GS_STADIUM;
  G.state_ticks = 0;
  G.unlock_tile = -1;
  G.bump_ticks = 0;
  for (int i = 1; i < STADIUMS && G.mode == MODE_CUP; i++) /* (the Exhibition has every stadium open) */
    if (stadium_open(i) && !SAVE.shown[i]) {
      SAVE.shown[i] = 1;
      save_write();
      G.unlock_tile = i;
      G.unlock_ticks = 0;
      G.cursor = i;
      break;
    }
}

/* the Pug Cup fixture: you and CPU teammates against the stadium's CPUs */
static void begin_cup(int stadium) {
  G.mode = MODE_CUP;
  load_scene(stadium);
  int n = CUP_SIZE[stadium - 1], lvl = G.info ? G.info->cpu_level : 0;
  for (int i = 0; i < MAXP; i++) {
    int team = i & 1, k = i / 2;
    if (k >= n) G.slot[i] = SLOT_OFF;
    else if (i == 0) G.slot[i] = SLOT_HUMAN;
    else G.slot[i] = team == TEAM_BLUE ? SLOT_PRO : SLOT_ROOKIE + lvl;
  }
  pads_in_order();
  start_match(stadium);
}

/* ── debug channel ──────────────────────────────────────────────────── */

static int pending_stadium = -1;
/* split screen's first kickoff: the views that showed their player how to
 * drive this frame (hud.how_views); sw split_how 0 leaves the line out of
 * split screen, as the game once did (the control of tests/pugball-newcomer.mjs) */
static int32_t how_views, split_how = 1;
/* the kickoff countdown's block on screen and whether it stepped aside from the cat (debug: hud.kick_rect,
 * hud.kick_dodged); sw kick_dodge 0 draws it in the middle as before (the kickoff overlay gate's control) */
static cw_rect kick_rect;
static int32_t kick_dodged, kick_dodge = 1;
static int32_t kick_rect_dbg[4]; /* x, y, w, h in canvas pixels */
static int32_t kick_cat[3];      /* the cat on screen at the kickoff: x, y, radius (canvas pixels; radius 0 off screen) */
static int32_t cam_posts = 1, cam_post_pulls; /* the camera's goal-post test (chase_view) */
static int32_t pug_seen;                     /* P1's pug in its picture, nothing of a goal frame in front of it (cam.pug_seen) */
static float cam_near_k = 1;                 /* 1: the camera at its full distance; 0: pulled all the way in (cam.near_k) */
static int32_t fov_kick = 1;                   /* sw fov_kick 0: a fixed field of view, as before */
/* motion blur at speed (PostProcess motion_blur: High and up by the engine, off with the player's reduced motion): the
 * shutter opens with P1's pug from 14 m/s to supersonic, so a fast run smears the stands past the edges of the
 * picture and play at an ordinary pace stays sharp. One view only: the post chain is the scene's, and split screen's
 * views are small. sw blur 0: never (the control) */
static bool blur_sw = true;
static int32_t blur_milli;   /* cam.blur: the shutter this frame, x1000 (0: the pass off) */
static uint64_t blur_frame;  /* the play camera set it this frame (blur_end turns it off when nothing did) */
static cw_node blur_scene, blur_post; /* the scene whose PostProcess it is */
static void blur_set(float shutter) {
  if (blur_scene.id != G.scene.id) { /* a new scene: its PostProcess starts with no blur */
    blur_scene = G.scene;
    blur_post = cw_node_valid(G.scene) ? find_type(G.scene, "PostProcess") : (cw_node){ 0 };
    blur_milli = 0;
  }
  int32_t milli = (int32_t)(shutter * 1000 + 0.5f);
  if (milli == blur_milli || !cw_node_valid(blur_post)) return;
  cw_node post = blur_post;
  cw_node_set(post, "motion_blur", cw_val_bool(milli > 0));
  if (milli > 0) cw_node_set(post, "motion_blur_shutter", cw_val_float(shutter));
  blur_milli = milli;
}
static void blur_end(uint64_t frame) {
  if (blur_frame != frame && blur_milli) blur_set(0);
}
static float fov_now;                          /* P1's view's field of view this frame (cam.fov) */
static void cam_posts_sw(int v);
static int32_t kick_dodge_sw(int v) {
  if (v >= 0) kick_dodge = v;
  return kick_dodge;
}
static void cmd_place(int argc, const char **argv, cw_reply *r) {
  if (argc < 4) {
    cw_reply_error(r, "usage: place <x> <z> <yaw>");
    return;
  }
  sim_place_pug(&G.S, 0, (float)atof(argv[1]), (float)atof(argv[2]), (float)atof(argv[3]));
  cw_reply_printf(r, "{\"placed\":[%s,%s,%s]}", argv[1], argv[2], argv[3]);
}
static void cmd_dropball(int argc, const char **argv, cw_reply *r) {
  if (argc < 4) {
    cw_reply_error(r, "usage: dropball <x> <y> <z>");
    return;
  }
  sim_place_ball(&G.S, (t3_vec3){ (float)atof(argv[1]), (float)atof(argv[2]), (float)atof(argv[3]) });
  cw_reply_printf(r, "{\"ball\":[%s,%s,%s]}", argv[1], argv[2], argv[3]);
}
static void cmd_sw(int argc, const char **argv, cw_reply *r) {
  /* split_how 0: no controls line in split views; kick_dodge 0: the kickoff countdown in the middle, over the cat;
   * exhibition_locked 1: the Exhibition's stadiums padlocked until the Cup opens them. Each is the old behaviour (a
   * gate's control) */
  if (argc < 3) {
    cw_reply_error(r, "usage: sw split_how|kick_dodge|exhibition_locked|cam_posts|fov_kick|hitstop|ies|blur|still_grass|grass_movers <0|1>");
    return;
  }
  int v = atoi(argv[2]) != 0;
  if (!strcmp(argv[1], "split_how")) split_how = v;
  else if (!strcmp(argv[1], "kick_dodge")) kick_dodge_sw(v);
  else if (!strcmp(argv[1], "exhibition_locked")) sw_exhibition_locked = v;
  else if (!strcmp(argv[1], "cam_posts")) cam_posts_sw(v);
  else if (!strcmp(argv[1], "fov_kick")) fov_kick = v;
  else if (!strcmp(argv[1], "hitstop")) hitstop_on = v;
  else if (!strcmp(argv[1], "blur")) blur_sw = v;
  else if (!strcmp(argv[1], "still_grass")) scenery_still_grass = v; /* the grass-sway check's control (from the next match) */
  else if (!strcmp(argv[1], "grass_movers")) scenery_no_movers = !v; /* the grass-movers check's control */
  else if (!strcmp(argv[1], "ies")) scenery_flood_profile(v); /* 0: the night floods as plain cones (the IES profile's control) */
  else {
    cw_reply_error(r, "usage: sw split_how|kick_dodge|exhibition_locked|cam_posts|fov_kick|hitstop|ies|blur|still_grass|grass_movers <0|1>");
    return;
  }
  cw_reply_printf(r, "{\"split_how\":%d,\"kick_dodge\":%d,\"exhibition_locked\":%d,\"cam_posts\":%d}", (int)split_how, (int)kick_dodge_sw(-1),
                  sw_exhibition_locked, (int)cam_posts);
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
static void cmd_stadium(int argc, const char **argv, cw_reply *r) {
  int n = argc > 1 ? atoi(argv[1]) : 0;
  if (n < 1 || n > STADIUMS) {
    cw_reply_error(r, "usage: stadium <1..5>: an exhibition there now");
    return;
  }
  pending_stadium = n;
  cw_reply_printf(r, "{\"stadium\":%d}", n);
}

/* ── the app ────────────────────────────────────────────────────────── */

static cw_font font_ui, font_ui_bold, font_title, font_score;

static void cam_frame(cw_tree *t, double alpha, void *user);
static void cmd_camtrace(int argc, const char **argv, cw_reply *r);
static void views_detail(cw_tree *t, double alpha, void *user);

/* the render-time camera log (debug command camtrace2): what is drawn each
 * frame, the camera object's position and the pug's place on screen */
static int camlog;
static void cam_log(cw_tree *t, double a, void *u) {
  (void)t, (void)a, (void)u;
  if (!camlog || !cw_node_valid(G.camera)) return;
  int me = -1;
  for (int i = 0; i < MAXP; i++)
    if (G.human_of[i] >= 0) { me = i; break; }
  if (me < 0 || G.state != GS_MATCH) return;
  t3_object *c = cw_node3d_object(G.camera);
  if (!c) return;
  t3_quat q = c->quaternion;
  t3_vec3 qu = { q.x, q.y, q.z };
#define QROT(v) v3add(v3add(v, v3mul(v3mul(v3cross(qu, v), 2), q.w)), v3cross(qu, v3mul(v3cross(qu, v), 2)))
  t3_vec3 fw = QROT(((t3_vec3){ 0, 0, -1 })), up = QROT(((t3_vec3){ 0, 1, 0 })), rt = v3cross(fw, up);
#undef QROT
  t3_vec3 P = v3add(world_pug_render_pos(me), (t3_vec3){ 0, 0.3f, 0 }), v = v3sub(P, c->position);
  float z = v3dot(v, fw);
  fprintf(stderr, "pcam %.4f %.4f %.4f %.4f %.5f %.5f\n", cw_time(), c->position.x, c->position.y, c->position.z,
          z > 0.01f ? v3dot(v, rt) / z : 0, z > 0.01f ? v3dot(v, up) / z : 0);
}
static void cmd_camlog(int argc, const char **argv, cw_reply *r) {
  camlog = argc > 1 ? atoi(argv[1]) : !camlog;
  cw_reply_printf(r, "{\"camtrace2\":%d}", camlog);
}

pug_dev DEV;
static void dev_env(void) {
  DEV.tt = getenv("PUG_TT");
  DEV.tt_pug = getenv("PUG_TT_PUG") ? atoi(getenv("PUG_TT_PUG")) : 2;
  DEV.cam_pug = getenv("PUG_CAM_PUG") != NULL;
  DEV.cam_crowd = getenv("PUG_CAM_CROWD") != NULL;
  DEV.cam_cat = getenv("PUG_CAM_CAT") != NULL;
  DEV.no_replay = getenv("PUG_NO_REPLAY") != NULL;
  DEV.record = getenv("PUG_RECORD");
}

static void init(void *u) {
  dev_env();
  (void)u;
  save_check();
  cw_quality_on_change(quality_changed, NULL);
  cw_quality_full_resolution(true); /* Auto gives up detail, never pixels */
  cw_quality_restore(gfx_saved()); /* the player's graphics settings, if they chose any; else Auto */
  cw_text_scale_restore(SAVE.text_scale); /* the player's text size and background, if they chose any */
  cw_quality_auto(true, 19);
#ifdef PUGBALL_PRESET
  save_preset(PUGBALL_PRESET);
#endif
  const char *pp = getenv("PUG_PROGRESS");
  if (pp && atoi(pp) >= 0 && atoi(pp) <= STADIUMS) save_preset(atoi(pp));
  save_fields();
  if (!cw_input_load_bindings_asset("input.cfg")) cw_warn("pugball: input.cfg had errors (see above)");
  cw_input_commit_defaults();
  G.a_fwd = cw_action_find("thr_fwd");
  G.a_back = cw_action_find("thr_back");
  G.a_left = cw_action_find("steer_l");
  G.a_right = cw_action_find("steer_r");
  G.a_pfwd = cw_action_find("pitch_fwd");
  G.a_pback = cw_action_find("pitch_back");
  G.a_jump = cw_action_find("jump");
  G.a_boost = cw_action_find("boost");
  G.a_slide = cw_action_find("slide");
  G.a_ballcam = cw_action_find("ballcam");
  G.a_start = cw_action_find("start");
  G.a_settings = cw_action_find("settings");
  G.a_sound = cw_action_find("sound");
  G.a_esc = cw_action_find("back");
  G.m_left = cw_action_find("m_left");
  G.m_right = cw_action_find("m_right");
  G.m_up = cw_action_find("m_up");
  G.m_down = cw_action_find("m_down");
  G.m_ok = cw_action_find("m_ok");
  G.m_alt = cw_action_find("m_alt");
  G.m_team = cw_action_find("m_team");
  G.m_leave = cw_action_find("m_leave");
  /* on-screen touch controls (logical window coordinates): a floating steer
   * stick on the left half; jump, boost, powerslide and ball cam on the
   * right, thumb-sized and clear of the scoreboard. The stick also throttles
   * (pushed: go; pulled straight back: reverse): human_pin */
  {
    int ww, wh;
    cw_window_size(&ww, &wh);
    float W = (float)ww, H = (float)wh, k = H / 540.0f;
    TOUCH_STICK = cw_touch_add_stick(0, H * 0.3f, W * 0.45f, H * 0.7f, 64 * k, true);
    TOUCH_JUMP = cw_touch_add_button(W - 168 * k, H - 178 * k, 150 * k, 150 * k);
    TOUCH_BOOST = cw_touch_add_button(W - 318 * k, H - 140 * k, 140 * k, 130 * k);
    TOUCH_SLIDE = cw_touch_add_button(W - 168 * k, H - 318 * k, 150 * k, 128 * k);
    TOUCH_CAM = cw_touch_add_button(W - 100 * k, 76 * k, 92 * k, 70 * k);
    char b[24];
    snprintf(b, sizeof b, "touch:%d.left", TOUCH_STICK);
    cw_action_bind_text(G.a_left, b);
    snprintf(b, sizeof b, "touch:%d.right", TOUCH_STICK);
    cw_action_bind_text(G.a_right, b);
    snprintf(b, sizeof b, "touch:%d", TOUCH_JUMP);
    cw_action_bind_text(G.a_jump, b);
    snprintf(b, sizeof b, "touch:%d", TOUCH_BOOST);
    cw_action_bind_text(G.a_boost, b);
    snprintf(b, sizeof b, "touch:%d", TOUCH_SLIDE);
    cw_action_bind_text(G.a_slide, b);
    snprintf(b, sizeof b, "touch:%d", TOUCH_CAM);
    cw_action_bind_text(G.a_ballcam, b);
  }
  cw_action_set_deadzone(G.a_left, 0.12f);
  cw_action_set_deadzone(G.a_right, 0.12f);
  cw_action_set_deadzone(G.a_fwd, 0.05f);
  cw_action_set_deadzone(G.a_back, 0.05f);
  audio_init();
  /* a 10 px distance range at the 48 px bake: room for the HUD's outlines
   * (up to 0.14 of the size on small text) and the titles' under-glow */
  const cw_font_desc fd = { .mode = CW_FONT_SDF, .sdf_padding = 10 };
  font_ui = cw_font_load("fonts/Fredoka-SemiBold.ttf", &fd);
  font_ui_bold = cw_font_load("fonts/Fredoka-Bold.ttf", &fd);
  font_title = cw_font_load("fonts/LilitaOne-Regular.ttf", &fd);
  font_score = cw_font_load("fonts/Bungee-Regular.ttf", &fd);
  /* (the printable English glyphs are prepared in the warm-up: warmup) */

  for (int i = 0; i < MAXP; i++) {
    G.slot[i] = SAVE.slot[i];
    G.look[i] = (pug_look){ SAVE.coat[i], SAVE.hat[i], 0, SAVE.trail[i] };
  }
  pads_in_order();
  memcpy(sheet_pad, G.pad_of, sizeof sheet_pad);
  G.secs_i = SAVE.secs_i;
  G.ballcam = 15;
  for (int k = 0; k < 4; k++) G.ballcam_h[k] = 1;
  G.mvp = -1;
  cw_debug_i32("game.state", &G.state);
  cw_debug_i32("grass.movers", &scenery_grass_movers);
  cw_debug_i32("grass.push_p1", &scenery_grass_push_p1);
  cw_debug_i32("game.mode", &G.mode);
  cw_debug_i32("game.rules", &G.rules);
  cw_debug_i32("feel.hitstops", &hitstops);
  cw_debug_i32("feel.held", &hitstop_held);
  cw_debug_i32("ball.radius", &ball_r_cm);
  cw_debug_i32("game.stadium", &G.stadium);
  cw_debug_i32("match.phase", &G.phase);
  cw_debug_i32("match.clock", &G.clock);
  cw_debug_field("match.score", G.score, CW_DBG_I32, 2);
  cw_debug_i32("match.winner", &G.winner);
  cw_debug_i32("match.mvp", &G.mvp);
  cw_debug_i32("match.replays", &RP.count);
  /* the lighting the last frame drew (render side, not gate fields) */
  cw_debug_i32("light.clustered", &LIT.clustered);
  cw_debug_i32("light.shadowed", &LIT.shadowed);
  cw_debug_i32("light.cascades", &LIT.cascades);
  cw_debug_field("ball.pos", G.ball_pos, CW_DBG_I32, 3);
  cw_debug_field("players.pos", G.pos, CW_DBG_I32, MAXP * 3);
  cw_debug_field("players.slot", G.slots, CW_DBG_I32, MAXP);
  cw_debug_field("players.goals", G.goals, CW_DBG_I32, MAXP);
  cw_debug_field("players.points", G.points, CW_DBG_I32, MAXP);
  cw_debug_field("players.boost", G.boost, CW_DBG_I32, MAXP);
  cw_debug_i32("count.hits", &G.hits);
  cw_debug_i32("count.demos", &G.demos);
  cw_debug_i32("count.jumps", &G.jumps);
  cw_debug_i32("count.dodges", &G.dodges);
  cw_debug_i32("count.pads", &G.pads);
  cw_debug_i32("count.bounces", &G.bounces);
  cw_debug_i32("ticks", &G.ticks);
  cw_debug_i32("cam.jolts", &cam_jolts);
  cw_debug_i32("cam.ballcam", &G.ballcam); /* bit p: pad p's ball cam */
  cw_debug_i32("cam.views", &G.nviews);  /* split screen: the views drawn (0: one camera) */
  cw_debug_u32("sim.hash", &G.hash);
  cw_debug_f32("perf.frame_ms", &PERF.frame_ms);
  cw_debug_f32("perf.fixed_ms", &PERF.fixed_ms);
  cw_debug_f32("perf.render_ms", &PERF.render_ms);
  cw_debug_f32("perf.gpu_ms", &PERF.gpu_ms);
  cw_debug_f32("perf.max_ms", &PERF.max_rep);
  cw_debug_i32("perf.over16", &PERF.over_rep);
  cw_debug_i32("perf.tier", &quality_tier);
  cw_debug_i32("input.mode", &input_mode); /* 0 mouse, 1 pad, 2 keys, 3 touch */
  cw_debug_u32("state.hash", &G.state_hash);
  cw_debug_u32("tex.hash", &tex_hash);
  cw_debug_u32("scenery.hash", &scenery_hash);
  cw_debug_i32("save.unlocked", &dbg_unlocked);
  cw_debug_i32("save.won", &dbg_won);
  cw_debug_bytes("save.bytes", &SAVE, sizeof SAVE);
  cw_debug_i32("save.migrated", &dbg_migrated);
  cw_debug_bytes("save.progress", &SAVE, sizeof SAVE);
  cw_debug_command("stadium", "stadium <1..5>: an exhibition there now", cmd_stadium);
  cw_debug_i32("hud.how_views", &how_views); /* split screen: the views showing the controls this frame */
  cw_debug_command("sw", "sw split_how|kick_dodge|exhibition_locked|cam_posts|fov_kick|hitstop|ies|blur|still_grass|grass_movers <0|1>: the old behaviour back (the gates controls; still_grass: the pitch without the foliage wind and movers from the next match; grass_movers 0: no grass pushed aside)", cmd_sw);
  cw_debug_field("hud.kick_rect", kick_rect_dbg, CW_DBG_I32, 4);
  cw_debug_i32("hud.kick_dodged", &kick_dodged);
  cw_debug_field("hud.kick_cat", kick_cat, CW_DBG_I32, 3);
  cw_debug_i32("cam.post_pulls", &cam_post_pulls);
  cw_debug_f32("cam.fov", &fov_now);
  cw_debug_i32("lights.ies", &dbg_ies);
  cw_debug_i32("cam.blur", &blur_milli);
  cw_debug_f32("cam.near_k", &cam_near_k);
  cw_debug_i32("cam.pug_seen", &pug_seen);
  cw_debug_command("place", "place <x> <z> <yaw>: P1's pug set down there, at rest (a gate's stage)", cmd_place);
  cw_debug_command("dropball", "dropball <x> <y> <z>: the cat held there at rest, then let go (a gate's stage)", cmd_dropball);
  cw_debug_command("bind", "bind <action> <bindings>: replace an action's bindings (binding text, as input.cfg writes it)", cmd_bind);
  cw_debug_command("camtrace2", "camtrace2 [0|1]: log the drawn camera and the pug's screen place every frame", cmd_camlog);
  cw_tree_add_hook(cw_scene_app_tree(), 2, 10, cam_log, NULL); /* after the nodes write their objects */
  cw_debug_command("camtrace", "camtrace [0|1]: print the chase camera every frame (pcam t eye.xyz pug.sx pug.sy)", cmd_camtrace);
  cw_tree_add_hook(cw_scene_app_tree(), 2, -10, cam_frame, NULL); /* before the nodes write their objects */
  cw_tree_add_hook(cw_scene_app_tree(), 2, 10, views_detail, NULL); /* after the nodes write their objects */
  cw_pipeline_set_views_shared_post(cw_pipeline_of(cw_scene_app_tree()), true); /* split screen: one post chain over the views */
  cw_debug_command("progress", "progress [show | preset <0..5>]: the save data; preset n = Cup fixtures 1..n won", cmd_progress);
  G.state_hash = 2166136261u;
  /* the title and the glyphs come next, in the warm-up (warmup) */
}

/* the end of the warm-up: dev aids that start somewhere other than the title */
static void warmup_done(void) {
  const char *a = getenv("PUG_STADIUM"); /* dev aid: straight into an exhibition */
  if (a && atoi(a) >= 1 && atoi(a) <= STADIUMS) {
    const char *ts = getenv("PUG_TEAM"); /* pugs a side */
    int n = ts ? CW_CLAMP(atoi(ts), 1, 3) : 2;
    for (int i = 0; i < MAXP; i++) G.slot[i] = i / 2 < n ? (i == 0 && !getenv("PUG_CPU_ONLY") ? SLOT_HUMAN : SLOT_ALLSTAR) : SLOT_OFF;
    pads_in_order();
    G.mode = MODE_EXHIBITION;
    start_match(atoi(a));
  }
}

/* ── the warm-up (cw_app_desc.warmup): the glyphs and the title, before the first playable frame ──
 * Init used to do all of it at once in the first frame: the four fonts' printable glyphs (their distance fields take
 * about half a second on a laptop), then the title backdrop (the park's collision world, six pugs and their coat
 * textures, the crowd), and that first frame held the window for most of a second with nothing on it. Now
 * it runs a piece a frame under the engine's loading screen, each a few tens of milliseconds: the glyphs in runs of
 * WARM_GLYPHS, then the title's stages (enter_title_stage). The engine's shader phase that follows
 * (src/scene/runner.c) compiles the title's programs a slice a frame under the same bar. The order of the work is the
 * same as before, so the glyph atlases, the textures (tex.hash) and the scene are the same; a test does the whole
 * warm-up inside its first frame. */
enum { WARM_GLYPH_LO = 32, WARM_GLYPH_HI = 126, WARM_GLYPHS = 24, WARM_FONTS = 4 };
enum { WARM_RUNS = (WARM_GLYPH_HI - WARM_GLYPH_LO + WARM_GLYPHS) / WARM_GLYPHS };
enum { WARM_STEPS = WARM_FONTS * WARM_RUNS + TITLE_STAGES };
static bool warmup(void *u) {
  (void)u;
  static int k;
  if (k < WARM_FONTS * WARM_RUNS) {
    /* SDF glyphs made now, so a new score or result never makes them mid-game */
    const cw_font ui_fonts[WARM_FONTS] = { font_ui, font_ui_bold, font_title, font_score };
    int lo = WARM_GLYPH_LO + (k % WARM_RUNS) * WARM_GLYPHS, hi = lo + WARM_GLYPHS - 1;
    cw_font_preload_range(ui_fonts[k / WARM_RUNS], lo, hi > WARM_GLYPH_HI ? WARM_GLYPH_HI : hi);
  } else enter_title_stage(k - WARM_FONTS * WARM_RUNS);
  k++;
  cw_loading_set(k, WARM_STEPS, k < WARM_FONTS * WARM_RUNS ? CW_LOAD_ASSETS : CW_LOAD_SCENE);
  if (k < WARM_STEPS) return false;
  warmup_done();
  return true;
}

/* ── player input on the pitch ──────────────────────────────────────── */

static int8_t q127(float v) { return (int8_t)(cw_clampf(v, -1, 1) * 127.0f); }

static pin human_pin(int slot) {
  int p = G.human_of[slot];
  pin in = { 0 };
  in.thr = q127(cw_action_strength(p, G.a_fwd) - cw_action_strength(p, G.a_back));
  in.steer = q127(cw_input_axis(p, G.a_left, G.a_right));
  in.pitch = q127(cw_input_axis(p, G.a_pfwd, G.a_pback));
  if (cw_action_pressed(p, G.a_jump)) in.btn |= PB_JUMP;
  if (cw_action_pressed(p, G.a_boost)) in.btn |= PB_BOOST;
  if (cw_action_pressed(p, G.a_slide)) in.btn |= PB_SLIDE;
  /* the touch stick throttles too: pushed anywhere goes, pulled straight back
   * reverses; it only pitches the instant a jump is pressed (the dodge's
   * direction), so pushing it to drive never noses a jump into the floor */
  if (p == 0 && cw_touch_control_active(TOUCH_STICK)) {
    cw_vec2 v = cw_touch_stick_value(TOUCH_STICK);
    float mag = sqrtf(v.x * v.x + v.y * v.y);
    if (in.thr == 0 && mag > 0.3f) in.thr = v.y > 0.7f && fabsf(v.x) < 0.55f ? -127 : 127;
    const pug *u = &G.S.p[slot];
    bool jump_now = (in.btn & PB_JUMP) && !(u->last_btn & PB_JUMP);
    in.pitch = jump_now && mag > 0.35f ? q127(v.y) : 0;
  }
  return in;
}

/* ── camera (fixed tick: identical on every host) ─────────────────── */

static int focus_slot(void) {
  for (int i = 0; i < MAXP; i++)
    if (G.human_of[i] >= 0) return i;
  return -1;
}

/* a critically damped spring: x chases target with angular frequency w */
static void spring3(t3_vec3 *x, t3_vec3 *v, t3_vec3 target, float w) {
  const float dt = 1.0f / 60;
  t3_vec3 a = v3sub(v3mul(v3sub(target, *x), w * w), v3mul(*v, 2 * w));
  *v = v3add(*v, v3mul(a, dt));
  *x = v3add(*x, v3mul(*v, dt));
}
static float wrap_pi(float a) {
  while (a > 3.1415927f) a -= 6.2831853f;
  while (a < -3.1415927f) a += 6.2831853f;
  return a;
}
/* two or more humans: one steep camera that frames every human and the cat.
 * It looks down from above the near touchline; the distance is the least
 * that puts every point inside a 26 degree cone round the view */
static void fit_tick(t3_vec3 *eye_out, t3_vec3 *at_out) {
  const sim *s = &G.S;
  t3_vec3 pts[MAXP + 1];
  int n = 0;
  pts[n++] = s->ball;
  for (int i = 0; i < MAXP; i++)
    if (G.human_of[i] >= 0) pts[n++] = s->p[i].dead ? world_pug_pos(i) : s->p[i].p;
  t3_vec3 c = { 0, 0, 0 };
  for (int i = 0; i < n; i++) c = v3add(c, pts[i]);
  c = v3mul(c, 1.0f / n);
  c.y = fminf(c.y, 3);
  const t3_vec3 v = v3norm((t3_vec3){ -0.42f, -1, 0 });
  const float tan_t = 0.4877f; /* tan 26 degrees */
  float d = 14;
  for (int i = 0; i < n; i++) {
    t3_vec3 r = v3sub(pts[i], c);
    float along = v3dot(r, v), lat = v3len(v3sub(r, v3mul(v, along)));
    float need = (lat + 1.5f) / tan_t - along;
    if (need > d) d = need;
  }
  if (d > 70) d = 70;
  *eye_out = v3sub(c, v3mul(v, d));
  *at_out = c;
}

static void sun_follow(void) {
  /* the sun's shadow box follows the play; split screen: one box round every
   * human (the views share the one shadow map), grown to hold them all */
  if (!cw_node_valid(G.sun)) return;
  const t3_mat4 *m = cw_node3d_global_transform(G.sun);
  t3_vec3 f = v3norm((t3_vec3){ -m->e[8], -m->e[9], -m->e[10] });
  t3_vec3 c = v3add(v3mul(G.cam_at, 0.6f), v3mul(G.cam_eye, 0.4f));
  float ext = G.sun_extent;
  if (G.nviews >= 2) {
    t3_vec3 lo = { 1e9f, 0, 1e9f }, hi = { -1e9f, 0, -1e9f };
    for (int i = 0; i < MAXP; i++) {
      if (G.human_of[i] < 0) continue;
      t3_vec3 p = G.S.p[i].p;
      lo.x = fminf(lo.x, p.x), lo.z = fminf(lo.z, p.z), hi.x = fmaxf(hi.x, p.x), hi.z = fmaxf(hi.z, p.z);
    }
    c = v3mul(v3add(lo, hi), 0.5f);
    float need = 0.5f * fmaxf(hi.x - lo.x, hi.z - lo.z) + 0.6f * G.sun_extent; /* the extent reaches ahead of each pug */
    ext = cw_clampf(need, G.sun_extent, AL + 10);
    ext = 4 * (float)(int)(ext / 4 + 0.999f); /* in steps, so the box is not redrawn at a new size every tick */
  }
  if (ext != G.sun_extent_set) {
    G.sun_extent_set = ext;
    cw_node_set(G.sun, "shadow_extent", cw_val_float(ext));
  }
  c.y = 0;
  cw_node3d_set_position(G.sun, v3sub(c, v3mul(f, 70)));
}

/* cam.jolts: frames whose eye moved unlike a smooth follow (a second difference over 0.03 m; a move of a metre or
 * more in a frame is a cut, not a jolt, and so is a snap the camera code makes, or a switch between the broadcast camera
 * (src 0) and the chase camera (src 1)); counted in a match only. Never, unless PUG_SHAKE_BUG, the camera gate's control */
static void jolt_track(t3_vec3 e, int src, bool cut) {
  static t3_vec3 p1, p2;
  static int seen, last_src = -1;
  if (cut || src != last_src) seen = 0;
  last_src = src;
  if (seen >= 1) {
    t3_vec3 d = v3sub(e, p1);
    if (v3dot(d, d) > 1.0f) seen = 0;
  }
  if (seen >= 2) {
    t3_vec3 j = v3add(v3sub(e, v3mul(p1, 2)), p2);
    if (v3dot(j, j) > 0.03f * 0.03f) cam_jolts++, cw_info("pugball: camera jolt at tick %d: %.3f m (camera %d)", G.ticks, (double)sqrtf(v3dot(j, j)), src);
  }
  p2 = p1, p1 = e, seen = seen < 2 ? seen + 1 : 2;
}

static void camera_tick(void) {
  if (!cw_node_valid(G.camera)) return;
  bool was_chase = G.chase_on;
  G.chase_on = false;
  cw_node_set(G.camera, "fov", cw_val_float(62)); /* the replay's and the menus' (the chase view kicks it per frame) */
  t3_vec3 at = { 0, 1, 0 }, eye = { 0, 12, -40 };
  float k_eye = 0.12f, k_at = 0.2f;
  const sim *s = &G.S;
  int me = focus_slot();
  if (G.state == GS_TITLE || G.state == GS_SHEET || G.state == GS_STADIUM || G.state == GS_LOCKER) {
    at = (t3_vec3){ 0, 1.3f, -AL + 10 };
    float a = G.ticks * 0.0025f;
    eye = (t3_vec3){ 2.4f * cw_sin(a), 1.7f, -AL + 9 - 5.2f - 0.4f * cw_cos(a) };
    if (G.state == GS_SHEET) { /* the pug being edited, up close */
      int c = G.cursor < MAXP ? G.cursor : 2;
      float x = (c - 2.5f) * 1.6f;
      at = (t3_vec3){ x, 0.5f, -AL + 9 };
      eye = (t3_vec3){ x * 0.7f, 1.3f, -AL + 9 - 3.4f };
    }
    k_eye = k_at = 0.05f;
  } else if (G.state == GS_FULLTIME) {
    at = (t3_vec3){ 0, 1.2f, 0 };
    float a = G.ticks * 0.003f;
    eye = (t3_vec3){ 30 * cw_sin(a), 14, 30 * cw_cos(a) };
    k_eye = k_at = 0.03f;
  } else if (G.state == GS_REPLAY) {
    /* the replay's cameras: low alongside the cat as the move builds, then
     * from inside the net as it arrives (a cut between them) */
    const sim *r = &RP.view;
    float side = s->goal_team == TEAM_BLUE ? 1.0f : -1.0f;
    bool net = RP.t > (float)(RP.n - REPLAY_AFTER - 70);
    static bool was_net;
    if (net != was_net) G.cam_snap = true;
    was_net = net;
    at = r->ball;
    if (net) {
      eye = (t3_vec3){ cw_clampf(r->ball.x * 0.3f, -GW + 1, GW - 1), 2.2f, side * (AL + GD - 0.8f) };
      k_eye = 0.05f, k_at = 0.25f;
    } else {
      /* from the pitch side of the cat (never squashed against a wall),
       * sweeping slowly round it */
      float dx = -r->ball.x, dz = side * (AL - 8) * 0.5f - r->ball.z, l = sqrtf(dx * dx + dz * dz);
      if (l < 0.01f) dx = 1, dz = 0, l = 1;
      float sw = 0.5f * cw_sin(RP.t * 0.012f), c = cw_cos(sw), sn = cw_sin(sw);
      float ux = (dx * c - dz * sn) / l, uz = (dx * sn + dz * c) / l;
      at = v3lerp(r->ball, (t3_vec3){ 0, 2, side * AL }, 0.2f); /* lead toward the goal it is going into */
      eye = (t3_vec3){ r->ball.x + ux * 10, cw_clampf(r->ball.y + 2.4f, 2, AH - 2), r->ball.z + uz * 10 };
      k_eye = 0.08f, k_at = 0.2f;
    }
  } else if (s->phase == PH_GOAL && s->phase_ticks < 170) {
    float side = s->goal_team == TEAM_BLUE ? 1.0f : -1.0f; /* the goal it went into */
    at = (t3_vec3){ 0, 2.2f, side * (AL + 1.5f) };
    float a = s->phase_ticks * 0.004f - 0.35f;
    eye = (t3_vec3){ 9 * cw_sin(a), 4.5f + s->phase_ticks * 0.01f, side * (AL - 12 + 2 * cw_cos(a)) };
    k_eye = 0.04f;
    k_at = 0.08f;
  } else if (me >= 0) {
    /* the chase cameras run per render frame (cam_frame): nothing to do on the tick */
    if (!was_chase) cw_node_set(G.camera, "interpolate", cw_val_bool(false)); /* cam_frame sets it every frame */
    G.chase_on = true;
    if (!was_chase || (s->phase == PH_KICKOFF && s->phase_ticks <= 1)) memset(G.cf_live, 0, sizeof G.cf_live);
    sun_follow();
    return;
  } else if (me >= 0) {
    fit_tick(&eye, &at);
    k_eye = 0.1f;
    k_at = 0.14f;
  } else {
    /* the broadcast camera: high in the side stand, panning with the cat */
    float bz = cw_clampf(s->ball.z, -AL + 6, AL - 6);
    at = (t3_vec3){ s->ball.x * 0.35f, 1.5f + s->ball.y * 0.3f, bz };
    eye = (t3_vec3){ AW - 1.5f, 13.5f, bz * 0.8f };
    k_eye = 0.06f;
    k_at = 0.1f;
  }
  if (DEV.tt && G.state == GS_TITLE) { /* dev aid: a turntable of pug 2 on parade (front34, side, face, head, profile, back) */
    const char *v = DEV.tt;
    t3_vec3 c = world_pug_pos(DEV.tt_pug);
    /* the pugs on parade face -z: "front" is from -z */
    if (!strcmp(v, "side")) eye = v3add(c, (t3_vec3){ 1.9f, 0.25f, 0 }), at = v3add(c, (t3_vec3){ 0, 0.05f, 0 });
    else if (!strcmp(v, "face")) eye = v3add(c, (t3_vec3){ 0.15f, 0.25f, -1.05f }), at = v3add(c, (t3_vec3){ 0, 0.2f, -0.35f });
    else if (!strcmp(v, "head")) eye = v3add(c, (t3_vec3){ 0.3f, 0.3f, -0.85f }), at = v3add(c, (t3_vec3){ 0, 0.24f, -0.33f });
    else if (!strcmp(v, "profile")) eye = v3add(c, (t3_vec3){ 0.85f, 0.26f, -0.36f }), at = v3add(c, (t3_vec3){ 0, 0.23f, -0.36f });
    else if (!strcmp(v, "cover")) eye = v3add(c, (t3_vec3){ 0.55f, 0.1f, -2.1f }), at = v3add(c, (t3_vec3){ 0.08f, 0.5f, 0 }); /* key art: low in front, the cat behind */
    else if (!strcmp(v, "icon")) eye = v3add(c, (t3_vec3){ 0.18f, 0.32f, -0.95f }), at = v3add(c, (t3_vec3){ 0, 0.27f, -0.36f });
    else if (!strcmp(v, "back")) eye = v3add(c, (t3_vec3){ -0.9f, 0.8f, 1.5f }), at = v3add(c, (t3_vec3){ 0, 0.05f, 0 });
    else eye = v3add(c, (t3_vec3){ -1.1f, 0.55f, -1.5f }), at = v3add(c, (t3_vec3){ 0, 0.05f, 0 });
    G.cam_snap = true;
  }
  if (DEV.cam_pug) { /* dev aid: a close look at blue 1 from its side */
    t3_vec3 p = s->p[0].p, f = pug_fwd(&s->p[0]);
    at = p;
    eye = v3add(p, (t3_vec3){ -f.z * 4.5f - f.x * 1.5f, 1.4f, f.x * 4.5f - f.z * 1.5f });
    G.cam_snap = true;
  }
  if (DEV.cam_crowd) { /* dev aid: the side stand from the touchline */
    at = (t3_vec3){ AW + 12, AH - 1.5f, 1 };
    eye = (t3_vec3){ AW + 2, AH, -3 };
    G.cam_snap = true;
  }
  if (DEV.cam_cat) { /* dev aid: a close look at the cat */
    at = s->ball;
    eye = v3add(s->ball, (t3_vec3){ 2.6f, 1.2f, -4.4f });
    G.cam_snap = true;
  }
#ifdef PUGBALL_AUTOPILOT
  { /* art captures: PUG_ART_CAM "eyeX eyeY eyeZ atX atY atZ", or PUG_ART_CAT "dx dy dz atY" from the cat, looking at it */
    const char *ac = getenv("PUG_ART_CAM"), *cc = getenv("PUG_ART_CAT");
    t3_vec3 e, a;
    float ay;
    if (ac && sscanf(ac, "%f %f %f %f %f %f", &e.x, &e.y, &e.z, &a.x, &a.y, &a.z) == 6) eye = e, at = a, G.cam_snap = true;
    else if (cc && sscanf(cc, "%f %f %f %f", &e.x, &e.y, &e.z, &ay) == 4)
      eye = v3add(s->ball, e), at = v3add(s->ball, (t3_vec3){ 0, ay, 0 }), G.cam_snap = true;
  }
#endif
  /* the chase camera restarts behind the pug at every kickoff and after a celebration */
  if (!(me >= 0 && G.state == GS_MATCH && !(s->phase == PH_GOAL && s->phase_ticks < 170)) ||
      (s->phase == PH_KICKOFF && s->phase_ticks <= 1))
    G.ch_live = false;
  if (was_chase) { /* leaving the chase camera: blend on from where it was */
    cw_node_set(G.camera, "interpolate", cw_val_bool(true));
    if (G.nviews) {
      cw_pipeline_set_views(cw_pipeline_of(cw_scene_app_tree()), NULL, 0);
      G.nviews = 0;
      apply_quality();
    }
    G.cam_eye = cw_node3d_position(G.camera);
    cw_node3d_snapshot(G.camera);
  }
  bool snapped = G.cam_snap;
  if (G.cam_snap) {
    G.cam_at = at;
    G.cam_eye = eye;
    G.cam_snap = false;
  } else {
    G.cam_at = v3add(G.cam_at, v3mul(v3sub(at, G.cam_at), k_at));
    G.cam_eye = v3add(G.cam_eye, v3mul(v3sub(eye, G.cam_eye), k_eye));
  }
  t3_vec3 e = G.cam_eye;
  float sh = fx_shake_bug();
  if (sh > 0.001f) {
    e.x += sh * 0.35f * cw_sin(G.ticks * 1.9f);
    e.y += sh * 0.35f * cw_sin(G.ticks * 2.7f + 1);
    e.z += sh * 0.35f * cw_sin(G.ticks * 2.3f + 2);
  }
  /* the camera node renders between this tick's view and the last (a cut snaps) */
  /* counted in play only: the menus move their showcase camera from shot to shot on purpose */
  if (!G.chase_on) jolt_track(e, 0, snapped || G.state != GS_MATCH);
  cw_node3d_snapshot(G.camera);
  cw_node3d_set_position(G.camera, e);
  cw_node3d_look_at(G.camera, G.cam_at, (t3_vec3){ 0, 1, 0 });
  if (snapped) cw_node3d_snapshot(G.camera);
  sun_follow();
}

/* ── the chase camera, per render frame ─────────────────────────────
 * Presentation only, so it runs on the frame's own clock: the pug and the
 * cat are taken between the last two ticks (alpha), the eye sits RIGIDLY
 * behind the pug at the smoothed heading (no position spring: the pug holds
 * its place on screen), and only three things are smoothed, all with
 * frame-rate independent exponentials: the heading, the camera's distance
 * (pulled in by the glass, the walls and the ceiling) and its height.
 * The heading's target is itself continuous: the ground heading and the
 * flight heading blend by smooth weights of speed and of a smoothed
 * on-the-ground value, and ball cam blends toward the cat with a smooth
 * dead zone near the pug. Nothing switches, so nothing catches up. */
static float smooth_k(float k, float dt) { return 1 - cw_exp(-k * dt); }
static t3_vec3 lerp3(t3_vec3 a, t3_vec3 b, float t) { return v3add(a, v3mul(v3sub(b, a), t)); }

static void track_tick(void) {
  for (int i = 0; i < MAXP; i++) {
    t3_vec3 p = G.S.p[i].dead ? world_pug_pos(i) : G.S.p[i].p;
    t3_vec3 d = v3sub(p, G.ip_cur[i]);
    G.ip_prev[i] = v3dot(d, d) > 16 ? p : G.ip_cur[i]; /* a respawn or kickoff: no blend */
    G.ip_cur[i] = p;
  }
  t3_vec3 d = v3sub(G.S.ball, G.ib_cur);
  G.ib_prev = v3dot(d, d) > 16 ? G.S.ball : G.ib_cur;
  G.ib_cur = G.S.ball;
}

/* the goal frames are drawn only (the mouths are holes in the arena's physics), so the camera's clearance test
 * asks them itself: the line from the pug to the eye keeps 0.45 m off the posts and the crossbar, the eye itself
 * 0.9 m. sw cam_posts 0: the walls alone, as before (the goal-mouth camera gate's control) */
static float post_gap(t3_vec3 q) {
  float best = 1e9f;
  for (int sz = -1; sz <= 1; sz += 2) {
    float gz = sz * (AL + 0.1f);
    for (int sx = -1; sx <= 1; sx += 2)
      if (q.y < GH + 0.3f) best = fminf(best, hypotf(q.x - sx * (GW + 0.16f), q.z - gz) - 0.16f);
    if (fabsf(q.x) < GW + 0.32f) best = fminf(best, hypotf(q.y - (GH + 0.16f), q.z - gz) - 0.16f);
  }
  return best;
}
static void cam_posts_sw(int v) { cam_posts = v; }
static bool posts_clear(t3_vec3 from, t3_vec3 to) {
  if (!cam_posts) return true;
  for (int i = 1; i <= 12; i++) {
    t3_vec3 q = lerp3(from, to, i / 12.0f);
    if (post_gap(q) < (i == 12 ? 0.9f : 0.45f)) return false;
  }
  return true;
}

static void chase_view(int h, int me, cw_node cam, double alpha, double now, float dt) {
  const sim *s = &G.S;
  const pug *u = &s->p[me];
  float a = (float)cw_clampf((float)alpha, 0, 1);
  t3_vec3 P = lerp3(G.ip_prev[me], G.ip_cur[me], a), B = lerp3(G.ib_prev, G.ib_cur, a);
  if (!G.cf_live[h]) dt = 0;
  /* the target heading, continuous: ground forward and flight velocity, blended */
  t3_vec3 f = pug_fwd(u);
  float hf = sqrtf(f.x * f.x + f.z * f.z), hv = sqrtf(u->v.x * u->v.x + u->v.z * u->v.z);
  float gnd = u->grounded && !u->dead && u->p.y < 2.6f ? 1.0f : 0.0f;
  G.cf_ground[h] += (gnd - G.cf_ground[h]) * smooth_k(6, dt);
  float wf = G.cf_ground[h] * cw_smoothstep(0.15f, 0.6f, hf);
  float wv = cw_smoothstep(1.0f, 6.0f, hv) * (0.35f + 0.65f * G.cf_ground[h]);
  t3_vec3 dir = { 0, 0, 0 };
  if (hf > 1e-4f) dir = v3add(dir, v3mul((t3_vec3){ f.x / hf, 0, f.z / hf }, wf));
  if (hv > 1e-4f) dir = v3add(dir, v3mul((t3_vec3){ u->v.x / hv, 0, u->v.z / hv }, wv * (1 - 0.6f * wf)));
  float wcar = v3len(dir);
  float sy, cy;
  cw_sincos(G.cf_yaw[h], &sy, &cy);
  t3_vec3 cur = { sy, 0, cy };
  /* with no clear heading (stopped, tumbling) the target is where it looks now */
  t3_vec3 car = wcar > 1e-4f ? lerp3(cur, v3mul(dir, 1 / wcar), cw_clampf(wcar, 0, 1)) : cur;
  t3_vec3 want = car;
  if (G.ballcam_h[h]) {
    t3_vec3 tb = { B.x - P.x, 0, B.z - P.z };
    float db = v3len(tb);
    float wb = cw_smoothstep(2.5f, 7.0f, db); /* close to the cat: let the car heading lead */
    if (db > 1e-4f) want = lerp3(car, v3mul(tb, 1 / db), wb);
  }
  float wl = v3len(want);
  float target = wl > 1e-4f ? cw_atan2(want.x, want.z) : G.cf_yaw[h];
  if (!G.cf_live[h]) {
    G.cf_yaw[h] = wl > 1e-4f ? target : (u->team == TEAM_BLUE ? 0 : 3.1415927f);
    G.cf_dist[h] = 5.2f;
    G.cf_high[h] = 1.8f;
    G.cf_lift[h] = 0;
    G.cf_ground[h] = gnd;
    G.cf_live[h] = true;
  }
  G.cf_yaw[h] = wrap_pi(G.cf_yaw[h] + wrap_pi(target - G.cf_yaw[h]) * smooth_k(G.ballcam_h[h] ? 4.0f : 5.0f, dt));
  cw_sincos(G.cf_yaw[h], &sy, &cy);
  t3_vec3 back = { -sy, 0, -cy };
  /* how far back and how high it may sit: the glass, walls and ceiling pull it in */
  float high_want = cw_clampf(AH - 1.4f - P.y, 0.6f, 1.8f);
  float dist_want = cam_posts ? 0.5f : 1.6f;
  for (int k = 0; k <= (cam_posts ? 15 : 12); k++) { /* (deep in a goal mouth: in as close as 0.7 m, over the pug) */
    float dd = 5.2f - k * 0.3f;
    t3_vec3 e = v3add(P, v3add(v3mul(back, dd), (t3_vec3){ 0, high_want, 0 }));
    if (arena_clear(P, e, 0.9f) && posts_clear(P, e)) {
      dist_want = dd;
      break;
    }
    if (k == 0 && arena_clear(P, e, 0.9f)) cam_post_pulls++; /* (the posts alone pulled it in) */
  }
  G.cf_dist[h] += (dist_want - G.cf_dist[h]) * smooth_k(dist_want < G.cf_dist[h] ? 12.0f : 3.0f, dt);
  G.cf_high[h] += (high_want - G.cf_high[h]) * smooth_k(6, dt);
  float lift_want = G.ballcam_h[h] ? cw_clampf((B.y - P.y) * 0.25f, 0, 2.2f) : 0;
  G.cf_lift[h] += (lift_want - G.cf_lift[h]) * smooth_k(3, dt);
  t3_vec3 eye = v3add(P, v3add(v3mul(back, G.cf_dist[h]), (t3_vec3){ 0, G.cf_high[h], 0 }));
  /* a look point ahead of and above the pug (lifted a little toward a high cat); when the walls or the goal frame
   * have pulled the camera in close it comes back over the pug and down, so the pug stays in the picture (in a goal
   * mouth the eye sits just behind it, and a point 2.5 m ahead would leave the pug under the bottom edge) */
  float near_k = cw_clampf((G.cf_dist[h] - 1.6f) / 3.0f, 0, 1);
  if (!cam_posts) near_k = 1; /* (the old framing, with the control) */
  t3_vec3 look = v3add(P, v3add(v3mul(back, -2.5f * near_k), (t3_vec3){ 0, 0.35f + (0.55f + G.cf_lift[h]) * near_k, 0 })); /* (no lift toward a high cat when cramped) */
  cam_near_k = near_k;
  float sh = fx_shake_bug(); /* the camera never shakes: only the gate's control puts it back */
  if (sh > 0.001f) {
    eye.x += sh * 0.3f * cw_sin((float)now * 31);
    eye.y += sh * 0.3f * cw_sin((float)now * 23 + 1);
  }
  cw_node3d_set_position(cam, eye);
  cw_node3d_look_at(cam, look, (t3_vec3){ 0, 1, 0 });
  /* the FOV kick: the view opens up to 9 degrees as the pug nears supersonic and a little more on boost, eased, so
   * speed is felt; it eases back in a moment when it slows */
  {
    if (G.cf_fov_base[h] <= 0) G.cf_fov_base[h] = G.cf_fov[h] = 62; /* (every stadium's camera and the split views') */
    float kick = fov_kick ? 9 * cw_smoothstep(11.0f, 19.5f, hv) + (u->boosting ? 2.0f : 0) : 0;
    float want_fov = G.cf_fov_base[h] + kick;
    G.cf_fov[h] += (want_fov - G.cf_fov[h]) * smooth_k(want_fov > G.cf_fov[h] ? 2.5f : 4.0f, dt);
    cw_node_set(cam, "fov", cw_val_float(G.cf_fov[h]));
    if (h == 0) fov_now = G.cf_fov[0];
  }
  if (h == 0) {
    blur_set(blur_sw && G.nviews < 2 ? 0.5f * cw_smoothstep(14.0f, 19.5f, hv) : 0);
    blur_frame = cw_frame_index();
  }
  if (cam.id == G.camera.id) jolt_track(eye, 1, false);
  if (cam.id == G.camera.id) {
    G.cam_eye = eye;
    G.cam_at = look;
    /* is the pug in the picture and clear of the goal frame? (cam.pug_seen, the goal-mouth gate) */
    t3_vec3 fw = v3norm(v3sub(look, eye)), rt = v3norm(v3cross(fw, (t3_vec3){ 0, 1, 0 })), up = v3cross(rt, fw);
    t3_vec3 pc = v3add(P, (t3_vec3){ 0, 0.35f, 0 }), v = v3sub(pc, eye);
    float z = v3dot(v, fw), th = tanf(G.cf_fov[h] * 0.5f * 3.1415927f / 180);
    bool in = z > 0.3f && fabsf(v3dot(v, up) / z) < th * 0.9f && fabsf(v3dot(v, rt) / z) < th * 1.7f;
    float gap = 1e9f;
    for (int i = 0; i <= 10; i++) gap = fminf(gap, post_gap(lerp3(eye, pc, i / 10.0f)));
    pug_seen = in && gap > 0.05f;
  }
  if (G.camtrace && cam.id == G.camera.id) {
    /* the pug's place on screen (tangent units) and the eye, for jerk checks */
    t3_vec3 fw = v3norm(v3sub(look, eye)), rt = v3norm(v3cross(fw, (t3_vec3){ 0, 1, 0 })), up = v3cross(rt, fw);
    t3_vec3 v = v3sub(v3add(P, (t3_vec3){ 0, 0.3f, 0 }), eye);
    float z = v3dot(v, fw);
    fprintf(stderr, "pcam %.4f %.4f %.4f %.4f %.5f %.5f\n", now, eye.x, eye.y, eye.z, z > 0.01f ? v3dot(v, rt) / z : 0, z > 0.01f ? v3dot(v, up) / z : 0);
  }
}
/* every human's chase camera this frame; with two or more, split screen */
static cw_node extra_camera(int k) {
  if (cw_node_valid(G.cams[k])) return G.cams[k];
  cw_node c = cw_node_new("Camera3D", "SplitCam");
  cw_node_add_child(G.scene, c);
  cw_node_set(c, "fov", cw_val_float(62));
  cw_node_set(c, "near", cw_val_float(0.2f));
  cw_node_set(c, "far", cw_val_float(600));
  cw_node_set(c, "interpolate", cw_val_bool(false));
  G.cams[k] = c;
  return c;
}
/* the views' rectangles (fractions of the output, from the top left): 2
 * players top and bottom; 3 the upper left, lower left and lower right
 * quadrants (the upper right holds the shared scoreboard and the mini map);
 * 4 the four quadrants */
static const float VIEW_RECT[5][4][4] = {
  { { 0 } }, { { 0, 0, 1, 1 } },
  { { 0, 0, 1, 0.5f }, { 0, 0.5f, 1, 0.5f } },
  { { 0, 0, 0.5f, 0.5f }, { 0, 0.5f, 0.5f, 0.5f }, { 0.5f, 0.5f, 0.5f, 0.5f } },
  { { 0, 0, 0.5f, 0.5f }, { 0.5f, 0, 0.5f, 0.5f }, { 0, 0.5f, 0.5f, 0.5f }, { 0.5f, 0.5f, 0.5f, 0.5f } },
};
static void cam_frame(cw_tree *t, double alpha, void *user) {
  (void)user;
  if (cw_node_valid(G.camera) && !G.nviews) {
    t3_camera *cam = (t3_camera *)cw_node3d_object(G.camera);
    const t3_mat4 *m = cw_node3d_global_transform(G.camera);
    int h = 0;
    cw_render_size(NULL, &h);
    scenery_crowd_detail((t3_vec3){m->e[12],m->e[13],m->e[14]},
                         .5f*h*fabsf(cam->projection_matrix.e[5]));
  }
  if (!G.chase_on || !cw_node_valid(G.camera)) return;
  double now = cw_time();
  float dt = (float)cw_clampf((float)(now - G.cf_last), 0, 0.1f);
  G.cf_last = now;
  /* the humans in pad order: P1's view first */
  int k = 0;
  for (int p = 0; p < 4; p++)
    for (int i = 0; i < MAXP; i++)
      if (G.human_of[i] == p) G.view_slot[k++] = i;
  cw_view views[4];
  for (int v = 0; v < k; v++) {
    int i = G.view_slot[v];
    cw_node cam = v == 0 ? G.camera : extra_camera(v);
    chase_view(G.human_of[i], i, cam, alpha, now, dt);
    const float *r = VIEW_RECT[k][v];
    views[v] = (cw_view){ cam, r[0], r[1], r[2], r[3] };
  }
  int nv = k >= 2 ? k : 0;
  cw_pipeline_set_views(cw_pipeline_of(t), views, nv);
  if (nv != G.nviews) {
    G.nviews = nv;
    apply_quality();
  }
}
/* split screen, once a frame (cw_object_set_views: the frame stays one pass): the pugs and the cat far from a view's
 * camera in their light meshes in that view, each view's grass thinned with distance from its camera */
static void views_detail(cw_tree *t, double alpha, void *user) {
  (void)t, (void)alpha, (void)user;
  const cw_view *vs = NULL;
  int n = cw_pipeline_views(cw_pipeline_of(cw_scene_app_tree()), &vs);
  if (n < 2) return;
  t3_vec3 eye[CW_MAX_VIEWS];
  for (int v = 0; v < n; v++) {
    eye[v] = (t3_vec3){ 0, 0, 0 };
    if (!cw_node_valid(vs[v].camera)) continue;
    const t3_mat4 *m = cw_node3d_global_transform(vs[v].camera);
    eye[v] = (t3_vec3){ m->e[12], m->e[13], m->e[14] };
  }
  world_views_detail(eye, n);
  scenery_views_detail(eye, n);
}
static void cmd_camtrace(int argc, const char **argv, cw_reply *r) {
  G.camtrace = argc > 1 ? atoi(argv[1]) : !G.camtrace;
  cw_reply_printf(r, "{\"camtrace\":%d}", G.camtrace);
}

/* ── layout shared by the update (mouse hit tests) and the HUD ─────── */

/* Every screen is laid out from the size its text draws at (the player's
 * Text size grows it, cartwheel/render2d.h): a box is as big as what it
 * holds, a row that no longer fits the canvas becomes a column, a line too
 * wide is wrapped, and the team sheet scrolls with its cursor when its cards
 * no longer fit. The same layout serves the mouse hit tests in the tick. */
static cw_font ui_font(float size) { return size < 20 ? font_ui_bold : font_ui; }
static cw_text_metrics measure(const char *s, float size) { return cw_font_measure(ui_font(size), s, &(cw_text_style){ .size = size }); }
static cw_text_metrics measure_w(const char *s, float size, float wrap, cw_text_align align) {
  return cw_font_measure(ui_font(size), s, &(cw_text_style){ .size = size, .wrap_width = wrap, .align = align });
}
static cw_text_metrics measure_bold(const char *s, float size) { return cw_font_measure(font_title, s, &(cw_text_style){ .size = size }); }
static cw_text_metrics measure_digits(const char *s, float size) { return cw_font_measure(font_score, s, &(cw_text_style){ .size = size }); }
/* cw_prompt_text_size for the layouts: prompts are measured while rendering
 * only (the engine counts a prompt asked for in the fixed tick as an error),
 * so the render keeps what it measured and the tick's hit tests reuse it */
static bool g_rendering;
static cw_vec2 psize(cw_font f, const char *s, int player, float size) {
  enum { N = 128 };
  static struct { char s[192]; float size; int player; cw_vec2 v; } cache[N];
  static int next;
  for (int i = 0; i < N; i++)
    if (cache[i].size == size && cache[i].player == player && !strcmp(cache[i].s, s)) {
      if (g_rendering) cache[i].v = cw_prompt_text_size(f, s, player, size);
      return cache[i].v;
    }
  if (!g_rendering) { /* not measured yet: the text alone, glyph names and all */
    cw_text_metrics m = cw_font_measure(f, s, &(cw_text_style){ .size = size });
    return cw_v2(m.width, m.height);
  }
  cw_vec2 v = cw_prompt_text_size(f, s, player, size);
  snprintf(cache[next].s, sizeof cache[next].s, "%s", s);
  cache[next].size = size, cache[next].player = player, cache[next].v = v;
  next = (next + 1) % N;
  return v;
}
/* a prompt line broken into lines no wider than maxw: at the wide gaps between
 * its items ("   ") where it can, else between words */
static const char *prompt_wrap(const char *s, int player, float size, float maxw) {
  static char out[640];
  enum { MAXW = 64 };
  const char *w0[MAXW];
  int wl[MAXW], gap[MAXW], n = 0;
  for (const char *p = s; *p && n < MAXW;) {
    int g = 0;
    while (*p == ' ') p++, g++;
    if (!*p) break;
    const char *e = p;
    while (*e && *e != ' ') e++;
    w0[n] = p, wl[n] = (int)(e - p), gap[n] = n ? g : 0, n++;
    p = e;
  }
  cw_font f = ui_font(size);
  size_t o = 0;
  char line[640];
  int start = 0;
  while (start < n) {
    int end = start + 1; /* words [start, end) fit */
    for (; end < n; end++) {
      size_t l = 0;
      for (int k = start; k <= end; k++) {
        if (k > start) for (int g = 0; g < gap[k] && l < sizeof line - 1; g++) line[l++] = ' ';
        for (int c = 0; c < wl[k] && l < sizeof line - 1; c++) line[l++] = w0[k][c];
      }
      line[l] = 0;
      if (psize(f, line, player, size).x > maxw) break;
    }
    if (end < n) /* break at the last wide gap in the line, if there is one */
      for (int k = end - 1; k > start; k--)
        if (gap[k] >= 3) {
          end = k;
          break;
        }
    if (o && o < sizeof out - 1) out[o++] = '\n';
    for (int k = start; k < end; k++) {
      if (k > start) for (int g = 0; g < gap[k] && o < sizeof out - 1; g++) out[o++] = ' ';
      for (int c = 0; c < wl[k] && o < sizeof out - 1; c++) out[o++] = w0[k][c];
    }
    start = end;
  }
  out[o] = 0;
  return out;
}
/* the height of a prompt line on its chip (prompt_line_for) */
static float prompt_line_h_for(const char *s, int player, float W, float size) {
  cw_font f = ui_font(size);
  float drawn = cw_text_drawn_size(f, size), padx = drawn * 0.8f, pady = drawn * 0.3f;
  return psize(f, prompt_wrap(s, player, size, W - 2 * padx - W * 0.04f), player, size).y + 2 * pady;
}
static float prompt_line_h(const char *s, float W, float size) { return prompt_line_h_for(s, 0, W, size); }
static const char *menu_prompt(void);

#define TITLE_ITEM 30
#define TITLE_SUB 14
#define LOGO_SIZE 104
static const char *const TITLE_ITEMS[2] = { "EXHIBITION", "PUG CUP" };
static const char *const TITLE_SUBS[2] = { "1v1 to 3v3, players and CPUs", "five stadiums, in order" };
static const char *const TITLE_TAG = "pugs with jet packs. one very round, very cross cat.";
typedef struct {
  cw_rect btn[2];
  float sub_dy, logo_size, logo_y, tag_y, prompt_bottom;
  bool tag;
} title_layout;
static title_layout title_layout_of(float W, float H) {
  float s = H / 540.0f;
  title_layout L = { 0 };
  float bw = 230 * s, ht = measure_bold("EXHIBITION", TITLE_ITEM * s).height, hs = measure("Ay", TITLE_SUB * s).height;
  for (int i = 0; i < 2; i++)
    bw = fmaxf(bw, fmaxf(measure_bold(TITLE_ITEMS[i], TITLE_ITEM * s).width, measure(TITLE_SUBS[i], TITLE_SUB * s).width) + 28 * s);
  float bh = fmaxf(58 * s, 2 * s + ht + hs + 6 * s);
  L.sub_dy = 2 * s + ht;
  L.prompt_bottom = H - 10 * s;
  float ptop = L.prompt_bottom - prompt_line_h(menu_prompt(), W, 16 * s), top;
  if (2 * bw + 24 * s <= W - 24 * s) {
    top = fminf(H * 0.78f, ptop - 14 * s - bh);
    for (int i = 0; i < 2; i++) L.btn[i] = cw_rect_make(W * 0.5f + (i ? 12 * s : -bw - 12 * s), top, bw, bh);
  } else {
    top = ptop - 14 * s - 2 * bh - 12 * s;
    for (int i = 0; i < 2; i++) L.btn[i] = cw_rect_make(W * 0.5f - bw * 0.5f, top + i * (bh + 12 * s), bw, bh);
  }
  L.logo_size = LOGO_SIZE * s;
  L.logo_y = H * 0.05f;
  float logo_h = measure_bold("P", L.logo_size).height * 0.95f, tag_h = prompt_line_h(TITLE_TAG, W, 19 * s), room = top - 12 * s;
  L.tag = true;
  L.tag_y = fmaxf(H * 0.3f, L.logo_y + logo_h);
  if (L.tag_y + tag_h > room) { /* a smaller logo makes room for the tagline */
    float k = fmaxf(0.55f, (room - tag_h - L.logo_y) / logo_h);
    if (k < 1) L.logo_size *= k, logo_h *= k;
    L.tag_y = L.logo_y + logo_h;
    L.tag = L.tag_y + tag_h <= room;
  }
  return L;
}
static cw_rect title_button(int i, float W, float H) { return title_layout_of(W, H).btn[i]; }

/* the pause menu: PAUSED, the graphics, sound and two text rows, one hint
 * line for the graphics and sound keys, RESUME and QUIT; under the
 * scoreboard when it leaves room, else over the match alone */
enum { PM_RESUME, PM_QUIT, PM_TEXT_SIZE, PM_TEXT_BG, PM_ITEMS };
#define PAUSE_ROW 22
#define PAUSE_BTN 26
typedef struct {
  cw_rect btn[2], gfx, sound, row[2];
  float title_y, hint_y;
  bool hud;
} pause_layout;
static const char *pause_hint(void);
static float hud_top_bottom(float W, float H);
static pause_layout pause_layout_of(float W, float H) {
  float s = H / 540.0f;
  pause_layout L = { 0 };
  float title_h = measure_bold("PAUSED", 64 * s).height * 0.9f;
  float row_h = measure_bold("TEXT SIZE: 100%", PAUSE_ROW * s).height + 12 * s;
  float hint_h = prompt_line_h(pause_hint(), W, 16 * s);
  cw_text_metrics bm = measure_bold("QUIT TO TITLE", PAUSE_BTN * s);
  float bw = fmaxf(230 * s, bm.width + 36 * s), bh = fmaxf(58 * s, bm.height + 18 * s), g = 8 * s;
  float rw = 340 * s;
  static const char *const WIDEST[4] = { "GRAPHICS: VERY LOW Â· 2160p", "SOUND: HEADPHONES", "TEXT SIZE: 200%", "TEXT BACKGROUND: OUTLINE" };
  for (int k = 0; k < 4; k++) rw = fmaxf(rw, measure_bold(WIDEST[k], PAUSE_ROW * s).width + 40 * s);
  rw = fminf(rw, W - 24 * s);
  bool btn_row = 2 * bw + 24 * s <= W - 24 * s;
  float total = title_h + g + 4 * (row_h + g) + hint_h + g + bh + (btn_row ? 0 : bh + g);
  float top = hud_top_bottom(W, H) + 8 * s, bottom = H - 10 * s;
  L.hud = bottom - top >= total;
  if (!L.hud) top = 10 * s;
  float y = top + fmaxf(0, (bottom - top - total) * 0.5f);
  L.title_y = y;
  y += title_h + g;
  cw_rect *rows[4] = { &L.gfx, &L.sound, &L.row[0], &L.row[1] };
  for (int k = 0; k < 4; k++) {
    *rows[k] = cw_rect_make(W * 0.5f - rw * 0.5f, y, rw, row_h);
    y += row_h + g;
  }
  L.hint_y = y + cw_text_drawn_size(ui_font(16 * s), 16 * s) * 0.3f;
  y += hint_h + g;
  if (btn_row)
    for (int i = 0; i < 2; i++) L.btn[i] = cw_rect_make(W * 0.5f + (i ? 12 * s : -bw - 12 * s), y, bw, bh);
  else
    for (int i = 0; i < 2; i++) L.btn[i] = cw_rect_make(W * 0.5f - bw * 0.5f, y + i * (bh + g), bw, bh);
  return L;
}
/* the team sheet: two columns of three slots (the middle shows the pug being
 * dressed). A card holds its pug's name and four settings in a 2 by 2 grid,
 * one column when two no longer fit; when the three rows of cards no longer
 * fit above KICK OFF the cards scroll with the cursor, a mark above or below
 * saying there is more */
#define SHEET_NAME 22
#define SHEET_CELL 14
#define SHEET_PLABEL 14
typedef struct {
  cw_rect card[MAXP], go;
  float face_r, face_col, h_name, h_cell, cell_w, arrow_w, team_y, pads_y, prompt_bottom;
  int cell_cols, first, rows_shown;
  bool pads_line, faces_beside;
} sheet_layout;
static int sheet_first; /* the first row of cards shown (render-only: the layout keeps the cursor in view) */
static const char *sheet_pads_prompt(void) { return "pads 2-4: {m_ok} joins   {m_left|m_right} switch sides   {m_leave} leaves"; }
static sheet_layout sheet_layout_of(float W, float H) {
  float s = H / 540.0f;
  sheet_layout L = { 0 };
  L.h_name = measure("Mg", SHEET_NAME * s).height;
  L.h_cell = measure("Mg", SHEET_CELL * s).height + 4 * s;
  L.arrow_w = measure("<", SHEET_CELL * s).width + 9 * s;
  float vw = 0;
  for (int k = 0; k < SLOT_KINDS; k++) vw = fmaxf(vw, measure(SLOT_NAME[k], SHEET_CELL * s).width);
  for (int k = 0; k < PUG_KINDS; k++) vw = fmaxf(vw, measure(PUG_COAT_NAME[k], SHEET_CELL * s).width);
  for (int k = 0; k < HAT_KINDS; k++) vw = fmaxf(vw, measure(HAT_NAME[k], SHEET_CELL * s).width);
  for (int k = 0; k < TRAIL_KINDS; k++) vw = fmaxf(vw, measure(TRAIL_NAME[k], SHEET_CELL * s).width);
  L.cell_w = fmaxf(104 * s, vw + 2 * L.arrow_w + 8 * s);
  float namew = 0, plw = measure("P1  pad 1", SHEET_PLABEL * s).width;
  for (int i = 0; i < MAXP; i++) namew = fmaxf(namew, measure(PUG_NAMES[i], SHEET_NAME * s).width);
  float maxw = (W - 36 * s - 10 * s) * 0.5f, pad = 6 * s;
  /* the face beside the whole card where it fits, else beside the name */
  L.face_r = fmaxf(25 * s, (L.h_name + 2 * L.h_cell) * 0.36f);
  L.face_col = 2 * L.face_r * 1.18f + 14 * s;
  L.cell_cols = 2;
  L.faces_beside = false;
  float head_w = namew + 12 * s + plw;
  float w = L.face_col + fmaxf(2 * L.cell_w + 4 * s, head_w) + pad;
  if (w > maxw) {
    L.faces_beside = true;
    L.face_r = L.h_name * 0.45f;
    L.face_col = 0;
    head_w += 2 * L.face_r * 1.18f + 8 * s;
    w = pad + fmaxf(2 * L.cell_w + 4 * s, head_w) + pad;
    if (w > maxw) L.cell_cols = 1, w = pad + fmaxf(L.cell_w, head_w) + pad;
  }
  w = fmaxf(290 * s, fminf(w, maxw));
  int cell_rows = L.cell_cols == 2 ? 2 : 4;
  float h = fmaxf(92 * s, 6 * s + L.h_name + 6 * s + cell_rows * (L.h_cell + 2 * s) + 4 * s), gap = 10 * s;
  if (!L.faces_beside) h = fmaxf(h, 2 * L.face_r * 1.18f + 12 * s);
  /* the bottom: the menu prompt, the pads line, KICK OFF */
  L.prompt_bottom = H - 10 * s;
  float y = L.prompt_bottom - prompt_line_h(menu_prompt(), W, 16 * s) - 10 * s;
  static bool pads_pad; /* P2 has a pad: asked of the prompts while rendering only, the tick reuses it */
  if (g_rendering) pads_pad = cw_prompt_device_of(1) == CW_PROMPT_PAD;
  L.pads_line = shows_glyphs() && pads_pad;
  float pads_h = L.pads_line ? prompt_line_h_for(sheet_pads_prompt(), 1, W, 16 * s) + 8 * s : 0;
  cw_text_metrics gm = measure_bold("KICK OFF THE CAT   5:00", 24 * s);
  float gw = fmaxf(340 * s, gm.width + 36 * s), gh = fmaxf(52 * s, gm.height + 16 * s);
  float title_h = measure_bold("THE TEAM SHEET", 44 * s).height, team_h = measure_digits("BISCUITS", 20 * s).height;
  float y0 = fmaxf(H * 0.17f, H * 0.02f + title_h + team_h + 8 * s);
  L.team_y = y0 - team_h - 4 * s;
  float go_y = fminf(H * 0.8f, y - pads_h - gh);
  int fit = (int)((go_y - 10 * s - y0 + gap) / (h + gap));
  if (fit < 1 && L.pads_line) { /* the pads line gives way to one row of cards */
    L.pads_line = false;
    go_y = fminf(H * 0.8f, y - gh);
    fit = (int)((go_y - 10 * s - y0 + gap) / (h + gap));
  }
  if (fit < 1) fit = 1;
  if (fit > 3) fit = 3;
  L.rows_shown = fit;
  int row = G.cursor < MAXP ? G.cursor / 2 : -1;
  if (row >= 0) {
    if (row < sheet_first) sheet_first = row;
    if (row >= sheet_first + fit) sheet_first = row - fit + 1;
  }
  if (sheet_first > 3 - fit) sheet_first = 3 - fit;
  if (sheet_first < 0) sheet_first = 0;
  L.first = sheet_first;
  for (int i = 0; i < MAXP; i++) {
    int team = i & 1, r = i / 2 - L.first;
    float x = team == TEAM_BLUE ? 18 * s : W - w - 18 * s;
    L.card[i] = r >= 0 && r < fit ? cw_rect_make(x, y0 + r * (h + gap), w, h) : cw_rect_make(-1e4f, -1e4f, 0, 0);
  }
  L.go = cw_rect_make(W * 0.5f - gw * 0.5f, fmaxf(go_y, y0 + fit * (h + gap) + 4 * s), gw, gh);
  L.pads_y = L.go.y + gh + 8 * s + cw_text_drawn_size(ui_font(16 * s), 16 * s) * 0.3f;
  return L;
}
static cw_rect slot_rect(int i, float W, float H) { return sheet_layout_of(W, H).card[i]; }
static cw_rect go_rect(float W, float H) { return sheet_layout_of(W, H).go; }
/* the stadium select: five tiles in a row; a tile shows its title when the
 * title fits it, else the stadium under the cursor names itself above its
 * blurb. Bottom up: the menu prompt, the fixture line, the blurb */
static const char *const STADIUM_BLURB[STADIUMS] = { "Sunshine, picnic blankets and a very grumpy cat.", "Floodlights, neon and a crowd that never sleeps.",
  "The sun goes down, the cat stays up.", "Snow on the fence, steam on your breath.", "Hedges, roses and a fountain. Mind the topiary." };
#define TILE_NUM 28
#define TILE_TITLE 17
#define TILE_SIZE_TXT 14
typedef struct {
  cw_rect tile[STADIUMS];
  float head_y, blurb_y, fixture_y, prompt_bottom, h_num, h_size;
  bool titles;
} stadium_layout;
static stadium_layout stadium_layout_of(float W, float H) {
  float s = H / 540.0f;
  stadium_layout L = { 0 };
  float gx = 12 * s, tw = fminf(168 * s, (W - 24 * s - (STADIUMS - 1) * gx) / STADIUMS);
  L.head_y = H * 0.06f;
  float y0 = fmaxf(H * 0.3f, L.head_y + measure_bold("THE PUG CUP", 50 * s).height + 10 * s);
  L.prompt_bottom = H - 10 * s;
  float y = L.prompt_bottom - prompt_line_h(menu_prompt(), W, 16 * s) - 10 * s;
  float fix_h = prompt_line_h("fixture 5: 3v3 against the all-stars", W, 15 * s);
  L.fixture_y = y - fix_h;
  y = L.fixture_y - 8 * s;
  float blurb_h = 0;
  for (int i = 0; i < STADIUMS; i++) {
    char b[200];
    snprintf(b, sizeof b, "%s:  %s", STADIUM_TITLES[i], STADIUM_BLURB[i]);
    blurb_h = fmaxf(blurb_h, prompt_line_h(b, W, 18 * s));
  }
  L.blurb_y = fminf(H * 0.62f, y - blurb_h);
  float room = L.blurb_y - cw_text_drawn_size(ui_font(18 * s), 18 * s) * 0.3f - 14 * s - y0; /* clear of the blurb's chip */
  L.h_num = measure_digits("5", TILE_NUM * s).height;
  L.h_size = measure("3v3", TILE_SIZE_TXT * s).height;
  float title_h = 0;
  for (int i = 0; i < STADIUMS; i++) title_h = fmaxf(title_h, measure_w(STADIUM_TITLES[i], TILE_TITLE * s, tw - 14 * s, CW_ALIGN_LEFT).height);
  float th = fmaxf(120 * s, 6 * s + L.h_num + 4 * s + title_h + 6 * s + L.h_size + 8 * s);
  L.titles = th <= room || th == 120 * s;
  if (!L.titles) th = fmaxf(fminf(120 * s, room), 6 * s + L.h_num + 16 * s); /* the cup size goes beside the number */
  float x0 = (W - (STADIUMS * tw + (STADIUMS - 1) * gx)) * 0.5f;
  for (int i = 0; i < STADIUMS; i++) L.tile[i] = cw_rect_make(x0 + i * (tw + gx), y0, tw, th);
  return L;
}
static cw_rect tile_rect(int i, float W, float H) { return stadium_layout_of(W, H).tile[i]; }
static bool in_rect(cw_vec2 m, cw_rect r) { return m.x >= r.x && m.x < r.x + r.w && m.y >= r.y && m.y < r.y + r.h; }

/* ── the fixed tick ─────────────────────────────────────────────────── */

static void sim_sounds(void) {
  const sim *s = &G.S;
  for (int i = 0; i < s->ev_n; i++) {
    const struct sim_event *e = &s->ev[i];
    switch (e->kind) {
    case EV_HIT: {
      float k = e->k;
      sfx_at(k > 0.45f ? SFX_HIT_BIG : SFX_HIT, e->at, 0.5f + 0.5f * k, 0.9f + 0.2f * k);
      /* the cat has opinions: a meow on a tap, a yowl on a whack, a hiss at a boosted pug */
      const pug *u = &s->p[e->a];
      if (u->boosting && k > 0.3f) sfx_at(SFX_HISS, e->at, 0.9f, 1);
      else if (k > 0.5f) sfx_at(SFX_YOWL, e->at, 0.6f + 0.4f * k, 1.15f - 0.3f * k);
      else if (k > 0.1f) sfx_at(SFX_MEOW, e->at, 0.4f + 0.6f * k, 1.2f - 0.3f * k);
      break;
    }
    case EV_BOUNCE: sfx_at(SFX_BOING, e->at, 0.3f + 0.5f * e->k, 1.1f - 0.3f * e->k); break;
    case EV_JUMP: case EV_DOUBLE: sfx_at(SFX_JUMP, e->at, 0.5f, e->kind == EV_DOUBLE ? 1.2f : 1); break;
    case EV_DODGE: sfx_at(SFX_DODGE, e->at, 0.6f, 1); break;
    case EV_LAND: if (e->k > 0.2f) sfx_at(SFX_LAND, e->at, 0.3f + 0.5f * e->k, 1); break;
    case EV_PAD: sfx_at(e->b ? SFX_PAD_BIG : SFX_PAD, e->at, 0.6f, 1); break;
    case EV_BUMP: sfx_at(SFX_BUMP, e->at, 0.4f + 0.6f * e->k, 1); break;
    case EV_DEMO:
      sfx_at(SFX_DEMO, e->at, 1, 1);
      sfx_at(SFX_BARK, e->at, 0.8f, 1.4f);
      snprintf(G.feed, sizeof G.feed, "%s flattened %s!", PUG_NAMES[e->a], PUG_NAMES[e->b]);
      G.feed_ticks = 180;
      break;
    case EV_GOAL:
      sfx(SFX_HORN, 1);
      sfx(SFX_CHEER, 1);
      sfx_at(SFX_YOWL, e->at, 1, 0.8f);
      break;
    case EV_KICKOFF: sfx_v(SFX_PURR, 0.35f, 1); break;
    case EV_GO: sfx(SFX_GO, 1); sfx_v(SFX_BARK, 0.7f, 1); break;
    case EV_OVERTIME: case EV_FINAL: sfx(SFX_WHISTLE, 1); break;
    default: break;
    }
  }
  if (s->phase == PH_KICKOFF && (s->phase_ticks == 1 || s->phase_ticks == 60 || s->phase_ticks == 120)) sfx(SFX_BEEP, 0.8f);
}

static void finish_match(void) {
  G.state = GS_FULLTIME;
  G.state_ticks = 0;
  /* the MVP: most points on the winning side */
  int best = -1;
  for (int i = 0; i < MAXP; i++)
    if (G.S.p[i].on && (G.S.winner < 0 || G.S.p[i].team == G.S.winner) && (best < 0 || G.S.p[i].points > G.S.p[best].points)) best = i;
  G.mvp = best;
  if (G.mode == MODE_CUP && G.S.winner == TEAM_BLUE && G.stadium >= 1) {
    int i = G.stadium - 1;
    bool first = !SAVE.won[i];
    SAVE.won[i] = 1;
    int margin = G.S.score[0] - G.S.score[1];
    if (margin > SAVE.best_margin[i]) SAVE.best_margin[i] = margin;
    if (first && i + 1 < STADIUMS) SAVE.shown[i + 1] = 0;
    save_write();
  }
  crowd_bed(false);
  sfx(SFX_CHEER, 1);
}

static void sheet_rebuild_pugs(void) {
  int keep = G.cursor, st = G.state_ticks, col = G.col;
  enter_title();
  G.state = GS_SHEET;
  G.cursor = keep;
  G.col = col;
  G.state_ticks = st;
}

/* change one setting of a slot on the team sheet: col 0 who plays, 1 coat,
 * 2 hat (unlocked ones), 3 boost trail (unlocked ones) */
static void sheet_change(int i, int col, int dx) {
  bool rebuild = false;
  if (col == 0) {
    int was = G.slot[i];
    G.slot[i] = SLOT_OFF; /* its pad is free while it changes */
    int v = was, pad = free_pad();
    for (int k = 0; k < SLOT_KINDS; k++) {
      v = (v + dx + SLOT_KINDS) % SLOT_KINDS;
      if (v == SLOT_OFF && i == 0) continue; /* the Biscuits always have a pug */
      if (v == SLOT_HUMAN && pad < 0) continue; /* four players already */
      break;
    }
    G.slot[i] = v;
    if (v == SLOT_HUMAN) G.pad_of[i] = was == SLOT_HUMAN ? G.pad_of[i] : pad;
    rebuild = true;
  } else if (col == 1) {
    G.look[i].coat = (G.look[i].coat + dx + PUG_KINDS) % PUG_KINDS;
    rebuild = true;
  } else if (col == 2) {
    int h = G.look[i].hat;
    for (int k = 0; k < HAT_KINDS; k++) {
      h = (h + dx + HAT_KINDS) % HAT_KINDS;
      if (hat_open(h)) break;
    }
    G.look[i].hat = h;
    rebuild = true;
  } else {
    int t = G.look[i].trail;
    for (int k = 0; k < TRAIL_KINDS; k++) {
      t = (t + dx + TRAIL_KINDS) % TRAIL_KINDS;
      if (trail_open(t)) break;
    }
    G.look[i].trail = t;
  }
  sfx(SFX_MOVE, 0.6f);
  if (rebuild) sheet_rebuild_pugs();
}
/* a setting's cell on a slot's card (shared by the HUD and the hit tests) */
static cw_rect cell_rect(cw_rect card, int c, float W, float H) {
  sheet_layout L = sheet_layout_of(W, H);
  float s = H / 540.0f, x0 = card.x + (L.faces_beside ? 6 * s : L.face_col), y0 = card.y + 6 * s + L.h_name + 6 * s;
  int col = L.cell_cols == 2 ? c % 2 : 0, row = L.cell_cols == 2 ? c / 2 : c;
  return cw_rect_make(x0 + col * (L.cell_w + 4 * s), y0 + row * (L.h_cell + 2 * s), L.cell_w, L.h_cell);
}


/* pad p takes a pug on the side with fewer players: a CPU's first, else an
 * empty slot (then it plays a side one bigger) */
static bool sheet_join(int p) {
  int hum[2] = { 0, 0 };
  for (int i = 0; i < MAXP; i++) hum[i & 1] += G.slot[i] == SLOT_HUMAN;
  int first = hum[TEAM_RED] < hum[TEAM_BLUE] ? TEAM_RED : TEAM_BLUE;
  for (int pass = 0; pass < 4; pass++) {
    int team = pass & 1 ? 1 - first : first;
    bool want_cpu = pass < 2;
    for (int i = team; i < MAXP; i += 2)
      if (want_cpu ? G.slot[i] >= SLOT_ROOKIE : G.slot[i] == SLOT_OFF) {
        G.slot[i] = SLOT_HUMAN;
        G.pad_of[i] = p;
        sheet_rebuild_pugs();
        return true;
      }
  }
  return false;
}
/* a player's pug changes sides: it trades places (and looks) with the other
 * side's first CPU, else its first empty slot */
static bool sheet_switch(int me) {
  int other = 1 - (me & 1), to = -1;
  for (int i = other; i < MAXP && to < 0; i += 2)
    if (G.slot[i] >= SLOT_ROOKIE) to = i;
  for (int i = other; i < MAXP && to < 0; i += 2)
    if (G.slot[i] == SLOT_OFF) to = i;
  if (to < 0) return false;
  int was = G.slot[to];
  pug_look lk = G.look[to];
  G.slot[to] = SLOT_HUMAN;
  G.pad_of[to] = G.pad_of[me];
  G.look[to] = G.look[me];
  G.look[me] = lk;
  G.slot[me] = was;
  /* a side left with nobody keeps a CPU */
  int left = 0;
  for (int i = me & 1; i < MAXP; i += 2) left += G.slot[i] != SLOT_OFF;
  if (!left) G.slot[me] = SLOT_PRO;
  sheet_rebuild_pugs();
  return true;
}

static void fixed_body(void);
static void fixed(void *u, double dt) {
  (void)u;
  (void)dt;
  perf_tick_begin();
  fixed_body();
  perf_tick_end();
}
static void fixed_body(void) {
  g_rendering = false; /* prompts are measured in render only */
  G.ticks++;
  G.state_ticks++;
  read_mouse();
  for (int i = 0; i < SFX_COUNT; i++)
    if (A.cooldown[i] > 0) A.cooldown[i]--;
  if (G.feed_ticks > 0) G.feed_ticks--;
  cw_vec2 cs = cw_r2d_canvas_size(), m = mouse_canvas();
  bool confirm = m_confirm(), back = m_back();
  int dx = m_dx(), dy = m_dy();
  switch (G.state) {
  case GS_TITLE: {
    if (dy || dx) {
      G.menu = (G.menu + dy + dx + 2) % 2;
      sfx(SFX_MOVE, 0.5f);
    }
    int hover = -1;
    for (int i = 0; i < 2; i++)
      if (in_rect(m, title_button(i, cs.x, cs.y))) hover = i;
    if (pointer_menus() && hover >= 0) G.menu = hover;
    if (G.state_ticks > 20 && (confirm || any_pressed(G.a_start) || (mouse_clicked && hover >= 0))) {
      sfx(SFX_SELECT, 1);
      sfx_v(SFX_BARK, 0.6f, 1.1f);
      G.mode = G.menu == 0 ? MODE_EXHIBITION : MODE_CUP;
      G.cursor = 0;
      G.col = 0;
      if (G.mode == MODE_EXHIBITION) G.state = GS_SHEET;
      else {
        for (int i = 0; i < STADIUMS; i++)
          if (stadium_open(i) && !SAVE.won[i]) {
            G.cursor = i;
            break;
          }
        enter_stadium_select();
      }
      G.state_ticks = 0;
    }
    break;
  }
  case GS_SHEET: {
    /* rows: the six slots (cursor 0..5 walks blue / red, row by row), then
     * the clock and KICK OFF. Left / right on a slot changes the column
     * value under the column cursor: who plays, coat, hat, trail. Player 1
     * (pad 1, the keyboard, the mouse) works the cursor; pads 2-4 join. */
    int rows = MAXP + 1;
    dx = (cw_action_just_pressed(0, G.m_right) ? 1 : 0) - (cw_action_just_pressed(0, G.m_left) ? 1 : 0);
    dy = (cw_action_just_pressed(0, G.m_down) ? 1 : 0) - (cw_action_just_pressed(0, G.m_up) ? 1 : 0);
    confirm = cw_action_just_pressed(0, G.m_ok);
    back = cw_action_just_pressed(0, G.a_esc);
    if (dy) { /* the slots in reading order (blue 1, red 1, blue 2, ...), then KICK OFF */
      G.cursor = (G.cursor + dy + rows) % rows;
      sfx(SFX_MOVE, 0.5f);
    }
    if (cw_action_just_pressed(0, G.m_alt) && G.cursor < MAXP) {
      G.col = (G.col + 1) % 4;
      sfx(SFX_MOVE, 0.6f);
    } else if (cw_action_just_pressed(0, G.m_alt) && G.cursor == MAXP) { /* the party rules */
      G.rules = (G.rules + 1) % RULES_KINDS;
      sfx(SFX_MOVE, 0.6f);
    }
    if (dx && G.cursor < MAXP) sheet_change(G.cursor, G.col, dx);
    if (dx && G.cursor == MAXP) {
      G.secs_i = CW_CLAMP(G.secs_i + dx, 0, 2);
      sfx(SFX_MOVE, 0.6f);
    }
    /* every pad: (A) joins (pads 2-4), a bumper (or left / right on pads
     * 2-4) takes its pug to the other side, (B) leaves (pads 2-4) */
    for (int p = 0; p < 4; p++) {
      int me = slot_of_pad(p);
      bool side = cw_action_just_pressed(p, G.m_team) ||
                  (p > 0 && (cw_action_just_pressed(p, G.m_left) || cw_action_just_pressed(p, G.m_right)));
      if (p > 0 && me < 0 && cw_action_just_pressed(p, G.m_ok)) {
        if (sheet_join(p)) sfx(SFX_SELECT, 0.8f);
        else sfx(SFX_LOCKED, 0.8f);
      } else if (me >= 0 && side) {
        if (sheet_switch(me)) sfx(SFX_SELECT, 0.7f);
        else sfx(SFX_LOCKED, 0.8f);
      } else if (p > 0 && me >= 0 && cw_action_just_pressed(p, G.m_leave)) {
        G.slot[me] = SLOT_PRO; /* a CPU takes the pug back */
        sfx(SFX_MOVE, 0.7f);
        sheet_rebuild_pugs();
      }
    }
    int hover = -1;
    for (int i = 0; i < MAXP; i++)
      if (in_rect(m, slot_rect(i, cs.x, cs.y))) hover = i;
    if (in_rect(m, go_rect(cs.x, cs.y))) hover = MAXP;
    if (!shows_glyphs() && hover >= 0 && mouse_moved) G.cursor = hover;
    /* a click or tap picks a card; on the picked card it steps the setting it lands on */
    if (mouse_clicked && hover >= 0 && hover < MAXP) {
      if (hover != G.cursor) {
        G.cursor = hover;
        sfx(SFX_MOVE, 0.5f);
      } else {
        cw_rect card = slot_rect(hover, cs.x, cs.y);
        for (int c = 0; c < 4; c++)
          if (in_rect(m, cell_rect(card, c, cs.x, cs.y))) {
            G.col = c;
            sheet_change(hover, c, 1);
            break;
          }
      }
    }
    int blue = 0, red = 0;
    for (int i = 0; i < MAXP; i++)
      if (G.slot[i] != SLOT_OFF) {
        if (i & 1) red++;
        else blue++;
      }
    bool go = G.state_ticks > 10 &&
              (any_pressed(G.a_start) || (confirm && G.cursor == MAXP && G.state_ticks > 10) || (mouse_clicked && hover == MAXP));
    if (go && blue >= 1 && red >= 1) {
      for (int i = 0; i < MAXP; i++) {
        SAVE.slot[i] = (uint8_t)G.slot[i];
        SAVE.coat[i] = (uint8_t)G.look[i].coat;
        SAVE.hat[i] = (uint8_t)G.look[i].hat;
        SAVE.trail[i] = (uint8_t)G.look[i].trail;
      }
      SAVE.secs_i = (uint8_t)G.secs_i;
      save_write();
      memcpy(sheet_pad, G.pad_of, sizeof sheet_pad);
      sfx(SFX_SELECT, 1);
      G.cursor = 0;
      enter_stadium_select();
    } else if (go) sfx(SFX_LOCKED, 1);
    if (back && G.state_ticks > 5) {
      G.state = GS_TITLE;
      G.state_ticks = 0;
    }
    break;
  }
  case GS_STADIUM: {
    if (dx) {
      int c = G.cursor + dx;
      if (c >= 0 && c < STADIUMS) {
        G.cursor = c;
        sfx(SFX_MOVE, 0.5f);
      }
    }
    int hover = -1;
    for (int i = 0; i < STADIUMS; i++)
      if (in_rect(m, tile_rect(i, cs.x, cs.y))) hover = i;
    if (!shows_glyphs() && hover >= 0 && mouse_moved) G.cursor = hover;
    if (G.bump_ticks > 0) G.bump_ticks--;
    if (G.unlock_tile >= 0 && ++G.unlock_ticks == 24) sfx(SFX_UNLOCK, 1);
    bool pick = G.state_ticks > 10 && (confirm || any_pressed(G.a_start) || (mouse_clicked && hover >= 0));
    if (pick && mouse_clicked && hover >= 0) G.cursor = hover;
    if (pick && !tile_open(G.cursor)) {
      G.bump_tile = G.cursor;
      G.bump_ticks = 18;
      sfx(SFX_LOCKED, 1);
    } else if (pick) {
      sfx(SFX_SELECT, 1);
      if (G.mode == MODE_CUP) begin_cup(G.cursor + 1);
      else start_match(G.cursor + 1);
    } else if (back && G.state_ticks > 5) {
      G.state = G.mode == MODE_EXHIBITION ? GS_SHEET : GS_TITLE;
      G.state_ticks = 0;
    }
    break;
  }
  case GS_MATCH: {
    if (hitstop_hold > 0) { /* the match holds for a beat (no input read, nothing steps) */
      hitstop_hold--;
      hitstop_held++;
      hitstop_frame = true;
      G.S.ev_n = 0;
      if (any_pressed(G.a_start)) G.state = GS_PAUSE, G.menu = 0, G.state_ticks = 0;
      break;
    }
    if (hitstop_cool > 0) hitstop_cool--;
    pin in[MAXP] = { 0 };
    for (int i = 0; i < MAXP; i++) {
      if (G.slot[i] == SLOT_HUMAN) in[i] = human_pin(i);
      else if (G.slot[i] >= SLOT_ROOKIE) in[i] = ai_think(&G.S, i, G.slot[i] - SLOT_ROOKIE, &G.ai[i]);
#ifdef PUGBALL_DEMO_TEST
      if (i == 1) in[i] = (pin){ 0 }; /* the parked pug waits to be flattened */
#endif
#ifdef PUGBALL_AUTOPILOT
      if (G.slot[i] == SLOT_HUMAN && getenv("PUG_ART_AIPLAY")) in[i] = ai_think(&G.S, i, 2, &G.ai[i]); /* art captures: the chase camera on a pug that plays itself */
#endif
    }
    for (int i = 0; i < MAXP; i++) /* each human toggles their own ball cam */
      if (G.human_of[i] >= 0 && cw_action_just_pressed(G.human_of[i], G.a_ballcam)) G.ballcam_h[G.human_of[i]] ^= 1;
    G.ballcam = 0;
    for (int p = 0; p < 4; p++) G.ballcam |= G.ballcam_h[p] << p;
    sim_step(&G.S, in);
    replay_record(&G.S);
    static FILE *rec; /* dev aid: PUG_RECORD=file logs every tick's input (tools/make-gate-script.mjs) */
    if (!rec && DEV.record) rec = fopen(DEV.record, "w");
    if (rec) fprintf(rec, "%d %d %d %d %d\n", G.S.tick, in[0].thr, in[0].steer, in[0].pitch, in[0].btn), fflush(rec);
    fx_events(&G.S);
    sim_sounds();
    for (int e = 0; e < G.S.ev_n && hitstop_on && hitstop_cool == 0; e++) {
      const struct sim_event *v = &G.S.ev[e];
      int hold = v->kind == EV_DEMO ? 4 : v->kind == EV_HIT && v->k >= HIT_STOP_K ? 2 + (int)(2.0f * cw_clampf((v->k - HIT_STOP_K) / (1 - HIT_STOP_K), 0, 1) + 0.5f) : 0;
      if (hold) hitstop_hold = hold, hitstop_cool = 40, hitstops++;
    }
    if (G.S.phase == PH_OVER && G.S.phase_ticks > 150) finish_match();
    else if (G.S.phase == PH_GOAL && G.S.phase_ticks == REPLAY_AT && RP.n > 60 && !DEV.no_replay) replay_start();
    else if (any_pressed(G.a_start)) {
      G.state = GS_PAUSE;
      G.menu = 0;
      G.state_ticks = 0;
    }
    break;
  }
  case GS_REPLAY: {
    RP.t += REPLAY_SPEED;
    bool skip = G.state_ticks > 20 && (confirm || back || any_pressed(G.a_start) || any_pressed(G.a_jump) || any_pressed(G.a_boost) ||
                                       any_pressed(G.a_ballcam) || mouse_clicked);
    if (skip || RP.t >= (float)(RP.n - 1)) replay_end();
    else replay_view();
    break;
  }
  case GS_PAUSE:
    if (cw_quality_menu_is_open()) break; /* the graphics page has the presses */
  {
    /* RESUME and QUIT side by side at the bottom, the two text rows above
     * them: up and down walk the rows, left and right pick a button or
     * change a row; a press or a tap on a row changes it too */
    pause_layout pl = pause_layout_of(cs.x, cs.y);
    bool text_row = G.menu == PM_TEXT_SIZE || G.menu == PM_TEXT_BG;
    int change = 0;
    if (dy < 0) G.menu = G.menu == PM_TEXT_BG ? PM_TEXT_SIZE : G.menu == PM_TEXT_SIZE ? PM_RESUME : PM_TEXT_BG, sfx(SFX_MOVE, 0.5f);
    else if (dy > 0) G.menu = G.menu == PM_TEXT_SIZE ? PM_TEXT_BG : G.menu == PM_TEXT_BG ? PM_RESUME : PM_TEXT_SIZE, sfx(SFX_MOVE, 0.5f);
    else if (dx && text_row) change = dx;
    else if (dx) G.menu = G.menu == PM_RESUME ? PM_QUIT : PM_RESUME, sfx(SFX_MOVE, 0.5f);
    for (int i = 0; i < 2; i++) /* a click or a tap on RESUME / QUIT */
      if (mouse_clicked && in_rect(m, pl.btn[i])) G.menu = i, confirm = true;
    for (int k = 0; k < 2; k++)
      if (mouse_clicked && in_rect(m, pl.row[k])) G.menu = PM_TEXT_SIZE + k, change = 1, confirm = false;
    if (confirm && text_row) change = 1, confirm = false;
    if (change && G.state_ticks > 5) {
      if (G.menu == PM_TEXT_SIZE) change > 0 ? cw_text_scale_cycle() : cw_text_scale_cycle_back();
      else for (int k = 0; k < (change > 0 ? 1 : 2); k++) cw_text_backdrop_cycle(); /* three settings: twice is back one */
      sfx(SFX_SELECT, 0.6f);
      save_write();
    }
    if (G.state_ticks > 5 && (any_pressed(G.a_start) || back || (confirm && G.menu == PM_RESUME))) G.state = GS_MATCH;
    else if (G.state_ticks > 5 && confirm && G.menu == PM_QUIT) enter_title();
  }
    break;
  case GS_FULLTIME:
    if (G.state_ticks > 150 && (confirm || any_pressed(G.a_start) || mouse_clicked)) {
      bool cup = G.mode == MODE_CUP, won = cup && G.S.winner == TEAM_BLUE;
      int st = G.stadium;
      for (int i = 0; i < MAXP; i++) G.slot[i] = SAVE.slot[i];
      memcpy(G.pad_of, sheet_pad, sizeof G.pad_of);
      enter_title();
      if (cup) {
        G.cursor = won && st < STADIUMS ? st : st - 1;
        enter_stadium_select();
      } else {
        G.state = GS_STADIUM;
        G.state_ticks = 0;
        G.cursor = st - 1;
      }
    }
    break;
  default: break;
  }
  if (pending_stadium > 0) {
    int a = pending_stadium;
    pending_stadium = -1;
    G.mode = MODE_EXHIBITION;
    start_match(a);
  }
  if (G.state == GS_REPLAY) {
    net_time_scale(REPLAY_SPEED); /* the nets in slow motion too */
    world_tick(&RP.view);
    net_time_scale(1);
    fx_tick(&RP.view);
    fx_events(&RP.view);
    scenery_tick(&RP.view, G.ticks, 0);
  } else if (G.state == GS_MATCH || G.state == GS_FULLTIME) {
    if (G.state == GS_FULLTIME) G.S.ev_n = 0;
    world_tick(&G.S);
    track_tick();
    if (!hitstop_frame) fx_tick(&G.S); /* the particles hold with the match */
    scenery_tick(&G.S, G.ticks, G.S.phase == PH_GOAL ? G.S.goal_team + 1 : 0); /* the scorers' fans leap */
  } else if (G.state != GS_PAUSE) {
    world_showcase(G.ticks, G.look, G.state == GS_SHEET && G.cursor < MAXP ? G.cursor : -1);
    world_tick(&G.S); /* the cat and pads idle */
    fx_tick(&G.S);
    scenery_tick(&G.S, G.ticks, 0);
  }
  camera_tick();
  hitstop_frame = false;
  ball_r_cm = (int32_t)(RB * 100 + 0.5f);
  save_fields();
  const sim *s = &G.S;
  G.phase = s->phase;
  G.clock = s->clock;
  G.score[0] = s->score[0], G.score[1] = s->score[1];
  G.winner = s->winner;
  G.hash = s->hash;
  G.ball_pos[0] = (int32_t)(s->ball.x * 100), G.ball_pos[1] = (int32_t)(s->ball.y * 100), G.ball_pos[2] = (int32_t)(s->ball.z * 100);
  for (int i = 0; i < MAXP; i++) {
    G.pos[i * 3] = (int32_t)(s->p[i].p.x * 100), G.pos[i * 3 + 1] = (int32_t)(s->p[i].p.y * 100), G.pos[i * 3 + 2] = (int32_t)(s->p[i].p.z * 100);
    G.slots[i] = G.slot[i];
    G.goals[i] = s->p[i].goals;
    G.points[i] = s->p[i].points;
    G.boost[i] = (int32_t)s->p[i].boost;
  }
  G.hits = s->hits, G.demos = s->demos, G.jumps = s->jumps, G.dodges = s->dodges, G.pads = s->pads_taken, G.bounces = s->bounces;
  int32_t ints[] = { G.state, G.mode, G.stadium, G.phase, G.score[0], G.score[1], G.clock };
  for (size_t k = 0; k < sizeof ints / sizeof ints[0]; k++) G.state_hash = (G.state_hash ^ (uint32_t)ints[k]) * 16777619u;
  G.state_hash = (G.state_hash ^ G.hash) * 16777619u;
}

static void gfx_input(void);
static void update(void *u, double dt) {
  read_device();
  (void)u;
  (void)dt;
  render_t0 = wall_ms();
  gfx_input();
  cw_lighting_stats ls;
  cw_lighting_get_stats(cw_scene_app_tree(), &ls);
  LIT.clustered = ls.clustered, LIT.shadowed = ls.shadowed, LIT.cascades = ls.cascades;
  if (!A.on) return;
  /* a listener per view (split screen: each spatial sound heard from the nearest pug's camera) */
  const cw_view *vs = NULL;
  int nv = G.nviews ? cw_pipeline_views(cw_pipeline_of(cw_scene_app_tree()), &vs) : 0;
  int nl = nv >= 2 ? nv : 1;
  for (int k = 0; k < nl; k++) {
    cw_node cam = nv >= 2 ? vs[k].camera : cw_render3d_camera(cw_scene_app_tree());
    if (!cw_node_valid(cam)) continue;
    const t3_mat4 *mm = cw_node3d_global_transform(cam);
    t3_vec3 p = { mm->e[12], mm->e[13], mm->e[14] }, f = { -mm->e[8], -mm->e[9], -mm->e[10] }, up = { mm->e[4], mm->e[5], mm->e[6] };
    cw_audio_set_listener_at(k, p, (t3_vec3){ 0, 0, 0 }, f, up);
  }
  cw_audio_set_listener_count(nl);
  cw_audio_update();
  if (A.wav) { /* offline: this frame's 1/60 s of the mix */
    static float buf[2 * 800];
    cw_audio_render(buf, 800);
    int16_t pcm[2 * 800];
    for (int i = 0; i < 1600; i++) pcm[i] = (int16_t)(cw_clampf(buf[i], -1, 1) * 32767);
    fwrite(pcm, 2, 1600, A.wav);
    A.wav_frames += 800;
  }
}

/* ── HUD (render2d over the 3D frame; render-only) ─────────────────── */

static void upper(char *b);
static float fit_title(const char *s, float size, float maxw);

static cw_color rgba(float r, float g, float b, float a) { return (cw_color){ r, g, b, a }; }

/* the outline alpha: the 12 offset stamps these outlines started as
 * overlapped about twice over each spot, so they read denser than one */
static float line_alpha(float a) { return 1 - (1 - a) * (1 - a); }
/* text with a soft outline, dark round light text and light round dark: one
 * layout, one draw (the outline is the SDF's, cw_text_style) */
static void text(const char *s, float x, float y, float size, cw_color c, cw_text_align align, float wrap) {
  cw_font f = size < 20 ? font_ui_bold : font_ui;
  bool light = c.r * 0.3f + c.g * 0.6f + c.b * 0.1f > 0.5f;
  cw_color line = light ? rgba(0.06f, 0.04f, 0.12f, line_alpha(0.85f * c.a)) : rgba(1, 0.98f, 0.95f, line_alpha(0.7f * c.a));
  cw_text_style st = { .size = size, .color = c, .align = align, .wrap_width = wrap, .outline_color = line,
                       .outline_width = light ? size * 0.09f + 0.6f : size * 0.05f + 0.4f };
  cw_r2d_text(f, s, cw_v2(x, y), &st);
}
/* display text: Lilita One, a thick outline and a soft dark under-glow */
static void bold(const char *s, float x, float y, float size, cw_color c, cw_text_align align, float wrap) {
  cw_text_style st = { .size = size, .color = c, .align = align, .wrap_width = wrap,
                       .outline_width = size * 0.07f, .outline_color = rgba(0.08f, 0.05f, 0.16f, c.a),
                       .shadow_color = rgba(0.05f, 0.03f, 0.12f, line_alpha(0.5f * c.a)), .shadow_offset = cw_v2(0, size * 0.05f),
                       .shadow_spread = size * 0.11f };
  cw_r2d_text(font_title, s, cw_v2(x, y), &st);
}
static void digits(const char *s, float x, float y, float size, cw_color c, cw_text_align align, float wrap) {
  cw_text_style st = { .size = size, .color = c, .align = align, .wrap_width = wrap, .outline_width = size * 0.06f,
                       .outline_color = rgba(0.04f, 0.03f, 0.1f, line_alpha(0.9f * c.a)) };
  cw_r2d_text(font_score, s, cw_v2(x, y), &st);
}
static void round_rect(cw_rect r, float rad, cw_color c) { cw_r2d_round_rect(r, rad, 8, c); }
static void panel(cw_rect r, float alpha, cw_color border, cw_color fill) {
  float rad = fminf(r.h * 0.25f, 20);
  round_rect(cw_rect_make(r.x + 3, r.y + 6, r.w, r.h), rad, rgba(0.03f, 0.02f, 0.08f, 0.3f * alpha));
  border.a *= alpha;
  fill.a *= alpha;
  round_rect(cw_rect_make(r.x - 3, r.y - 3, r.w + 6, r.h + 6), rad + 3, border);
  round_rect(r, rad, fill);
}
static void glass(cw_rect r, float alpha) { panel(r, alpha, rgba(1, 1, 1, 0.55f), rgba(0.07f, 0.06f, 0.16f, 0.66f)); }
static void chip(const char *s, float cx, float y, float size, float alpha) {
  cw_text_style st = { .size = size };
  cw_text_metrics mm = cw_font_measure(size < 20 ? font_ui_bold : font_ui, s, &st);
  float padx = size * 0.8f, pady = size * 0.3f;
  round_rect(cw_rect_make(cx - mm.width * 0.5f - padx, y - pady, mm.width + 2 * padx, mm.height + 2 * pady), size * 0.7f,
             rgba(0.06f, 0.04f, 0.12f, 0.55f * alpha));
}
/* text with button prompts in it ({jump}, {m_ok}: cartwheel/prompt.h) for
 * `player`'s device, placed as text() places it (x the box's left; centred or
 * right-aligned within wrap) */
static cw_vec2 ptext(const char *s, int player, float x, float y, float size, cw_color c, cw_text_align align, float wrap) {
  float px = align == CW_ALIGN_CENTER ? x + wrap * 0.5f : align == CW_ALIGN_RIGHT ? x + wrap : x;
  return cw_prompt_text(size < 20 ? font_ui_bold : font_ui, s, player, cw_v2(px, y), size, c, align);
}
/* a centred line on a dark chip, prompts drawn for `player` */
static void prompt_line_for(const char *s, int player, float W, float y, float size) {
  cw_font f = ui_font(size);
  float drawn = cw_text_drawn_size(f, size), padx = drawn * 0.8f, pady = drawn * 0.3f;
  s = prompt_wrap(s, player, size, W - 2 * padx - W * 0.04f); /* broken into lines to fit the canvas */
  cw_vec2 m = psize(f, s, player, size);
  round_rect(cw_rect_make(W * 0.5f - m.x * 0.5f - padx, y - pady, m.x + 2 * padx, m.y + 2 * pady), drawn * 0.7f, rgba(0.06f, 0.04f, 0.12f, 0.55f));
  ptext(s, player, 0, y, size, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, W);
}
static void prompt_line(const char *s, float W, float y, float size) { prompt_line_for(s, 0, W, y, size); }
/* a prompt line centred in the column x .. x + w, its text from y down
 * (a split-screen view's own line) */
static void prompt_line_in(const char *s, int player, float x, float w, float y, float size) {
  cw_font f = ui_font(size);
  float drawn = cw_text_drawn_size(f, size), padx = drawn * 0.8f, pady = drawn * 0.3f;
  s = prompt_wrap(s, player, size, w - 2 * padx - w * 0.04f);
  cw_vec2 m = psize(f, s, player, size);
  round_rect(cw_rect_make(x + w * 0.5f - m.x * 0.5f - padx, y - pady, m.x + 2 * padx, m.y + 2 * pady), drawn * 0.7f, rgba(0.06f, 0.04f, 0.12f, 0.55f));
  ptext(s, player, x, y, size, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, w);
}
/* a prompt line whose chip ends at bottom */
static void prompt_line_above_for(const char *s, int player, float W, float bottom, float size) {
  float pady = cw_text_drawn_size(ui_font(size), size) * 0.3f;
  prompt_line_for(s, player, W, bottom - prompt_line_h_for(s, player, W, size) + pady, size);
}
static void prompt_line_above(const char *s, float W, float bottom, float size) { prompt_line_above_for(s, 0, W, bottom, size); }
/* text on a panel of the game's own: no outline, the Text background adds nothing */
static void label(const char *s, float x, float y, float size, cw_color c, cw_text_align align, float wrap) {
  cw_text_style st = { .size = size, .color = c, .align = align, .wrap_width = wrap, .own_backdrop = true };
  cw_r2d_text(ui_font(size), s, cw_v2(x, y), &st);
}
static void star(float x, float y, float r, cw_color fill, float rot) {
  cw_vec2 p[10];
  for (int i = 0; i < 10; i++) {
    float a = rot - 1.5707963f + i * 0.6283185f, rr = i & 1 ? r * 0.45f : r;
    p[i] = cw_v2(x + rr * cw_cos(a), y + rr * cw_sin(a));
  }
  cw_r2d_fan(cw_v2(x, y), p, 10, true, fill);
  cw_r2d_polygon_lines(p, 10, r * 0.1f + 1, rgba(0.25f, 0.12f, 0.02f, fill.a));
}
static void padlock(float x, float y, float sz, float open, float alpha) {
  cw_vec2 arc[13];
  float lift = open * sz * 0.45f;
  for (int i = 0; i <= 12; i++) {
    float a = 3.1415927f * i / 12;
    arc[i] = cw_v2(x + sz * 0.3f * cw_cos(a), y - sz * 0.15f - lift - sz * 0.32f * cw_sin(a));
  }
  cw_color steel = rgba(0.75f, 0.75f, 0.8f, alpha), dark = rgba(0.15f, 0.1f, 0.2f, alpha);
  cw_r2d_polyline(arc, 13, sz * 0.13f + 1.5f, false, dark);
  cw_r2d_polyline(arc, 13, sz * 0.13f, false, steel);
  cw_rect body = cw_rect_make(x - sz * 0.42f, y - sz * 0.12f, sz * 0.84f, sz * 0.66f);
  round_rect(cw_rect_make(body.x - 1.5f, body.y - 1.5f, body.w + 3, body.h + 3), sz * 0.14f, dark);
  round_rect(body, sz * 0.12f, rgba(1, 0.75f, 0.25f, alpha));
  cw_vec2 c = cw_v2(body.x + body.w * 0.5f, body.y + body.h * 0.45f);
  cw_r2d_circle(c, sz * 0.08f, 12, dark);
}

/* a pug's face, flat (portraits) */
static const float COAT2D[PUG_KINDS][3] = { { 0.86f, 0.71f, 0.5f }, { 0.16f, 0.15f, 0.15f }, { 0.92f, 0.62f, 0.36f }, { 0.74f, 0.74f, 0.76f } };
static void pug_face(float x, float y, float r, int coat, int team, bool sad, float a) {
  cw_color furc = rgba(COAT2D[coat][0], COAT2D[coat][1], COAT2D[coat][2], a), mask = rgba(0.1f, 0.08f, 0.08f, a);
  cw_color tc = rgba(TEAM_RGB[team][0], TEAM_RGB[team][1], TEAM_RGB[team][2], a);
  cw_r2d_circle(cw_v2(x, y), r * 1.18f, 28, tc);
  cw_r2d_circle(cw_v2(x, y), r * 1.06f, 28, rgba(0.08f, 0.06f, 0.14f, a));
  for (int s = -1; s <= 1; s += 2) cw_r2d_circle(cw_v2(x + s * r * 0.78f, y - r * 0.45f), r * 0.32f, 14, mask);
  cw_r2d_circle(cw_v2(x, y + r * 0.05f), r * 0.9f, 28, furc);
  cw_r2d_circle(cw_v2(x, y + r * 0.38f), r * 0.5f, 22, mask);
  for (int s = -1; s <= 1; s += 2) {
    float ex = x + s * r * 0.38f, ey = y - r * 0.08f;
    if (sad) {
      cw_r2d_line(cw_v2(ex - r * 0.14f, ey - r * 0.14f), cw_v2(ex + r * 0.14f, ey + r * 0.14f), r * 0.08f + 1, mask);
      cw_r2d_line(cw_v2(ex - r * 0.14f, ey + r * 0.14f), cw_v2(ex + r * 0.14f, ey - r * 0.14f), r * 0.08f + 1, mask);
    } else {
      cw_r2d_circle(cw_v2(ex, ey), r * 0.24f, 16, rgba(1, 1, 1, a));
      cw_r2d_circle(cw_v2(ex, ey + r * 0.02f), r * 0.16f, 14, rgba(0.25f, 0.15f, 0.07f, a));
      cw_r2d_circle(cw_v2(ex, ey + r * 0.02f), r * 0.09f, 12, rgba(0.02f, 0.02f, 0.02f, a));
      cw_r2d_circle(cw_v2(ex + r * 0.07f, ey - r * 0.07f), r * 0.05f, 8, rgba(1, 1, 1, a));
    }
  }
  cw_r2d_circle(cw_v2(x, y + r * 0.28f), r * 0.13f, 12, rgba(0.02f, 0.02f, 0.02f, a));
  cw_r2d_circle(cw_v2(x + r * 0.06f, y + r * 0.62f), r * 0.1f, 10, rgba(1, 0.45f, 0.55f, a));
}

static const char *menu_prompt(void) {
  switch (G.state) {
  case GS_TITLE: return shows_glyphs() ? "{m_left|m_right} choose   {m_ok} go" : on_touch() ? "tap to choose" : "click to choose";
  case GS_SHEET:
    if (G.cursor == MAXP && shows_glyphs()) return "{m_up|m_down} pug   {m_left|m_right} clock   {m_alt} party rules   {start} kick off   {back} back";
    return shows_glyphs() ? "{m_up|m_down} pug   {m_left|m_right} change   {m_alt} next setting   {m_team} switch sides   {start} kick off   {back} back"
                          : "pick a pug, then click / tap a setting to change it   KICK OFF to play";
  case GS_STADIUM:
    return shows_glyphs() ? "{m_left|m_right} choose   {m_ok} go   {back} back" : on_touch() ? "tap a stadium" : "click a stadium";
  case GS_REPLAY: return shows_glyphs() ? "any button to skip" : on_touch() ? "tap to skip" : "click to skip";
  case GS_FULLTIME: return shows_glyphs() ? "{m_ok} to continue" : on_touch() ? "tap to continue" : "click to continue";
  default: return "";
  }
}

static void glow_cursor(cw_rect r, float s, float rad, bool dim) {
  float g = 4 * s + 2 * s * cw_sin(G.ticks * 0.15f);
  round_rect(cw_rect_make(r.x - g, r.y - g, r.w + 2 * g, r.h + 2 * g), rad + g, dim ? rgba(0.7f, 0.7f, 0.75f, 0.9f) : rgba(1, 0.85f, 0.3f, 0.95f));
}

static void draw_title(float W, float H, float s) {
  title_layout L = title_layout_of(W, H);
  float bob = 4 * s * cw_sin(G.ticks * 0.05f);
  /* the logo (art: its own size, whatever the text size) */
  const char *logo = "PUGBALL";
  static const float LC[7][3] = { { 1, 0.78f, 0.3f }, { 1, 0.6f, 0.25f }, { 1, 0.42f, 0.35f }, { 0.35f, 0.7f, 1 },
                                  { 0.4f, 0.85f, 0.55f }, { 1, 0.78f, 0.3f }, { 1, 0.55f, 0.7f } };
  float size = L.logo_size;
  cw_text_style st = { .size = size, .fixed_size = true };
  float total = cw_font_measure(font_title, logo, &st).width, x = (W - total) * 0.5f;
  for (int i = 0; logo[i]; i++) {
    char ch[2] = { logo[i], 0 };
    float w = cw_font_measure(font_title, ch, &st).width;
    float jump = fabsf(cw_sin(G.ticks * 0.06f - i * 0.5f)) * 12 * s * size / (LOGO_SIZE * s);
    cw_text_style ls = { .size = size, .color = rgba(LC[i][0], LC[i][1], LC[i][2], 1), .fixed_size = true, .outline_width = size * 0.07f,
                         .outline_color = rgba(0.08f, 0.05f, 0.16f, 1), .shadow_color = rgba(0.05f, 0.03f, 0.12f, line_alpha(0.5f)),
                         .shadow_offset = cw_v2(0, size * 0.05f), .shadow_spread = size * 0.11f };
    cw_r2d_text(font_title, ch, cw_v2(x, L.logo_y + bob - jump), &ls);
    x += w;
  }
  if (L.tag) prompt_line(TITLE_TAG, W, L.tag_y, 19 * s);
  for (int i = 0; i < 2; i++) {
    cw_rect r = L.btn[i];
    bool cur = G.menu == i;
    if (cur) glow_cursor(r, s, 20, false);
    panel(r, 1, rgba(1, 1, 1, 0.8f), cur ? rgba(0.95f, 0.45f, 0.2f, 0.95f) : rgba(0.12f, 0.1f, 0.28f, 0.85f));
    bold(TITLE_ITEMS[i], r.x, r.y + 2 * s, TITLE_ITEM * s, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, r.w);
    label(TITLE_SUBS[i], r.x, r.y + L.sub_dy, TITLE_SUB * s, rgba(1, 0.92f, 0.8f, 0.95f), CW_ALIGN_CENTER, r.w);
  }
  prompt_line_above(menu_prompt(), W, L.prompt_bottom, 16 * s);
}

static void draw_sheet(float W, float H, float s) {
  sheet_layout L = sheet_layout_of(W, H);
  bold("THE TEAM SHEET", 0, H * 0.02f, 44 * s, rgba(1, 0.8f, 0.3f, 1), CW_ALIGN_CENTER, W);
  char buf[96];
  for (int t = 0; t < 2; t++) {
    cw_rect r0 = L.card[t + 2 * L.first];
    digits(TEAM_NAMES[t], r0.x, L.team_y, 20 * s, rgba(TEAM_RGB[t][0] * 0.6f + 0.4f, TEAM_RGB[t][1] * 0.6f + 0.4f, TEAM_RGB[t][2] * 0.6f + 0.4f, 1),
           CW_ALIGN_CENTER, r0.w);
  }
  for (int i = 0; i < MAXP; i++) {
    cw_rect r = L.card[i];
    if (r.w <= 0) continue; /* scrolled out */
    int team = i & 1;
    bool cur = G.cursor == i, off = G.slot[i] == SLOT_OFF;
    cw_color tc = rgba(TEAM_RGB[team][0], TEAM_RGB[team][1], TEAM_RGB[team][2], 1);
    if (cur) glow_cursor(r, s, 18, false);
    panel(r, off ? 0.55f : 1, tc, rgba(0.08f, 0.06f, 0.16f, 0.84f));
    float nx;
    if (L.faces_beside) {
      pug_face(r.x + 6 * s + L.face_r * 1.18f, r.y + 6 * s + L.h_name * 0.5f, L.face_r, G.look[i].coat, team, off, off ? 0.45f : 1);
      nx = r.x + 6 * s + 2 * L.face_r * 1.18f + 8 * s;
    } else {
      pug_face(r.x + L.face_col * 0.5f, r.y + r.h * 0.5f, L.face_r, G.look[i].coat, team, off, off ? 0.45f : 1);
      nx = r.x + L.face_col;
    }
    label(PUG_NAMES[i], nx, r.y + 6 * s, SHEET_NAME * s, rgba(1, 1, 1, off ? 0.5f : 1), CW_ALIGN_LEFT, 0);
    cw_color sc = G.slot[i] == SLOT_HUMAN ? rgba(0.55f, 1, 0.6f, 1) : off ? rgba(0.65f, 0.65f, 0.7f, 1) : rgba(0.75f, 0.85f, 1, 1);
    const char *vals[4] = { SLOT_NAME[G.slot[i]], PUG_COAT_NAME[G.look[i].coat], HAT_NAME[G.look[i].hat], TRAIL_NAME[G.look[i].trail] };
    for (int c = 0; c < 4; c++) {
      cw_rect cr = cell_rect(r, c, W, H);
      bool sel = cur && G.col == c;
      if (sel) round_rect(cr, 8 * s, rgba(1, 0.8f, 0.3f, 0.3f));
      cw_color vc = c == 0 ? sc : rgba(1, 0.95f, 0.85f, off ? 0.4f : 0.95f);
      float ty = cr.y + 2 * s;
      if (sel) {
        label("<", cr.x + 3 * s, ty, SHEET_CELL * s, vc, CW_ALIGN_LEFT, 0);
        label(">", cr.x, ty, SHEET_CELL * s, vc, CW_ALIGN_RIGHT, cr.w - 3 * s);
      }
      label(vals[c], cr.x + L.arrow_w, ty, SHEET_CELL * s, vc, CW_ALIGN_LEFT, 0);
    }
    if (G.slot[i] == SLOT_HUMAN) {
      int k = G.pad_of[i];
      snprintf(buf, sizeof buf, "P%d  pad %d", k + 1, k + 1);
      label(buf, r.x, r.y + 6 * s + (L.h_name - measure(buf, SHEET_PLABEL * s).height) * 0.5f, SHEET_PLABEL * s, rgba(0.6f, 1, 0.65f, 0.95f), CW_ALIGN_RIGHT, r.w - 10 * s);
    }
  }
  /* more cards above or below: a mark on each column */
  for (int t = 0; t < 2; t++) {
    cw_rect a = L.card[t + 2 * L.first], z = L.card[t + 2 * (L.first + L.rows_shown - 1)];
    float mx = a.x + a.w * 0.5f, w = 12 * s;
    if (L.first > 0) {
      cw_vec2 tri[3] = { { mx - w, a.y - 4 * s }, { mx + w, a.y - 4 * s }, { mx, a.y - 4 * s - w } };
      cw_r2d_polygon(tri, 3, rgba(1, 0.85f, 0.3f, 0.95f));
    }
    if (L.first + L.rows_shown < 3) {
      float y = z.y + z.h + 4 * s;
      cw_vec2 tri[3] = { { mx - w, y }, { mx + w, y }, { mx, y + w } };
      cw_r2d_polygon(tri, 3, rgba(1, 0.85f, 0.3f, 0.95f));
    }
  }
  cw_rect gr = L.go;
  if (G.cursor == MAXP) glow_cursor(gr, s, 18, false);
  panel(gr, 1, rgba(1, 1, 1, 0.75f), rgba(0.95f, 0.45f, 0.2f, 0.94f));
  static const char *const RULE_NAME[RULES_KINDS] = { "", "   MOON CAT", "   BOTTOMLESS BOOST", "   BIG CAT" };
  snprintf(buf, sizeof buf, "KICK OFF THE CAT   %d:00%s", MATCH_SECS[G.secs_i] / 60, RULE_NAME[G.rules % RULES_KINDS]);
  float gsz = 24 * s, gwid = measure_bold(buf, gsz).width;
  if (gwid > gr.w - 20 * s) gsz = fmaxf(16 * s, gsz * (gr.w - 20 * s) / gwid); /* (a long rule's name) */
  bold(buf, gr.x, gr.y + (gr.h - measure_bold(buf, gsz).height) * 0.5f, gsz, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, gr.w);
  if (L.pads_line) prompt_line_for(sheet_pads_prompt(), 1, W, L.pads_y, 16 * s); /* pads 2-4: drawn for P2's pad */
  prompt_line_above(menu_prompt(), W, L.prompt_bottom, 16 * s);
}

static void draw_stadium_select(float W, float H, float s) {
  stadium_layout L = stadium_layout_of(W, H);
  char buf[200];
  bool banner = G.unlock_tile >= 0 && G.unlock_ticks >= 24 && G.unlock_ticks < 110;
  if (!banner) bold(G.mode == MODE_CUP ? "THE PUG CUP" : "PICK A STADIUM", 0, L.head_y, 50 * s, rgba(1, 0.8f, 0.3f, 1), CW_ALIGN_CENTER, W);
  for (int i = 0; i < STADIUMS; i++) {
    cw_rect r = L.tile[i];
    bool cur = i == G.cursor;
    bool unlocking = i == G.unlock_tile && G.unlock_ticks < 80;
    float ut = unlocking ? (float)G.unlock_ticks : 999;
    bool locked = !tile_open(i) || (unlocking && ut < 24);
    if (i == G.bump_tile && G.bump_ticks > 0) r.x += cw_sin(G.bump_ticks * 1.7f) * 7 * s * G.bump_ticks / 18.0f;
    if (unlocking && ut >= 24) {
      float k = (ut - 24) / 56, pop = 1 + 0.14f * cw_sin(k * 3.1415927f) * (1 - k);
      r = cw_rect_make(r.x - r.w * (pop - 1) * 0.5f, r.y - r.h * (pop - 1) * 0.5f, r.w * pop, r.h * pop);
    }
    const float *tc = THEME_RGB[i];
    if (cur) glow_cursor(r, s, 20, locked);
    if (locked) panel(r, 1, rgba(0.4f, 0.4f, 0.45f, 1), rgba(0.17f, 0.16f, 0.22f, 0.92f));
    else panel(r, 1, rgba(tc[0], tc[1], tc[2], 1), rgba(tc[0] * 0.32f, tc[1] * 0.32f, tc[2] * 0.32f + 0.06f, 0.92f));
    snprintf(buf, sizeof buf, "%d", i + 1);
    digits(buf, r.x + 10 * s, r.y + 6 * s, TILE_NUM * s, locked ? rgba(0.55f, 0.55f, 0.6f, 1) : rgba(tc[0], tc[1], tc[2], 1), CW_ALIGN_LEFT, 0);
    if (L.titles) label(STADIUM_TITLES[i], r.x + 8 * s, r.y + 10 * s + L.h_num, TILE_TITLE * s, rgba(1, 1, 1, locked ? 0.45f : 1), CW_ALIGN_LEFT, r.w - 14 * s);
    float lock_sz = fminf(26 * s, r.h * 0.3f), lock_y = r.y + r.h - lock_sz * 0.85f;
    if (locked) {
      padlock(r.x + r.w * 0.5f, lock_y, lock_sz, 0, 1);
      continue;
    }
    if (unlocking && ut < 70) {
      float k = (ut - 24) / 46;
      padlock(r.x + r.w * 0.5f + k * 30 * s, lock_y - k * k * 90 * s, lock_sz, fminf(1, k * 4), 1 - k);
      for (int p = 0; p < 8; p++) {
        float a = p * 0.785f + 0.3f, d = (10 + k * 70) * s;
        star(r.x + r.w * 0.5f + d * cw_cos(a), r.y + r.h * 0.5f + d * cw_sin(a), (6 - 4 * k) * s, rgba(1, 0.9f, 0.3f, 1 - k), k * 3);
      }
    }
    if (G.mode == MODE_CUP) {
      float sr = fminf(13 * s, L.h_num * 0.45f);
      if (SAVE.won[i]) star(r.x + r.w - sr - 8 * s, r.y + 6 * s + L.h_num * 0.5f, sr, rgba(1, 0.82f, 0.15f, 1), 0);
      snprintf(buf, sizeof buf, "%dv%d", CUP_SIZE[i], CUP_SIZE[i]);
      if (!L.titles) label(buf, r.x + 14 * s + measure_digits("5", TILE_NUM * s).width, r.y + 6 * s + (L.h_num - L.h_size) * 0.5f, TILE_SIZE_TXT * s,
                           rgba(1, 0.95f, 0.85f, 0.9f), CW_ALIGN_LEFT, 0);
      else label(buf, r.x + 8 * s, r.y + r.h - L.h_size - 8 * s, TILE_SIZE_TXT * s, rgba(1, 0.95f, 0.85f, 0.9f), CW_ALIGN_LEFT, 0);
    }
  }
  if (banner) { /* in the heading's place */
    snprintf(buf, sizeof buf, "%s IS OPEN!", STADIUM_TITLES[G.unlock_tile]);
    upper(buf);
    float a = cw_clampf((110 - G.unlock_ticks) / 20.0f, 0, 1);
    bold(buf, 0, L.head_y, fit_title(buf, 40 * s, W - 24 * s), rgba(1, 0.92f, 0.4f, a), CW_ALIGN_CENTER, W);
  }
  const char *b = tile_open(G.cursor) ? STADIUM_BLURB[G.cursor] : G.mode == MODE_CUP ? "Win the fixture before it to open this one."
                                                                                         : "Win it in the Pug Cup to play here.";
  if (!L.titles) { /* the tiles have no room for their titles: the cursor's names itself */
    snprintf(buf, sizeof buf, "%s:  %s", STADIUM_TITLES[G.cursor], b);
    b = buf;
  }
  prompt_line(b, W, L.blurb_y, 18 * s);
  if (G.mode == MODE_CUP && stadium_open(G.cursor)) {
    static const char *const LV[3] = { "rookies", "pros", "all-stars" };
    char fb[96];
    snprintf(fb, sizeof fb, "fixture %d: %dv%d against the %s", G.cursor + 1, CUP_SIZE[G.cursor], CUP_SIZE[G.cursor],
             LV[G.cursor < 1 ? 0 : G.cursor < 3 ? 1 : 2]);
    prompt_line(fb, W, L.fixture_y, 15 * s);
  }
  prompt_line_above(menu_prompt(), W, L.prompt_bottom, 16 * s);
}

/* a boost gauge's radius: at least base, and enough for its number and
 * BOOST (both grow with the player's text size) */
static float gauge_label_size(float base, float s) { return fmaxf(14 * s, base * 0.24f); }
static float gauge_r(float base, float s) {
  float bs = gauge_label_size(base, s);
  cw_text_metrics b = measure("BOOST", bs), d = measure_digits("100", base * 0.55f);
  return fmaxf(base, fmaxf(fmaxf(b.width, d.width) * 0.66f + 4 * s, (b.height + d.height) * 0.72f));
}
/* a boost gauge: a ring of segments filling clockwise, the number inside;
 * r from gauge_r, base the size it was asked for */
static void boost_gauge_at(float cx, float cy, float r, float base, float boost, int team, float s);
static void boost_gauge(float cx, float cy, float r, float boost, int team, float s) {
  enum { SEGS = 32 };
  static float SA[SEGS][2], CA[SEGS][2]; /* each segment's two edges */
  if (CA[0][0] == 0)
    for (int k = 0; k < SEGS; k++) {
      cw_sincos(-2.35f + 4.7f * k / SEGS, &SA[k][0], &CA[k][0]);
      cw_sincos(-2.35f + 4.7f * (k + 0.8f) / SEGS, &SA[k][1], &CA[k][1]);
    }
  int lit = (int)(boost / 100 * SEGS + 0.5f);
  cw_r2d_circle(cw_v2(cx, cy), r * 1.12f, 40, rgba(0.04f, 0.03f, 0.1f, 0.55f));
  /* the ring of segments: one draw call */
  cw_vertex2d v[SEGS * 4];
  uint32_t idx[SEGS * 6];
  for (int k = 0; k < SEGS; k++) {
    float hk = (float)k / SEGS;
    cw_color c = k < lit ? rgba(1, 0.45f + 0.4f * hk, 0.12f + 0.2f * hk, 1) : rgba(0.3f, 0.28f, 0.36f, 0.6f);
    cw_vec2 q[4] = { cw_v2(cx + r * SA[k][0], cy - r * CA[k][0]), cw_v2(cx + r * SA[k][1], cy - r * CA[k][1]),
                     cw_v2(cx + r * 0.78f * SA[k][1], cy - r * 0.78f * CA[k][1]), cw_v2(cx + r * 0.78f * SA[k][0], cy - r * 0.78f * CA[k][0]) };
    for (int j = 0; j < 4; j++) v[k * 4 + j] = (cw_vertex2d){ q[j], cw_v2(0, 0), c };
    uint32_t b0 = (uint32_t)k * 4;
    uint32_t t[6] = { b0, b0 + 1, b0 + 2, b0, b0 + 2, b0 + 3 };
    memcpy(idx + k * 6, t, sizeof t);
  }
  cw_r2d_triangles((cw_texture){ 0 }, v, SEGS * 4, idx, SEGS * 6);
  (void)s;
}
static void boost_gauge_at(float cx, float cy, float r, float base, float boost, int team, float s) {
  boost_gauge(cx, cy, r, boost, team, s);
  char buf[8];
  snprintf(buf, sizeof buf, "%d", (int)boost);
  float bs = gauge_label_size(base, s);
  cw_text_metrics d = measure_digits(buf, base * 0.55f), b = measure("BOOST", bs);
  float top = cy - (d.height + b.height) * 0.5f + r * 0.04f; /* the two lines centred in the ring */
  digits(buf, cx - r, top, base * 0.55f, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, r * 2);
  text("BOOST", cx - r, top + d.height * 0.92f, bs, rgba(TEAM_RGB[team][0] * 0.5f + 0.5f, TEAM_RGB[team][1] * 0.5f + 0.5f, TEAM_RGB[team][2] * 0.5f + 0.5f, 0.95f),
       CW_ALIGN_CENTER, r * 2);
}

/* the view the HUD draws into (split screen: one human's camera and
 * rectangle; otherwise the scene's camera over the whole canvas) */
static struct { cw_node cam; float x, y, w, h; cw_rect corner; } HV; /* corner: the view's gauge and camera chip, kept clear of edge arrows */
/* world -> canvas through the HUD view's camera; false when it is behind the camera */
static bool project(t3_vec3 p, float W, float H, cw_vec2 *out) {
  cw_node cam = cw_node_valid(HV.cam) ? HV.cam : cw_render3d_camera(cw_scene_app_tree());
  if (!cw_node_valid(cam)) return false;
  float ox = 0, oy = 0;
  if (cw_node_valid(HV.cam)) ox = HV.x, oy = HV.y, W = HV.w, H = HV.h;
  t3_camera *c = (t3_camera *)cw_node3d_object(cam);
  if (!c) return false;
  t3_vec3 v = t3_vec3_apply_mat4(p, &c->matrix_world_inverse);
  if (v.z > -0.1f) {
    /* behind: mirror it so the edge arrow still points the right way */
    *out = cw_v2(ox + W * 0.5f - v.x * 1000, oy + H * 0.5f + v.y * 1000);
    return false;
  }
  t3_vec3 n = t3_vec3_apply_mat4(v, &c->projection_matrix);
  *out = cw_v2(ox + (n.x * 0.5f + 0.5f) * W, oy + (0.5f - n.y * 0.5f) * H);
  return true;
}

/* the bottom corner a split view's gauge and camera chip take (view_hud) */
static cw_rect view_corner(float W, float s) {
  bool left = HV.x < 1 && HV.w < W * 0.9f;
  float r = gauge_r(34 * s, s), cw2 = measure("BALL CAM", 14 * s).width, ch = measure("BALL CAM", 14 * s).height;
  float w = fmaxf(2 * r * 1.12f + 10 * s, cw2 + 2 * 14 * s * 0.8f + 20 * s), h = 2 * r * 1.12f + 10 * s + ch + 8 * s + 14 * s * 0.3f;
  return cw_rect_make(left ? HV.x : HV.x + HV.w - w, HV.y + HV.h - h, w, h);
}
/* a marker over something: a chevron with a label when it is on screen, an
 * arrow pinned to the screen's edge pointing at it when it is not */
static void marker(t3_vec3 at, const char *label, cw_color c, float W, float H, float s, bool always_chevron) {
  cw_vec2 sp;
  bool front = project(at, W, H, &sp);
  float m = 34 * s, X0 = 0, Y0 = 0;
  if (cw_node_valid(HV.cam)) X0 = HV.x, Y0 = HV.y, W = HV.w, H = HV.h;
  bool on = front && sp.x > X0 + m && sp.x < X0 + W - m && sp.y > Y0 + m && sp.y < Y0 + H - m;
  cw_color dark = rgba(0.05f, 0.03f, 0.1f, 0.85f);
  if (on) {
    if (!always_chevron) return;
    float bob = 3 * s * cw_sin(G.ticks * 0.15f), y = sp.y - 8 * s + bob, w = 11 * s;
    cw_vec2 t[3] = { cw_v2(sp.x - w, y - w), cw_v2(sp.x + w, y - w), cw_v2(sp.x, y + w * 0.4f) };
    cw_vec2 o[3] = { cw_v2(sp.x - w - 3 * s, y - w - 2 * s), cw_v2(sp.x + w + 3 * s, y - w - 2 * s), cw_v2(sp.x, y + w * 0.4f + 3.5f * s) };
    cw_r2d_polygon(o, 3, dark);
    cw_r2d_polygon(t, 3, c);
    text(label, sp.x - 60 * s, y - w - 4 * s - measure(label, 15 * s).height, 15 * s, c, CW_ALIGN_CENTER, 120 * s);
    return;
  }
  /* pin to the edge along the line from the centre */
  float cx = X0 + W * 0.5f, cy = Y0 + H * 0.5f, dx = sp.x - cx, dy = sp.y - cy;
  float l = sqrtf(dx * dx + dy * dy);
  if (l < 1e-3f) dx = 0, dy = 1, l = 1;
  dx /= l, dy /= l;
  float kx = dx != 0 ? (W * 0.5f - m) / fabsf(dx) : 1e9f, ky = dy != 0 ? (H * 0.5f - m) / fabsf(dy) : 1e9f, k = fminf(kx, ky);
  float r = fmaxf(16 * s, measure(label, 14 * s).width * 0.55f + 2 * s);
  if (r + 12 * s > m) { /* a bigger arrow keeps its margin from the edge */
    float m2 = r + 14 * s;
    kx = dx != 0 ? (W * 0.5f - m2) / fabsf(dx) : 1e9f, ky = dy != 0 ? (H * 0.5f - m2) / fabsf(dy) : 1e9f, k = fminf(kx, ky);
  }
  float x = cx + dx * k, y = cy + dy * k;
  if (HV.corner.w > 0 && x + r + 12 * s > HV.corner.x && x - r - 12 * s < HV.corner.x + HV.corner.w && y + r + 12 * s > HV.corner.y)
    x = HV.corner.x < X0 + W * 0.5f ? HV.corner.x + HV.corner.w + r + 14 * s : HV.corner.x - r - 14 * s; /* beside the gauge and its chip */
  cw_r2d_circle(cw_v2(x, y), r + 3 * s, 20, dark);
  cw_r2d_circle(cw_v2(x, y), r, 20, c);
  cw_vec2 tip = cw_v2(x + dx * (r + 12 * s), y + dy * (r + 12 * s)), sd = cw_v2(-dy * r * 0.6f, dx * r * 0.6f);
  cw_vec2 tri[3] = { tip, cw_v2(x + dx * r + sd.x, y + dy * r + sd.y), cw_v2(x + dx * r - sd.x, y + dy * r - sd.y) };
  cw_r2d_polygon(tri, 3, c);
  text(label, x - r * 2, y - measure(label, 14 * s).height * 0.5f, 14 * s, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, r * 4);
}

/* the on-screen controls, while touch is the device in use */
static void touch_button(int id, const char *label, cw_color c, float s) {
  (void)s;
  if (id < 0) return;
  bool on = cw_touch_control_active(id);
  /* the control's rect lives in window coordinates: its centre and size on the canvas */
  int ww, wh;
  cw_window_size(&ww, &wh);
  cw_vec2 cs = cw_r2d_canvas_size();
  float kx = cs.x / (float)ww, ky = cs.y / (float)wh;
  float H = (float)wh, k = H / 540.0f;
  float x = 0, y = 0, w = 0, h = 0;
  if (id == TOUCH_JUMP) x = ww - 168 * k, y = H - 178 * k, w = 150 * k, h = 150 * k;
  else if (id == TOUCH_BOOST) x = ww - 318 * k, y = H - 140 * k, w = 140 * k, h = 130 * k;
  else if (id == TOUCH_SLIDE) x = ww - 168 * k, y = H - 318 * k, w = 150 * k, h = 128 * k;
  else x = ww - 100 * k, y = 76 * k, w = 92 * k, h = 70 * k;
  cw_vec2 ctr = cw_v2((x + w * 0.5f) * kx, (y + h * 0.5f) * ky);
  float r = fminf(w * kx, h * ky) * 0.42f;
  cw_r2d_circle(ctr, r + 3, 32, rgba(0.04f, 0.03f, 0.1f, on ? 0.75f : 0.45f));
  cw_r2d_circle(ctr, r, 32, rgba(c.r, c.g, c.b, on ? 0.9f : 0.42f));
  float ls = fmaxf(14 * cs.y / 540.0f, r * 0.42f);
  text(label, ctr.x - r * 2, ctr.y - measure(label, ls).height * 0.5f, ls, rgba(1, 1, 1, 0.95f), CW_ALIGN_CENTER, r * 4);
}
static void draw_touch(float W, float H, float s) {
  (void)W, (void)H;
  if (TOUCH_STICK < 0) return;
  int ww, wh;
  cw_window_size(&ww, &wh);
  cw_vec2 cs = cw_r2d_canvas_size();
  float kx = cs.x / (float)ww, ky = cs.y / (float)wh, k = (float)wh / 540.0f;
  bool on = cw_touch_control_active(TOUCH_STICK);
  cw_vec2 c = cw_touch_stick_center(TOUCH_STICK);
  if (!on) c = cw_v2(150 * k, wh - 150 * k); /* where a thumb starts: drawn there until it lands */
  c = cw_v2(c.x * kx, c.y * ky);
  float r = 64 * k * ky;
  cw_r2d_circle(c, r + 4, 40, rgba(0.04f, 0.03f, 0.1f, 0.35f));
  cw_r2d_circle_lines(c, r, 3 * s, 40, rgba(1, 1, 1, on ? 0.8f : 0.45f));
  cw_vec2 v = on ? cw_touch_stick_value(TOUCH_STICK) : cw_v2(0, 0);
  cw_r2d_circle(cw_v2(c.x + v.x * r, c.y + v.y * r), r * 0.42f, 28, rgba(1, 0.85f, 0.35f, on ? 0.9f : 0.5f));
  if (!on) text("steer + go", c.x - r * 2, c.y + r + 6 * s, 14 * s, rgba(1, 1, 1, 0.85f), CW_ALIGN_CENTER, r * 4);
  touch_button(TOUCH_JUMP, "JUMP", rgba(0.3f, 0.75f, 0.35f, 1), s);
  touch_button(TOUCH_BOOST, "BOOST", rgba(1, 0.5f, 0.15f, 1), s);
  touch_button(TOUCH_SLIDE, "SLIDE", rgba(0.35f, 0.55f, 1, 1), s);
  touch_button(TOUCH_CAM, "CAM", rgba(0.6f, 0.45f, 0.9f, 1), s);
}

/* the scoreboard: blue score | clock | red score, centred on cx from y down
 * (k scales its boxes: 1 alone on the screen, smaller where the split views
 * meet; the team names under them never go under the body text size).
 * Every box is as big as its text; returns the bottom of the names */
#define TEAM_NAME_SIZE(k, s) fmaxf(12 * (k), 14 * (s))
static float scoreboard_bottom(float k, float s) {
  float bh = fmaxf(54 * k, measure_digits("8", 38 * k).height + 8 * k);
  return bh + 2 * k + measure("BISCUITS", TEAM_NAME_SIZE(k, s)).height;
}
static float scoreboard(float cx, float y, float k, float s) {
  const sim *S = &G.S;
  char buf[32];
  float ns = TEAM_NAME_SIZE(k, s);
  float bw = fmaxf(120 * k, fmaxf(measure_digits("88", 38 * k).width + 20 * k, fmaxf(measure("BISCUITS", ns).width, measure("SAUSAGES", ns).width) + 6 * k));
  float bh = fmaxf(54 * k, measure_digits("8", 38 * k).height + 8 * k);
  float cwid = fmaxf(130 * k, measure_digits("+8:88", 30 * k).width + 20 * k), x0 = cx - cwid * 0.5f - bw;
  for (int t = 0; t < 2; t++) {
    cw_rect r = cw_rect_make(t ? cx + cwid * 0.5f : x0, y, bw, bh);
    round_rect(r, 12 * k, rgba(TEAM_RGB[t][0] * 0.8f, TEAM_RGB[t][1] * 0.8f, TEAM_RGB[t][2] * 0.8f, 0.92f));
    snprintf(buf, sizeof buf, "%d", S->score[t]);
    digits(buf, r.x, r.y + (bh - measure_digits(buf, 38 * k).height) * 0.5f, 38 * k, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, r.w);
    text(TEAM_NAMES[t], r.x - 20 * k, r.y + bh + 2 * k, ns, rgba(1, 1, 1, 0.95f), CW_ALIGN_CENTER, r.w + 40 * k);
  }
  cw_rect cr = cw_rect_make(cx - cwid * 0.5f, y - 2 * k, cwid, bh + 4 * k);
  round_rect(cr, 12 * k, rgba(0.06f, 0.05f, 0.14f, 0.9f));
  int secs = S->overtime ? S->clock / 60 : (S->clock + 59) / 60;
  snprintf(buf, sizeof buf, "%s%d:%02d", S->overtime ? "+" : "", secs / 60, secs % 60);
  bool hurry = !S->overtime && secs <= 30 && S->phase == PH_PLAY;
  digits(buf, cr.x, cr.y + (cr.h - measure_digits(buf, 30 * k).height) * 0.5f, 30 * k, hurry && (G.ticks / 20) % 2 ? rgba(1, 0.5f, 0.3f, 1) : rgba(1, 1, 1, 1),
         CW_ALIGN_CENTER, cr.w);
  if (S->overtime) text("OVERTIME", cr.x - 20 * k, cr.y + cr.h + 2 * k, ns, rgba(1, 0.8f, 0.3f, 1), CW_ALIGN_CENTER, cr.w + 40 * k);
  return y + bh + 2 * k + measure("BISCUITS", ns).height;
}

/* where the pause menu may start with the HUD kept under it: below the
 * scoreboard alone on the screen; split screen keeps no HUD under the menu */
static float hud_top_bottom(float W, float H) {
  (void)W;
  float s = H / 540.0f;
  return G.nviews >= 2 ? H : 10 * s + scoreboard_bottom(s, s);
}

/* the pitch from above in r: both goals, the cat and every pug in its team's
 * colour (the players' labelled). The pitch's length runs across, the
 * Biscuits' goal on the left */
static void minimap(cw_rect r, float s) {
  const sim *S = &G.S;
  float k = fminf(r.w / (2 * (AL + GD) + 2), r.h / (2 * AW + 2));
  float cx = r.x + r.w * 0.5f, cy = r.y + r.h * 0.5f;
#define MAP(p) cw_v2(cx + (p).z * k, cy - (p).x * k)
  const float *tc = THEME_RGB[G.info ? G.info->theme : 0];
  cw_color line = rgba(1, 1, 1, 0.55f);
  /* the goals behind their lines, then the pitch over them */
  for (int t = 0; t < 2; t++) {
    float side = t == TEAM_BLUE ? -1.0f : 1.0f;
    float gx = side < 0 ? cx - (AL + GD) * k : cx + AL * k;
    round_rect(cw_rect_make(gx, cy - GW * k, GD * k, 2 * GW * k), 3 * s,
               rgba(TEAM_RGB[t][0] * 0.7f, TEAM_RGB[t][1] * 0.7f, TEAM_RGB[t][2] * 0.7f, 0.95f));
  }
  cw_rect pr = cw_rect_make(cx - AL * k, cy - AW * k, 2 * AL * k, 2 * AW * k);
  round_rect(cw_rect_make(pr.x - 2 * s, pr.y - 2 * s, pr.w + 4 * s, pr.h + 4 * s), AC * k + 2 * s, rgba(0.9f, 0.92f, 1, 0.75f));
  round_rect(pr, AC * k, rgba(0.1f + tc[0] * 0.18f, 0.22f + tc[1] * 0.2f, 0.12f + tc[2] * 0.15f, 0.95f));
  cw_r2d_line(cw_v2(cx, pr.y), cw_v2(cx, pr.y + pr.h), 1.5f * s, line);
  cw_r2d_circle_lines(cw_v2(cx, cy), 6 * k, 1.5f * s, 32, line);
  for (int t = 0; t < 2; t++) { /* the goal mouths */
    float gx = t == TEAM_BLUE ? pr.x : pr.x + pr.w;
    cw_r2d_line(cw_v2(gx, cy - GW * k), cw_v2(gx, cy + GW * k), 3 * s, rgba(TEAM_RGB[t][0] * 0.5f + 0.5f, TEAM_RGB[t][1] * 0.5f + 0.5f, TEAM_RGB[t][2] * 0.5f + 0.5f, 1));
  }
  /* the pugs: a dot with a nose pointing where it faces */
  cw_rect lab[MAXP];
  int nlab = 0;
  cw_color dark = rgba(0.04f, 0.03f, 0.1f, 0.9f);
  for (int i = 0; i < MAXP; i++) {
    const pug *u = &S->p[i];
    if (!u->on || u->dead) continue;
    cw_vec2 c = MAP(u->p);
    t3_vec3 f = pug_fwd(u);
    float fl = sqrtf(f.x * f.x + f.z * f.z), rr = (G.human_of[i] >= 0 ? 6.5f : 5) * s;
    cw_color col = rgba(TEAM_RGB[u->team][0], TEAM_RGB[u->team][1], TEAM_RGB[u->team][2], 1);
    if (fl > 0.1f) {
      cw_vec2 tip = cw_v2(c.x + f.z / fl * rr * 1.9f, c.y - f.x / fl * rr * 1.9f);
      cw_r2d_line(c, tip, 3.5f * s, dark);
      cw_r2d_line(c, tip, 2 * s, col);
    }
    cw_r2d_circle(c, rr + 1.5f * s, 16, G.human_of[i] >= 0 ? rgba(1, 1, 1, 1) : dark);
    cw_r2d_circle(c, rr, 16, col);
    if (G.human_of[i] >= 0) { /* its label, unless it would land on one already drawn */
      char lb[12];
      snprintf(lb, sizeof lb, "P%d", G.human_of[i] + 1);
      cw_text_metrics lm = measure(lb, 14 * s);
      cw_rect lr = cw_rect_make(c.x - lm.width * 0.5f, c.y - rr - 2 * s - lm.height, lm.width, lm.height);
      bool clear = true;
      for (int k = 0; k < nlab; k++)
        if (lr.x < lab[k].x + lab[k].w && lr.x + lr.w > lab[k].x && lr.y < lab[k].y + lab[k].h && lr.y + lr.h > lab[k].y) clear = false;
      if (clear) {
        lab[nlab++] = lr;
        text(lb, c.x - 30 * s, lr.y, 14 * s, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, 60 * s);
      }
    }
  }
  /* the cat, over everything */
  cw_vec2 b = MAP(S->ball);
  float br = fmaxf(RB * k, 5 * s);
  cw_r2d_circle(b, br + 2 * s, 20, dark);
  cw_r2d_circle(b, br, 20, rgba(1, 0.68f, 0.3f, 1));
#undef MAP
}

/* one human's corner of the HUD in its view: the boost gauge and which
 * camera it has at the bottom, its name at the top, on the view's outer side
 * (clear of the scoreboard where the views meet) */
static bool view_how; /* the view shows the controls line (its camera chip steps aside) */
static void view_hud(int i, float W, float s) {
  const sim *S = &G.S;
  char buf[16];
  int t = S->p[i].team, pad = G.human_of[i];
  cw_color tc = rgba(TEAM_RGB[t][0] * 0.6f + 0.4f, TEAM_RGB[t][1] * 0.6f + 0.4f, TEAM_RGB[t][2] * 0.6f + 0.4f, 1);
  snprintf(buf, sizeof buf, "P%d", pad + 1);
  bool left = HV.x < 1 && HV.w < W * 0.9f; /* the left column of the quadrants */
  float base = 34 * s, r = gauge_r(base, s), gx = left ? HV.x + r * 1.12f + 10 * s : HV.x + HV.w - r * 1.12f - 10 * s, gy = HV.y + HV.h - r * 1.12f - 10 * s;
  boost_gauge_at(gx, gy, r, base, S->p[i].boost, t, s);
  bool bc = G.ballcam_h[pad];
  const char *cam = bc ? "BALL CAM" : "CAR CAM";
  float ch = measure(cam, 14 * s).height, cy = gy - r * 1.12f - ch - 8 * s, cw2 = measure(cam, 14 * s).width;
  float ccx = left ? fmaxf(gx, HV.x + cw2 * 0.5f + 20 * s) : fminf(gx, HV.x + HV.w - cw2 * 0.5f - 20 * s); /* the chip stays in its view */
  if (!view_how) {
    chip(cam, ccx, cy, 14 * s, 1);
    text(cam, ccx - cw2, cy, 14 * s, bc ? rgba(1, 0.85f, 0.35f, 1) : rgba(0.75f, 0.9f, 1, 1), CW_ALIGN_CENTER, 2 * cw2);
  }
  if (left) text(buf, HV.x + 12 * s, HV.y + 8 * s, 22 * s, tc, CW_ALIGN_LEFT, 0);
  else text(buf, HV.x, HV.y + 8 * s, 22 * s, tc, CW_ALIGN_RIGHT, HV.w - 12 * s);
}

/* the controls, as the first kickoff shows them (each player's own glyphs) */
#define HOW_PAD "{thr_fwd} go   {thr_back} back   {steer_l|steer_r} steer   {jump} jump   {boost} boost   {slide} powerslide   {ballcam} ball cam"

static void draw_hud(float W, float H, float s) {
  const sim *S = &G.S;
  char buf[96];
  const cw_view *vs = NULL;
  int nv = G.nviews ? cw_pipeline_views(cw_pipeline_of(cw_scene_app_tree()), &vs) : 0;
  bool split = nv >= 2 && (G.state == GS_MATCH || G.state == GS_PAUSE);
  how_views = 0;
  if (split) {
    /* each view: its own pug's chevron, the cat's edge arrow, its corner of
     * the HUD and, at a kickoff, the countdown */
    for (int v = 0; v < nv; v++) {
      int i = G.view_slot[v];
      HV.cam = vs[v].camera, HV.x = vs[v].x * W, HV.y = vs[v].y * H, HV.w = vs[v].w * W, HV.h = vs[v].h * H;
      int t = S->p[i].team;
      cw_color tc = rgba(TEAM_RGB[t][0] * 0.6f + 0.4f, TEAM_RGB[t][1] * 0.6f + 0.4f, TEAM_RGB[t][2] * 0.6f + 0.4f, 1);
      snprintf(buf, sizeof buf, "P%d", G.human_of[i] + 1);
      HV.corner = view_corner(W, s);
      if (!S->p[i].dead) marker(v3add(S->p[i].p, (t3_vec3){ 0, 1.15f, 0 }), buf, tc, W, H, s, true);
      marker(S->ball, "CAT", rgba(1, 0.68f, 0.3f, 1), W, H, s, false);
      view_how = S->phase == PH_KICKOFF && S->tick < 200 && split_how && G.state == GS_MATCH;
      view_hud(i, W, s);
      view_how = false;
      float vk = HV.h / H; /* the view's share of the height */
      if (S->phase == PH_KICKOFF) {
        int n = 3 - S->phase_ticks / 60;
        float f = (S->phase_ticks % 60) / 60.0f, pop = 1 + 0.35f * (1 - f) * (1 - f);
        snprintf(buf, sizeof buf, "%d", n < 1 ? 1 : n);
        digits(buf, HV.x, HV.y + HV.h * 0.2f, 96 * s * vk * pop, rgba(1, 0.9f, 0.4f, 1 - f * 0.3f), CW_ALIGN_CENTER, HV.w);
        /* the first kickoff: how to drive, for this view's player (the
         * throttle is on the triggers, not the stick: nobody guesses it),
         * under the countdown and clear of the shared scoreboard and gauges */
        if (S->tick < 200 && split_how && G.state == GS_MATCH) { /* the camera chip stepped aside for it */
          prompt_line_in(HOW_PAD, G.human_of[i], HV.x, HV.w, HV.y + HV.h * 0.5f, 16 * s);
          how_views++;
        }
      } else if (S->phase == PH_PLAY && S->phase_ticks < 50 && S->tick > 200) {
        float f = S->phase_ticks / 50.0f;
        bold("GO!", HV.x, HV.y + HV.h * 0.16f, 110 * s * vk * (1 + 0.3f * (1 - f)), rgba(1, 0.75f, 0.2f, 1 - f), CW_ALIGN_CENTER, HV.w);
      }
      HV.cam = (cw_node){ 0 };
      HV.corner = (cw_rect){ 0 };
    }
    cw_r2d_rect(cw_rect_make(0, H * 0.5f - 1.5f * s, W, 3 * s), rgba(0.05f, 0.03f, 0.1f, 0.9f));
    if (nv >= 3) cw_r2d_rect(cw_rect_make(W * 0.5f - 1.5f * s, 0, 3 * s, H), rgba(0.05f, 0.03f, 0.1f, 0.9f));
    /* the shared scoreboard: on the seam (2), atop the free quadrant with the
     * mini map under it (3), where the four views meet (4) */
    if (nv == 2) scoreboard(W * 0.5f, H * 0.5f - 27 * 0.62f * s, 0.62f * s, s);
    else if (nv == 4) scoreboard(W * 0.5f, H * 0.5f - 27 * 0.55f * s, 0.55f * s, s);
    else {
      cw_rect q = cw_rect_make(W * 0.5f + 1.5f * s, 0, W * 0.5f - 1.5f * s, H * 0.5f - 1.5f * s);
      cw_r2d_rect(q, rgba(0.07f, 0.06f, 0.16f, 1));
      float sb = scoreboard(q.x + q.w * 0.5f, q.y + 10 * s, 0.75f * s, s) + 6 * s;
      float feed_h = measure("Mg", 16 * s).height + 12 * s;
      minimap(cw_rect_make(q.x + 12 * s, sb, q.w - 24 * s, q.y + q.h - feed_h - 8 * s - sb), s); /* the news feed under it */
    }
  } else {
    scoreboard(W * 0.5f, 10 * s, s, s);
    if (G.state == GS_MATCH || G.state == GS_PAUSE) {
      /* the humans' markers (always: they read through everything), and the
       * cat's edge arrow when it is off screen */
      for (int i = 0; i < MAXP; i++) {
        if (G.human_of[i] < 0 || S->p[i].dead) continue;
        snprintf(buf, sizeof buf, "P%d", G.human_of[i] + 1);
        int t = S->p[i].team;
        marker(v3add(S->p[i].p, (t3_vec3){ 0, 1.15f, 0 }), buf, rgba(TEAM_RGB[t][0] * 0.6f + 0.4f, TEAM_RGB[t][1] * 0.6f + 0.4f, TEAM_RGB[t][2] * 0.6f + 0.4f, 1),
               W, H, s, true);
      }
      marker(S->ball, "CAT", rgba(1, 0.68f, 0.3f, 1), W, H, s, false);
    }
    /* the boost gauges (one human: big, with the camera it has) */
    int nh = humans(), k = 0;
    for (int i = 0; i < MAXP; i++) {
      if (G.human_of[i] < 0) continue;
      float base = nh == 1 ? 58 * s : 38 * s;
      if (on_touch() && nh == 1) base = 46 * s;
      float r = gauge_r(base, s), lh = measure("Mg", 14 * s).height, step = 2 * r * 1.12f + lh + 14 * s;
      float cx = nh == 1 ? W - r * 1.12f - 20 * s : (k % 2 ? W - r * 1.12f - 14 * s : r * 1.12f + 14 * s);
      float cy = nh == 1 ? H - r * 1.12f - 20 * s : H - r * 1.12f - 14 * s - (k / 2) * step;
      if (on_touch() && nh == 1) cx = r * 1.12f + 14 * s, cy = scoreboard_bottom(s, s) + 24 * s + lh + r * 1.12f; /* the thumbs have the bottom corners */
      boost_gauge_at(cx, cy, r, base, S->p[i].boost, S->p[i].team, s);
      if (nh == 1) {
        bool bc = G.ballcam_h[G.human_of[i]];
        const char *cam = bc ? "BALL CAM" : "CAR CAM";
        float cw2 = measure(cam, 14 * s).width, ccx = fminf(cx, W - cw2 * 0.5f - 20 * s), ccy = cy - r * 1.12f - lh - 8 * s;
        chip(cam, ccx, ccy, 14 * s, 1);
        text(cam, ccx - cw2, ccy, 14 * s, bc ? rgba(1, 0.85f, 0.35f, 1) : rgba(0.75f, 0.9f, 1, 1), CW_ALIGN_CENTER, 2 * cw2);
      } else {
        snprintf(buf, sizeof buf, "P%d", G.human_of[i] + 1);
        text(buf, cx - r, cy - r * 1.12f - lh - 4 * s, 14 * s, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, r * 2);
      }
      k++;
    }
  }
  /* the kickoff countdown (split screen: in each view, above) */
  if (!split && S->phase == PH_KICKOFF) {
    int n = 3 - S->phase_ticks / 60;
    float f = (S->phase_ticks % 60) / 60.0f, pop = 1 + 0.35f * (1 - f) * (1 - f);
    snprintf(buf, sizeof buf, "%d", n < 1 ? 1 : n);
    /* the countdown and its line stand beside the cat, never over it: a newcomer must see the ball now. The block
     * (the number over the line) is centred; where it would cover the cat it steps to the side with more room */
    const char *line = S->overtime ? "golden goal: next one wins" : "kick off the cat!";
    float dsz = 96 * s * pop, dh = measure_digits("3", 96 * s * 1.35f).height, dw = measure_digits("3", 96 * s * 1.35f).width;
    float lh = prompt_line_h(line, W, 18 * s), lw = fminf(W * 0.9f, psize(ui_font(18 * s), line, 0, 18 * s).x + 3 * cw_text_drawn_size(ui_font(18 * s), 18 * s));
    float bw = fmaxf(dw, lw), y0 = scoreboard_bottom(s, s) + 8 * s, ly = y0 + dh + 4 * s, cx = W * 0.5f;
    cw_vec2 cc, ct;
    kick_dodged = 0;
    kick_cat[2] = 0;
    /* the side it stepped to holds (the cat bobbing on the block's edge flipped it left, right and back frame by frame,
     * the big number jumping across the screen), and it stays stepped aside half a second after the cat clears it */
    static int kick_side; /* 0 centred, 1 right of the cat, -1 left */
    static int kick_hold;
    float want = cx;
    if (project(S->ball, W, H, &cc) && project(v3add(S->ball, (t3_vec3){ 0, RB, 0 }), W, H, &ct)) {
      float cr = fabsf(cc.y - ct.y) * 1.15f + 12 * s;
      kick_cat[0] = (int32_t)cc.x, kick_cat[1] = (int32_t)cc.y, kick_cat[2] = (int32_t)(fabsf(cc.y - ct.y));
      bool over = cc.x + cr > cx - bw * 0.5f && cc.x - cr < cx + bw * 0.5f && cc.y + cr > y0 && cc.y - cr < ly + lh;
      if (over && kick_dodge) {
        float right = cc.x + cr + 16 * s + bw * 0.5f, left = cc.x - cr - 16 * s - bw * 0.5f;
        if (kick_side == 0) kick_side = W - right > left ? 1 : -1;
        kick_hold = 30;
        want = cw_clampf(kick_side > 0 ? right : left, bw * 0.5f + 12 * s, W - bw * 0.5f - 12 * s);
        kick_dodged = 1;
      } else if (kick_side != 0 && kick_hold > 0) { /* clear of the cat a moment before it comes back to the middle */
        kick_hold--;
        float right = cc.x + cr + 16 * s + bw * 0.5f, left = cc.x - cr - 16 * s - bw * 0.5f;
        want = cw_clampf(kick_side > 0 ? right : left, bw * 0.5f + 12 * s, W - bw * 0.5f - 12 * s);
        kick_dodged = 1;
      } else kick_side = 0;
    }
    cx = want;
    kick_rect = cw_rect_make(cx - bw * 0.5f, y0, bw, ly + lh - y0);
    kick_rect_dbg[0] = (int32_t)kick_rect.x, kick_rect_dbg[1] = (int32_t)kick_rect.y, kick_rect_dbg[2] = (int32_t)kick_rect.w, kick_rect_dbg[3] = (int32_t)kick_rect.h;
    digits(buf, cx - bw * 0.5f, y0 + (dh - measure_digits(buf, dsz).height) * 0.5f, dsz, rgba(1, 0.9f, 0.4f, 1 - f * 0.3f), CW_ALIGN_CENTER, bw);
    prompt_line_in(line, 0, cx - W * 0.45f, W * 0.9f, ly, 18 * s);
  } else if (!split && S->phase == PH_PLAY && S->phase_ticks < 50 && S->tick > 200) {
    float f = S->phase_ticks / 50.0f;
    bold("GO!", 0, H * 0.15f, 110 * s * (1 + 0.3f * (1 - f)), rgba(1, 0.75f, 0.2f, 1 - f), CW_ALIGN_CENTER, W);
  }
  /* the goal banner */
  if (S->phase == PH_GOAL) {
    int t = S->phase_ticks;
    float in = cw_clampf(t / 10.0f, 0, 1), out = cw_clampf((200 - t) / 20.0f, 0, 1), a = in * out;
    int team = S->goal_team;
    float bounce = 1 + 0.25f * cw_clampf(1 - t / 14.0f, 0, 1);
    float sub_h = measure_w("Mg", 19 * s, W, CW_ALIGN_CENTER).height;
    cw_r2d_rect(cw_rect_make(0, H * 0.06f + 70 * s, W, fmaxf(118 * s, 90 * s + sub_h + 10 * s)), rgba(TEAM_RGB[team][0] * 0.4f, TEAM_RGB[team][1] * 0.4f, TEAM_RGB[team][2] * 0.4f, 0.4f * a));
    bold(S->scorer < 0 ? "OWN GOAL!" : "GOAL!", 0, H * 0.06f + 70 * s, 80 * s * bounce, rgba(1, 0.92f, 0.45f, a), CW_ALIGN_CENTER, W);
    if (S->scorer >= 0) {
      if (S->assister >= 0) snprintf(buf, sizeof buf, "%s scores!   assist: %s", PUG_NAMES[S->scorer], PUG_NAMES[S->assister]);
      else snprintf(buf, sizeof buf, "%s scores for the %s!", PUG_NAMES[S->scorer], team ? "Sausages" : "Biscuits");
    } else snprintf(buf, sizeof buf, "the cat bounced in off the %s", team ? "Biscuits" : "Sausages");
    text(buf, 0, H * 0.06f + 160 * s, 19 * s, rgba(1, 1, 1, a), CW_ALIGN_CENTER, W);
  }
  if (S->phase == PH_OVER) {
    float a = cw_clampf(S->phase_ticks / 15.0f, 0, 1);
    bold("FULL TIME!", 0, H * 0.32f, 84 * s, rgba(1, 0.9f, 0.4f, a), CW_ALIGN_CENTER, W);
  }
  if (G.feed_ticks > 0) { /* split screen: under the scoreboard */
    float a = cw_clampf(G.feed_ticks / 20.0f, 0, 1), fx = 0, fw = W, fy = H * 0.2f;
    if (split && nv == 3) fx = W * 0.5f, fw = W * 0.5f, fy = H * 0.5f - measure(G.feed, 16 * s).height - 10 * s;
    else if (split) {
      float k = (nv == 2 ? 0.62f : 0.55f) * s;
      fy = H * 0.5f - 27 * k + scoreboard_bottom(k, s) + 10 * s;
    } else fy = fmaxf(fy, 10 * s + scoreboard_bottom(s, s) + 12 * s);
    chip(G.feed, fx + fw * 0.5f, fy, 16 * s, a);
    text(G.feed, fx, fy, 16 * s, rgba(1, 0.85f, 0.6f, a), CW_ALIGN_CENTER, fw);
  }
  if (S->phase == PH_KICKOFF && S->tick < 200 && !split) {
    const char *how = on_touch() ? "left thumb: steer and go   right thumb: jump, boost, slide" : HOW_PAD;
    prompt_line_above(how, W, H - 10 * s, 16 * s);
    how_views = 1;
  }
}

static void draw_fulltime(float W, float H, float s) {
  const sim *S = &G.S;
  char buf[96];
  float in = cw_clampf(G.state_ticks / 20.0f, 0, 1);
  const char *head = S->winner == TEAM_BLUE ? "BISCUITS WIN!" : S->winner == TEAM_RED ? "SAUSAGES WIN!" : "A DRAW!";
  if (G.mode == MODE_CUP) head = S->winner == TEAM_BLUE ? "FIXTURE WON!" : "SO CLOSE...";
  bold(head, 0, H * 0.03f, 58 * s, S->winner >= 0 ? rgba(TEAM_RGB[S->winner][0] * 0.5f + 0.5f, TEAM_RGB[S->winner][1] * 0.5f + 0.5f, TEAM_RGB[S->winner][2] * 0.5f + 0.5f, in)
                                                   : rgba(1, 1, 1, in), CW_ALIGN_CENTER, W);
  float hy = H * 0.03f + measure_bold("A", 58 * s).height * 0.95f;
  snprintf(buf, sizeof buf, "%d  -  %d", S->score[0], S->score[1]);
  digits(buf, 0, fmaxf(H * 0.16f, hy), 40 * s, rgba(1, 1, 1, in), CW_ALIGN_CENTER, W);
  float y = fmaxf(H * 0.16f, hy) + measure_digits(buf, 40 * s).height + 6 * s;
  if (G.mode == MODE_CUP && S->winner == TEAM_BLUE && G.stadium < STADIUMS) {
    snprintf(buf, sizeof buf, "%s is open!", STADIUM_TITLES[G.stadium]);
    prompt_line(buf, W, fmaxf(H * 0.26f, y + 4 * s), 18 * s);
    y = fmaxf(H * 0.26f, y + 4 * s) + prompt_line_h(buf, W, 18 * s);
  }
  /* the stats table, MVP starred: every column as wide as its header and its
   * numbers; when they do not all fit, the headers take two staggered rows */
  static const char *const HEAD[6] = { "PTS", "GOALS", "ASSISTS", "SAVES", "SHOTS", "DEMOS" };
  float hs = 14 * s, hh = measure("Mg", hs).height, vh = measure("8", 16 * s).height, nh = measure("Mg", 17 * s).height;
  float rh = fmaxf(30 * s, fmaxf(vh, nh) + 8 * s), fr = fmaxf(11 * s, nh * 0.5f);
  float namew = 0;
  for (int i = 0; i < MAXP; i++) namew = fmaxf(namew, measure(PUG_NAMES[i], 17 * s).width);
  float mvpw = 2 * fr + 6 * s + measure("MVP", 14 * s).width + 8 * s;
  float name_col = 2 * fr * 1.18f + 14 * s + namew + 8 * s + mvpw;
  float colw[6], tw = name_col;
  bool stagger = false;
  for (int pass = 0; pass < 2; pass++) {
    tw = name_col;
    for (int c = 0; c < 6; c++) {
      float hw = measure(HEAD[c], hs).width + 12 * s;
      colw[c] = fmaxf(fmaxf(stagger ? 0 : 60 * s, measure("88", 16 * s).width + 14 * s), stagger ? hw * 0.55f : hw);
      tw += colw[c];
    }
    if (tw <= W - 48 * s) break;
    stagger = true;
  }
  float x = (W - tw) * 0.5f, head_h = stagger ? 2 * hh + 4 * s : hh + 4 * s;
  int n = 0;
  for (int i = 0; i < MAXP; i++) n += S->p[i].on;
  float pbottom = H - 10 * s, ptop = pbottom - prompt_line_h(menu_prompt(), W, 16 * s);
  y = fmaxf(y + 14 * s + head_h, fminf(H * 0.36f, ptop - 14 * s - rh * n));
  glass(cw_rect_make(x - 12 * s, y - head_h - 8 * s, tw + 24 * s, rh * n + head_h + 14 * s), in);
  float cx = x + name_col;
  for (int c = 0; c < 6; c++) {
    float hy2 = y - head_h - 2 * s + (stagger && (c & 1) ? hh + 4 * s : 0);
    label(HEAD[c], cx - 40 * s, hy2, hs, rgba(1, 0.9f, 0.6f, in), CW_ALIGN_CENTER, colw[c] + 80 * s);
    cx += colw[c];
  }
  int order[MAXP], m = 0;
  for (int i = 0; i < MAXP; i++)
    if (S->p[i].on) order[m++] = i;
  for (int a = 0; a < m; a++)
    for (int b = a + 1; b < m; b++)
      if (S->p[order[b]].points > S->p[order[a]].points) {
        int t = order[a];
        order[a] = order[b];
        order[b] = t;
      }
  for (int r = 0; r < m; r++) {
    int i = order[r];
    const pug *u = &S->p[i];
    float yy = y + r * rh;
    pug_face(x + fr * 1.18f + 4 * s, yy + rh * 0.5f, fr, G.look[i].coat, u->team, false, in);
    cw_color nc = rgba(TEAM_RGB[u->team][0] * 0.45f + 0.55f, TEAM_RGB[u->team][1] * 0.45f + 0.55f, TEAM_RGB[u->team][2] * 0.45f + 0.55f, in);
    float nx = x + 2 * fr * 1.18f + 14 * s;
    label(PUG_NAMES[i], nx, yy + (rh - nh) * 0.5f, 17 * s, nc, CW_ALIGN_LEFT, 0);
    if (i == G.mvp) {
      float mx = nx + namew + 8 * s;
      star(mx + fr, yy + rh * 0.5f, fr, rgba(1, 0.82f, 0.15f, in), G.ticks * 0.03f);
      label("MVP", mx + 2 * fr + 6 * s, yy + (rh - measure("MVP", 14 * s).height) * 0.5f, 14 * s, rgba(1, 0.85f, 0.3f, in), CW_ALIGN_LEFT, 0);
    }
    int vals[6] = { u->points, u->goals, u->assists, u->saves, u->shots, u->demos };
    float vx = x + name_col;
    for (int c = 0; c < 6; c++) {
      snprintf(buf, sizeof buf, "%d", vals[c]);
      label(buf, vx, yy + (rh - vh) * 0.5f, 16 * s, rgba(1, 1, 1, in), CW_ALIGN_CENTER, colw[c]);
      vx += colw[c];
    }
  }
  if (G.state_ticks > 150) prompt_line_above(menu_prompt(), W, pbottom, 16 * s);
}

static void draw_replay(float W, float H, float s) {
  float h1 = measure_bold("REPLAY", 28 * s).height, h2 = measure_bold(menu_prompt(), 18 * s).height;
  float bar = fmaxf(H * 0.09f, h1 + 10 * s), bar2 = fmaxf(H * 0.09f, h2 + 10 * s);
  cw_r2d_rect(cw_rect_make(0, 0, W, bar), rgba(0, 0, 0, 0.85f));
  cw_r2d_rect(cw_rect_make(0, H - bar2, W, bar2), rgba(0, 0, 0, 0.85f));
  float blink = (G.ticks / 20) % 2 ? 1 : 0.55f;
  bold("REPLAY", 24 * s, (bar - h1) * 0.5f, 28 * s, rgba(1, 0.85f, 0.3f, blink), CW_ALIGN_LEFT, W);
  bold(menu_prompt(), 0, H - bar2 + (bar2 - h2) * 0.5f, 18 * s, rgba(1, 1, 1, 0.85f), CW_ALIGN_CENTER, W);
}
/* the graphics settings from the pause screen (cartwheel/quality_menu.h): the
 * settings action or a tap opens the page, which owns the presses while it is open (the
 * G or a tap opens the page, which owns the presses while it is open (the
 * pause menu's tick leaves them alone). Render-only, so it is read in
 * update, never in the simulation; the choice is kept in the save */
static cw_rect gfx_rect(float W, float H) { return pause_layout_of(W, H).gfx; }
/* the sound row under it: the sound action or a tap switches speakers / headphones */
static cw_rect sound_rect(float W, float H) { return pause_layout_of(W, H).sound; }
static void sound_input(void) {
  const cw_raw_input *in = cw_input_raw();
  bool hit = any_pressed(G.a_sound);
  cw_vec2 cs = cw_r2d_canvas_size();
  if ((in->mouse_pressed & 1) && in_rect(mouse_canvas(), sound_rect(cs.x, cs.y))) hit = true;
  if (!hit) return;
  SAVE.sound ^= 1;
  sound_apply();
  save_write();
  sfx(SFX_SELECT, 0.6f);
}
static void gfx_input(void) {
  if (G.state != GS_PAUSE) {
    cw_quality_menu_close();
    return;
  }
  if (cw_quality_menu_is_open()) {
    cw_quality_menu_update();
    if (!cw_quality_menu_is_open()) {
      sfx(SFX_SELECT, 0.6f);
      if (cw_quality_menu_changed()) save_write();
    }
    return;
  }
  if (G.state_ticks < 5) return;
  sound_input();
  const cw_raw_input *in = cw_input_raw();
  bool hit = any_pressed(G.a_settings);
  cw_vec2 cs = cw_r2d_canvas_size();
  if ((in->mouse_pressed & 1) && in_rect(mouse_canvas(), gfx_rect(cs.x, cs.y))) hit = true;
  if (!hit) return;
  cw_quality_menu_open();
  sfx(SFX_SELECT, 0.6f);
}
/* " · 1080p": the render resolution beside the graphics preset (the host
 * sets it, RetroArch's Internal Resolution; read-only here) */
/* a label's size so that it fits maxw (shrunk, never grown): the graphics
 * line is longer at 1080p than at 540p, MEDIUM longer than LOW */
static float fit_title(const char *s, float size, float maxw) {
  float w = cw_font_measure(font_title, s, &(cw_text_style){ .size = size }).width;
  float k = w > maxw && w > 0 ? maxw / w : 1;
  return size * fmaxf(k, 14.0f / 22.0f); /* never under the body text size */
}
static void gfx_res_suffix(char *buf, size_t cap) {
  size_t n = strlen(buf);
  snprintf(buf + n, cap > n ? cap - n : 0, " \xC2\xB7 %s", cw_render_res_label());
}
static void draw_gfx(float W, float H, float s) {
  cw_rect r = gfx_rect(W, H);
  panel(r, 1, rgba(1, 1, 1, 0.6f), rgba(0.12f, 0.1f, 0.28f, 0.85f));
  char buf[64];
  snprintf(buf, sizeof buf, "GRAPHICS: %s", cw_quality_label());
  for (char *c = buf; *c; c++) *c = (char)(*c >= 'a' && *c <= 'z' ? *c - 32 : *c);
  gfx_res_suffix(buf, sizeof buf); /* the render resolution: the host sets it */
  float sz = fit_title(buf, 22 * s, r.w - 16 * s);
  bold(buf, r.x, r.y + 10 * s + (22 * s - sz) * 0.5f, sz, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, r.w);
  ptext(on_touch() ? "tap for settings" : "{settings} settings", 0, r.x, r.y + r.h + 6 * s, 16 * s, rgba(1, 1, 1, 0.8f), CW_ALIGN_CENTER, r.w);
}

static const char *pause_hint(void) {
  return on_touch() ? "tap a row to change it" : "{settings} graphics   {sound} sound   {m_up|m_down} text rows";
}
/* a pause row: a panel with its text centred; the cursor's glows */
static void pause_row(cw_rect r, const char *txt, bool cur, float s) {
  if (cur) glow_cursor(r, s, 16, false);
  panel(r, 1, rgba(1, 1, 1, 0.55f), cur ? rgba(0.95f, 0.45f, 0.2f, 0.95f) : rgba(0.12f, 0.1f, 0.28f, 0.85f));
  float sz = fit_title(txt, PAUSE_ROW * s, r.w - 16 * s);
  bold(txt, r.x, r.y + (r.h - measure_bold(txt, sz).height) * 0.5f, sz, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, r.w);
}
static void upper(char *b) {
  for (char *c = b; *c; c++) *c = (char)(*c >= 'a' && *c <= 'z' ? *c - 32 : *c);
}
static void draw_pause(float W, float H, float s) {
  pause_layout L = pause_layout_of(W, H);
  cw_r2d_rect(cw_rect_make(0, 0, W, H), rgba(0.04f, 0.02f, 0.1f, 0.45f));
  bold("PAUSED", 0, L.title_y, 64 * s, rgba(1, 0.85f, 0.3f, 1), CW_ALIGN_CENTER, W);
  char buf[64];
  snprintf(buf, sizeof buf, "GRAPHICS: %s", cw_quality_label());
  upper(buf);
  gfx_res_suffix(buf, sizeof buf); /* the render resolution: the host sets it */
  pause_row(L.gfx, buf, false, s);
  pause_row(L.sound, SAVE.sound ? "SOUND: HEADPHONES" : "SOUND: SPEAKERS", false, s);
  snprintf(buf, sizeof buf, "TEXT SIZE: %s", cw_text_scale_label());
  pause_row(L.row[0], buf, G.menu == PM_TEXT_SIZE, s);
  snprintf(buf, sizeof buf, "TEXT BACKGROUND: %s", cw_text_backdrop_label());
  upper(buf);
  pause_row(L.row[1], buf, G.menu == PM_TEXT_BG, s);
  prompt_line(pause_hint(), W, L.hint_y, 16 * s);
  static const char *const ITEMS[2] = { "RESUME", "QUIT TO TITLE" };
  for (int i = 0; i < 2; i++) {
    cw_rect r = L.btn[i];
    if (G.menu == i) glow_cursor(r, s, 20, false);
    panel(r, 1, rgba(1, 1, 1, 0.8f), G.menu == i ? rgba(0.95f, 0.45f, 0.2f, 0.95f) : rgba(0.12f, 0.1f, 0.28f, 0.85f));
    bold(ITEMS[i], r.x, r.y + (r.h - measure_bold(ITEMS[i], PAUSE_BTN * s).height) * 0.5f, PAUSE_BTN * s, rgba(1, 1, 1, 1), CW_ALIGN_CENTER, r.w);
  }
}

/* lights.ies: the clustered lights the engine draws with an IES profile this frame (the floods at night; the gate) */
static void ies_count(void) {
  cw_lighting_stats ls = { 0 };
  cw_tree *t = cw_current_tree();
  if (t) cw_lighting_get_stats(t, &ls);
  dbg_ies = ls.ies;
}
static void render(void *u, double alpha) {
  ies_count();
  g_rendering = true;
  blur_end(cw_frame_index());
  (void)u;
  (void)alpha;
  cw_r2d_begin(&(cw_r2d_pass_desc){ .clear = false });
  if (DEV.tt) { /* the turntable: no HUD */
    cw_r2d_end();
    return;
  }
#ifdef PUGBALL_AUTOPILOT
  if (getenv("PUG_NO_HUD")) { /* art captures: the 3D alone */
    cw_r2d_end();
    return;
  }
#endif
  cw_vec2 cs = cw_r2d_canvas_size();
  float W = cs.x, H = cs.y, s = H / 540.0f;
  switch (G.state) {
  case GS_TITLE: draw_title(W, H, s); break;
  case GS_SHEET: draw_sheet(W, H, s); break;
  case GS_STADIUM: draw_stadium_select(W, H, s); break;
  case GS_MATCH:
    draw_hud(W, H, s);
    if (touch_controls && on_touch() && humans() == 1 && cw_touch_controls_on()) draw_touch(W, H, s); /* a cart: the host draws the pad */
    break;
  case GS_PAUSE:
    if (pause_layout_of(W, H).hud) draw_hud(W, H, s); /* the HUD stays when the menu fits under the scoreboard */
    draw_pause(W, H, s);
    break;
  case GS_FULLTIME: draw_fulltime(W, H, s); break;
  case GS_REPLAY: draw_replay(W, H, s); break;
  default: break;
  }
  cw_quality_menu_draw(&(cw_quality_menu_style){ .font = font_ui, .accent = rgba(1, 0.85f, 0.3f, 1) });
  cw_r2d_end();
  g_rendering = false;
  perf_frame(render_t0);
}

static void wav_close(void) {
  if (!A.wav) return;
  uint32_t data = A.wav_frames * 4, rate = 48000;
  uint8_t h[44] = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0 };
  uint32_t riff = 36 + data, br = rate * 4;
  memcpy(h + 4, &riff, 4);
  memcpy(h + 24, &rate, 4);
  memcpy(h + 28, &br, 4);
  h[32] = 4, h[34] = 16;
  memcpy(h + 36, "data", 4);
  memcpy(h + 40, &data, 4);
  fseek(A.wav, 0, SEEK_SET);
  fwrite(h, 1, 44, A.wav);
  fclose(A.wav);
  A.wav = NULL;
}
static void shutdown(void *u) {
  (void)u;
  wav_close();
  if (A.on) cw_audio_shutdown();
}

cw_app_desc cw_main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  cw_scene_register_builtin_types();
  cw_node_type_register(&stadium_type);
#ifdef PUGBALL_AUTOPILOT
  cw_set_raw_input_filter(autopilot, NULL);
#endif
  static cw_app_desc base = { .title = "Pugball", .width = 960, .height = 540, .debug = true, .init = init, .warmup = warmup, .fixed_update = fixed,
                              .update = update, .render = render, .shutdown = shutdown, .save = save_block, .save_size = sizeof save_block,
                              .touch_pointer = true, /* taps work the menus (the engine's primary-finger pointer) */
                              .max_substeps = 3 /* a slow frame slows the game rather than spiralling */ };
  const char *res = getenv("PUG_RES");
  if (res && strchr(res, 'x')) {
    base.width = atoi(res);
    base.height = atoi(strchr(res, 'x') + 1);
  }
  return cw_scene_app(NULL, &base);
}
