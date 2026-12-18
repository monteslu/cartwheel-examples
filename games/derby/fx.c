/* derby effects. All of them read the simulation's state and events;
 * nothing here feeds the rules. GPU particles (GPUParticles3D) simulate on
 * the tree's fixed step from hashed seeds, so every host draws the same
 * effects.
 *
 *   dust      each car's tyres throw dirt when they skid, spin up or
 *             barrel along; a big cloud off a hard hit
 *   engines   smoke from under the bonnet as a car takes damage, thin
 *             grey to thick black; fire and black smoke on a wreck, then
 *             a smoulder
 *   crashes   sparks off the contact, chips of paint and glass, a flash,
 *             a shake that grows with the hit
 *   scrapes   a spray of sparks along a grind
 *   wrecks    a burst of flame, a scorch on the dirt under it
 *   lights    a flickering fire light over every burning wreck (clustered,
 *             with the floodlights: cartwheel/lighting.h), an ember glow
 *             while it smoulders, a flash on a big hit or a wreck
 *   haze      with volumetric fog (fx_volumetric): low dust over the
 *             whole bowl, and a pall of smoke over each smoking car that
 *             the floodlights' beams and the fires light from inside
 *
 * Scorches are screen-space decals in a box only 0.9 m deep round the dirt,
 * so a car parked on one darkens no more than its tyres. Mesh decals
 * (Decal3D mode MESH) do not fit here: a mesh decal skips any source whose
 * material carries a three.c extension, and clustered lighting gives every
 * lit material one (the dirt and the car bodies included); cut from an
 * unlit stand-in of the dirt instead, the scorch drew faint and faceted.
 * The cars' own scrapes stay their deformable paint (cars.c tears it to
 * bare steel round every dent): a decal stamped on a body would not follow
 * the dents that land after it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cartwheel/math.h"
#include "cartwheel/particles.h"
#include "world.h"

#define SCORCHES 12

static struct {
  bool ready;
  int theme;
  cw_node root;
  cw_node dust[MAXC], smoke[MAXC], fire[MAXC], mud[MAXC];
  cw_node steam[MAXC];      /* white steam from a staved-in radiator */
  cw_node oil[MAXC];        /* a dark pool spreading under a dying engine (Decal3D) */
  float oil_r[MAXC];
  t3_vec3 oil_at[MAXC];     /* where the pool lies: a car that drives off leaves it to shrink into the dirt */
  cw_node sparks[4], chips[3], glass[2], cloud[3], grind[3], boom[2];
  cw_node ring[3];          /* a ring of dust thrown out along the dirt by a hard hit */
  int ring_i;
  bool slow;                /* the big-hit beat: the bursts at a third of their speed */
  int sparks_i, chips_i, glass_i, cloud_i, grind_i, boom_i;
  cw_node scorch[SCORCHES];
  int scorch_i;
  cw_node fire_light[MAXC]; /* a burning wreck's light */
  cw_node haze[MAXC];       /* the pall over a smoking car (volumetric fog) */
  cw_node dust_haze;        /* low dust over the bowl (volumetric fog) */
  bool vol;                 /* volumetric fog on: the haze shows */
  cw_node flash[3];
  int flash_age[3];
  float flash_e[3];
  int next_flash;
  float shake;
  int ticks;
  int smoke_level[MAXC]; /* 0 none, 1 thin, 2 thick, 3 fire, 4 smoulder */
} FX;

static cw_node pnode(const char *name, const char *const *kv, int seed) {
  cw_node n = cw_node_new("GPUParticles3D", name);
  cw_node_add_child(FX.root, n);
  for (int i = 0; kv[i]; i += 2) {
    cw_value v;
    const cw_prop *p = cw_node_find_prop(n, kv[i], NULL);
    if (p && p->type == CW_T_ENUM) {
      cw_node_set(n, kv[i], cw_val_enum(kv[i + 1]));
      continue;
    }
    if (!p || !cw_value_parse(kv[i + 1], p->type, &v)) {
      cw_warn("derby: bad particle setting %s = %s", kv[i], kv[i + 1]);
      continue;
    }
    cw_node_set(n, kv[i], v);
  }
  cw_node_set(n, "emitting", cw_val_bool(false));
  cw_node_set(n, "seed", cw_val_int(seed));
  return n;
}
static void set_str(cw_node n, const char *prop, const char *s) {
  cw_value v;
  if (cw_value_parse(s, CW_T_STRING, &v)) cw_node_set(n, prop, v);
}
static void burst_at(cw_node n, t3_vec3 at) {
  cw_node3d_set_position(n, at);
  cw_particles_restart(n);
}

/* ── recipes ────────────────────────────────────────────────────────── */

static const char *const DUST[] = { "amount", "70", "lifetime", "1.6", "lifetime_random", "0.4", "emission_shape", "BOX",
  "emission_extents", "vec3(0.9, 0.1, 0.3)", "direction", "vec3(0, 0.4, -1)", "spread", "35", "speed_min", "0.6", "speed_max", "2.4",
  "gravity", "vec3(0, 0.25, 0)", "damping", "1.4", "size", "0.7", "size_random", "0.5", "size_curve", "\"0 0.35, 0.3 1, 1 1.7\"",
  "color_ramp", "\"0 0.42 0.33 0.24 0, 0.1 0.45 0.36 0.27 0.26, 1 0.5 0.42 0.33 0\"", "blend", "ALPHA", "soft_distance", "0.6",
  "turbulence", "0.8", "turbulence_scale", "0.4", "local_coords", "false", NULL };
static const char *const SMOKE[] = { "amount", "90", "lifetime", "2.6", "lifetime_random", "0.3", "emission_shape", "BOX",
  "emission_extents", "vec3(0.5, 0.1, 0.4)", "direction", "vec3(0, 1, 0)", "spread", "20", "speed_min", "0.8", "speed_max", "1.8",
  "gravity", "vec3(0.3, 0.6, 0)", "damping", "0.8", "size", "0.88", "size_random", "0.51", "size_curve", "\"0 0.3, 0.3 1, 1 2.4\"",
  "color_ramp", "\"0 0.5 0.5 0.5 0, 0.12 0.45 0.45 0.45 0.5, 1 0.6 0.6 0.6 0\"", "blend", "ALPHA", "soft_distance", "0.5",
  "turbulence", "1.1", "turbulence_scale", "0.35", "local_coords", "false", NULL };
static const char *const FIRE[] = { "amount", "220", "lifetime", "0.9", "lifetime_random", "0.3", "emission_shape", "BOX",
  "emission_extents", "vec3(0.7, 0.25, 1.1)", "direction", "vec3(0, 1, 0)", "spread", "18", "speed_min", "1.8", "speed_max", "4",
  "gravity", "vec3(0, 2.5, 0)", "damping", "1", "size", "0.95", "size_random", "0.5", "size_curve", "\"0 0.6, 0.25 1.2, 1 0.2\"",
  "color_ramp", "\"0 1 0.85 0.45 1, 0.25 1 0.5 0.1 1, 0.7 0.7 0.18 0.03 0.7, 1 0.2 0.05 0.02 0\"", "energy", "3.5", "blend", "ADD",
  "turbulence", "1.6", "turbulence_scale", "0.45", "local_coords", "false", NULL };
static const char *const MUD[] = { "amount", "40", "lifetime", "1.1", "lifetime_random", "0.4", "emission_shape", "BOX",
  "emission_extents", "vec3(0.9, 0.05, 0.15)", "direction", "vec3(0, 0.7, -1)", "spread", "30", "speed_min", "2", "speed_max", "5",
  "gravity", "vec3(0, -9.8, 0)", "damping", "0.3", "draw_mode", "MESH", "mesh_primitive", "TETRA", "size", "0.06", "size_random", "0.7",
  "spin", "10", "blend", "OPAQUE", "color_ramp", "\"0 0.22 0.16 0.11 1, 1 0.18 0.13 0.09 1\"", "bounce", "0.15", "collision_radius", "0.03",
  "collide_depth", "true", "local_coords", "false", NULL };
static const char *const SPARKS[] = { "amount", "45", "lifetime", "0.55", "lifetime_random", "0.5", "explosiveness", "1", "one_shot", "true",
  "emission_shape", "SPHERE", "emission_radius", "0.15", "spread", "75", "speed_min", "3", "speed_max", "8", "direction", "vec3(0, 1, 0)",
  "gravity", "vec3(0, -12, 0)", "damping", "1", "draw_mode", "STRETCHED", "stretch", "0.025", "size", "0.025",
  "color_ramp", "\"0 1 0.95 0.75 1, 0.3 1 0.65 0.2 1, 1 0.8 0.15 0.04 0\"", "energy", "7", "blend", "ADD", "bounce", "0.35",
  "collision_radius", "0.03", "collide_depth", "true", NULL };
static const char *const GRIND[] = { "amount", "60", "lifetime", "0.5", "lifetime_random", "0.4", "explosiveness", "0.6", "one_shot", "true",
  "emission_shape", "SPHERE", "emission_radius", "0.1", "spread", "50", "speed_min", "3", "speed_max", "8", "direction", "vec3(0, 0.6, 1)",
  "gravity", "vec3(0, -12, 0)", "draw_mode", "STRETCHED", "stretch", "0.05", "size", "0.04",
  "color_ramp", "\"0 1 0.9 0.6 1, 1 0.9 0.3 0.05 0\"", "energy", "6", "blend", "ADD", NULL };
static const char *const CHIPS[] = { "amount", "36", "lifetime", "1.6", "lifetime_random", "0.4", "explosiveness", "1", "one_shot", "true",
  "emission_shape", "SPHERE", "emission_radius", "0.3", "spread", "180", "speed_min", "2", "speed_max", "6", "direction", "vec3(0, 1, 0)",
  "gravity", "vec3(0, -9.8, 0)", "draw_mode", "MESH", "mesh_primitive", "BOX", "size", "0.07", "size_random", "0.6", "spin", "9",
  "blend", "OPAQUE", "bounce", "0.3", "collision_radius", "0.03", "collide_depth", "true", NULL };
static const char *const GLASS[] = { "amount", "70", "lifetime", "1.4", "lifetime_random", "0.4", "explosiveness", "1", "one_shot", "true",
  "emission_shape", "SPHERE", "emission_radius", "0.4", "spread", "180", "speed_min", "2", "speed_max", "5", "gravity", "vec3(0, -9.8, 0)",
  "draw_mode", "MESH", "mesh_primitive", "BOX", "size", "0.04", "size_random", "0.5", "spin", "12", "energy", "1.5",
  "color_ramp", "\"0 0.75 0.85 0.9 1, 1 0.6 0.7 0.75 1\"", "blend", "OPAQUE", "bounce", "0.4", "collision_radius", "0.02",
  "collide_depth", "true", NULL };
static const char *const CLOUD[] = { "amount", "60", "lifetime", "2.2", "lifetime_random", "0.4", "explosiveness", "0.95", "one_shot", "true",
  "emission_shape", "SPHERE", "emission_radius", "0.8", "spread", "180", "speed_min", "1", "speed_max", "3.5", "direction", "vec3(0, 0.4, 0)",
  "gravity", "vec3(0, 0.3, 0)", "damping", "1.8", "size", "1.6", "size_random", "0.5", "size_curve", "\"0 0.4, 0.3 1, 1 1.8\"",
  "color_ramp", "\"0 0.45 0.36 0.27 0, 0.08 0.48 0.39 0.3 0.55, 1 0.52 0.45 0.36 0\"", "blend", "ALPHA", "soft_distance", "0.8",
  "turbulence", "0.9", "turbulence_scale", "0.35", NULL };
static const char *const BOOM[] = { "amount", "160", "lifetime", "0.9", "explosiveness", "1", "one_shot", "true", "emission_shape", "SPHERE",
  "emission_radius", "0.8", "spread", "180", "speed_min", "1.5", "speed_max", "6.5", "gravity", "vec3(0, 3, 0)", "damping", "3.2",
  "size", "1.5", "size_random", "0.5", "size_curve", "\"0 0.5, 0.2 1.4, 1 0.3\"",
  "color_ramp", "\"0 1 0.95 0.7 1, 0.2 1 0.6 0.15 1, 0.55 0.6 0.18 0.04 0.8, 1 0.12 0.08 0.06 0\"", "energy", "4", "blend", "ADD",
  "turbulence", "1.5", "turbulence_scale", "0.5", NULL };

/* a hard hit's ring: dirt shoved out flat along the ground from under the contact, widening and settling */
/* steam off a burst radiator: white, quick to rise and thin out, never as heavy as the engine's smoke */
static const char *const STEAM[] = { "amount", "75", "lifetime", "1.1", "lifetime_random", "0.3", "emission_shape", "BOX",
  "emission_extents", "vec3(0.5, 0.05, 0.1)", "direction", "vec3(0, 1, 0.3)", "spread", "25", "speed_min", "1.6", "speed_max", "2.8",
  "gravity", "vec3(0, 1.2, 0)", "damping", "1.6", "size", "0.64", "size_random", "0.56", "size_curve", "\"0 0.3, 0.3 1, 1 2.2\"",
  "color_ramp", "\"0 0.85 0.86 0.88 0, 0.1 0.82 0.83 0.85 0.14, 1 0.9 0.9 0.92 0\"", "blend", "ALPHA", "soft_distance", "0.4",
  "turbulence", "1.2", "turbulence_scale", "0.4", "local_coords", "false", NULL };
static const char *const RING[] = { "amount", "110", "lifetime", "1.5", "lifetime_random", "0.3", "explosiveness", "1", "one_shot", "true",
  "emission_shape", "RING", "emission_radius", "0.9", "emission_inner_radius", "0.7", "emission_normal_speed", "7", "speed_min", "0",
  "speed_max", "0.6", "direction", "vec3(0, 1, 0)", "spread", "10", "gravity", "vec3(0, 0.15, 0)", "damping", "3.4", "size", "0.9",
  "size_random", "0.4", "size_curve", "\"0 0.4, 0.25 1, 1 2\"",
  "color_ramp", "\"0 0.46 0.37 0.27 0, 0.08 0.48 0.39 0.29 0.5, 1 0.52 0.44 0.35 0\"", "blend", "ALPHA", "soft_distance", "0.7",
  "turbulence", "0.6", "turbulence_scale", "0.3", NULL };

void fx_reset(void) {
  bool vol = FX.vol;
  memset(&FX, 0, sizeof FX);
  FX.vol = vol;
}

void fx_init(cw_node scene, int theme) {
  fx_reset();
  FX.theme = theme;
  FX.root = cw_node_new("Node3D", "FX");
  cw_node_add_child(scene, FX.root);
  for (int i = 0; i < MAXC; i++) {
    FX.dust[i] = pnode("Dust", DUST, 100 + i);
    FX.smoke[i] = pnode("Smoke", SMOKE, 120 + i);
    FX.fire[i] = pnode("Fire", FIRE, 140 + i);
    FX.mud[i] = pnode("Mud", MUD, 160 + i);
    FX.steam[i] = pnode("Steam", STEAM, 180 + i);
  }
  for (int i = 0; i < 4; i++) FX.sparks[i] = pnode("Sparks", SPARKS, 200 + i);
  for (int i = 0; i < 3; i++) FX.chips[i] = pnode("Chips", CHIPS, 210 + i);
  for (int i = 0; i < 2; i++) FX.glass[i] = pnode("Glass", GLASS, 220 + i);
  for (int i = 0; i < 3; i++) FX.cloud[i] = pnode("Cloud", CLOUD, 230 + i);
  for (int i = 0; i < 3; i++) FX.grind[i] = pnode("Grind", GRIND, 240 + i);
  for (int i = 0; i < 2; i++) FX.boom[i] = pnode("Boom", BOOM, 250 + i);
  for (int i = 0; i < 3; i++) FX.ring[i] = pnode("HitRing", RING, 260 + i);
  for (int i = 0; i < 3; i++) {
    char name[16];
    snprintf(name, sizeof name, "Flash%d", i);
    FX.flash[i] = cw_node_get(scene, name);
    /* a flash is a blink: kept out of the fog's eight lights for the floods and the fires */
    if (cw_node_valid(FX.flash[i])) cw_node_set(FX.flash[i], "fog_energy", cw_val_float(0));
  }
  for (int i = 0; i < MAXC; i++) {
    cw_node l = cw_node_new("OmniLight3D", "FireLight");
    cw_node_add_child(FX.root, l);
    cw_node_set(l, "color", cw_val_color(1, 0.46f, 0.16f, 1));
    cw_node_set(l, "energy", cw_val_float(0));
    cw_node_set(l, "range", cw_val_float(12));
    cw_node_set(l, "decay", cw_val_float(2));
    cw_node_set(l, "fog_energy", cw_val_float(0.7f));
    cw_node_set(l, "visible", cw_val_bool(false));
    FX.fire_light[i] = l;
    cw_node h = cw_node_new("FogVolume3D", "Pall");
    cw_node_add_child(FX.root, h);
    cw_node_set(h, "shape", cw_val_enum("ELLIPSOID"));
    cw_node_set(h, "size", cw_val_vec3(3.5f, 3, 3.5f));
    cw_node_set(h, "albedo", cw_val_color(0.16f, 0.15f, 0.14f, 1)); /* oily smoke: it drinks the light */
    cw_node_set(h, "edge_fade", cw_val_float(0.6f));
    cw_node_set(h, "height_falloff", cw_val_float(0.25f));
    cw_node_set(h, "noise", cw_val_float(0.75f));
    cw_node_set(h, "noise_scale", cw_val_float(0.45f));
    cw_node_set(h, "noise_wind", cw_val_vec3(0.3f, 0.9f, 0.1f));
    cw_node_set(h, "visible", cw_val_bool(false));
    FX.haze[i] = h;
  }
  /* the dust the bout has kicked up, hanging low in the bowl */
  FX.dust_haze = cw_node_new("FogVolume3D", "DustHaze");
  cw_node_add_child(FX.root, FX.dust_haze);
  cw_node_set(FX.dust_haze, "shape", cw_val_enum("BOX"));
  cw_node_set(FX.dust_haze, "size", cw_val_vec3(2 * AW + 6, 5, 2 * AL + 6));
  cw_node3d_set_position(FX.dust_haze, (t3_vec3){ 0, 2.5f, 0 });
  cw_node_set(FX.dust_haze, "density", cw_val_float(0.008f));
  cw_node_set(FX.dust_haze, "albedo", cw_val_color(0.78f, 0.66f, 0.52f, 1));
  cw_node_set(FX.dust_haze, "height_falloff", cw_val_float(0.55f));
  cw_node_set(FX.dust_haze, "edge_fade", cw_val_float(0.25f));
  cw_node_set(FX.dust_haze, "noise", cw_val_float(0.55f));
  cw_node_set(FX.dust_haze, "noise_scale", cw_val_float(0.12f));
  cw_node_set(FX.dust_haze, "noise_wind", cw_val_vec3(0.5f, 0.05f, 0.2f));
  FX.ready = true;
  fx_volumetric(FX.vol);
}

/* the haze is volumetric fog's alone (the analytic fog carries the dusk without it) */
void fx_volumetric(bool on) {
  FX.vol = on;
  if (!FX.ready) return;
  cw_node_set(FX.dust_haze, "visible", cw_val_bool(on));
  if (!on)
    for (int i = 0; i < MAXC; i++) cw_node_set(FX.haze[i], "visible", cw_val_bool(false));
}

float fx_shake(void) { return FX.shake; }

/* a flash swells over a tenth of a second and fades over a second, and a new one starts at most every 24 ticks
 * (two and a half a second): a pile-up of hits inside that time feeds the flash already rising instead of starting
 * another, so stacked crashes never strobe */
#define FLASH_RISE 6
#define FLASH_GAP 24
static void flash(t3_vec3 at, float energy) {
  int young = -1;
  for (int k = 0; k < 3; k++)
    if (FX.flash_age[k] > 0 && FX.flash_age[k] < FLASH_GAP && (young < 0 || FX.flash_age[k] < FX.flash_age[young])) young = k;
  if (young >= 0) {
    if (FX.flash_age[young] <= FLASH_RISE && energy > FX.flash_e[young]) FX.flash_e[young] = energy;
    return;
  }
  int i = FX.next_flash++ % 3;
  if (!cw_node_valid(FX.flash[i])) return;
  cw_node3d_set_position(FX.flash[i], at);
  FX.flash_age[i] = 1;
  FX.flash_e[i] = energy;
}

/* a burn scar on the dirt where the car went up: one of four in the sheet
 * (tools/make-decals.mjs) */
static void scorch(t3_vec3 at, float rot) {
  int k = FX.scorch_i++, i = k % SCORCHES;
  if (!cw_node_valid(FX.scorch[i])) {
    FX.scorch[i] = cw_node_new("Decal3D", "Scorch");
    cw_node_add_child(FX.root, FX.scorch[i]);
    cw_node_set(FX.scorch[i], "texture", cw_val_string("decals/scorch.png"));
    cw_node_set(FX.scorch[i], "blend", cw_val_enum("MULTIPLY"));
    cw_node_set(FX.scorch[i], "color", cw_val_color(1, 1, 1, 0.95f));
    cw_node_set(FX.scorch[i], "size", cw_val_vec3(6.5f, 7.5f, 0.9f));
    cw_node_set(FX.scorch[i], "normal_fade", cw_val_float(0.5f)); /* (not up the tyres' sides) */
  }
  int v = k & 3;
  {
    cw_value r = { CW_T_VEC4 };
    r.v[0] = (float)(v & 1) * 256, r.v[1] = (float)(v >> 1) * 256, r.v[2] = r.v[3] = 256;
    cw_node_set(FX.scorch[i], "region", r);
  }
  cw_node3d_set_position(FX.scorch[i], (t3_vec3){ at.x, 0.05f, at.z });
  cw_node3d_set_rotation(FX.scorch[i], (t3_vec3){ -1.5707963f, 0, rot });
}

static void paint_chips(cw_node n, int colour) {
  char ramp[96];
  const float *c = CAR_RGB[colour % CAR_COLOURS];
  snprintf(ramp, sizeof ramp, "\"0 %.2f %.2f %.2f 1, 1 %.2f %.2f %.2f 1\"", c[0], c[1], c[2], c[0] * 0.6f, c[1] * 0.6f, c[2] * 0.6f);
  set_str(n, "color_ramp", ramp);
}

static int colour_of[MAXC];
void fx_set_colours(const int colours[MAXC]);
void fx_set_colours(const int colours[MAXC]) { memcpy(colour_of, colours, sizeof colour_of); }

void fx_events(const sim *s) {
  if (!FX.ready) return;
  for (int i = 0; i < s->ev_n; i++) {
    const struct sim_event *e = &s->ev[i];
    switch (e->kind) {
    case EV_CRASH: {
      float k = e->k;
      if (k > 1.5f) burst_at(FX.sparks[FX.sparks_i++ % 4], e->at);
      if (k > 3) {
        cw_node ch = FX.chips[FX.chips_i++ % 3];
        paint_chips(ch, colour_of[k > 6 ? e->b : e->a]);
        burst_at(ch, e->at);
        burst_at(FX.cloud[FX.cloud_i++ % 3], (t3_vec3){ e->at.x, 0.4f, e->at.z });
        flash((t3_vec3){ e->at.x, 1.2f, e->at.z }, fminf(40, k * 3));
      }
      if (k > 7) burst_at(FX.glass[FX.glass_i++ % 2], (t3_vec3){ e->at.x, 1.1f, e->at.z });
      if (k > 6) burst_at(FX.ring[FX.ring_i++ % 3], (t3_vec3){ e->at.x, 0.15f, e->at.z });
      FX.shake = fmaxf(FX.shake, fminf(1, k * 0.06f));
      break;
    }
    case EV_WALL:
      if (e->k > 2) {
        burst_at(FX.sparks[FX.sparks_i++ % 4], e->at);
        burst_at(FX.cloud[FX.cloud_i++ % 3], (t3_vec3){ e->at.x, 0.4f, e->at.z });
      }
      if (e->k > 5) {
        cw_node ch = FX.chips[FX.chips_i++ % 3];
        paint_chips(ch, colour_of[e->a]);
        burst_at(ch, e->at);
      }
      FX.shake = fmaxf(FX.shake, fminf(0.7f, e->k * 0.04f));
      break;
    case EV_LAND: /* a body slammed onto the dirt: a roll, a landing on its roof */
      burst_at(FX.cloud[FX.cloud_i++ % 3], (t3_vec3){ e->at.x, 0.3f, e->at.z });
      if (e->k > 5) burst_at(FX.glass[FX.glass_i++ % 2], e->at);
      FX.shake = fmaxf(FX.shake, fminf(0.6f, e->k * 0.04f));
      break;
    case EV_SCRAPE:
      if ((FX.ticks & 3) == 0 && e->k > 3) burst_at(FX.grind[FX.grind_i++ % 3], e->at);
      break;
    case EV_WRECK: {
      burst_at(FX.boom[FX.boom_i++ % 2], (t3_vec3){ e->at.x, 1, e->at.z });
      burst_at(FX.glass[FX.glass_i++ % 2], (t3_vec3){ e->at.x, 1.2f, e->at.z });
      burst_at(FX.cloud[FX.cloud_i++ % 3], (t3_vec3){ e->at.x, 0.5f, e->at.z });
      flash((t3_vec3){ e->at.x, 1.5f, e->at.z }, 60);
      scorch(e->at, s->c[e->a].h);
      FX.shake = fmaxf(FX.shake, 0.8f);
      break;
    }
    default: break;
    }
  }
}

static const char *const SMOKE_RAMP[3] = {
  "\"0 0.45 0.45 0.46 0, 0.12 0.38 0.38 0.39 0.22, 1 0.5 0.5 0.5 0\"",          /* steam and burning oil, grey */
  "\"0 0.09 0.085 0.08 0, 0.08 0.07 0.065 0.06 0.72, 1 0.22 0.21 0.2 0\"",      /* thick, oily black */
  "\"0 0.05 0.045 0.04 0, 0.08 0.04 0.038 0.035 0.85, 1 0.2 0.19 0.18 0\"" };   /* a fire's */

static void oil_tick(int i, const car *c) {
  bool leak = c->hp < 30 && c->up_y > 0.5f;
  float dx = c->x - FX.oil_at[i].x, dz = c->z - FX.oil_at[i].z;
  bool here = dx * dx + dz * dz < 1.5f * 1.5f;
  float want = leak && here ? (c->wrecked ? 1.6f : 1.1f) : 0;
  if (c->respawn > 0) want = 0, FX.oil_r[i] = 0;
  FX.oil_r[i] += (want - FX.oil_r[i]) * (want > FX.oil_r[i] ? 0.004f : 0.03f);
  if (FX.oil_r[i] < 0.05f && leak && !here) FX.oil_at[i] = (t3_vec3){ c->x, 0.04f, c->z }, FX.oil_r[i] = 0.06f; /* a new pool where it stands */
  if (FX.oil_r[i] < 0.05f) {
    if (cw_node_valid(FX.oil[i])) cw_node_set(FX.oil[i], "visible", cw_val_bool(false));
    return;
  }
  if (!cw_node_valid(FX.oil[i])) {
    FX.oil[i] = cw_node_new("Decal3D", "Oil");
    cw_node_add_child(FX.root, FX.oil[i]);
    cw_node_set(FX.oil[i], "texture", cw_val_string("decals/scorch.png"));
    cw_node_set(FX.oil[i], "blend", cw_val_enum("MULTIPLY"));
    cw_node_set(FX.oil[i], "normal_fade", cw_val_float(0.5f));
    cw_value r = { CW_T_VEC4 };
    r.v[0] = 256, r.v[1] = 256, r.v[2] = r.v[3] = 256;
    cw_node_set(FX.oil[i], "region", r);
  }
  float d = FX.oil_r[i];
  cw_node_set(FX.oil[i], "visible", cw_val_bool(true));
  cw_node_set(FX.oil[i], "color", cw_val_color(0.35f, 0.33f, 0.3f, 0.85f));
  cw_node_set(FX.oil[i], "size", cw_val_vec3(1.4f * d, 1.8f * d, 0.6f));
  cw_node3d_set_position(FX.oil[i], FX.oil_at[i]);
  cw_node3d_set_rotation(FX.oil[i], (t3_vec3){ -1.5707963f, 0, (float)i * 1.3f });
}

void fx_tick(const sim *s) {
  if (!FX.ready) return;
  FX.ticks++;
  FX.shake *= 0.9f;
  for (int i = 0; i < MAXC; i++) {
    const car *c = &s->c[i];
    if (!c->on) continue;
    const car_spec *k = &CAR_SPEC[c->kind];
    float fx, fz;
    cw_sincos(c->h, &fx, &fz);
    float speed = sqrtf(c->vx * c->vx + c->vz * c->vz);
    /* dust off the rear wheels, pointing back from the car */
    t3_vec3 rear = { c->x + fx * k->ar, c->y + 0.25f, c->z + fz * k->ar };
    cw_node3d_set_position(FX.dust[i], rear);
    cw_node3d_set_rotation(FX.dust[i], (t3_vec3){ 0, c->h, 0 });
    bool dusty = !c->wrecked && (c->slip_r > 1.5f || c->slip_f > 2.5f || speed > 9 || (c->rpm > 0.6f && speed < 4 && s->phase == PH_GO));
    bool down = c->veh.contacts > 0; /* nothing kicks up dirt in the air or on its roof */
    cw_node_set(FX.dust[i], "emitting", cw_val_bool(dusty && down));
    /* clods flung off the rear tyres when they spin or slide hard */
    cw_node3d_set_position(FX.mud[i], (t3_vec3){ rear.x, rear.y - 0.05f, rear.z });
    cw_node3d_set_rotation(FX.mud[i], (t3_vec3){ 0, c->h, 0 });
    cw_node_set(FX.mud[i], "emitting", cw_val_bool(down && !c->wrecked && (c->slip_r > 3.5f || (c->rpm > 0.7f && speed < 5 && s->phase == PH_GO))));
    /* the bonnet: smoke as the engine fails, fire on a wreck, then a smoulder (from
     * under the car when it lies on its roof) */
    float hy = c->y + (c->up_y > 0 ? 0.95f * c->up_y : 0.3f);
    t3_vec3 hood = { c->x + fx * k->hl * 0.55f, hy, c->z + fz * k->hl * 0.55f };
    if (c->wrecked) hood = (t3_vec3){ c->x + fx * k->hl * 0.3f, hy - 0.05f, c->z + fz * k->hl * 0.3f };
    cw_node3d_set_position(FX.smoke[i], hood);
    cw_node3d_set_position(FX.fire[i], hood);
    /* the radiator: a front staved in past 0.6 vents steam out of the grille while the engine runs */
    {
      t3_vec3 grille = { c->x + fx * k->hl * 0.92f, c->y + 0.55f * fmaxf(0.2f, c->up_y), c->z + fz * k->hl * 0.92f };
      cw_node3d_set_position(FX.steam[i], grille);
      cw_node3d_set_rotation(FX.steam[i], (t3_vec3){ 0, c->h, 0 });
      cw_node_set(FX.steam[i], "emitting", cw_val_bool(!c->wrecked && c->respawn == 0 && c->zone[ZONE_FRONT] > 0.6f && c->up_y > 0.5f));
    }
    /* oil: under a car below 30 hp a dark pool grows where it stands (it follows the car: a slow leak, not a trail) */
    oil_tick(i, c);
    int lvl = c->wrecked ? (c->wreck_ticks < 600 ? 3 : 4) : c->hp < 30 ? 2 : c->hp < 65 ? 1 : 0;
    if (c->respawn > 0 && c->respawn < 30) lvl = 0;
    /* the fire's light flickers (hashed from the tick: every host the same), an
     * ember glow while it smoulders; the pall over the car thickens with the smoke */
    bool lit = lvl >= 3;
    cw_node_set(FX.fire_light[i], "visible", cw_val_bool(lit));
    if (lit) {
      /* a slow waver, never a flicker: two sines under 3 Hz (1.8 and 2.7) and a hashed wobble eased between
       * knots 24 ticks apart (the hash is from the tick: every host the same) */
      float t = (float)FX.ticks;
      uint32_t k0 = (uint32_t)(FX.ticks / 24), k1 = k0 + 1;
      uint32_t h0 = (k0 * 2654435761u ^ (uint32_t)i * 40503u), h1 = (k1 * 2654435761u ^ (uint32_t)i * 40503u);
      h0 = (h0 ^ (h0 >> 15)) * 2246822519u, h1 = (h1 ^ (h1 >> 15)) * 2246822519u;
      float j0 = (float)((h0 >> 8) & 0xffff) / 65535.0f - 0.5f, j1 = (float)((h1 >> 8) & 0xffff) / 65535.0f - 0.5f;
      float u = (float)(FX.ticks % 24) / 24.0f;
      u = u * u * (3 - 2 * u);
      float jit = j0 + (j1 - j0) * u;
      float fl = 0.78f + 0.10f * cw_sin(t * 0.19f + i * 1.7f) + 0.06f * cw_sin(t * 0.28f + i) + 0.12f * jit;
      float e = lvl == 3 ? 46 * fminf(1, (600 - c->wreck_ticks) / 150.0f + 0.15f) : 4.5f * (0.85f + 0.15f * cw_sin(t * 0.09f + i));
      cw_node3d_set_position(FX.fire_light[i], (t3_vec3){ hood.x, hood.y + (lvl == 3 ? 0.9f : 0.35f), hood.z });
      cw_node_set(FX.fire_light[i], "energy", cw_val_float(e * fl));
    }
    bool pall = FX.vol && lvl >= 2;
    cw_node_set(FX.haze[i], "visible", cw_val_bool(pall));
    if (pall) {
      cw_node3d_set_position(FX.haze[i], (t3_vec3){ hood.x + 0.8f, hood.y + 2.2f, hood.z });
      cw_node_set(FX.haze[i], "density", cw_val_float(lvl == 2 ? 0.08f : lvl == 3 ? 0.15f : 0.06f));
    }
    if (lvl != FX.smoke_level[i]) {
      FX.smoke_level[i] = lvl;
      if (lvl >= 1) set_str(FX.smoke[i], "color_ramp", SMOKE_RAMP[lvl == 1 ? 0 : lvl == 2 ? 1 : 2]);
      cw_node_set(FX.smoke[i], "amount", cw_val_int(lvl == 1 ? 55 : lvl == 2 ? 80 : lvl == 3 ? 120 : 40));
      cw_node_set(FX.smoke[i], "emitting", cw_val_bool(lvl >= 1));
      cw_node_set(FX.fire[i], "emitting", cw_val_bool(lvl == 3));
    }
  }
  for (int i = 0; i < 3; i++) {
    if (!cw_node_valid(FX.flash[i])) continue;
    int a = FX.flash_age[i];
    float e = 0;
    if (a > 0) {
      float u = (float)a / FLASH_RISE;
      e = a < FLASH_RISE ? FX.flash_e[i] * u * u * (3 - 2 * u) : FX.flash_e[i] * cw_exp(-(a - FLASH_RISE) * 0.06f);
      FX.flash_age[i] = a < 66 ? a + 1 : 0;
    }
    cw_node_set(FX.flash[i], "energy", cw_val_float(e));
  }
}

/* the big-hit beat (main.c): the bursts run at a third of their speed while the bout is held */
void fx_slow(bool on) {
  if (!FX.ready || on == FX.slow) return;
  FX.slow = on;
  cw_value v = cw_val_float(on ? 0.33f : 1);
  cw_node *sets[] = { FX.sparks, FX.chips, FX.glass, FX.cloud, FX.grind, FX.boom, FX.ring };
  int counts[] = { 4, 3, 2, 3, 3, 2, 3 };
  for (int k = 0; k < 7; k++)
    for (int i = 0; i < counts[k]; i++) cw_node_set(sets[k][i], "speed_scale", v);
  for (int i = 0; i < MAXC; i++) cw_node_set(FX.fire[i], "speed_scale", v), cw_node_set(FX.smoke[i], "speed_scale", v);
}
