/* racer: the app. main.c owns the race itself (the track, the sim, the world, the
 * cameras and the split-screen views); ui.c owns every other screen and the HUD.
 *
 * Dev aids from the environment, read once:
 *   RACER_MAP=n          straight into map n (0-based)
 *   RACER_PLAYERS=n      humans (1..4: split screen)
 *   RACER_AUTO=1         every kart driven by the CPU (a hands-off run; the _auto build sets it)
 *   RACER_LAPS=n         laps
 *   RACER_CAM=top        a fixed look from above the track (the map's overview)
 *   RACER_VIEW=n         the camera follows kart n (an all-CPU run follows the leader otherwise)
 *   RACER_TRACE=file     log every half second what each kart is doing
 *   RACER_TEST_STEER=x   kart 0 holds steering x at full throttle (a handling test) from race tick 200 (RACER_TEST_STEER_FROM=n)
 *   RACER_BOT=1|keys     the human karts are driven by the CPU driver (see human_in); the debug command `bot 0|1|2` does the same
 *                        for hosts without an environment (2: keyboard-style steering)
 *   RACER_MODE=trial     with RACER_MAP: a time trial (one kart, no items, the map's ghost); RACER_RUNS=n has the bot drive n
 *                        runs in a row, each retried by itself (a deterministic ghost record and replay)
 *   RACER_CLASS=0|1|2    speed class (Standard, Fast, Blazing) for a dev race; RACER_ASSIST=1|2|3 steering (1) and auto
 *                        accelerate (2) assists for the humans
 *   RACER_TEST_AT=s:speed  kart 0 (RACER_TEST_KART=n another) on the road at s metres when the lights go out; L<n>:speed
 *                        30 m before the n-th loop; B<n>:metres:speed on branch n (a shortcut), that far from its mouth
 *   RACER_TEST_YAW=deg   with RACER_TEST_AT=s:speed[:lat]: turned that far off the road's heading (180: the wrong way)
 *   RACER_BATTLE_AT=x,z,yaw,speed[,y]  kart 0 at that point of an arena (its own frame; on what is under y, default 30) when the lights go out
 *   RACER_EYE=x,y,z,tx,ty,tz  a fixed camera there looking at the target, no HUD (a still of any part of a map)
 *   RACER_JITLOG=1       log each frame the drawn distance from view 0's camera to its kart (with CW_FRAME_HZ: is it steady);
 *                        RACER_NOINTERP=1 draws the karts at the tick rate, the old way, as a control
 *   RACER_SPLIT=a:b      log each kart's time from progress a to b (metres): what a shortcut is worth
 *   RACER_AI_TAKE=0|1    every CPU driver stays out of (0) or takes (1) every shortcut; RACER_AILOG=1 logs their choices
 *   RACER_MODE=battle    with RACER_MAP=n: a battle in arena n (0 Crusher Yard, 1 Foundry Pit, 2 Spillway Basin, 3 Frost Lake,
 *                        4 Twin Spires, 5 Mesa Run: the last two capture the flag only);
 *                        RACER_KARTS=2..8 karts in it (humans first, CPUs fill), RACER_BATTLE_TIME=secs the round's length (three
 *                        minutes otherwise). RACER_MODE=ctf, koth and assault the same for capture the flag, king of the
 *                        mountain
 *   RACER_VOICE_LOG=file the announcer (announcer.c) logs every line it says, drops or cuts, with the time (1: the
 *                        engine log); tools/voice-log.mjs reads the logs back (pacing, overlaps)
 *
 * Battle (sim_battle.inc, ai_battle.c, arena.c, balloons.c, ui_battle.inc): race_setup.mode RM_BATTLE puts ARENAS[map] on
 * instead of a race map. The sim knows it by map_def.arena (sim.battle); the CPU drivers switch to ai_battle_think; a view whose
 * kart is out follows the leader that is still in (spectate). race_setup.arena_mode picks the round (sim_set_arena_mode: balloons,
 * capture the flag, king of the mountain; modes_gfx.c draws the flags and the hill). Debug command
 * `battle <arena> [humans] [secs] [karts] [mode]`; debug fields battle.*, ctf.*, hill.* and karts.balloons / points / out / team /
 * caps / hill are in the racer-battle, racer-ctf and racer-koth gates. RACER_UI=arena opens the arena
 * select (RACER_UI_MAP=n picks the arena). In a battle RACER_TRACE logs every kart's place, speed, balloons, points and item
 * every half second (R: its CPU driver is backing out), and with RACER_TRACE_KART=n that kart every tick with where its
 * driver aims and what its feelers see (games/racer/ai_battle.c).
 *
 * Time trial (ghost.c, ui_trial.inc): the race has one kart and no item boxes. game_retry() puts the same race back on the
 * grid without a reload (sim_restart: a short countdown). The human kart's pose is recorded every third tick (ghost_rec_*);
 * ui.c keeps the best run in the save data and passes it back in race_setup.ghost, which game_start_race loads and draws
 * as a translucent kart (render only: not a body in the sim). Debug commands: `trial <map> [runs]`, `bot <0|1|2>`;
 * debug fields trial.*, ghost.* are in the gates. Assists (assist.c) and auto accelerate are applied in human_in. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "cartwheel/debug.h"
#include "cartwheel/input.h"
#include "cartwheel/math.h"
#include "cartwheel/pipeline.h"
#include "cartwheel/platform.h"
#include "cartwheel/quality.h"
#include "cartwheel/quality_menu.h"
#include "cartwheel/render2d.h"
#include "cartwheel/resource.h"
#include "arena.h"
#include "textures.h"
#include "ui.h"
#include "world.h"

typedef struct rig {
  cw_node cam;
  t3_vec3 eye, eye_v, look, look_v, up, fwd, cam_eye, cam_at;
  t3_vec3 erel, lrel; /* the chase camera: eye and look point relative to the kart (springs in eye_v, look_v) */
  bool live, snap, chase;
  float spd_s; /* the chase camera's speed, smoothed: the raw one shivers with the suspension every tick */
  float base_fov, fov_k;
  bool falling;      /* off the road and going down: the camera holds its orientation and stays where it was */
  t3_vec3 fall_eye;  /* where the eye stopped when the fall began */
  float lift;        /* metres the eye was lifted this tick to stay over the road under it */
  t3_vec3 anc, anc_v; /* the chase's anchor on the kart, its velocity eased (see rig_tick) */
  float occ;          /* an arena: the share of the eye's distance left clear of walls and cover (1: none in the way) */
  float occ_up;       /* an arena: metres the eye is raised to see over a low wall or trim in the way */
  int wild_t;         /* an arena: ticks the view still turns capped after the kart was out of hand */
} rig;

static struct {
  int32_t ticks, phase, views, loaded;
  int32_t draws, tris;
  int32_t boxes[MAXK];
  int32_t place[MAXK], lap[MAXK], prog[MAXK], falls[MAXK], cuts[MAXK], speed[MAXK], tricks[MAXK], hits[MAXK], lat[MAXK], ypos[MAXK], upy[MAXK], spd_max[MAXK], finished[MAXK], best_lap[MAXK], finish_tick[MAXK];
  int32_t balloons[MAXK], points[MAXK], out[MAXK], battle_left, battle_end, battle_alive;
  int32_t amode, team_score[2], flag_state[2], hill_holder, hill_spot, team[MAXK], caps[MAXK], hill[MAXK]; /* capture the flag, king of the mountain */
  int32_t assault[7]; /* assault: half, stage, objectives done in each half, ticks to the last in each, the winning team */
  int spect[CW_MAX_VIEWS]; /* battle: the kart a view watches once its own is out (-1: none yet) */
  uint32_t hash;
  cw_node scene, sun;
  track trk;
  bool have_track;
  cw_quality race_quality; /* the graphics level this race's scenery was built for */
  sim S;
  ai_mem ai[MAXK];
  bool human[MAXK];
  int human_of[MAXK]; /* kart -> view, or -1 */
  int view_kart[CW_MAX_VIEWS];
  int pl[CW_MAX_VIEWS]; /* the input player behind each view */
  int nviews;
  int cam_mode;
  float cam_t;
  rig rig[CW_MAX_VIEWS];
  bool auto_all;
  race_setup setup;
  bool trial, assist_steer, assist_gas;
  int bot;            /* 0 hands, 1 the CPU driver, 2 the CPU driver with keyboard-style steering */
  int dev_eye;        /* view 0 held at eye_at[0] looking at eye_at[1] (RACER_EYE, the debug command `eye`) */
  t3_vec3 eye_at[2];
  uint32_t seed;
  int32_t ghost_rec_n;
  uint32_t ghost_rec_hash, ghost_play_hash;
  cw_action a_fwd, a_back, a_left, a_right, a_pup, a_pdn, a_drift, a_item, a_trick, a_look, a_reset;
} G;

static cw_node find_type(cw_node n, const char *type) {
  if (cw_node_is(n, type)) return n;
  for (int i = 0;; i++) {
    cw_node c = cw_node_child(n, i);
    if (!cw_node_valid(c)) return (cw_node){ 0 };
    cw_node r = find_type(c, type);
    if (cw_node_valid(r)) return r;
  }
}

/* ── the game API the UI uses ───────────────────────────────────────── */

bool game_loaded(void) { return G.have_track; }
const sim *game_sim(void) { return &G.S; }
int game_views(void) { return G.nviews; }
/* The views the scenery is built for. Below High the graphics settings ask for what three or four views get whatever the
 * number of views: shorter ranges, fewer trees, no tree shadows, no planar water. A Vega 8 at High spent 11-20 ms a frame
 * of its one main thread just issuing draws. Auto's level is saved, so a weak machine builds its races thin from then on. */
int game_planned_views(void) {
  int n = G.setup.humans < 1 ? 1 : G.setup.humans > MAXV ? MAXV : G.setup.humans;
  if (n < 3 && (getenv("RACER_THIN") || cw_quality_get() < CW_QUALITY_HIGH)) n = 3;
  return n;
}
int game_view_player(int v) { return G.pl[v]; }
void game_set_camera(int mode) {
  if (mode == 2 && G.nviews > 1) {
    /* the results: one big view of the winner, not the split screen */
    cw_pipeline *pl = cw_pipeline_of(cw_scene_app_tree());
    cw_pipeline_set_views(pl, NULL, 0);
    cw_pipeline_set_views_shared_post(pl, false);
    G.nviews = 1;
    G.views = 1;
    G.rig[0].base_fov = 64;
  }
  G.cam_mode = mode;
  G.cam_t = 0;
  for (int v = 0; v < CW_MAX_VIEWS; v++) G.rig[v].live = false;
}

int game_view_own_kart(int v) { return v >= 0 && v < G.nviews ? G.view_kart[v] : -1; }

int game_view_kart(int v) {
  /* battle: a view whose kart is out watches another (spectate; camera_tick picks it) */
  if (v >= 0 && v < G.nviews && G.view_kart[v] >= 0 && G.S.battle && G.S.k[G.view_kart[v]].parked && G.spect[v] >= 0) return G.spect[v];
  if (v >= 0 && v < G.nviews && G.view_kart[v] >= 0) return G.view_kart[v];
  static int dev_view = -2;
  if (dev_view == -2) dev_view = getenv("RACER_VIEW") ? atoi(getenv("RACER_VIEW")) % MAXK : -1;
  if (dev_view >= 0) return dev_view;
  return G.S.order[0];
}

void game_view_rect(int v, float W, float H, float *x, float *y, float *w, float *h) {
  int n = G.nviews;
  if (n < 2) {
    *x = *y = 0, *w = W, *h = H;
    return;
  }
  if (n == 2) {
    bool stacked = W >= H;
    *x = stacked ? 0 : W * 0.5f * (float)v;
    *y = stacked ? H * 0.5f * (float)v : 0;
    *w = stacked ? W : W * 0.5f;
    *h = stacked ? H * 0.5f : H;
    return;
  }
  static const int Q3[3] = { 0, 2, 3 };
  int q = n == 3 ? Q3[v] : v;
  *x = (q & 1) ? W * 0.5f : 0;
  *y = (q >> 1) ? H * 0.5f : 0;
  *w = W * 0.5f;
  *h = H * 0.5f;
}

/* ── loading a race ─────────────────────────────────────────────────── */

static void unload(void) {
  if (G.have_track) {
    audio_race_stop();
    balloons_reset();
    modes_gfx_reset();
    ghost_gfx_reset();
    ghost_unload();
    fx_reset();
    items_reset();
    sim_free(&G.S);
    world_reset();
    track_free(&G.trk);
    G.have_track = false;
  }
  if (cw_node_valid(G.scene)) cw_node_free(G.scene);
  G.scene = (cw_node){ 0 };
  G.loaded = 0;
}

void game_end_race(void) { unload(); }
bool game_is_trial(void) { return G.have_track && G.trial; }
bool game_commit_ghost(ghost_saved *dst, uint32_t time_cs) { return G.trial && ghost_rec_commit(dst, time_cs); }

static float steer_smooth[CW_MAX_VIEWS];

void game_set_ghost(const ghost_saved *g) {
  if (!G.have_track || !G.trial) return;
  ghost_gfx_reset();
  ghost_unload();
  if (g && ghost_load(g, &G.trk)) ghost_gfx_build(G.scene);
}

void game_retry(void) {
  if (!G.have_track || !G.trial) return;
  sim_restart(&G.S, G.seed, 60);
  memset(steer_smooth, 0, sizeof steer_smooth);
  for (int i = 0; i < MAXK; i++) ai_reset(&G.ai[i], i, 2, 100u + (uint32_t)i);
  ghost_rec_start(&G.S.k[0]);
  world_tick(&G.S);
  ghost_gfx_tick(&G.S);
  for (int i = 0; i < MAXK; i++)
    if (G.S.k[i].on && cw_node_valid(kartgfx_node(i))) cw_node3d_snapshot(kartgfx_node(i));
  audio_race_start(&G.S, G.S.md);
  game_set_camera(0);
  for (int v = 0; v < CW_MAX_VIEWS; v++) G.rig[v].snap = true;
  G.phase = G.S.phase;
}

static void views_setup(void) {
  int n = 0;
  for (int i = 0; i < MAXK; i++) n += G.human_of[i] >= 0;
  G.nviews = n < 1 ? 1 : n;
  G.views = G.nviews;
  cw_node cam0 = find_type(G.scene, "Camera3D");
  memset(G.rig, 0, sizeof G.rig);
  G.rig[0].cam = cam0;
  for (int v = 0; v < CW_MAX_VIEWS; v++) G.rig[v].snap = true;
  for (int v = 0; v < CW_MAX_VIEWS; v++) G.view_kart[v] = -1;
  for (int i = 0; i < MAXK; i++)
    if (G.human_of[i] >= 0) G.view_kart[G.human_of[i]] = i;
  cw_pipeline *pl = cw_pipeline_of(cw_scene_app_tree());
  if (G.nviews < 2) {
    G.rig[0].base_fov = 64;
    cw_pipeline_set_views(pl, NULL, 0);
    cw_pipeline_set_views_shared_post(pl, false);
    return;
  }
  int ww = 0, wh = 0;
  cw_window_size(&ww, &wh);
  bool stacked = G.nviews == 2 && ww >= wh;
  float fov = stacked ? 48 : 64;
  cw_view vw[CW_MAX_VIEWS];
  static const float Q[CW_MAX_VIEWS][2] = { { 0, 0 }, { 0.5f, 0 }, { 0, 0.5f }, { 0.5f, 0.5f } };
  static const int Q3[3] = { 0, 2, 3 };
  for (int v = 0; v < G.nviews; v++) {
    cw_node c = cam0;
    if (v > 0) {
      char name[16];
      snprintf(name, sizeof name, "Camera%d", v + 1);
      c = cw_node_new("Camera3D", name);
      cw_node_add_child(G.scene, c);
      cw_node_set(c, "near", cw_val_float(0.2f));
      cw_node_set(c, "far", cw_val_float(2600));
      cw_node_set(c, "interpolate", cw_val_bool(true));
      G.rig[v].cam = c;
    }
    cw_node_set(c, "fov", cw_val_float(fov));
    G.rig[v].base_fov = fov;
    if (G.nviews == 2) vw[v] = stacked ? (cw_view){ c, 0, 0.5f * v, 1, 0.5f } : (cw_view){ c, 0.5f * v, 0, 0.5f, 1 };
    else {
      int q = G.nviews == 3 ? Q3[v] : v;
      vw[v] = (cw_view){ c, Q[q][0], Q[q][1], 0.5f, 0.5f };
    }
  }
  cw_pipeline_set_views(pl, vw, G.nviews);
  cw_pipeline_set_views_shared_post(pl, true);
  cw_node post = find_type(G.scene, "PostProcess");
  /* no ambient occlusion in split screen, and so no depth prepass to feed it: that pass only doubles the draw calls of the views */
  if (cw_node_valid(post)) cw_node_set(post, "ssao", cw_val_bool(false)), cw_node_set(post, "depth_prepass", cw_val_bool(false));
}

/* A race loads in stages (load_*), so the warm-up can run one a frame under the engine's loading screen and its bar
 * moves between them; game_start_race runs them all at once. LD carries what the stages share. */
static struct {
  race_setup rs;
  const map_def *md;
  int map, humans;
  bool battle;
} LD;

/* ── loading slices (game.h) ── */
static uint64_t slice_t0;
static uint64_t mono_ns(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts); /* (cw_time does not move inside a frame in a cart) */
  return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}
void load_slice_begin(void) { slice_t0 = mono_ns(); }
bool load_slice_over(void) { return mono_ns() - slice_t0 >= 20000000ull; }

/* The texture kinds each map's load asks for (bit k: textures.h kind k; the debug field tex.used after each map has
 * loaded, the attract race on Salt Flats included), made before the road under the loading screen a band of rows a
 * slice. Made where the road or the scenery first asked for it, a road's or a ground's set held one frame for 50 to
 * 200 ms. A kind missing from a list is still made where it is first asked for, in one go. */
static const uint64_t RACE_TEX[NMAPS] = { 0x2c38200cull, 0x426049c00ull, 0x24080042ull, 0x2a4202026ull, 0xe4011002ull, 0xac020014ull, 0xa42100c0ull, 0x24240920ull };
static const uint64_t TEST_TEX = 0xb4000001ull;
static const uint64_t ARENA_TEX[NARENAS] = { 0x900004020ull, 0x2000000ull, 0x200000ull, 0x800010ull, 0x200080ull, 0x300004ull,
                                             0x600200ull, 0x1400000ull, 0x200000ull, 0x0ull, 0x600001ull, 0x200000ull };
static int tex_next; /* the next kind to look at */
static int tex_done, tex_total;
static float tex_part; /* of the kind being made */
static uint64_t load_tex_mask(void) { return LD.battle ? ARENA_TEX[LD.map] : LD.map < 0 ? TEST_TEX : RACE_TEX[LD.map]; }
static bool load_textures(void) {
  uint64_t m = load_tex_mask();
  if (tex_next == 0) {
    tex_done = tex_total = 0;
    for (int k = 0; k < TEX_KINDS; k++) tex_total += (int)(m >> k & 1);
  }
  for (int n = 0; tex_next < TEX_KINDS; n++) {
    tex_part = tex_warm_share(tex_next);
    if (!(m >> tex_next & 1)) {
      tex_next++;
      continue;
    }
    if (n && load_slice_over()) return false;
    if (tex_warm(tex_next)) tex_next++, tex_done++, tex_part = 0;
    else tex_part = tex_warm_share(tex_next);
  }
  tex_next = 0;
  return true;
}

/* the map's scene and its track; false when either failed */
static bool load_scene(const race_setup *rs) {
  unload();
  tex_used[0] = tex_used[1] = 0;
  G.race_quality = cw_quality_get();
  G.setup = *rs;
  LD.rs = *rs;
  rs = &LD.rs;
  bool battle = LD.battle = rs->mode == RM_BATTLE && !rs->attract;
  int map = rs->map < 0 ? -1 : rs->map >= NMAPS ? NMAPS - 1 : rs->map;
  if (battle) map = rs->map < 0 ? 0 : rs->map % NARENAS;
  LD.map = map;
  const map_def *md = LD.md = battle ? ARENAS[map] : map < 0 ? &map_test : MAPS[map];
  cw_tree *t = cw_scene_app_tree();
  G.scene = cw_scene_instance_path(md->scene);
  if (CW_HANDLE_IS_NULL(G.scene)) {
    cw_error("racer: %s failed to load", md->scene);
    return false;
  }
  cw_node_add_child(cw_tree_root(t), G.scene);
  G.sun = cw_node_get(G.scene, "Sun");
  cw_node cam = find_type(G.scene, "Camera3D");
  if (cw_node_valid(cam)) cw_node_set(cam, "interpolate", cw_val_bool(true));
  if (!track_build(&G.trk, md->spec)) {
    cw_error("racer: the track of map %d did not build", map);
    return false;
  }
  G.have_track = true;
  return true;
}

/* the karts, the sim and the road (the map's scenery is the next stage) */
static void load_road(void) {
  const race_setup *rs = &LD.rs;
  const map_def *md = LD.md;
  int map = LD.map;
  bool battle = LD.battle;
  bool on[MAXK];
  int veh[MAXK];
  memset(G.human, 0, sizeof G.human);
  G.trial = rs->mode == RM_TRIAL && !rs->attract;
  G.assist_steer = rs->assist_steer, G.assist_gas = rs->assist_gas;
  int humans = G.auto_all ? 0 : rs->humans > MAXV ? MAXV : rs->humans;
  /* a battle can have fewer karts: the humans and enough CPUs to make it up */
  int nk = battle && rs->karts > 0 ? CW_CLAMP(rs->karts, humans > 2 ? humans : 2, MAXK) : MAXK;
  for (int i = 0; i < MAXK; i++) {
    on[i] = (!G.trial || i == 0) && i < nk; /* a time trial has one kart */
    veh[i] = (i * 5 + 1) % NVEH;
    G.human_of[i] = -1;
  }
  if (G.trial) humans = G.auto_all ? 0 : 1;
  for (int i = 0; i < humans; i++) {
    G.human[i] = true;
    G.human_of[i] = i;
    veh[i] = rs->vehicle[i] % NVEH;
  }
  /* models agent, dev aid: RACER_STUDIO=<vehicle 0..5> makes kart 0 that vehicle (RACER_COLOUR=n paints it) and the camera orbits it */
  if (getenv("RACER_STUDIO") && !humans) veh[0] = atoi(getenv("RACER_STUDIO")) % NVEH;
  G.seed = 7u + (uint32_t)(map + 1) * 101u + (battle ? 5000u : 0u);
  /* a battle's sim.map is 100 + the arena, so nothing that keys on a race map (best laps, the outlines) takes it for one */
  sim_init(&G.S, &G.trk, md, battle ? 100 + map : map, G.trial ? 1 : rs->laps > 0 ? rs->laps : md->laps, on, veh, G.seed);
  sim_set_class(&G.S, G.trial ? CLASS_STANDARD : rs->speed_class);
  if (battle) sim_set_battle_time(&G.S, rs->battle_secs * TICK_HZ);
  /* the item boxes option (and the time trial) leaves the road without boxes; nothing is built for them (a battle always has them) */
  if ((!rs->items && !battle) || G.trial) G.S.nbox = 0;
  G.S.item_set = rs->turbos_only || getenv("RACER_TURBOS") ? 1 : 0; /* dev aid: RACER_TURBOS=1 forces the turbos-only preset */
  for (int i = 0; i < MAXK; i++) {
    G.S.k[i].human = G.human[i];
    G.S.k[i].colour = i < humans ? rs->colour[i] & 7 : (i + 3) & 7;
    /* Mixed, the default: one Ace, two Pros, the rest Rookies (three Aces made the default too hard) */
    int skill = rs->cpu_skill >= 3 ? (i < 2 ? 2 : i < 4 ? 1 : 0) : rs->cpu_skill;
    ai_reset(&G.ai[i], i, skill, 100u + (uint32_t)i);
  }
  if (getenv("RACER_STUDIO") && getenv("RACER_COLOUR") && !humans) G.S.k[0].colour = atoi(getenv("RACER_COLOUR")) & 7;
  if (battle) {
    /* a battle tells karts apart by their balloons: the CPU karts take the paints no human has */
    bool used[8] = { false };
    for (int i = 0; i < humans; i++) used[G.S.k[i].colour & 7] = true;
    int c = 0;
    for (int i = humans; i < MAXK; i++) {
      while (c < 8 && used[c]) c++;
      G.S.k[i].colour = c < 8 ? c : (i + 3) & 7;
      if (c < 8) used[c] = true;
    }
    /* the round's rules (capture the flag puts everyone in a team, and the teams wear red and blue) */
    sim_set_arena_mode(&G.S, rs->arena_mode);
    if (mode_teams(&G.S))
      for (int i = 0; i < MAXK; i++) G.S.k[i].colour = G.S.k[i].team & 1; /* Red, Blue */
  }
  for (int v = 0; v < CW_MAX_VIEWS; v++) G.pl[v] = v;
  LD.humans = humans;
  world_build_road(G.scene, &G.S, md);
}

/* the map's scenery: the longest stage by far, a slice a call; true once built */
static bool load_scenery(void) { return world_build_scenery_step(G.scene, &G.S, LD.md); }

/* the ghost, items, effects, views and sound: the race is ready */
static void load_finish(void) {
  const race_setup *rs = &LD.rs;
  const map_def *md = LD.md;
  int map = LD.map, humans = LD.humans;
  if (G.trial && rs->ghost && ghost_load(rs->ghost, &G.trk)) ghost_gfx_build(G.scene);
  if (G.trial) ghost_rec_start(&G.S.k[0]);
  items_build(G.scene, &G.S);
  balloons_build(G.scene, &G.S);
  modes_gfx_build(G.scene, &G.S);
  fx_init(G.scene, &G.S, md);
  for (int v = 0; v < CW_MAX_VIEWS; v++) G.spect[v] = -1;
  views_setup();
  audio_race_start(&G.S, md);
  G.cam_mode = rs->attract ? 1 : 0;
  G.cam_t = 0;
  G.loaded = 1;
  cw_info("racer: map %d (%s), %d humans, %d laps, track %.0f m", map, md->name, humans, G.S.laps, G.trk.length);
}

void game_start_race(const race_setup *rs) {
  if (!load_scene(rs)) return;
  for (int st = 1; st > 0 && st < LOAD_STAGES;) st = game_start_race_stage(rs, st);
}

/* One stage of loading rs, for a loading screen that draws between them: stage 0 first, then the stage returned,
 * until it returns LOAD_STAGES (loaded) or -1 (failed: nothing is loaded). */
int game_start_race_stage(const race_setup *rs, int stage) {
  switch (stage) {
  case 0: return load_scene(rs) ? 1 : (unload(), -1);
  case 1: return load_textures() ? 2 : 1;
  case 2: load_road(); return 3;
  case 3: return load_scenery() ? 4 : 3;
  default: load_finish(); return LOAD_STAGES;
  }
}

/* ── loading a race under the loading screen ──────────────────────────
 * A race loaded in one go froze the window for seconds: its scenery took over a second to build and its first render
 * compiled every shader in the same frame (the front end's demo race at start-up, and every race picked from the
 * menus). Now it loads a stage a frame under the engine's loading screen, its bar and each stage's name shown before
 * the stage runs, and the engine's shader phase that follows compiles the new map's programs a slice a frame under the
 * same bar (the stages are its first half). At start-up the warm-up runs it (cw_app_desc.warmup); in play a loading
 * phase does (cw_loading_begin, game_load_race). Dev and test runs that start somewhere else (RACER_MAP, RACER_UI, the
 * _auto build, the debug channel's race commands) load in one go as before. */
static struct {
  race_setup rs;
  int stage, bar0; /* bar0: where the bar starts (the warm-up's own part comes first) */
  void (*done)(void);
  bool on;
} PL;

/* one stage of PL's race: true once it is loaded (or failed), when PL.done has run */
static bool race_load_step(void *u) {
  (void)u;
  /* the bar before each stage, of 100 (the textures and the scenery move it as they go) */
  static const int at[LOAD_STAGES + 1] = { 0, 2, 30, 34, 96, 100 };
  static const cw_load_stage label[LOAD_STAGES] = { CW_LOAD_ASSETS, CW_LOAD_TEXTURES, CW_LOAD_MESHES, CW_LOAD_SCENE, CW_LOAD_SCENE };
  load_slice_begin();
  PL.stage = game_start_race_stage(&PL.rs, PL.stage);
  if (PL.stage >= 0 && PL.stage < LOAD_STAGES) {
    int s = PL.stage, a = at[s], span = at[s + 1] - a;
    float k = s == 1 && tex_total ? ((float)tex_done + tex_part) / (float)tex_total : s == 3 ? world_scenery_progress() : 0.0f;
    int bar = a + (int)((float)span * k);
    cw_loading_set(PL.bar0 + bar * (100 - PL.bar0) / 100, 100, label[s]);
    return false;
  }
  cw_loading_set(100, 100, CW_LOAD_SCENE);
  PL.on = false;
  if (PL.done) PL.done();
  return true;
}

void game_load_race(const race_setup *rs, void (*done)(void)) {
  PL.rs = *rs, PL.stage = 0, PL.bar0 = 0, PL.done = done, PL.on = true;
  cw_loading_begin(race_load_step, NULL);
}

bool game_race_loading(void) { return PL.on; }

/* the warm-up's first part, before the attract race: the sounds and the fonts, a slice a call (the bar's first BOOT_BAR) */
enum { BOOT_BAR = 10 };
static bool boot_step(void) {
  static int st;
  if (st == 0) {
    if (!audio_load_step()) return false;
    st = 1;
    if (load_slice_over()) return false;
  }
  if (st == 1) {
    if (!ui_fonts_step()) return false;
    st = 2;
  }
  return true;
}

static bool warmup(void *u) {
  (void)u;
  load_slice_begin();
  if (!boot_step()) {
    cw_loading_set((int)(BOOT_BAR * (0.5f * audio_load_share() + 0.5f * ui_fonts_share())), 100, CW_LOAD_ASSETS);
    return false;
  }
  if (!PL.on) {
    static bool asked;
    if (asked) return true;
    asked = true;
#ifdef RACER_AUTOPILOT
    return true;
#endif
    if (!ui_attract_setup(&PL.rs)) return true;
    PL.stage = 0, PL.bar0 = BOOT_BAR, PL.done = ui_attract_loaded, PL.on = true;
  }
  return race_load_step(NULL);
}

/* ── input ──────────────────────────────────────────────────────────── */

static int8_t q127(float v) { return (int8_t)(cw_clampf(v, -1, 1) * 127.0f); }

/* the CPU driver for kart i: the racing line, or the battle driver in an arena */
static kin cpu_think(int i) { return G.S.battle ? ai_battle_think(&G.S, i, &G.ai[i]) : ai_think(&G.S, i, &G.ai[i]); }

static kin human_in(int kart) {
  int p = G.pl[G.human_of[kart]];
  kin in = { 0 };
  {
    /* dev aid: RACER_BOT=1 drives the human karts with the CPU driver through the human path (a whole split-screen race without hands) */
    if (G.bot) {
      kin b = cpu_think(kart);
      /* the CPU driver never tricks: the bot taps the button once it has been airborne a while */
      if (G.S.k[kart].air_ticks > 14 && G.S.k[kart].air_ticks < 18) b.btn |= KB_TRICK;
      if (G.bot == 2) {
        /* RACER_BOT=keys: a keyboard driver, steering all or nothing through the same easing as a held key */
        float want = abs(b.steer) < 20 ? 0.0f : (b.steer > 0 ? 1.0f : -1.0f), *ss = &steer_smooth[G.human_of[kart]];
        *ss += (want - *ss) * (fabsf(want) > fabsf(*ss) ? 0.13f : 0.24f);
        b.steer = q127(*ss);
        b.btn &= ~KB_DRIFT;
      }
      return b;
    }
  }
  in.thr = q127(cw_action_strength(p, G.a_fwd) - cw_action_strength(p, G.a_back));
  if (G.assist_gas) {
    /* auto accelerate: the throttle is held unless the brake is pressed. Before the lights it stays the player's own (a
     * held throttle would flood the engine), but the rocket start's moment is given: it costs no speed to use the assist */
    const sim *S = &G.S;
    float br = cw_action_strength(p, G.a_back);
    if (S->phase == PH_RACE) in.thr = br > 0.05f ? q127(-br) : 127;
    else if (S->phase == PH_COUNT && S->phase_ticks >= 166 && br < 0.05f) in.thr = 127;
  }
  /* a key is all or nothing: ease it in and out so a tap is a nudge and a hold a full lock (about a fifth of a second
   * to full lock); a stick gets a softer centre, so small corrections stay small */
  float raw = cw_input_axis(p, G.a_left, G.a_right), *ss = &steer_smooth[G.human_of[kart]];
  raw = raw * (0.45f + 0.55f * fabsf(raw));
  *ss += (raw - *ss) * (fabsf(raw) > fabsf(*ss) ? 0.13f : 0.24f);
  in.steer = q127(*ss);
  in.pitch = q127(cw_action_strength(p, G.a_pup) - cw_action_strength(p, G.a_pdn));
  if (cw_action_pressed(p, G.a_drift)) in.btn |= KB_DRIFT;
  if (cw_action_pressed(p, G.a_item)) in.btn |= KB_ITEM;
  if (cw_action_pressed(p, G.a_trick)) in.btn |= KB_TRICK;
  if (cw_action_pressed(p, G.a_reset)) in.btn |= KB_RESET;
  if (cw_action_pressed(p, G.a_look)) in.btn |= KB_BACK;
  if (G.assist_steer) assist_steer(&G.S, kart, &in);
  return in;
}

/* ── cameras (fixed tick) ───────────────────────────────────────────── */

static void spring3(t3_vec3 *x, t3_vec3 *v, t3_vec3 target, float w) {
  const float dt = 1.0f / 60;
  t3_vec3 a = { (target.x - x->x) * w * w - v->x * 2 * w, (target.y - x->y) * w * w - v->y * 2 * w, (target.z - x->z) * w * w - v->z * 2 * w };
  v->x += a.x * dt, v->y += a.y * dt, v->z += a.z * dt;
  x->x += v->x * dt, x->y += v->y * dt, x->z += v->z * dt;
}

/* sw jump_hold <0|1>: 1 = a jump's flight holds the chase camera at the lip like a fall, as it once did (the control
 * of tests/racer-jump-camera.mjs) */
int racer_jump_hold;
int racer_cam_calm = 1;

/* a toward b by at most max radians (both unit) */
static t3_vec3 turn_toward(t3_vec3 a, t3_vec3 b, float max) {
  float c = cw_clampf(v3dot(a, b), -1, 1), ang = acosf(c);
  if (ang <= max || ang < 1e-5f) return b;
  t3_vec3 o = v3sub(b, v3mul(a, c));
  if (v3len(o) < 1e-5f) o = fabsf(a.y) < 0.9f ? v3norm(v3cross(a, (t3_vec3){ 0, 1, 0 })) : (t3_vec3){ 1, 0, 0 };
  else o = v3norm(o);
  return v3norm(v3add(v3mul(a, cw_cos(max)), v3mul(o, cw_sin(max))));
}

/* sample i (or one beside it) is in a jump's flight: the samples there follow the arc its landing is built for */
static bool in_jump(const track *t, int i) {
  if (i < 0 || i >= t->nall) return false;
  for (int j = -2; j <= 2; j++) {
    int q = i + j;
    if (q >= 0 && q < t->nall && (t->s[q].flags & TF_GAP)) return true;
  }
  return false;
}

static void rig_tick(int v) {
  rig *r = &G.rig[v];
  if (!cw_node_valid(r->cam)) return;
  const sim *s = &G.S;
  int me = game_view_kart(v);
  const kart *k = &s->k[me];
  t3_vec3 e, at, upv = { 0, 1, 0 };
  bool was_chase = r->chase;
  r->chase = false;
  static int dev_top = -1;
  if (dev_top < 0) dev_top = getenv("RACER_CAM") && !strcmp(getenv("RACER_CAM"), "top");
  static bool eye_env;
  if (!eye_env) /* dev aid: RACER_EYE=x,y,z,tx,ty,tz (or the debug command `eye`) holds the camera there looking at the target (no HUD) */
    eye_env = true, G.dev_eye = getenv("RACER_EYE") && sscanf(getenv("RACER_EYE"), "%f,%f,%f,%f,%f,%f", &G.eye_at[0].x, &G.eye_at[0].y, &G.eye_at[0].z, &G.eye_at[1].x, &G.eye_at[1].y, &G.eye_at[1].z) == 6;
  if (G.dev_eye && v == 0) {
    e = G.eye_at[0], at = G.eye_at[1];
    r->snap = true;
  } else if (dev_top && v == 0) {
    const track *t = s->track;
    float minx = 1e9f, maxx = -1e9f, minz = 1e9f, maxz = -1e9f;
    for (int i = 0; i < t->n; i += 8) {
      minx = fminf(minx, t->s[i].p.x), maxx = fmaxf(maxx, t->s[i].p.x);
      minz = fminf(minz, t->s[i].p.z), maxz = fmaxf(maxz, t->s[i].p.z);
    }
    float cx = (minx + maxx) * 0.5f, cz = (minz + maxz) * 0.5f, ext = fmaxf(maxx - minx, maxz - minz);
    e = (t3_vec3){ cx, ext * 1.05f, cz - 1 };
    at = (t3_vec3){ cx, 0, cz };
    upv = (t3_vec3){ 0, 0, 1 };
    r->snap = true;
  } else if (getenv("RACER_STUDIO") && v == 0 && G.cam_mode != 2) {
    /* models agent, dev aid: orbit kart 0 in its own frame. RACER_STUDIO_CAM=azimuth,distance,height (degrees: 0 behind, 90 left,
     * 180 front, 270 right; metres) holds a view, otherwise a slow turntable */
    static float studio_t;
    float az = studio_t * 24.0f, dist = 4.2f, hgt = 1.3f;
    if (getenv("RACER_STUDIO_CAM")) sscanf(getenv("RACER_STUDIO_CAM"), "%f,%f,%f", &az, &dist, &hgt);
    studio_t += 1.0f / 60;
    const kart *sk = &s->k[0];
    float a = az * 0.0174533f;
    t3_vec3 off = v3add(v3mul(kart_fwd(sk), -cw_cos(a) * dist), v3mul(kart_right(sk), -cw_sin(a) * dist));
    e = v3add(v3add(sk->p, off), v3mul(kart_up(sk), hgt));
    at = v3add(sk->p, v3mul(kart_up(sk), 0.25f));
    upv = kart_up(sk);
    r->snap = true;
  } else if (G.cam_mode == 1) {
    /* a demo: a camera flying along the track a little ahead of the leader, to one side and above it */
    float sd = k->loc.ms + 26.0f;
    float side = 7.0f + 4.0f * cw_sin(G.cam_t * 0.31f);
    tsample m = track_at(s->track, sd);
    t3_vec3 base = v3add(m.p, v3add(v3mul(m.r, side), v3mul(m.u, 4.0f + 2.0f * cw_sin(G.cam_t * 0.5f))));
    if (!r->live) r->eye = base, r->eye_v = (t3_vec3){ 0, 0, 0 }, r->look = k->p, r->look_v = (t3_vec3){ 0, 0, 0 }, r->live = true;
    spring3(&r->eye, &r->eye_v, base, 2.2f);
    spring3(&r->look, &r->look_v, v3add(k->p, v3mul(kart_fwd(k), 6)), 3.5f);
    e = r->eye, at = r->look;
    G.cam_t += 1.0f / 60;
  } else if (G.cam_mode == 2) {
    /* the results: round the winner */
    float a = G.cam_t * 0.35f;
    const kart *w = &s->k[s->order[0]];
    tsample m = track_at_loc(s->track, &w->loc, 0);
    e = v3add(w->p, v3add(v3mul(m.r, 7.5f * cw_sin(a)), v3add(v3mul(m.f, 7.5f * cw_cos(a)), v3mul(m.u, 2.6f))));
    at = v3add(w->p, v3mul(m.u, 0.8f));
    r->live = false;
    G.cam_t += 1.0f / 60;
  } else {
    t3_vec3 up = kart_up(k), f = kart_fwd(k);
    /* the camera's own up and forward follow the road's and the kart's, smoothed: a loop turns the view with the road */
    t3_vec3 tsup = up;
    if (k->loc.on_road || k->grounded) {
      tsample m = track_at_loc(s->track, &k->loc, 0);
      tsup = v3norm(v3add(v3mul(m.u, 0.7f), v3mul(up, 0.3f)));
    }
    float spd = v3len(k->v);
    t3_vec3 want_f = f;
    if (spd > 6) {
      t3_vec3 vf = v3norm(k->v);
      want_f = v3norm(v3add(v3mul(f, 0.55f), v3mul(vf, 0.45f)));
    }
    bool back = (k->last_btn & KB_BACK) != 0;
    if (!r->live) r->up = tsup, r->fwd = want_f;
    /* a fall off the road (into space on the orbit, off a branch): the camera does not tumble with the kart. It keeps the
     * up and forward it had and stops where it was, watching the kart drop away; the respawn cuts back to the chase.
     * Turned with the kart, sky, planet and road swung through the view several times a second */
    /* (a jump's flight is not a fall: over a gap the road is never "on_road", and held at the lip the view stood still
     * and watched the kart fly away, then cut back to the chase on the landing. A fall is off the side of the road or
     * well below it: below a jump's arc by more than its landing can catch, below the road elsewhere. Big air over a
     * crest is above the road and the chase follows it too) */
    bool fall_like = racer_jump_hold != 0 || k->loc.i < 0;
    if (!fall_like) {
      tsample lm = track_at_loc(s->track, &k->loc, 0);
      bool gap = in_jump(s->track, k->loc.i);
      fall_like = fabsf(k->loc.lat) > lm.hw + (gap ? 3.0f : 0.8f) || k->loc.height < (gap ? -6.0f : -1.5f);
    }
    bool falling = r->live && !k->loc.on_road && !k->grounded && k->air_ticks > 8 && k->respawn_ticks <= 0 && fall_like;
    if (falling && !r->falling) r->fall_eye = r->eye;
    if (!falling && r->falling) r->live = false; /* the respawn: one cut back to the chase, not a swing across the void */
    r->falling = falling;
    if (falling) tsup = r->up, want_f = r->fwd;
    /* at a loop's mouth and inside it the view turns with the road quickly and closes in: lagging, it stared straight
     * into the road rising ahead, a wall of deck filling the screen */
    bool loopy = false;
    if (k->loc.i >= 0 && k->loc.br < 0)
      for (int j = -4; j <= 24 && !loopy; j += 4) loopy = (s->track->s[(k->loc.i + j + s->track->n) % s->track->n].flags & (TF_LOOP | TF_WALLTURN)) != 0;
    /* an arena (sw cam_calm): the view stays level and turns no faster than a driver would look round. A kart spun by a
     * hit, tumbling down a slope or flung through the air is the kart's, never the picture's: the camera keeps the world's
     * up (a little of the deck's on a ramp), looks along the way the kart is going (or holds its look when it is all but
     * stopped), and its turn and roll are capped. Turned with a spinning or tumbling kart it swept the scenery through the
     * view several times a second (the flash sweep: a kart tumbling down Floodgate's spillway rolled the view under a
     * dark bridge, 15.6 s; one wedged on Spindle's hazard trims rolled and swung across them, 20.6 s) */
    bool calm = s->battle && racer_cam_calm && !loopy;
    bool wild = calm && (k->spin_ticks > 0 || !k->grounded || v3dot(up, (t3_vec3){ 0, 1, 0 }) < 0.7f);
    if (calm) {
      t3_vec3 wup = { 0, 1, 0 };
      tsup = wild ? wup : v3norm(v3add(v3mul(wup, 0.8f), v3mul(tsup, 0.2f)));
      if (wild) {
        t3_vec3 vh = { k->v.x, 0, k->v.z };
        want_f = v3len(vh) > 5.0f ? v3norm(vh) : r->fwd;
      }
    }
    float ku = loopy ? 0.22f : 0.07f, kf = loopy ? 0.25f : 0.09f;
    t3_vec3 nup = v3norm(v3add(v3mul(r->up, 1 - ku), v3mul(tsup, ku)));
    t3_vec3 nfwd = v3norm(v3add(v3mul(r->fwd, 1 - kf), v3mul(want_f, kf)));
    /* at most 0.6 rad/s of roll; 1.2 rad/s of turn while the kart is out of hand and 2.4 for a second after, while the
     * view comes round behind it again (a free swing back after a spin whipped the scenery across the view). Driving, the
     * view turns with the kart as on a road: capped there it fell behind every corner and showed the kart side on */
    if (wild) r->wild_t = 60;
    else if (r->wild_t > 0) r->wild_t--;
    if (calm && r->live) {
      nup = turn_toward(r->up, nup, 0.01f);
      if (wild || r->wild_t > 0) nfwd = turn_toward(r->fwd, nfwd, wild ? 0.02f : 0.04f);
    }
    r->up = nup, r->fwd = nfwd;
    t3_vec3 fh = v3norm(v3sub(r->fwd, v3mul(r->up, v3dot(r->fwd, r->up))));
    float split = G.nviews > 1 ? 0.88f : 1.0f;
    if (!r->live) r->spd_s = spd;
    r->spd_s += (spd - r->spd_s) * 0.04f;
    float dist = (4.9f + r->spd_s * 0.03f) * split * (loopy ? 0.75f : 1.0f), high = (2.0f + r->spd_s * 0.008f) * split;
    if (back) fh = v3mul(fh, -1);
    /* the springs run on the eye and look point relative to the kart: a world-space spring trails a moving target by
     * 2v/w (ten metres at 30 m/s), so only the swing round corners and over crests lags, never the distance */
    t3_vec3 erel = v3add(v3mul(fh, -dist), v3mul(r->up, high));
    t3_vec3 lrel = v3add(v3mul(fh, 5.0f), v3mul(r->up, 0.9f));
    if (!r->live || !was_chase) {
      r->erel = erel, r->lrel = lrel;
      r->eye_v = r->look_v = (t3_vec3){ 0, 0, 0 };
      r->anc = k->p, r->anc_v = k->v;
      r->live = true;
    }
    r->chase = true;
    if (back) r->erel = erel, r->lrel = lrel;
    /* (the wall's U turns the kart at over 2 rad/s: on the usual springs the view fell 45 degrees behind it and stared at the outside rail) */
    bool on_wall = k->loc.i >= 0 && k->loc.br < 0 && (s->track->s[k->loc.i].flags & TF_WALLTURN) && fabsf(s->track->s[k->loc.i].u.y) < 0.1f;
    spring3(&r->erel, &r->eye_v, erel, on_wall ? 16.0f : 6.0f);
    spring3(&r->lrel, &r->look_v, lrel, on_wall ? 20.0f : 9.0f);
    /* the eye and the look point hang from an anchor that follows the kart with its velocity eased over a few ticks:
     * a landing's stop, a bump's kick or a wall's knock is the kart's and never jolts the whole view (pinned to the
     * kart, the picture took each hit in one frame). It runs at the kart's own velocity, so it never trails at speed */
    if (r->snap || v3len(v3sub(k->p, r->anc)) > 4.0f) r->anc = k->p, r->anc_v = k->v; /* a kart put back on the road: one cut */
    r->anc_v = v3add(r->anc_v, v3mul(v3sub(k->v, r->anc_v), 0.25f));
    r->anc = v3add(r->anc, v3mul(r->anc_v, 1.0f / 60));
    r->anc = v3add(r->anc, v3mul(v3sub(k->p, r->anc), 0.2f));
    r->eye = v3add(r->anc, r->erel), r->look = v3add(r->anc, r->lrel);
    /* an arena (sw cam_calm): the eye never sits in a wall, a trim or cover. Kept behind a kart that hugs or is wedged on
     * one it was in it, an arm's length from its stripes or under its shadow, and every jolt of the kart swept them across
     * the view (Spindle's hazard trims, 20.6 s). Over a low wall or trim it rises (up to 3 m) and looks down over it; where
     * that is not clear either it comes in before whatever is in the way, never nearer than 2.5 m, at once, and eases back
     * out over a second */
    if (calm && !r->falling) {
      t3_vec3 piv = v3add(r->anc, v3mul(r->up, 1.0f)), d = v3sub(r->eye, piv);
      float len = v3len(d), fr = 1, want = 1, want_up = 0;
      t3_vec3 wup = { 0, 1, 0 };
      if (len > 0.5f && sim_ray(s, piv, v3mul(d, 1.0f + 0.6f / len), &fr, NULL)) {
        t3_vec3 hi = v3add(d, v3mul(wup, 3.0f));
        float hl = v3len(hi), fr2 = 1;
        if (!sim_ray(s, piv, v3mul(hi, 1.0f + 0.6f / hl), &fr2, NULL)) want_up = 3.0f;
        else want = cw_clampf(fr * (1.0f + 0.6f / len) - 0.6f / len, fminf(1, 2.5f / len), 1);
      }
      if (!r->live || r->snap || r->occ <= 0) r->occ = want, r->occ_up = want_up;
      r->occ = want < r->occ ? want : r->occ + (want - r->occ) * 0.03f;
      r->occ_up += (want_up - r->occ_up) * (want_up > r->occ_up ? 0.25f : 0.03f);
      r->eye = v3add(v3add(piv, v3mul(d, r->occ)), v3mul(wup, r->occ_up));
    } else r->occ = 1, r->occ_up = 0;
    if (r->falling) { /* held where the fall began, looking at the kart as it drops away */
      r->eye = r->fall_eye, r->erel = v3sub(r->eye, k->p);
      r->look = v3add(k->p, v3mul(r->up, 0.9f));
    }
    /* never under the road: where it curls up into a loop (or over a crest) the eye behind the kart can end up below the
     * deck and the view shows its underside as a dark wall across the road. Keep the eye 1.2 m over the road beneath it */
    {
      static int eye_hint[CW_MAX_VIEWS] = { -1, -1, -1, -1 };
      track_loc el;
      r->lift = 0;
      track_locate(s->track, r->eye, eye_hint[v], &el);
      eye_hint[v] = el.i;
      if (el.i >= 0 && el.on_road && el.height < 1.2f && el.height > -6.0f) {
        tsample em = track_at_loc(s->track, &el, 0);
        r->lift = 1.2f - el.height;
        r->eye = v3add(r->eye, v3mul(em.u, 1.2f - el.height));
        r->erel = v3sub(r->eye, r->anc);
      }
    }
    e = r->eye, at = r->look;
    upv = r->up;
    /* the field of view opens with speed and a boost: the world rushes */
    float want_k = cw_clampf((spd - 24.0f) / 32.0f, 0, 1) + (k->boost_ticks > 0 ? 0.6f : 0);
    r->fov_k += (want_k - r->fov_k) * 0.06f;
    if (r->base_fov > 0) cw_node_set(r->cam, "fov", cw_val_float(r->base_fov + 13.0f * r->fov_k));
    /* no camera shake: hits and blasts rumble the pad (rumble_events) and never move the picture */
  }
  r->cam_eye = e, r->cam_at = at;
  bool snapped = r->snap;
  r->snap = false;
  cw_node3d_snapshot(r->cam);
  cw_node3d_set_position(r->cam, e);
  cw_node3d_look_at(r->cam, at, upv);
  if (snapped) cw_node3d_snapshot(r->cam);
}

static void camera_tick(void) {
  if (!G.have_track) return;
  /* battle: a view whose kart is out watches the leader still in, and keeps watching it until that one is out too */
  if (G.S.battle)
    for (int v = 0; v < G.nviews; v++) {
      int own = G.view_kart[v];
      if (own < 0 || !G.S.k[own].parked) continue;
      int cur = G.spect[v];
      if (cur >= 0 && !G.S.k[cur].out) continue;
      int pick = -1;
      for (int r = 0; r < MAXK && pick < 0; r++) {
        int ki = G.S.order[r];
        if (G.S.k[ki].on && !G.S.k[ki].out) pick = ki;
      }
      if (pick >= 0 && pick != cur) G.spect[v] = pick, G.rig[v].live = false, G.rig[v].snap = true;
    }
  for (int v = 0; v < G.nviews; v++) rig_tick(v);
  /* the sun's shadow box follows the play */
  if (cw_node_valid(G.sun)) {
    const t3_mat4 *m = cw_node3d_global_transform(G.sun);
    float fx = -m->e[8], fy = -m->e[9], fz = -m->e[10], l = sqrtf(fx * fx + fy * fy + fz * fz);
    fx /= l, fy /= l, fz /= l;
    t3_vec3 c = { 0, 0, 0 };
    for (int v = 0; v < G.nviews; v++) {
      c.x += G.rig[v].cam_at.x / (float)G.nviews;
      c.y += G.rig[v].cam_at.y / (float)G.nviews;
      c.z += G.rig[v].cam_at.z / (float)G.nviews;
    }
    cw_node3d_set_position(G.sun, (t3_vec3){ c.x - fx * 80, c.y - fy * 80, c.z - fz * 80 });
  }
}

/* ── the fixed tick ─────────────────────────────────────────────────── */

static void trace(void) {
  static FILE *tr;
  static bool tr_checked;
  if (!tr_checked) {
    tr_checked = true;
    if (getenv("RACER_TRACE")) tr = fopen(getenv("RACER_TRACE"), "w");
  }
  {
    /* dev aid: RACER_SPLIT=a:b logs each kart's time from progress a to progress b (metres; a shortcut's worth) */
    static float sa = -1, sb = -1, last[MAXK];
    static int t0[MAXK];
    if (sa < 0 && getenv("RACER_SPLIT")) sscanf(getenv("RACER_SPLIT"), "%f:%f", &sa, &sb);
    if (sa >= 0)
      for (int i = 0; i < MAXK; i++) {
        const kart *k = &G.S.k[i];
        if (!k->on) continue;
        if (last[i] < sa && k->prog >= sa) t0[i] = G.S.tick;
        if (last[i] < sb && k->prog >= sb && t0[i]) cw_info("split kart %d: %.2f s (shortcuts %d)", i, (float)(G.S.tick - t0[i]) / TICK_HZ, k->cuts), t0[i] = 0;
        last[i] = k->prog;
      }
  }
  if (!tr) return;
  const char *tk = getenv("RACER_TRACE_KART");
  if (tk && !G.S.battle) {
    int from = getenv("RACER_TRACE_FROM") ? atoi(getenv("RACER_TRACE_FROM")) : 880;
    if (G.S.tick < from || G.S.tick >= from + 220) return;
    const kart *k = &G.S.k[atoi(tk)];
    const cw_vehicle3d *c = sim_car(&G.S, atoi(tk));
    fprintf(tr, "t%d br=%d ms=%.1f s=%.1f lat=%.2f h=%.2f spd=%.1f vy=%.1f %s i=%d pitch=%.1f falls=%d spin=%d st=%d yaw=%.2f lv=%.1f ct=%d c=%.2f/%.2f/%.2f/%.2f up.y=%.2f p=(%.1f %.1f %.1f)\n", G.S.tick,
            k->loc.br, k->loc.ms, k->loc.s, k->loc.lat, k->loc.height, k->speed, k->v.y, k->grounded ? "G" : "air", k->loc.i, kart_fwd(k).y, k->falls, k->spin_ticks,
            (int)(k->steer * 100), v3dot(k->w, kart_up(k)), v3dot(k->v, kart_right(k)), c->contacts, c->wheel[0].compression, c->wheel[1].compression,
            c->wheel[2].compression, c->wheel[3].compression, kart_up(k).y, k->p.x, k->p.y, k->p.z);
    return;
  }
  if (G.S.battle && getenv("RACER_TRACE_KART")) {
    /* one kart of a battle every tick: where it is and where its driver aims */
    int ti = atoi(getenv("RACER_TRACE_KART")) & 7;
    const kart *k = &G.S.k[ti];
    const ai_mem *m = &G.ai[ti];
    fprintf(tr, "t%d p=(%.1f %.1f %.1f) spd=%.1f fwd=(%.2f %.2f) aim=(%.1f %.1f %.1f) feel=%.2f/%.2f/%.2f rev=%d slow=%d frust=%d roam=%d box=%d tgt=%d btn=%d spin=%d thr=%d\n", G.S.tick, k->p.x, k->p.z - ARENA_CZ, k->p.y, k->speed,
            kart_fwd(k).x, kart_fwd(k).z, m->b_aim.x, m->b_aim.z - ARENA_CZ, m->b_aim.y, m->b_feel[0], m->b_feel[1], m->b_feel[2], m->b_reverse, m->b_slow, m->b_frust, m->b_roam, m->b_box, m->b_target, (int)G.S.k[ti].last_btn, k->spin_ticks, m->b_thr);
    return;
  }
  /* the last tick each kart was spinning, backing out or put back (for the causes below) */
  static int last_spin[MAXK], last_rev[MAXK], last_back[MAXK];
  for (int i = 0; i < MAXK && G.S.battle; i++) {
    if (G.S.k[i].spin_ticks > 0) last_spin[i] = G.S.tick;
    if (G.ai[i].b_reverse > 0) last_rev[i] = G.S.tick;
    if (G.S.k[i].respawn_ticks > 0) last_back[i] = G.S.tick;
  }
  if (G.S.tick % 30) return;
  if (G.S.battle) {
    /* a battle: where each kart is, its speed, balloons, points, item and whether its driver is backing out */
    fprintf(tr, "%d left %d ph%d", G.S.tick, G.S.battle_left / TICK_HZ, G.S.phase);
    for (int i = 0; i < MAXK; i++) {
      const kart *k = &G.S.k[i];
      if (!k->on) continue;
      /* f= what is going on round it: S spinning, K another kart within 4 m, W a wall within a third of its feeler, G its aim
       * within 8 m, H getting going after a spin (1.5 s), C after backing out (1 s), P the start or a put-back (2.5 s), then its
       * throttle + 0 - */
      char fl[12] = "", *fp = fl;
      if (k->spin_ticks == 0 && G.S.tick - last_spin[i] < 90 && last_spin[i] > 0) *fp++ = 'H';
      if (G.ai[i].b_reverse == 0 && G.S.tick - last_rev[i] < 60 && last_rev[i] > 0) *fp++ = 'C';
      if (G.S.race_ticks < 150 || (last_back[i] > 0 && G.S.tick - last_back[i] < 150)) *fp++ = 'P';
      bool near_k = false;
      for (int j = 0; j < MAXK; j++)
        if (j != i && G.S.k[j].on && !G.S.k[j].out && v3len(v3sub(G.S.k[j].p, k->p)) < 4.0f) near_k = true;
      if (k->spin_ticks > 0) *fp++ = 'S';
      if (near_k) *fp++ = 'K';
      if (G.ai[i].b_feel[1] < 0.33f) *fp++ = 'W';
      if (v3len(v3sub(G.ai[i].b_aim, k->p)) < 8.0f) *fp++ = 'G';
      *fp++ = G.ai[i].b_thr > 0 ? '+' : G.ai[i].b_thr < 0 ? '-' : '0';
      *fp = 0;
      fprintf(tr, " | %.0f,%.0f,%.0f %.0f b%d p%d i%d f=%s%s%s", k->p.x, k->p.z - ARENA_CZ, k->p.y, k->speed, k->balloons, k->points, k->item, fl, G.ai[i].b_reverse ? " R" : "",
              k->out ? " OUT" : "");
    }
    fprintf(tr, "\n");
    fflush(tr);
    return;
  }
  fprintf(tr, "%d", G.S.tick);
  for (int i = 0; i < MAXK; i++) {
    const kart *k = &G.S.k[i];
    fprintf(tr, " | %.0f %.1f%s%d f%d", k->prog, k->speed, k->grounded ? "" : "^", k->place, k->falls);
  }
  fprintf(tr, "\n");
  fflush(tr);
}

static void fixed(void *u, double dt) {
  (void)u;
  (void)dt;
  G.ticks++;
  ui_fixed();
  audio_pause(G.have_track && !ui_race_runs());
  if (G.have_track && ui_race_runs()) {
    kin in[MAXK] = { { 0 } };
    /* the bot starts every run from the same driving state, at the same moment of the countdown (a retry joins it at 60 of 180), so
     * runs repeat; the CPU karts are left as they were */
    if (G.bot && G.S.phase == PH_COUNT && G.S.phase_ticks == 100)
      for (int i = 0; i < MAXK; i++)
        if (G.S.k[i].on && G.human[i]) ai_reset(&G.ai[i], i, 2, 100u + (uint32_t)i);
    for (int i = 0; i < MAXK; i++) {
      if (!G.S.k[i].on) continue;
      if (G.human[i] && !G.S.k[i].finished) in[i] = human_in(i);
      else in[i] = cpu_think(i);
      static float test_steer = 9;
      if (test_steer == 9) test_steer = getenv("RACER_TEST_STEER") ? (float)atof(getenv("RACER_TEST_STEER")) : 0;
      /* dev aid: RACER_TEST_HOP=t presses kart 0's hop (the drift button) on race tick t (a missile dodge test) */
      static int hop_at = -2;
      if (hop_at == -2) hop_at = getenv("RACER_TEST_HOP") ? atoi(getenv("RACER_TEST_HOP")) : -1;
      if (i == 0 && hop_at >= 0 && G.S.phase == PH_RACE && G.S.race_ticks == hop_at) in[i].btn |= KB_DRIFT;
      static int steer_from = -1;
      if (steer_from < 0) steer_from = getenv("RACER_TEST_STEER_FROM") ? atoi(getenv("RACER_TEST_STEER_FROM")) : 200;
      if (i == 0 && test_steer != 0 && G.S.phase == PH_RACE && G.S.race_ticks > steer_from) in[i] = (kin){ .thr = 127, .steer = q127(test_steer) };
    }
    {
      /* dev aid: RACER_USE=kart:item:tick makes that kart use that item (IT_*) at that race tick */
      if (getenv("RACER_USE") && G.S.phase == PH_RACE) {
        int uk = 0, ui = 0, ut = 0;
        sscanf(getenv("RACER_USE"), "%d:%d:%d", &uk, &ui, &ut);
        if (G.S.race_ticks == ut) sim_use(&G.S, uk & 7, ui);
      }
      /* dev aid: RACER_TEST_AT=s:speed puts kart 0 on the road there, moving, when the lights go out */
      static int at_done;
      if (!at_done && getenv("RACER_TEST_AT") && G.S.phase == PH_RACE && G.S.race_ticks == 1) {
        float sd = 0, sp = 30, lat_at = 0;
        const char *at = getenv("RACER_TEST_AT");
        int tk = getenv("RACER_TEST_KART") ? atoi(getenv("RACER_TEST_KART")) & 7 : 0;
        if (*at == 'L') { /* L<n>:speed: 30 m before the n-th loop or corkscrew */
          int n = atoi(at + 1);
          sd = G.S.track->s[G.S.track->loop_from[n]].s - 30;
          sscanf(strchr(at, ':') + 1, "%f", &sp);
        } else if (*at == 'B') { /* B<n>:metres:speed: on branch n (a shortcut), that far from its mouth */
          int n = atoi(at + 1);
          sscanf(strchr(at, ':') + 1, "%f:%f", &sd, &sp);
          sim_put_branch(&G.S, tk, n, sd, sp);
          at_done = 1;
        } else sscanf(at, "%f:%f:%f", &sd, &sp, &lat_at); /* s:speed[:lat] */
        if (!at_done) sim_put(&G.S, tk, sd, lat_at, sp);
        at_done = 1;
      }
      /* dev aid: RACER_BATTLE_AT=x,z,yaw,speed puts kart 0 (RACER_TEST_KART=n another) at that point of the arena (its own
       * frame, yaw in degrees), moving, when the lights go out */
      static int bat_done;
      if (!bat_done && G.S.battle && getenv("RACER_BATTLE_AT") && G.S.phase == PH_RACE && G.S.race_ticks == 1) {
        float bx = 0, bz = 0, byaw = 0, bsp = 0, by = 30;
        sscanf(getenv("RACER_BATTLE_AT"), "%f,%f,%f,%f,%f", &bx, &bz, &byaw, &bsp, &by);
        sim_battle_put(&G.S, getenv("RACER_TEST_KART") ? atoi(getenv("RACER_TEST_KART")) & 7 : 0, bx, by, bz, byaw, bsp);
        bat_done = 1;
      }
    }
    sim_step(&G.S, in);
    if (G.trial) {
      if (G.S.phase == PH_RACE && !G.S.k[0].finished) ghost_rec_tick(&G.S.k[0], G.S.race_ticks);
      ghost_gfx_tick(&G.S);
      G.ghost_rec_n = ghost_rec_count(), G.ghost_rec_hash = ghost_rec_hash(), G.ghost_play_hash = ghost_play_hash();
    }
    /* a teleport pad took a kart a view follows: the view cuts to the far end (no swing round across the arena) */
    for (int e = 0; e < G.S.ev_n; e++)
      for (int v = 0; v < G.nviews && G.S.ev[e].kind == EV_TELE; v++)
        if (game_view_kart(v) == G.S.ev[e].a) G.rig[v].live = false, G.rig[v].snap = true;
    world_tick(&G.S);
    items_tick(&G.S);
    fx_events(&G.S);
    fx_tick(&G.S);
    audio_events(&G.S);
    rumble_events(&G.S);
    stats_events(&G.S);
    bumpcheck_events(&G.S);
    rumble_tick(&G.S);
    t3_vec3 eyes[CW_MAX_VIEWS];
    for (int v = 0; v < G.nviews; v++) eyes[v] = cw_node_valid(G.rig[v].cam) ? cw_node3d_global_position(G.rig[v].cam) : G.rig[v].cam_eye;
    audio_tick(&G.S, eyes, G.nviews);
    trace();
    /* the log's marks round the racing itself (a host with no debug channel still shows them) */
    if (G.S.phase == PH_RACE && G.S.race_ticks == 1) cw_info("racer: green light");
    if (G.S.phase == PH_DONE && G.S.phase_ticks == 1) cw_info("racer: race over after %.1f s", (double)G.S.race_ticks / 60.0);
    if (G.S.phase == PH_DONE && G.S.phase_ticks == 1) ui_race_over();
  }
  camera_tick();
  if (G.have_track) {
    for (int i = 0; i < MAXK; i++) {
      const kart *k = &G.S.k[i];
      G.place[i] = k->place;
      G.lap[i] = k->lap;
      G.prog[i] = (int32_t)(k->prog * 10);
      G.falls[i] = k->falls;
      G.cuts[i] = k->cuts;
      G.speed[i] = (int32_t)(k->speed * 10);
      G.tricks[i] = k->tricks;
      G.hits[i] = k->hits_taken;
      G.lat[i] = (int32_t)(k->loc.lat * 10);
      G.ypos[i] = (int32_t)(k->p.y * 10);
      G.upy[i] = (int32_t)(kart_up(k).y * 100);
      G.boxes[i] = k->boxes;
      G.spd_max[i] = (int32_t)(k->top_speed_seen * 10);
      G.finished[i] = k->finished;
      G.best_lap[i] = (int32_t)(k->best_lap * 100);
      G.finish_tick[i] = k->finished ? k->finish_tick : 0;
      G.balloons[i] = k->balloons, G.points[i] = k->points, G.out[i] = k->out;
      G.team[i] = k->team, G.caps[i] = k->caps, G.hill[i] = k->hill_ticks;
    }
    G.battle_left = G.S.battle_left, G.battle_end = G.S.battle_end, G.battle_alive = G.S.alive;
    G.amode = G.S.amode, G.hill_holder = G.S.hill_holder, G.hill_spot = G.S.hill_i;
    for (int t = 0; t < 2; t++) G.team_score[t] = G.S.team_score[t], G.flag_state[t] = G.S.flag[t].state;
    G.assault[0] = G.S.as_half, G.assault[1] = G.S.as_stage, G.assault[2] = G.S.as_res[0].done, G.assault[3] = G.S.as_res[1].done;
    G.assault[4] = G.S.as_res[0].ticks, G.assault[5] = G.S.as_res[1].ticks, G.assault[6] = G.S.win_team;
    G.phase = G.S.phase;
    G.hash = G.S.hash;
  }
  static bool dev_started;
  {
    /* dev aid: RACER_RELOAD=n starts the same race over again every n ticks (a leak or a stale pointer shows up) */
    static int reload_at = -1;
    if (reload_at < 0) reload_at = getenv("RACER_RELOAD") ? atoi(getenv("RACER_RELOAD")) : 0;
    if (reload_at > 0 && G.ticks > 2 && (G.ticks - 2) % reload_at == 0 && G.have_track) {
      race_setup again = G.setup;
      ui_enter_race(&again);
    }
  }
#ifdef RACER_AUTOPILOT
  /* the _auto build: no menus, eight CPU karts on map 0 for one lap, for hosts that send no input */
  if (!dev_started && G.ticks == 1) { /* before the front end starts its own demo race on its second tick */
    dev_started = true;
    race_setup rs = { .map = 0, .laps = 1, .humans = 0, .cpu_skill = 3, .items = true };
    ui_enter_race(&rs);
  }
#endif
  if (!dev_started && G.ticks == 2 && getenv("RACER_MAP")) {
    dev_started = true;
    int dm = atoi(getenv("RACER_MAP"));
    race_setup rs = { .map = dm < 0 ? -1 : dm % NMAPS, .laps = getenv("RACER_LAPS") ? atoi(getenv("RACER_LAPS")) : 0,
                      .humans = getenv("RACER_PLAYERS") ? CW_CLAMP(atoi(getenv("RACER_PLAYERS")), 1, MAXV) : 1, .cpu_skill = 3, .items = true };
    for (int i = 0; i < MAXV; i++) rs.vehicle[i] = i * 2 % NVEH, rs.colour[i] = i;
    if (getenv("RACER_CLASS")) rs.speed_class = CW_CLAMP(atoi(getenv("RACER_CLASS")), 0, CLASS_COUNT - 1);
    if (getenv("RACER_ASSIST")) rs.assist_steer = (atoi(getenv("RACER_ASSIST")) & 1) != 0, rs.assist_gas = (atoi(getenv("RACER_ASSIST")) & 2) != 0;
    const char *rm = getenv("RACER_MODE");
    if (rm && (!strcmp(rm, "battle") || !strcmp(rm, "ctf") || !strcmp(rm, "koth") || !strcmp(rm, "assault"))) {
      rs.mode = RM_BATTLE, rs.map = (dm < 0 ? 0 : dm) % NARENAS;
      rs.arena_mode = !strcmp(rm, "ctf") ? AM_CTF : !strcmp(rm, "koth") ? AM_KOTM : !strcmp(rm, "assault") ? AM_ASSAULT : AM_BALLOON;
      rs.karts = getenv("RACER_KARTS") ? atoi(getenv("RACER_KARTS")) : 0;
      rs.battle_secs = getenv("RACER_BATTLE_TIME") ? atoi(getenv("RACER_BATTLE_TIME")) : 0;
    }
    if (getenv("RACER_MODE") && !strcmp(getenv("RACER_MODE"), "trial") && dm >= 0) {
      rs.mode = RM_TRIAL, rs.items = false, rs.humans = 1;
      rs.ghost = ui_trial_ghost(rs.map);
      if (getenv("RACER_RUNS")) ui_set_auto_runs(atoi(getenv("RACER_RUNS")));
    }
    ui_enter_race(&rs);
  }
}

/* a debug command for hosts that cannot set environment variables (carts): race <map -1..7> [humans] [laps] [class] [assists] */
static void cmd_race(int argc, const char **argv, cw_reply *r) {
  int dm = argc > 1 ? atoi(argv[1]) : 0;
  race_setup rs = { .map = dm < 0 ? -1 : dm % NMAPS, .humans = argc > 2 ? CW_CLAMP(atoi(argv[2]), 0, MAXV) : 0, .laps = argc > 3 ? atoi(argv[3]) : 0,
                    .cpu_skill = 3, .items = true };
  for (int i = 0; i < MAXV; i++) rs.vehicle[i] = i * 2 % NVEH, rs.colour[i] = i;
  if (argc > 4) rs.speed_class = CW_CLAMP(atoi(argv[4]), 0, CLASS_COUNT - 1);
  if (argc > 5) rs.assist_steer = (atoi(argv[5]) & 1) != 0, rs.assist_gas = (atoi(argv[5]) & 2) != 0;
  if (argc > 6) rs.vehicle[0] = CW_CLAMP(atoi(argv[6]), 0, NVEH - 1);
  ui_enter_race(&rs);
  if (r) cw_reply_printf(r, "{\"race\":%d}", dm);
}

/* loadrace <map> [arena]: a race on that map (an arena round with a second argument) loaded as the menus load one, under
 * the loading screen a slice a frame, with no humans and no menus after it (what a load in play costs) */
static void cmd_loadrace(int argc, const char **argv, cw_reply *r) {
  race_setup rs = { .map = argc > 1 ? atoi(argv[1]) : 0, .cpu_skill = 3, .items = true, .mode = argc > 2 ? RM_BATTLE : RM_RACE };
  for (int i = 0; i < MAXV; i++) rs.vehicle[i] = i * 2 % NVEH, rs.colour[i] = i;
  game_load_race(&rs, NULL);
  if (r) cw_reply_printf(r, "{\"loadrace\":%d}", rs.map);
}

/* trial <map 0..7> [runs]: a time trial now; with the bot on (`bot 1`) runs drives that many runs, retrying after each */
static void cmd_trial(int argc, const char **argv, cw_reply *r) {
  int dm = argc > 1 ? CW_CLAMP(atoi(argv[1]), 0, NMAPS - 1) : 0;
  race_setup rs = { .map = dm, .humans = 1, .laps = 1, .cpu_skill = 3, .mode = RM_TRIAL };
  for (int i = 0; i < MAXV; i++) rs.vehicle[i] = i * 2 % NVEH, rs.colour[i] = i;
  rs.ghost = ui_trial_ghost(dm);
  ui_set_auto_runs(argc > 2 ? atoi(argv[2]) : 0);
  ui_enter_race(&rs);
  if (r) cw_reply_printf(r, "{\"trial\":%d}", dm);
}

/* cup <cup 0..1> [humans] [laps] [races]: a cup now, clicking through its own results and standings (use with `bot 1`) */
static void cmd_cup(int argc, const char **argv, cw_reply *r) {
  ui_debug_cup(argc > 1 ? atoi(argv[1]) : 0, argc > 2 ? atoi(argv[2]) : 1, argc > 3 ? atoi(argv[3]) : 0, argc > 4 ? atoi(argv[4]) : 0);
  if (r) cw_reply_printf(r, "{\"cup\":1}");
}

/* battle <arena 0..5> [humans] [secs] [karts] [mode]: an arena round now (secs 0: three minutes; karts 0: eight; mode 0 balloons,
 * 1 capture the flag, 2 king of the mountain) */
static void cmd_battle(int argc, const char **argv, cw_reply *r) {
  int a = argc > 1 ? CW_CLAMP(atoi(argv[1]), 0, NARENAS - 1) : 0;
  race_setup rs = { .map = a, .humans = argc > 2 ? CW_CLAMP(atoi(argv[2]), 0, MAXV) : 0, .laps = 1, .cpu_skill = 3, .items = true, .mode = RM_BATTLE,
                    .battle_secs = argc > 3 ? atoi(argv[3]) : 0, .karts = argc > 4 ? atoi(argv[4]) : 0,
                    .arena_mode = argc > 5 ? CW_CLAMP(atoi(argv[5]), 0, AM_KINDS - 1) : AM_BALLOON };
  for (int i = 0; i < MAXV; i++) rs.vehicle[i] = i * 2 % NVEH, rs.colour[i] = i;
  ui_enter_race(&rs);
  if (r) cw_reply_printf(r, "{\"battle\":%d}", a);
}

/* a fixed camera for stills of any part of a map, where there is no environment (a cart on romdev) */
static void cmd_eye(int argc, const char **argv, cw_reply *r) {
  if (argc >= 7) {
    G.eye_at[0] = (t3_vec3){ (float)atof(argv[1]), (float)atof(argv[2]), (float)atof(argv[3]) };
    G.eye_at[1] = (t3_vec3){ (float)atof(argv[4]), (float)atof(argv[5]), (float)atof(argv[6]) };
    G.dev_eye = 1;
  } else G.dev_eye = 0;
  if (r) cw_reply_printf(r, "{\"eye\":%d}", G.dev_eye);
}

/* put <s> [speed] [lat] [kart]: a kart on the road there, moving (what RACER_TEST_AT does natively, for hosts with no environment) */
static int jc_cut; /* frames the jump camera's records leave out after `put` moved a kart (the view cuts to it) */
static void cmd_put(int argc, const char **argv, cw_reply *r) {
  bool ok = argc > 1 && G.have_track && !G.S.battle;
  int k = argc > 4 ? atoi(argv[4]) & 7 : 0;
  if (ok) sim_put(&G.S, k, (float)atof(argv[1]), argc > 3 ? (float)atof(argv[3]) : 0, argc > 2 ? (float)atof(argv[2]) : 30);
  /* a kart moved by hand: a view on it cuts there, as at a respawn, instead of swinging across the map */
  if (ok)
    for (int v = 0; v < G.nviews; v++)
      if (game_view_kart(v) == k) G.rig[v].live = false, G.rig[v].snap = true, jc_cut = 3;
  if (r) cw_reply_printf(r, "{\"put\":%d}", ok ? 1 : 0);
}

static void cmd_bot(int argc, const char **argv, cw_reply *r) {
  G.bot = argc > 1 ? CW_CLAMP(atoi(argv[1]), 0, 2) : 1;
  if (r) cw_reply_printf(r, "{\"bot\":%d}", G.bot);
}

static void update(void *u, double dt) {
  (void)u;
  (void)dt;
  /* one step a race: the scenery is built for the level at its load (game_planned_views), so a step shows only in the
   * next race, and measuring on would walk High to Low on the same heavy scenery. And only three seconds past the green:
   * the load's tail and the countdown (a Vega 8: 66 ms a frame of first uploads) say nothing about the race */
  cw_quality_auto_measure(G.have_track && ui_race_runs() && cw_quality_get() == G.race_quality && G.S.phase == PH_RACE && G.S.race_ticks > 180);
}

/* ── the chase camera over the jumps (debug: jcam.*, tests/racer-jump-camera.mjs) ───────────────────────────────────
 * Every drawn frame from a jump's take-off to 45 frames after the landing, view 0's kart as drawn against view 0's
 * camera as drawn: where it sits on the screen (x and y from -1 to 1, the middle 0), how far it is from the eye, and the
 * eye's change of velocity from one frame to the next (a cut or a shake is a spike there). One record a jump. */
#define JC_MAX 16
static struct {
  int32_t n, ndone;
  int32_t s[JC_MAX], frames[JC_MAX], air[JC_MAX], held[JC_MAX], fell[JC_MAX], speed[JC_MAX];
  int32_t ndc[JC_MAX * 4];  /* x min, x max, y min, y max, x1000 */
  int32_t dist[JC_MAX * 2]; /* eye to kart, min and max, mm */
  int32_t acc[JC_MAX];      /* the eye's largest change of velocity in a frame, mm per frame per frame */
  int32_t acc_at[JC_MAX];   /* the frame of the record it came at */
  int32_t kacc[JC_MAX];     /* the drawn kart's own change of velocity at that frame, mm per frame per frame */
  int32_t lift[JC_MAX];     /* the most the eye was lifted in a tick to stay over the road, mm */
  int32_t acc_road;         /* the same over chase frames out of any jump (the road's own bumps), for scale */
  int32_t fall_held;        /* frames out of any jump the camera was held for a fall (off the side, below the road) */
  int32_t gaps, gap_s0[24], gap_s1[24]; /* the map's jumps, metres along the road from the take-off to the landing */
  bool active, have1, have2;
  int after;
  t3_vec3 e1, e2, k1, k2;
} JC;

static void jcam_reset(void) {
  int32_t g = JC.gaps, s0[24], s1[24];
  memcpy(s0, JC.gap_s0, sizeof s0), memcpy(s1, JC.gap_s1, sizeof s1);
  memset(&JC, 0, sizeof JC);
  JC.gaps = g, memcpy(JC.gap_s0, s0, sizeof s0), memcpy(JC.gap_s1, s1, sizeof s1);
}

static void jcam_frame(cw_vec2 cs) {
  if (!G.have_track || G.S.battle || G.nviews < 1 || G.cam_mode != 0 || !cw_node_valid(G.rig[0].cam)) { JC.have1 = JC.have2 = false; return; }
  if (jc_cut > 0) { /* put moved the kart: no record across the cut */
    jc_cut--;
    JC.have1 = JC.have2 = false;
    if (JC.active) JC.active = false, JC.ndone = JC.n;
    return;
  }
  const track *t = G.S.track;
  JC.gaps = t->ngaps < 24 ? t->ngaps : 24;
  for (int g = 0; g < JC.gaps; g++) JC.gap_s0[g] = (int32_t)t->s[t->gap_from[g]].s, JC.gap_s1[g] = (int32_t)t->s[t->gap_to[g]].s;
  int me = game_view_kart(0);
  const kart *k = &G.S.k[me];
  t3_object *ko = cw_node3d_object(kartgfx_node(me));
  if (!ko) return;
  const t3_mat4 *m = cw_node3d_global_transform(G.rig[0].cam);
  t3_object *co = cw_node3d_object(G.rig[0].cam);
  if (!co) return;
  t3_vec3 eye = co->position, rx = { m->e[0], m->e[1], m->e[2] }, uy = { m->e[4], m->e[5], m->e[6] }, bz = { m->e[8], m->e[9], m->e[10] };
  t3_vec3 d = v3sub(ko->position, eye);
  float depth = -v3dot(d, v3norm(bz));
  cw_value fov = { 0 };
  if (!cw_node_get_prop(G.rig[0].cam, "fov", &fov)) fov.f = 64;
  float ty = tanf((float)fov.f * 0.5f * 0.0174533f), asp = cs.y > 0 ? cs.x / cs.y : 16.0f / 9.0f;
  float nx = depth > 0.1f ? v3dot(d, v3norm(rx)) / depth / (ty * asp) : 9.0f, ny = depth > 0.1f ? v3dot(d, v3norm(uy)) / depth / ty : 9.0f;
  float acc = 0;
  bool chase = G.rig[0].chase && k->respawn_ticks <= 0;
  float kacc = 0;
  if (JC.have1 && JC.have2 && chase) acc = v3len(v3add(v3sub(eye, v3mul(JC.e1, 2)), JC.e2));
  if (JC.have1 && JC.have2 && chase) kacc = v3len(v3add(v3sub(ko->position, v3mul(JC.k1, 2)), JC.k2));
  JC.k2 = JC.k1, JC.k1 = ko->position;
  JC.e2 = JC.e1, JC.e1 = eye, JC.have2 = JC.have1, JC.have1 = chase;
  bool gap = in_jump(t, k->loc.i) && !k->grounded;
  if (gap && !JC.active && JC.n < JC_MAX) {
    int j = JC.n++;
    JC.active = true, JC.after = 0;
    JC.s[j] = (int32_t)k->loc.ms, JC.speed[j] = (int32_t)v3len(k->v);
    JC.ndc[j * 4] = JC.ndc[j * 4 + 2] = 99999, JC.ndc[j * 4 + 1] = JC.ndc[j * 4 + 3] = -99999;
    JC.dist[j * 2] = 999999, JC.dist[j * 2 + 1] = 0;
  }
  if (!JC.active) {
    if (G.rig[0].falling) JC.fall_held++;
    if (chase && (int32_t)(acc * 1000) > JC.acc_road) JC.acc_road = (int32_t)(acc * 1000);
    return;
  }
  int j = JC.n - 1;
  JC.frames[j]++;
  if (k->air_ticks > JC.air[j]) JC.air[j] = k->air_ticks;
  if (G.rig[0].falling) JC.held[j]++;
  if (k->respawn_ticks > 0) JC.fell[j] = 1;
  int32_t ix = (int32_t)(CW_CLAMP(nx, -9.0f, 9.0f) * 1000), iy = (int32_t)(CW_CLAMP(ny, -9.0f, 9.0f) * 1000), dm = (int32_t)(v3len(d) * 1000);
  if (ix < JC.ndc[j * 4]) JC.ndc[j * 4] = ix;
  if (ix > JC.ndc[j * 4 + 1]) JC.ndc[j * 4 + 1] = ix;
  if (iy < JC.ndc[j * 4 + 2]) JC.ndc[j * 4 + 2] = iy;
  if (iy > JC.ndc[j * 4 + 3]) JC.ndc[j * 4 + 3] = iy;
  if (dm < JC.dist[j * 2]) JC.dist[j * 2] = dm;
  if (dm > JC.dist[j * 2 + 1]) JC.dist[j * 2 + 1] = dm;
  if ((int32_t)(acc * 1000) > JC.acc[j]) JC.acc[j] = (int32_t)(acc * 1000), JC.acc_at[j] = JC.frames[j], JC.kacc[j] = (int32_t)(kacc * 1000);
  if ((int32_t)(G.rig[0].lift * 1000) > JC.lift[j]) JC.lift[j] = (int32_t)(G.rig[0].lift * 1000);
  /* the record ends 45 frames after the wheels are back down (or at a respawn) */
  if (gap || !k->grounded) JC.after = 0;
  else JC.after++;
  if (JC.after > 45 || JC.fell[j]) JC.active = false, JC.ndone = JC.n;
}

static void cmd_jcam(int argc, const char **argv, cw_reply *r) {
  if (argc > 1 && !strcmp(argv[1], "reset")) jcam_reset();
  if (r) cw_reply_printf(r, "{\"n\":%d,\"done\":%d,\"active\":%d,\"gaps\":%d}", JC.n, JC.ndone, JC.active ? 1 : 0, JC.gaps);
}

/* motion blur under a boost (PostProcess motion_blur: High and up by the engine, off with the player's reduced motion):
 * the shutter opens over a few frames as view 0's kart boosts and closes after it, so a boost smears the roadside and
 * the rest of the race stays sharp. Solo races only: the post chain is shared by split screen's views. */
int racer_blur = 1;
static float blur_k;           /* the shutter, eased */
static int32_t blur_milli;     /* cam.blur: the shutter set this frame, x1000 (0: the pass off) */
static cw_node blur_scene, blur_post;
static void blur_frame(void) {
  float want = 0;
  int kid = G.have_track && G.nviews == 1 ? G.view_kart[0] : -1;
  if (racer_blur && kid >= 0 && kid < MAXK && ui_race_runs()) {
    const kart *k = &G.S.k[kid];
    if (k->boost_ticks > 0) want = 0.3f + 0.2f * CW_CLAMP(k->boost_k - 1, 0, 1);
  }
  blur_k += (want - blur_k) * (want > blur_k ? 0.15f : 0.06f);
  if (want == 0 && blur_k < 0.02f) blur_k = 0;
  if (blur_scene.id != G.scene.id) {
    blur_scene = G.scene;
    blur_post = cw_node_valid(G.scene) ? find_type(G.scene, "PostProcess") : (cw_node){ 0 };
    blur_milli = 0;
  }
  int32_t milli = (int32_t)(blur_k * 1000 + 0.5f);
  if (milli == blur_milli || !cw_node_valid(blur_post)) return;
  cw_node_set(blur_post, "motion_blur", cw_val_bool(milli > 0));
  if (milli > 0) cw_node_set(blur_post, "motion_blur_shutter", cw_val_float(blur_k));
  blur_milli = milli;
}

static void render(void *u, double alpha) {
  (void)u;
  audio_frame();
  blur_frame();
  /* dev aid: RACER_JITLOG=1 logs, each frame, the distance from view 0's camera to its kart as last drawn (both blended
   * between ticks): steady at a render rate off the tick rate (CW_FRAME_HZ=144) when the two are drawn alike */
  if (getenv("RACER_JITLOG") && G.have_track && cw_node_valid(G.rig[0].cam)) {
    t3_object *ko = cw_node3d_object(kartgfx_node(game_view_kart(0))), *co = cw_node3d_object(G.rig[0].cam);
    if (ko && co) cw_info("jit %d %.4f %.3f", G.S.tick, v3len(v3sub(ko->position, co->position)), alpha);
  }
  if (G.have_track) {
    {
      t3_vec3 eyes[CW_MAX_VIEWS];
      for (int v = 0; v < G.nviews; v++) eyes[v] = cw_node_valid(G.rig[v].cam) ? cw_node3d_global_position(G.rig[v].cam) : G.rig[v].cam_eye;
      world_set_eyes(eyes, G.nviews);
    }
    world_frame(alpha);
    balloons_frame(&G.S, (float)alpha);
    modes_gfx_frame(&G.S, (float)alpha);
    {
      cw_render3d_stats rs;
      cw_render3d_get_stats(cw_scene_app_tree(), &rs);
      G.draws = rs.draw_calls, G.tris = rs.triangles;
    }
    fx_frame(&G.S, (float)alpha);
  }
  cw_r2d_begin(&(cw_r2d_pass_desc){ .clear = false });
  cw_vec2 cs = cw_r2d_canvas_size();
  jcam_frame(cs);
  if (!getenv("RACER_STUDIO") && !G.dev_eye) ui_render(cs.x, cs.y); /* models agent: the studio view has no HUD over the kart */
  {
    /* the menus' real karts (kartgfx.c's showroom) hang under view 0's camera, the one view the menus draw over; what
     * ui_render asked for above is placed for the next frame */
    cw_node cam = G.have_track && G.nviews == 1 ? G.rig[0].cam : (cw_node){ 0 };
    cw_value fov = { 0 };
    if (!cw_node_valid(cam) || !cw_node_get_prop(cam, "fov", &fov)) fov.f = 64;
    showroom_frame(cam, (float)fov.f, cs.y > 0 ? cs.x / cs.y : 16.0f / 9.0f);
  }
  cw_quality_menu_draw(&(cw_quality_menu_style){ .font = ui_menu_font() /* ui agent */, .accent = (cw_color){ 1.0f, 0.80f, 0.15f, 1 } });
  cw_r2d_end();
}

/* what Auto chose, in the log: a host with no debug channel (a libretro core) still shows it */
static void quality_changed(cw_quality q, void *user) {
  (void)q, (void)user;
  if (G.have_track) ui_save_settings(); /* (a race: the save has loaded, and Auto's step was made there) */
  static const char *const NM[CW_QUALITY_COUNT] = { "Very Low", "Low", "Medium", "High", "Ultra" };
  cw_info("racer: graphics %s (%s), now %s, %s", cw_quality_label(), cw_quality_is_auto() ? "auto" : "chosen", NM[cw_quality_get()], cw_render_res_label());
}

static void init(void *u) {
  (void)u;
  cw_quality_full_resolution(true); /* the racer draws at the output's size: Auto gives up detail, never pixels */
  cw_quality_on_change(quality_changed, NULL);
  cw_quality_restore(0);
  if (getenv("RACER_LOW")) cw_quality_set(CW_QUALITY_LOW, false); /* dev aid: what Low costs in a test run */
  cw_quality_auto(true, 17.5f); /* a steady 60: the default budget, 19 ms, sat happily at 53 fps on a Vega 8 */
  if (!cw_input_load_bindings_asset("input.cfg")) cw_warn("racer: input.cfg had errors (see above)");
  cw_input_commit_defaults();
  G.a_fwd = cw_action_find("thr_fwd");
  G.a_back = cw_action_find("thr_back");
  G.a_left = cw_action_find("steer_l");
  G.a_right = cw_action_find("steer_r");
  G.a_pup = cw_action_find("pitch_up");
  G.a_pdn = cw_action_find("pitch_dn");
  G.a_drift = cw_action_find("drift");
  G.a_item = cw_action_find("item");
  G.a_trick = cw_action_find("trick");
  G.a_look = cw_action_find("look");
  G.a_reset = cw_action_find("reset");
  cw_debug_i32("ticks", &G.ticks);
  cw_debug_i32("cam.blur", &blur_milli);
  cw_debug_i32("race.phase", &G.phase);
  cw_debug_i32("race.ticks", &G.S.race_ticks); /* ticks since the lights went out */
  cw_debug_field("karts.boxes", G.boxes, CW_DBG_I32, MAXK); /* item boxes taken */
  cw_debug_i32("race.loaded", &G.loaded);
  cw_debug_i32("views", &G.views);
  cw_debug_field("karts.place", G.place, CW_DBG_I32, MAXK);
  cw_debug_field("karts.lap", G.lap, CW_DBG_I32, MAXK);
  cw_debug_field("karts.prog", G.prog, CW_DBG_I32, MAXK);
  cw_debug_field("karts.falls", G.falls, CW_DBG_I32, MAXK);
  cw_debug_field("karts.cuts", G.cuts, CW_DBG_I32, MAXK); /* shortcuts taken (branches driven to their end) */
  cw_debug_field("karts.speed", G.speed, CW_DBG_I32, MAXK);
  cw_debug_field("karts.tricks", G.tricks, CW_DBG_I32, MAXK);
  cw_debug_field("render.draws", &G.draws, CW_DBG_I32, 1);
  cw_debug_field("render.tris", &G.tris, CW_DBG_I32, 1);
  cw_debug_f32_array("cam.eye", (float *)&G.rig[0].cam_eye, 3);
  cw_debug_f32_array("cam.at", (float *)&G.rig[0].cam_at, 3);
  cw_debug_field("karts.hits", G.hits, CW_DBG_I32, MAXK);
  cw_debug_field("karts.lat", G.lat, CW_DBG_I32, MAXK); /* metres x10 to the right of the centre line */
  cw_debug_field("karts.y", G.ypos, CW_DBG_I32, MAXK); /* height, metres x10 */
  cw_debug_field("karts.upy", G.upy, CW_DBG_I32, MAXK); /* how much of the kart's up points at the sky x100: 0 on a wall, -100 upside down */
  cw_debug_field("karts.top_speed", G.spd_max, CW_DBG_I32, MAXK);
  cw_debug_field("karts.finished", G.finished, CW_DBG_I32, MAXK);
  cw_debug_field("karts.best_lap", G.best_lap, CW_DBG_I32, MAXK);
  cw_debug_field("karts.finish_tick", G.finish_tick, CW_DBG_I32, MAXK);
  cw_debug_u32("sim.hash", &G.hash);
  cw_debug_field("tex.used", tex_used, CW_DBG_I32, 2);
  cw_debug_command("race", "race <map -1..7> [humans] [laps] [class] [assists] [ride 0..5]: start a race now (ride: the first player's vehicle)", cmd_race);
  cw_debug_command("loadrace", "loadrace <map -1..7> [arena]: that race (or arena round) loaded under the loading screen as the menus load one, no humans", cmd_loadrace);
  cw_debug_command("trial", "trial <map 0..7> [runs]: start a time trial now (the bot drives <runs> runs when it is on)", cmd_trial);
  cw_debug_command("cup", "cup <0..1> [humans] [laps] [races]: a cup now, clicking through its own results (with `bot 1`)", cmd_cup);
  cw_debug_command("eye", "eye <x y z tx ty tz>: hold view 0's camera there looking at the target, no HUD (no arguments: back to the chase)", cmd_eye);
  cw_debug_i32("jcam.n", &JC.n); /* jumps recorded since `jcam reset` (the chase camera over each: see jcam_frame) */
  cw_debug_i32("jcam.done", &JC.ndone);
  cw_debug_field("jcam.s", JC.s, CW_DBG_I32, JC_MAX);
  cw_debug_field("jcam.frames", JC.frames, CW_DBG_I32, JC_MAX);
  cw_debug_field("jcam.air", JC.air, CW_DBG_I32, JC_MAX);
  cw_debug_field("jcam.held", JC.held, CW_DBG_I32, JC_MAX);
  cw_debug_field("jcam.fell", JC.fell, CW_DBG_I32, JC_MAX);
  cw_debug_field("jcam.speed", JC.speed, CW_DBG_I32, JC_MAX);
  cw_debug_field("jcam.ndc", JC.ndc, CW_DBG_I32, JC_MAX * 4);
  cw_debug_field("jcam.dist", JC.dist, CW_DBG_I32, JC_MAX * 2);
  cw_debug_field("jcam.acc", JC.acc, CW_DBG_I32, JC_MAX);
  cw_debug_i32("jcam.acc_road", &JC.acc_road);
  cw_debug_field("jcam.acc_at", JC.acc_at, CW_DBG_I32, JC_MAX);
  cw_debug_field("jcam.kacc", JC.kacc, CW_DBG_I32, JC_MAX);
  cw_debug_field("jcam.lift", JC.lift, CW_DBG_I32, JC_MAX);
  cw_debug_i32("jcam.fall_held", &JC.fall_held);
  cw_debug_i32("jumps.n", &JC.gaps);
  cw_debug_field("jumps.s0", JC.gap_s0, CW_DBG_I32, 24);
  cw_debug_field("jumps.s1", JC.gap_s1, CW_DBG_I32, 24);
  cw_debug_command("jcam", "jcam [reset]: the chase camera over the jumps (jcam.* fields); reset starts the records over", cmd_jcam);
  cw_debug_command("put", "put <s> [speed] [lat] [kart]: a kart on the road at s metres, moving", cmd_put);
  cw_debug_command("bot", "bot <0|1|2>: the human karts driven by the CPU driver (2: keyboard-style steering)", cmd_bot);
  cw_debug_command("battle", "battle <arena 0..5> [humans] [secs] [karts] [mode 0 balloons|1 flag|2 hill|3 assault]: an arena round now (secs 0: three minutes)", cmd_battle);
  cw_debug_i32("battle.mode", &G.amode);
  cw_debug_field("ctf.score", G.team_score, CW_DBG_I32, 2);
  cw_debug_field("ctf.flag", G.flag_state, CW_DBG_I32, 2);
  cw_debug_i32("hill.holder", &G.hill_holder);
  cw_debug_i32("hill.spot", &G.hill_spot);
  cw_debug_field("assault", G.assault, CW_DBG_I32, 7);
  cw_debug_field("karts.team", G.team, CW_DBG_I32, MAXK);
  cw_debug_field("karts.caps", G.caps, CW_DBG_I32, MAXK);
  cw_debug_field("karts.hill", G.hill, CW_DBG_I32, MAXK);
  cw_debug_field("karts.balloons", G.balloons, CW_DBG_I32, MAXK);
  cw_debug_field("karts.points", G.points, CW_DBG_I32, MAXK);
  cw_debug_field("karts.out", G.out, CW_DBG_I32, MAXK);
  cw_debug_i32("battle.left", &G.battle_left);
  cw_debug_i32("battle.end", &G.battle_end);
  cw_debug_i32("battle.alive", &G.battle_alive);
  cw_debug_field("ghost.rec_n", &G.ghost_rec_n, CW_DBG_I32, 1);
  cw_debug_u32("ghost.rec_hash", &G.ghost_rec_hash);
  cw_debug_u32("ghost.play_hash", &G.ghost_play_hash);
  if (getenv("RACER_BOT")) G.bot = !strcmp(getenv("RACER_BOT"), "keys") ? 2 : 1;
#ifdef RACER_AUTOPILOT
  G.auto_all = true;
#endif
  if (getenv("RACER_AUTO")) G.auto_all = true;
  kartgfx_debug_init();
  floatcheck_debug_init();
  audio_init();
  ui_init();
}

static void shutdown(void *u) {
  (void)u;
  unload();
  audio_shutdown();
  ui_shutdown();
}

cw_app_desc cw_main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  cw_scene_register_builtin_types();
  static cw_app_desc base = { .title = GAME_TITLE, .width = 960, .height = 540, .debug = true, .init = init, .warmup = warmup, .fixed_update = fixed,
                              .update = update, .render = render, .shutdown = shutdown, .touch_pointer = true, .max_substeps = 3, .reversed_depth = true };
  /* ui agent: the save data and RACER_RES (pure getters from ui.c) */
  base.save = ui_save_ptr();
  base.save_size = ui_save_size();
  int rw, rh;
  if (ui_dev_resolution(&rw, &rh)) base.width = rw, base.height = rh;
  return cw_scene_app(NULL, &base);
}
