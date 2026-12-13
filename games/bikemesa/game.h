/* BikeMesa: shared state between the simulation (bike.c), the tracks (track.c),
 * the look (view.c, models.c, textures.c) and the app (main.c). Everything
 * that feeds the simulation advances only in fixed_update, from the tick
 * action snapshot (cartwheel/input.h), cartwheel/math.h, Box2D and (a
 * crash) Box3D. */
#ifndef BIKEMESA_GAME_H
#define BIKEMESA_GAME_H

#include "cartwheel/audio.h"
#include "cartwheel/input.h"
#include "cartwheel/physics2d.h"
#include "cartwheel/physics3d.h"
#include "cartwheel/render3d.h"
#include "cartwheel/scene_file.h"

/* the display name lives here only: naming is not settled */
#define GAME_TITLE "BikeMesa"

#define TICK_HZ 60
#define BIKEMESA_TRACKS_MAX 19
#define MAX_POPUPS 16
#define TRACK_HALF_W 2.0f   /* the riding surface spans z -W..W */
/* four lanes across it: lane 0 at the back (-z),
 * lane 3 at the front, nearest the camera */
#define LANES 4
#define LANE_W 0.9f
static inline float lane_z(float lane) { return (lane - (LANES - 1) * 0.5f) * LANE_W; }

typedef enum {
  GS_TITLE,  /* title over a scenic ride-by */
  GS_SELECT, /* track select */
  GS_COUNT,  /* 3-2-1 on the start line */
  GS_RIDE,   /* riding */
  GS_CRASH,  /* the rider tumbling; respawn at the checkpoint after */
  GS_FINISH, /* crossed the line: the result panel */
  GS_REPLAY, /* a wipeout replayed in slow motion (the sim waits) */
  GS_CHARACTER, /* the players pick a rider and a bike each over a rotating preview; pads join here */
} game_state;

typedef enum {
  SFX_PEDAL, SFX_LAND, SFX_CRASH, SFX_THUD, SFX_CHECK, SFX_FINISH, SFX_TRICK, SFX_SELECT, SFX_LOCKED, SFX_COUNTDOWN,
  SFX_GO, SFX_BOOST, SFX_WHOOSH, SFX_STAR, SFX_SLOWCRASH, SFX_BALL, SFX_BLOCK, SFX_CHICKEN, SFX_COUNT
} sfx_id;

/* tracks.inc (tools/make-tracks.mjs) */
typedef struct track_piece { const float *pts; int count; } track_piece;
typedef struct track_desc {
  const char *name, *theme;
  bool ready;                     /* tuned: shown on the select screen (others only with BIKEMESA_ALL_TRACKS) */
  const char *scene;
  int par;                        /* seconds for the gold medal */
  const track_piece *pieces;
  int piece_count;
  const float *checks;            /* x, y pairs */
  int check_count;
  const float *boosts;            /* x0, x1 pairs */
  int boost_count;
  const float *kickers;           /* x0, x1, h triples: built ramps (planks) */
  int kicker_count;
  float finish_x, finish_y, min_y, max_y, length;
  const float *bridges;           /* x0, y0, x1, y1: plank bridges that fall behind you */
  int bridge_count;
  const float *ice;               /* x0, x1: icy patches */
  int ice_count;
  float gravity, grip, drag;      /* m/s^2 (10 on Earth), tyre grip and air drag factors */
  const char *music;              /* audio/<music>.ogg */
  const float *movers;            /* kind, x, y, len: moving set pieces (MOVER_*) */
  int mover_count;
  const float *highs;             /* x0, x1, y0, y1: the high routes' plank decks, sloping from y0 to y1 */
  int high_count;
  const float *loops;             /* x, y, r: vertical loops (the bottom at x, y; ridden clockwise as seen) */
  int loop_count;
  const float *pinches;           /* x0, x1, lo, hi: only lanes lo..hi open from x0 to x1 */
  int pinch_count;
  const float *ramps;             /* x0, up, h, top, down, lo, hi: a ramp on lanes lo..hi only */
  int ramp_count;
  const float *corkscrews;        /* x0, x1, ground_y, radius, direction */
  int corkscrew_count;
} track_desc;
/* World-space riding pose on an axial corkscrew. Returns zero outside it. */
static inline bool track_corkscrew_pose(const track_desc *t, float x, float y, float z,
                                         t3_vec3 *at, float *roll) {
  if (!t) return false;
  for (int i = 0; i < t->corkscrew_count; i++) {
    const float *c = t->corkscrews + i * 5;
    if (x < c[0] || x > c[1]) continue;
    float u = (x - c[0]) / (c[1] - c[0]);
    u = u * u * (3.0f - 2.0f * u);
    float a = c[4] * 6.283185307f * u, sn = sinf(a), cs = cosf(a);
    if (at) *at = (t3_vec3){ x, c[2] + c[3] * (1 - cs) + (y - c[2]) * cs - z * sn,
                            c[3] * sn + (y - c[2]) * sn + z * cs };
    if (roll) *roll = a;
    return true;
  }
  return false;
}
/* the height of track t's ramps in lane `lane` above the ground at x (0: none there) */
float track_ramp_h(const track_desc *t, float x, int lane);
/* where the track narrows: lanes lo..hi open over [x0, x1); with a wall, the
 * closed lanes end at x0 in a barrier (a rider still in one crashes). The
 * explicit pinches, and each loop's: its run-in on the back lanes (0, 1),
 * its run-out on the front ones (2, 3) */
typedef struct narrow { float x0, x1; int lo, hi; bool wall; } narrow;
#define MAX_NARROWS 12
#define NARROW_TAPER 24.0f /* m: the lines and cones close in over this before a narrow (fair warning) */
#define WIDEN_TAPER 10.0f  /* and open out over this after */
int track_narrows(const track_desc *t, narrow *out);
bool track_lane_open(const track_desc *t, float x, int lane);
extern int TRACK_COUNT;
const track_desc *track_get(int i);

/* a floating trick / bonus label (render only) */
typedef struct popup {
  char text[40];
  int points, age;
  float x, y;
} popup;

/* save data in cw_app_desc.save */
typedef struct save_track {
  int32_t best_ticks;  /* 0 = never finished */
  int32_t best_score;
  uint8_t medal;       /* 0 none, 1 bronze, 2 silver, 3 gold */
  uint8_t cleared, shown, stars; /* stars: 1 finished, 2 and 3 for trick scores (STAR2, STAR3) */
} save_track;
/* the "progress" slot of the save store (cartwheel/save.h): a field added at the END loads as 0 from an older save */
typedef struct save_data {
  save_track tr[BIKEMESA_TRACKS_MAX];
  uint32_t quality; /* independent of track scores */
  uint8_t text_size, text_bg, pad[2]; /* version 12: cw_text_scale_saved() (0 = none chosen), cw_text_backdrop_get() */
} save_data;

/* bike.c: the bicycle and its rider in a Box2D world (a crash: in crash.c's Box3D world) */
typedef struct bike_input {
  float pedal, brake, lean; /* 0..1, 0..1, -1 back .. +1 forward */
  bool hold;                /* feet down: the wheels locked (the start line) */
  bool hop;                 /* the hop button went down this tick */
  uint8_t pose;             /* POSE_*: the pose held (the trick system's) */
} bike_input;
enum { POSE_NONE, POSE_NO_HANDS, POSE_NO_FEET, POSE_SUPERMAN };

typedef struct bike_state {
  /* pose for the renderer: bodies' interpolated transforms come from bike_pose */
  bool alive;                /* false while the rider is down */
  bool grounded_rear, grounded_front;
  int air_ticks, wheelie_ticks;
  float air_rot;             /* summed frame rotation while airborne (rad) */
  float speed;               /* m/s along the frame */
  float crank;               /* pedal crank angle (rad) */
  float lean_shown;          /* the rider's lean, eased (render) */
  float x, y, angle;         /* frame, last step */
  float vx, vy;
  int hops;
  int loops;                 /* loops ridden all the way round (this ride) */
} bike_state;

#define ALIEN_PARTS 8
/* Torso, head, paired upper/forearms and feet, in frame coordinates. */
static const t3_vec3 ALIEN_HOME[ALIEN_PARTS] = {
  {.76f,.785f,0}, {.795f,.995f,0},
  {.753f,.848f,.133f}, {.802f,.750f,.154f},
  {.753f,.848f,-.133f}, {.802f,.750f,-.154f},
  {.795f,.603f,.070f}, {.795f,.603f,-.070f}
};
typedef struct bike_pose {
  cw_xform2 frame, rear, front;
  float crank, lean, steering, ankle[2];
  float drive; /* signed pedal load for upper body counterbalance */
  float z;                   /* riding: the lane's depth the rider is drawn at (main.c fills it in) */
  cw_xform2 limb[10];        /* RAG_*: the riding pose, in the frame's plane */
  cw_xform2 cap;             /* the cap on the head */
  /* a crash: the rider, the bike and the cap tumbling in the 3D world (world
   * space, z included); the 2D fields above are not used */
  bool ragdoll, hands_free, feet_free, alien_gone;
  cw_xform3 alien[ALIEN_PARTS];
  cw_xform3 limb3[10], frame3, rear3, front3, cap3;
} bike_pose;
enum { RAG_TORSO, RAG_HEAD, RAG_UARM_L, RAG_FARM_L, RAG_UARM_R, RAG_FARM_R, RAG_THIGH_L, RAG_SHIN_L, RAG_THIGH_R, RAG_SHIN_R, RAG_COUNT };

#define MAX_RIDERS 4
enum { BIKE_FOLDING, BIKE_CRUISER, BIKE_EBIKE, BIKE_DJ, BIKE_PENNY, BIKE_BMX, BIKE_BIGWHEEL, BIKE_MODEL_COUNT };
#define BIKE_COLOR_COUNT 8
static const float BIKE_PAINT[BIKE_COLOR_COUNT][3] = {
  {.05f,.34f,.16f},{.72f,.035f,.035f},{.055f,.19f,.68f},{.95f,.67f,.035f},
  {.95f,.24f,.025f},{.38f,.12f,.63f},{.025f,.025f,.03f},{.88f,.9f,.88f}
};
void models_person_only(int idx,bool person);
/* Paint defaults belong to the frame, independently of the rider. */
static inline int bike_default_color(int model) {
  switch (model) {
  case BIKE_CRUISER: case BIKE_DJ: case BIKE_BIGWHEEL: return 1; /* red */
  case BIKE_EBIKE: return 7; /* white */
  case BIKE_BMX: return 2; /* blue */
  case BIKE_PENNY: return 6; /* black */
  default: return 0; /* Brompton green */
  }
}
/* A 60-inch ordinary needs a longer inseam to clear the tire at the saddle. */
static inline float bike_leg_length(int model) { return model == BIKE_PENNY ? .50f : .44f; }
typedef struct bike_fit {
  float wheel_r, front_r; /* front_r == 0 uses rear radius */
  cw_vec2 rear_axle, front_axle, hip, shoulder, head, bars, saddle;
} bike_fit;
/* Frame-local contact and rider points are shared by physics and drawing. */
static inline bike_fit bike_fit_for(int model) {
  switch (model) {
  case BIKE_BIGWHEEL: return (bike_fit){ .wheel_r=.1524f,.front_r=.3302f,
    .rear_axle={-.94f,-.1778f},.front_axle={0,0},
    .hip={-.65f,.11f},.shoulder={-.70f,.63f},.head={-.64f,.88f},
    .bars={-.20f,.65f},.saddle={-.70f,.035f} };
  case BIKE_BMX: return (bike_fit){ .wheel_r=.254f,
    .rear_axle={-.50f,-.08f}, .front_axle={.57f,-.08f},
    .hip={-.19f,.76f}, .shoulder={.12f,1.24f}, .head={.22f,1.49f},
    .bars={.38f,.955f}, .saddle={-.22f,.68f} };
  case BIKE_PENNY: return (bike_fit){ .wheel_r=.2032f, .front_r=.762f,
    .rear_axle={-1.10f,-.5588f}, .front_axle={0,0},
    .hip={-.18f,.90f}, .shoulder={.04f,1.37f}, .head={.14f,1.62f},
    .bars={.18f,.98f}, .saddle={-.20f,.825f} };
  case BIKE_DJ: return (bike_fit){ .wheel_r=.3302f, .front_r=.254f,
    .rear_axle={-.64f,-.14f}, .front_axle={1.12f,-.2162f},
    .hip={-.20f,.84f}, .shoulder={.06f,1.34f}, .head={.16f,1.59f},
    .bars={.56f,.9638f}, .saddle={-.25f,.75f} };
  case BIKE_CRUISER: return (bike_fit){ .wheel_r = 0.3302f, .rear_axle = {-.62f,-.14f}, .front_axle = {.70f,-.14f},
    .hip = {-.23f,.84f}, .shoulder = {-.07f,1.34f}, .head = {.03f,1.59f}, .bars = {.38f,1.08f}, .saddle = {-.27f,.75f} };
  case BIKE_EBIKE: return (bike_fit){ .wheel_r = 0.34925f, .rear_axle = {-.64f,-.17f}, .front_axle = {.72f,-.17f},
    .hip = {-.18f,.89f}, .shoulder = {.17f,1.37f}, .head = {.27f,1.62f}, .bars = {.61f,.99f}, .saddle = {-.24f,.80f} };
  default: return (bike_fit){ .wheel_r = .20f, .rear_axle = {-.46f,-.05f}, .front_axle = {.56f,-.05f},
    .hip = {-.12f,.84f}, .shoulder = {.20f,1.30f}, .head = {.32f,1.55f}, .bars = {.42f,1.0f}, .saddle = {-.20f,.76f} };
  }
}
void bike_world_create(const track_desc *t);
void bike_world_destroy(void);
/* several riders share one world (local multiplayer): set the count after
 * the world is made, then pick a rider before bike_spawn / bike_get / the
 * other per-rider calls; bike_step_all steps them all, in[i] being rider i's */
void bike_set_riders(int n);
int bike_riders(void);
int bike_bumps(void); /* contacts begun between two riders' bikes this world */
void bike_select(int i);
void bike_set_model(int model); /* selected rider; call before spawn */
void bike_set_lane(int lane); /* the selected rider's lane: riders in one lane bump, other lanes pass through */
int bike_lane(void);
void bike_step_all(const bike_input *in, const bool *boosting);
float bike_loop_shift(void); /* 0..1: how far across the selected rider is in a loop's sideways shift (two lanes) */
void bike_spawn(float x, float y, float v0); /* v0: a rolling start (m/s) */
void bike_step(const bike_input *in, bool boosting);
const bike_state *bike_get(void);
bool bike_rider_near(float x,float radius);
bool bike_crashed_this_tick(void);
bool bike_bailed_this_tick(void);                       /* the crash was landing in a pose */
void bike_landing_more(float *err, int pose_ticks[4]);  /* the last landing: frame vs slope, ticks in each pose */
void bike_air_poses(int pose_ticks[4]);                 /* this air so far: ticks in each pose */
int bike_landed_this_tick(float *rotation, int *air_ticks); /* 1 on a landing */
void bike_pose_get(float alpha, bike_pose *out);
void bike_set_z(float z); /* the selected rider's drawn depth this tick: a crash starts from it */
bool bike_crash_focus(t3_vec3 *at, t3_vec3 *vel); /* down: where the tumbling rider is (the camera frames it) */
float track_height_at(float x, bool *found);
uint32_t bike_hash(uint32_t h);
int bike_planks(float alpha, cw_xform2 *out, float *half_w, int cap);
enum { MOVER_NONE, MOVER_DRAWBRIDGE, MOVER_SEESAW, MOVER_WRECK, MOVER_LOGS, MOVER_TRAIN };
#define DEER_CROSSINGS 2
typedef struct deer_pose {
  t3_vec3 p;
  float roll, gait, wreck;
  bool visible;
} deer_pose;
/* Deterministic fantasy-forest crossings, shared by the ride and its view. */
int bike_deer_poses(float alpha, t3_vec3 out[DEER_CROSSINGS]);
void bike_deer_visual_poses(float alpha, deer_pose out[DEER_CROSSINGS]);
bool bike_deer_hit_this_tick(void);
void view_deer_poses(const deer_pose poses[DEER_CROSSINGS]);
/* a set piece's pose for drawing; a, b: its size, or the wrecking ball's
 * pivot, or the train's depth z and length */
typedef struct mover_pose { int kind; cw_xform2 x; float a, b; } mover_pose;
int bike_movers(float alpha, mover_pose *out, int cap);

/* models.c: the 3D bike and rider, driven by bike_pose */
/* a new attribute onto a geometry, which keeps the only reference */
static inline void set_attr(t3_geometry *g, t3_attr_slot slot, t3_attribute *a) {
  t3_geometry_set_attribute(g, slot, a);
  t3_release(a);
}
static inline void set_index(t3_geometry *g, t3_attribute *a) {
  t3_geometry_set_index(g, a);
  t3_release(a);
}
void models_build(cw_node parent);
void models_set_selection(int idx, int character, int bike, int color); /* rider idx's pick, before models_build_rider */
void models_turntable(int idx, float angle, float center_x);
void models_sync(const bike_pose *p);
void models_build_rider(cw_node parent, int idx); /* rider idx's bike and rider, in its colours */
void models_sync_rider(int idx, const bike_pose *p, float z);
void models_set_track(const track_desc *t);
void models_close(bool close); /* the riders in every triangle (the pick screen) or the play meshes; before models_views */
void models_views(int idx, uint32_t near); /* the near look in the views of near, the far one (one draw) in the others */
void models_refresh(int idx); /* rider idx's world matrices, after posing it again mid-frame */
void models_unbind(void); /* before the scene is freed */
void models_forget(void);
/* geometries placed by their matrices merged into one (positions, normals,
 * uvs, colours: the attributes in mask, geo_merge_mask's bits) */
bool geo_mergeable(const t3_geometry *g);
unsigned geo_merge_mask(const t3_geometry *g);
t3_geometry *geo_merge(const t3_geometry *const *gs, const t3_mat4 *const *mats, int n, unsigned mask);

/* crash.c: the 3D world a crash tumbles in, built once a track's scenery is:
 * static shapes from the same track data view.c draws (the ribbon and its
 * cliff faces, the ramps, the bank, the rocks, the ground, the decks, loops
 * and barriers); bike.c adds the rider, the bike and the moving pieces */
void crash_world_build(const track_desc *t);
void crash_world_destroy(void);
cw_world3d crash_world(void);
enum { L3_SCENE, L3_RIDER, L3_BIKE, L3_HAND, L3_TOY }; /* the crash world's layers */

/* view.c: the track ribbon and the scenery around it, per theme */
void view_build(cw_node parent, const track_desc *t, int track_index);
/* decode the next of what the track's scenery will need (its signs' images) for about budget_ms: true once all are ready */
bool view_prefetch_step(const track_desc *t, double budget_ms);
void view_prefetch_drop(void); /* drop what a build did not use */
int view_build_stage(cw_node parent, const track_desc *t, int track_index, int stage); /* one stage of view_build: 0 first, returns the next, -1 when built */
void view_tick(float rider_x, float rider_y, float speed, bool grounded);
void view_forget(void);
void view_density(float k); /* share of the grass tufts drawn, 0..1 (cw_quality_density) */
void view_ground_detail(bool full); /* distant ground with every map (true) or its colour map alone */
void view_fx(int views); /* volumetric fog for this many views (0: as before) and the graphics settings */
void view_frame(float alpha); /* moving scenery (the bridge planks) at the frame's alpha */
void view_stream(const cw_node *cameras, int n);
void view_grass_still(bool still); /* the wind off in the grass (the still_grass control) */
void view_grass(const cw_node *cameras, int n); /* the grass the cameras see, posed once for the frame (after they are placed); none: no grass */
void fx_dust(float x, float y, float amount);
void fx_burst(float x, float y, int kind);
float view_bank_y(float x, float z); /* the bank behind the track (z <= -TRACK_HALF_W - 0.3) */
float view_ground_at(float x);      /* the bank's ground line: the track's height, bridged and smoothed */
#define VIEW_ROCK_PTS 14
typedef struct view_rock { t3_vec3 p[VIEW_ROCK_PTS]; } view_rock; /* a rock's hull points, in the world */
int view_rocks(const view_rock **out);
extern uint32_t wind_hash;

/* backdrop.c: the distant land as a Terrain3D for the themes that have one
 * (render only); false: none (view.c's landforms stand in) */
bool backdrop_build(cw_node parent, const track_desc *t, int track_index);
void backdrop_forget(void);

/* textures.c: procedural PBR texture sets */
enum { TEX_ROCK, TEX_DIRT, TEX_GRASS, TEX_SANDSTONE, TEX_SNOW, TEX_ASPHALT, TEX_WOOD, TEX_BARK, TEX_LEAVES, TEX_SAND,
       TEX_MOSS, TEX_METAL, TEX_FABRIC, TEX_FLAKE, TEX_COTTON, TEX_GRANITE, TEX_BASALT, TEX_MOSSROCK, TEX_CONCRETE, TEX_KINDS };
typedef struct tex_set { t3_texture *map, *normal, *rough, *ao; } tex_set;
const tex_set *tex_get(int kind);
void tex_trail(t3_material *m, int kind);
void tex_apply(t3_material *m, int kind, float rx, float ry, float normal_scale, float ao_intensity);
void tex_free_all(void);
extern uint32_t tex_hash;

/* main.c */
void game_sfx(sfx_id id, float volume);

#endif

/* Lightweight Toybox clutter, sharing the crash world's deterministic solver. */
#define LOOSE_SCATTER 180
#define TOY_PIT_START (LOOSE_SCATTER+84)
#define TOY_PIT_BALLS 432
#define LOOSE_TOYS (TOY_PIT_START+TOY_PIT_BALLS)
int crash_toys_count(void);
cw_xform3 crash_toy_pose(int i, float alpha);
void crash_riding_wheels(int rider, cw_xform3 rear, cw_xform3 front, int model, bool alive);
uint32_t crash_toys_hash(uint32_t h);
float chocolate_amount(const track_desc *t, float x);

void view_chocolate_tick(int rider,float x,float y,float z,bool grounded,bool crashed);
void models_chocolate(int rider);
void models_chocolate_hit(int rider,t3_vec3 point,t3_vec3 normal);

int crash_toy_kind(int i);
float crash_toy_size(int i);
void crash_toy_sounds(const cw_phys_event3d *ev,int n);

void bike_finish_tumble(void);

int bike_rider_for_body(cw_body3d body);
int bike_chocolate_raycast(t3_vec3 origin, t3_vec3 delta, cw_ray_hit3d *hit);
