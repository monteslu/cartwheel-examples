/* racer's 3D side: everything here only reads the simulation (game.h) and
 * draws it, on the fixed tick, so every host draws the same frame. */
#ifndef RACER_WORLD_H
#define RACER_WORLD_H

#include "cartwheel/render3d.h"
#include "cartwheel/scene_file.h"
#include "game.h"

t3_color lin(float r, float g, float b); /* screen colour -> linear */
t3_material *phys(t3_color c, float rough, float metal);
float rough_diffuse(void); /* how rough the diffuse of dusty surfaces is (RACER_NOEON: 0, to compare) */
cw_node hang(cw_node parent, const char *name, t3_object *obj);
void add_mesh(cw_node parent, const char *name, t3_geometry *g, t3_material *m, bool cast, bool recv);

/* models.c: the karts */
typedef struct kart_model {
  t3_object *root;
  t3_object *wheel[4];   /* pivots at the wheel centres: steer about y, spin about x (set by world.c) */
  t3_object *body;       /* the shell: rolls and pitches a little on its own */
  t3_object *shield, *flame[2];
  t3_material *paint;
  int veh, colour;
} kart_model;
extern const float KART_RGB[8][3];
void kart_build(kart_model *m, int veh, int colour);

/* How many views the race being built will have (1..4; set before a map's scenery() runs). A map thins its detail
 * when this is above 1: every view draws the whole scene. */
int game_planned_views(void);

/* kartgfx.c: the karts as drawn: nodes, wheels, body motion, effects that belong to a kart (shield, flames) */
void kartgfx_build(cw_node parent, const sim *s);
void kartgfx_reset(void);
void kartgfx_set_eyes(const t3_vec3 *e, int n); /* the views eyes: far karts draw simpler */
void world_set_eyes(const t3_vec3 *e, int n);     /* the views eyes: far karts draw simpler */
void kartgfx_tick(const sim *s);               /* fixed tick: pose from the sim */
cw_node kartgfx_node(int i);
void kartgfx_debug_init(void);                 /* the drawn tyres' gap to the road: karts.gap_mm and the rest, the `gap` command */
void kartgfx_frame(const sim *s, float alpha); /* every frame: body, driver, wheels, flames, shield posed between the last two ticks (s may be NULL: the last sim) */
void kartgfx_drift_colour(int kart, float rgb[3]); /* the tyre smoke and spark colour of this kart's drift charge: grey, blue, orange, purple */

/* The showroom (kartgfx.c): the menus show real karts, the race's own rigs, held in front of the view's camera (its
 * children: they move with it) so each stands where a menu wants it on the screen. Render only: no sim state. A slot
 * asked for this frame is drawn from the next one on; a slot not asked for is hidden. A new vehicle, paint or number
 * builds that slot's rig again. */
#define SHOW_MAX 4
typedef struct show_kart {
  int veh, colour, number;
  float nx, ny;          /* where its wheels meet the ground on the view: -1..1, y up */
  float half;            /* half its length on the view, in half heights of the view */
  float yaw, tilt;       /* turned about its own up (0: side on, nose to the right), its top tipped toward the eye (radians) */
  float spin, look;      /* the wheels' turn, the driver's head turned (radians) */
  float boost, cheer, t; /* the exhaust flame 0..1, the driver's arms up 0..1, the time (seconds) for the flicker */
  bool stand;            /* on a turntable in its paint */
  bool back;             /* a stage backdrop behind it, across back_lo..back_hi of the view (-1..1, y up) */
  float back_lo[2], back_hi[2];
} show_kart;
void showroom_want(int slot, const show_kart *k);
void showroom_frame(cw_node cam, float fov_deg, float aspect); /* each frame: places the karts asked for, hides the rest */
void showroom_reset(void);

/* world.c */
void world_build(cw_node scene, const sim *s, const map_def *map);
/* world_build in two parts, a frame apart under the loading screen (main.c's warm-up): the road and karts, then the map's scenery */
void world_build_road(cw_node scene, const sim *s, const map_def *map);
void world_build_scenery(cw_node scene, const sim *s, const map_def *map);
/* the same a slice a call (load_slice_over): true once built */
bool world_build_scenery_step(cw_node scene, const sim *s, const map_def *map);
float world_scenery_progress(void); /* 0..1 of the scenery being built */
bool world_ready(void); /* the map has settled (its scenery cleared from the lanes): the loading screen may lift */
void world_reset(void);
void world_tick(const sim *s);
void world_frame(double alpha);   /* every frame: animated materials (boost strips, water), map scenery_frame */
const track_geo *world_geo(void);
cw_node world_scene(void); /* the map's scenery root (invalid before a map is built) */
void floatcheck_debug_init(void); /* the floatcheck command (floatcheck.c) */
const track *world_track(void); /* the race's road (NULL in an arena) */
void floatcheck_frame(void);      /* its work, a slice a frame */

/* fx.c: everything that flies and flashes (particles, sparks, smoke, splashes, speed lines) */
void fx_init(cw_node scene, const sim *s, const map_def *map);
void fx_reset(void);
void fx_events(const sim *s);        /* fixed tick: this tick's sim events become effects */
void fx_tick(const sim *s);          /* fixed tick */
void fx_frame(const sim *s, float alpha); /* every frame: emitters follow the karts as drawn */
float fx_speed_lines(int kart);      /* 0..1: how hard the view following this kart should show speed (HUD uses it) */

/* Ambient particle emitters a map can place from its scenery() callback (fx_amb.c). All are render only.
 *   FXA_RAIN      fast thin streaks that fall past the camera
 *   FXA_SNOW      slow drifting flakes
 *   FXA_EMBERS    glowing sparks rising and flickering out
 *   FXA_STEAM     a plume of white vapour rising and spreading
 *   FXA_DUST      low drifting dust, a haze of motes (a dust devil when the box is tall)
 *   FXA_MIST      big soft pale clouds drifting slowly at ground level
 *   FXA_FIREFLIES small glowing dots wandering and pulsing
 * density scales how many particles (1 = the default for that kind). */
enum { FXA_RAIN, FXA_SNOW, FXA_EMBERS, FXA_STEAM, FXA_DUST, FXA_MIST, FXA_FIREFLIES, FXA_KINDS };
/* An emitter that follows EVERY view's camera (one for each of up to four views, tuned down in split screen): the box
 * rides above the camera and slightly ahead of it, so it rains or snows wherever the player looks. Best for
 * RAIN, SNOW and DUST. scene is the node scenery() was given. */
void fx_ambient_follow(cw_node scene, int kind, float density);
/* An emitter fixed in the world: particles spawn in a box of half sizes `extents` round `at`. It switches off beyond
 * fade_dist metres from every view's camera and fades in over the last 40 percent of that range (0: always on).
 * Returns the node (for a map that wants to move it, e.g. a steam vent that pulses). */
cw_node fx_ambient_at(cw_node scene, int kind, t3_vec3 at, t3_vec3 extents, float density, float fade_dist);
/* A map's own GPUParticles3D fixed in the world, given the same distance fade: off (not drawn, not simulated) beyond
 * fade_dist metres from every view's camera, faded in over the last 40 percent of that range. The node's color tint is
 * the fade's, so leave it white. */
void fx_ambient_fade(cw_node n, float fade_dist);
extern int fx_splash_once; /* sw splash_once <0|1>: 0 = a splash every time the sim tells of a kart in water (a gate's control) */
extern int fx_cam_soft; /* sw cam_soft <0|1>: 0 = a boost flares, sparks and lights full size at a camera and a missile's light stays whole there (a gate's control) */
/* sw blast_calm <0|1>: 0 = a blast's fireball, flash sphere and ring the saturated orange-red they were, born at full strength and as big and bright
 * at a camera however many go off there in a second, as before (a gate's control) */
extern int fx_blast_calm;
/* how strongly a blast at `at` this tick is drawn, 0..1 (fx.c): small and dim at a camera, and a second or later blast within 18 m of
 * one in under a second dimmer still. Asked by every module that draws the blast (fx.c, items_gfx.c), one answer a blast */
float fx_blast_k(int tick, t3_vec3 at);
float fx_cam_dist2(t3_vec3 p); /* squared metres from p to the nearest view's camera (fx.c; 0 with none) */
extern int fx_trick_soft; /* sw trick_soft <0|1>: 0 = a trick's sparkles at a camera too (a gate's control) */
extern int fx_amb_fade_on; /* sw amb_fade <0|1>: 0 keeps those emitters on at any distance (a gate's control) */

/* audio.c: engines, tyres, boosts, items, ambience and the music */
void audio_init(void);
/* The sounds and the announcer's lines, after audio_init: a few a call under the loading screen (the warm-up; each
 * sample decodes its Ogg), true once all are loaded. audio_init itself loads none. */
bool audio_load_step(void);
float audio_load_share(void); /* 0..1 of what audio_load_step loads */
void audio_race_start(const sim *s, const map_def *map);
void audio_race_stop(void);
void rumble_events(const sim *s);     /* fixed tick: pad rumble for this tick's sim events (needs the engine's cw_input_rumble; else nothing) */
float ground_height_cb(float x, float z, void *ud);
void geomcheck_run(cw_node scene, t3_object *root, const track *t);
void geomclean_begin(cw_node scene, t3_object *root, const track *t); /* at load: scenery in the lanes is cut out over */
bool geomclean_step(int budget);                                       /* the next frames, budget triangles a frame (geomcheck.c) */
float geomclean_progress(void);                                        /* its share done, 0..1 */
/* how far the map has settled (world_ready at 1): the lanes' clean, under the loading screen's black */
float world_settle_progress(void);
void groundv_run(cw_node scene, t3_object *root, float qx, float qz); /* dev aid RACER_GROUNDV */
void geomclean_snapshot(t3_object *root); /* the places of everything on the first frame: what moves is not cleaned */
void stats_events(const sim *s);      /* fixed tick: dev aid RACER_STATS=1 logs the race's dynamics when it ends (stats.c) */
void bumpcheck_events(const sim *s);  /* fixed tick: dev aid RACER_BUMPLOG=1 logs sudden unexplained stops (stats.c) */
void rumble_tick(const sim *s);       /* fixed tick: the rumbles that last (boost, drift, rough road) */
void rumble_set_enabled(bool on);
bool rumble_enabled(void);
void audio_events(const sim *s);     /* fixed tick: this tick's sim events */
void audio_tick(const sim *s, const t3_vec3 *eye, int neyes); /* fixed tick: engines follow the karts; one listener per view */
void audio_ui(int sfx);              /* a menu sound: AUI_* */
void audio_music(int track);         /* -1 stops; 0 menu, 1.. a map's music is NMAP+1 */
void audio_shutdown(void);
enum { AUI_MOVE, AUI_SELECT, AUI_BACK, AUI_COUNT, AUI_GO, AUI_WRONG_WAY, AUI_FINAL_LAP, AUI_COUNT_KINDS };
void audio_frame(void);              /* every rendered frame: keeps the music streaming (cw_audio_update); cheap, safe to call when paused */
void audio_pause(bool paused);       /* the race is paused: engines, tyres and wind go quiet (the music and menu sounds go on) */
/* the player's volumes from the options screen (ui.c): v is 0..1; the audio module applies it to every sound on that bus */
enum { ABUS_MUSIC, ABUS_SFX };
void audio_set_volume(int bus, float v);
/* the announcer (announcer.c): on or off (the options page; saved), and the calls the menus make after a race */
void audio_set_announcer(bool on);
bool audio_announcer(void);
enum { ANN_RECORD, ANN_MEDAL_BRONZE, ANN_MEDAL_SILVER, ANN_MEDAL_GOLD, ANN_MEDAL_AUTHOR, ANN_CUP_WIN, ANN_CUP_TROPHY, ANN_CUP_DONE };
void audio_announce(int what);
/* announcer.c's side of audio.c (audio.c drives it on the fixed tick; parent is the bus it speaks into) */
void announcer_init(int parent); /* the lines load after it: announcer_load_step */
bool announcer_load_step(void);
float announcer_load_share(void); /* 0..1 of the lines loaded */       /* a few of the lines a call (load_slice_over); true once all are loaded */
void announcer_shutdown(void);
void announcer_set_volume(float v);
void announcer_race_start(const sim *s, bool humans);
void announcer_race_stop(void);
void announcer_pause(bool paused);
void announcer_events(const sim *s);
void announcer_tick(const sim *s);
void announcer_wrong_way(void);
float announcer_duck(void);       /* 0..1: how much it is speaking (the music and the engines make room) */

/* items_gfx.c: what the hazards and boxes look like */
void items_build(cw_node scene, const sim *s);
void items_reset(void);
void items_tick(const sim *s);       /* fixed tick: boxes, missiles, oil, mines placed from the sim */
void items_frame(const sim *s, float alpha); /* every frame: boxes, hazards and blasts posed between the last two ticks (s may be NULL) */
void items_set_eyes(const t3_vec3 *e, int n); /* the views' eyes: a missile's flame fades out right at a camera */
void item_icon_color(int item, float rgb[3]); /* the colour of an item (IT_*), for icons and trails */

#endif
