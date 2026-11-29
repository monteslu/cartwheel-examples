/* racer's arena rounds as drawn: capture the flag's two bases and flags, king of the mountain's hill. Render only: every
 * pose is read from the sim (sim.flag, sim.base, sim.hill, the karts) each frame, placed between the last two ticks.
 *
 *   a base     a glowing ring on the floor in the team's colour with a pedestal in the middle
 *   a flag     a pole with a waving cloth and a beam of light up from it (seen from across the arena): on its pedestal at
 *              home, on the carrier's back, or lying on the floor in a pulsing ring once dropped
 *   the hill   a ring on the floor, a faint disc and a see-through wall of light round it, gold while nobody holds it, the
 *              holder's colour, flashing red when contested; it blinks before it moves and swells up where it lands
 *   a pad      an arena's teleport pads (every round): a column of light over the plate arena.c draws, rings rising up it,
 *              brighter for a moment after it takes a kart */
#include <math.h>
#include <string.h>

#include "arena.h"
#include "cartwheel/math.h"
#include "models.h"

#define PI 3.14159265f

static const float TEAM_RGB[2][3] = { { 0.95f, 0.18f, 0.14f }, { 0.18f, 0.45f, 1.0f } };

static struct {
  bool built;
  const sim *s;
  t3_object *root;
  /* capture the flag */
  t3_object *base_ring[2], *base_disc[2], *pedestal[2];
  t3_object *flag[2], *cloth[2], *beam[2], *drop_ring[2];
  t3_material *ring_mat[2], *disc_mat[2], *beam_mat[2], *drop_mat[2];
  /* king of the mountain */
  t3_object *hill, *hill_ring, *hill_disc, *hill_wall, *hill_ring2;
  t3_material *hill_ring_mat, *hill_disc_mat, *hill_wall_mat;
  int hill_i;
  float hill_pop;     /* 0..1: the swell where it lands */
  /* the teleport pads */
  int ntele;
  t3_object *tele_beam[ARENA_MAXT], *tele_ring[ARENA_MAXT][2];
  t3_material *tele_beam_mat[ARENA_MAXT], *tele_ring_mat[ARENA_MAXT];
  float tele_kick[ARENA_MAXT];  /* 0..1: the flare after it took a kart */
  /* assault: each objective's marker (a ring, a see-through wall round a zone, a beam over a target), and the gates */
  t3_object *as_mark[ASSAULT_MAXO], *as_ring[ASSAULT_MAXO], *as_wall[ASSAULT_MAXO], *as_beam[ASSAULT_MAXO];
  t3_material *as_ring_mat[ASSAULT_MAXO], *as_wall_mat[ASSAULT_MAXO], *as_beam_mat[ASSAULT_MAXO];
  int ngate, gate[32];
  float gate_t[32];             /* the time it went (0: standing) */
  float as_hit[ASSAULT_MAXO];   /* 0..1: the flash after a hit */
  int as_hold[ASSAULT_MAXO];    /* ticks a hit keeps the marker lit (sw blast_calm) */
  int as_step[ASSAULT_MAXO];    /* the tick its envelope last stepped */
  int as_tick;
  int tele_tick;
  t3_geometry *geo[16];
  int ngeo;
  t3_material *mats[120];
  int nmat;
} M;

static t3_geometry *keep(t3_geometry *g) {
  if (g && M.ngeo < 16) M.geo[M.ngeo++] = g;
  return g;
}
static t3_material *keepm(t3_material *m) {
  if (m && M.nmat < 120) M.mats[M.nmat++] = m;
  return m;
}

void modes_gfx_reset(void) {
  for (int i = 0; i < M.ngeo; i++) t3_release(M.geo[i]);
  for (int i = 0; i < M.nmat; i++) t3_release(M.mats[i]);
  memset(&M, 0, sizeof M);
}

static t3_material *glow_mat(const float rgb[3], float opacity) {
  t3_material *m = t3_mesh_basic_material_new(0xffffff);
  m->color = lin(rgb[0], rgb[1], rgb[2]);
  m->transparent = true, m->depth_write = false, m->blending = T3_ADDITIVE_BLENDING, m->opacity = opacity, m->fog = false;
  m->side = T3_DOUBLE_SIDE;
  return keepm(m);
}

static t3_object *mesh_in(t3_object *parent, t3_geometry *g, t3_material *m, bool cast) {
  t3_mesh *me = t3_mesh_new(g, m);
  me->base.cast_shadow = cast;
  me->base.receive_shadow = false;
  me->base.frustum_culled = false;
  t3_object_add(parent, me);
  t3_release(me);
  return &me->base;
}

static t3_object *group_in(t3_object *parent) {
  t3_object *o = t3_group_new();
  t3_object_add(parent, o);
  t3_release(o);
  return o;
}

/* a flat ring on the floor, inner radius a, outer 1 (scaled to size) */
static t3_geometry *ring_geo(float a) {
  t3_geometry *g = t3_ring_geometry_new(a, 1.0f, 64, 1);
  t3_geometry_rotate_x(g, -PI * 0.5f);
  return keep(g);
}

static void tele_build(const arena_rt *a) {
  t3_geometry *col = keep(t3_cylinder_geometry_new(1.0f, 1.0f, 1.0f, 32, 1, true));
  t3_geometry_translate(col, 0, 0.5f, 0);
  t3_geometry *ring = ring_geo(0.86f);
  M.ntele = a->ntele;
  for (int i = 0; i < a->ntele; i++) {
    const struct arena_tele_rt *t = &a->tele[i];
    uint32_t c = t->col ? t->col : 0x7fe8ff;
    float rgb[3] = { (float)((c >> 16) & 255) / 255.0f, (float)((c >> 8) & 255) / 255.0f, (float)(c & 255) / 255.0f };
    M.tele_beam_mat[i] = glow_mat(rgb, 0.2f);
    M.tele_ring_mat[i] = glow_mat(rgb, 0.7f);
    M.tele_beam[i] = mesh_in(M.root, col, M.tele_beam_mat[i], false);
    t3_object_set_position(M.tele_beam[i], t->at.x, t->at.y + 0.15f, t->at.z);
    t3_object_set_scale(M.tele_beam[i], t->r, 4.5f, t->r);
    for (int k = 0; k < 2; k++) M.tele_ring[i][k] = mesh_in(M.root, ring, M.tele_ring_mat[i], false);
  }
}

void modes_gfx_build(cw_node scene, const sim *s) {
  modes_gfx_reset();
  M.s = s;
  if (!s->battle || !s->arena || (s->amode == AM_BALLOON && s->arena->ntele <= 0)) return;
  M.root = t3_group_new();
  hang(scene, "ArenaMode", M.root);
  t3_release(M.root);
  if (s->arena->ntele > 0) tele_build(s->arena);
  if (s->amode == AM_BALLOON) {
    M.built = true;
    return;
  }
  t3_geometry *ring = ring_geo(0.9f), *disc = keep(t3_circle_geometry_new(1.0f, 48));
  t3_geometry_rotate_x(disc, -PI * 0.5f);
  t3_geometry *wall = keep(t3_cylinder_geometry_new(1.0f, 1.0f, 1.0f, 48, 1, true));
  t3_geometry_translate(wall, 0, 0.5f, 0);
  if (s->amode == AM_ASSAULT && s->arena->def->assault) {
    const assault_def *d = s->arena->def->assault;
    static const float GOLD[3] = { 1.0f, 0.78f, 0.22f };
    t3_geometry *bg = keep(t3_cylinder_geometry_new(0.5f, 0.9f, 1.0f, 16, 1, true));
    t3_geometry_translate(bg, 0, 0.5f, 0);
    for (int o = 0; o < d->nobjs && o < ASSAULT_MAXO; o++) {
      const assault_obj *b = &d->objs[o];
      if (b->kind == AO_TURRET) continue;
      M.as_mark[o] = group_in(M.root);
      t3_object_set_position(M.as_mark[o], b->x, b->y + 0.06f, b->z + ARENA_CZ);
      M.as_ring_mat[o] = glow_mat(GOLD, 0.85f);
      M.as_wall_mat[o] = glow_mat(GOLD, 0.15f);
      M.as_beam_mat[o] = glow_mat(GOLD, 0.2f);
      float r = b->kind == AO_DESTROY ? b->r + 2.5f : b->r;
      M.as_ring[o] = mesh_in(M.as_mark[o], ring, M.as_ring_mat[o], false);
      t3_object_set_scale(M.as_ring[o], r, 1, r);
      if (b->kind != AO_DESTROY) {
        M.as_wall[o] = mesh_in(M.as_mark[o], wall, M.as_wall_mat[o], false);
        t3_object_set_scale(M.as_wall[o], r, 2.5f, r);
      }
      M.as_beam[o] = mesh_in(M.as_mark[o], bg, M.as_beam_mat[o], false);
      t3_object_set_position(M.as_beam[o], 0, b->kind == AO_DESTROY ? b->h : 0, 0);
      t3_object_set_scale(M.as_beam[o], 1, 40, 1);
    }
    M.ngate = arena_gates(s->arena, M.gate, 32);
    (void)disc;
  } else if (s->amode == AM_CTF) {
    /* the flag: a pole, a cloth off it, a ball on top (the cloth its own mesh, so it can wave) */
    mb pb = { 0 };
    float pole[3] = { 0.75f, 0.75f, 0.78f }, knob[3] = { 1.0f, 0.85f, 0.3f };
    mb_cyl(&pb, xf_at(0, 1.5f, 0), 0.07f, 0.07f, 3.0f, 10, pole);
    mb_ball(&pb, v3(0, 3.05f, 0), 0.14f, knob);
    t3_geometry *pg = keep(mb_done(&pb));
    t3_geometry *cg = keep(t3_box_geometry_new(1.7f, 1.05f, 0.06f, 6, 3, 1));
    t3_geometry_translate(cg, 0.85f, 0, 0);
    mb sb = { 0 };
    float stone[3] = { 0.32f, 0.3f, 0.3f }, rim[3] = { 0.9f, 0.85f, 0.75f };
    mb_cyl(&sb, xf_at(0, 0.3f, 0), 0.9f, 1.1f, 0.6f, 20, stone);
    mb_cyl(&sb, xf_at(0, 0.62f, 0), 0.95f, 0.95f, 0.06f, 20, rim);
    t3_geometry *sg = keep(mb_done(&sb));
    t3_geometry *bg = keep(t3_cylinder_geometry_new(0.35f, 0.6f, 1.0f, 14, 1, true));
    t3_geometry_translate(bg, 0, 0.5f, 0);
    t3_material *pm = keepm(phys(lin(1, 1, 1), 0.4f, 0.6f));
    pm->vertex_colors = true;
    for (int t = 0; t < 2; t++) {
      const float *c = TEAM_RGB[t];
      M.ring_mat[t] = glow_mat(c, 0.85f);
      M.disc_mat[t] = glow_mat(c, 0.12f);
      M.beam_mat[t] = glow_mat(c, 0.22f);
      M.drop_mat[t] = glow_mat(c, 0.8f);
      t3_material *cm = keepm(phys(lin(c[0], c[1], c[2]), 0.6f, 0));
      cm->emissive = lin(c[0], c[1], c[2]);
      cm->emissive_intensity = 0.45f;
      M.base_ring[t] = mesh_in(M.root, ring, M.ring_mat[t], false);
      M.base_disc[t] = mesh_in(M.root, disc, M.disc_mat[t], false);
      M.pedestal[t] = mesh_in(M.root, sg, pm, true);
      M.flag[t] = group_in(M.root);
      mesh_in(M.flag[t], pg, pm, true);
      t3_object *cl = group_in(M.flag[t]);
      t3_object_set_position(cl, 0.05f, 2.4f, 0);
      mesh_in(cl, cg, cm, true);
      M.cloth[t] = cl;
      M.beam[t] = mesh_in(M.root, bg, M.beam_mat[t], false);
      M.drop_ring[t] = mesh_in(M.root, ring, M.drop_mat[t], false);
    }
  } else {
    static const float GOLD[3] = { 1.0f, 0.8f, 0.25f };
    M.hill = group_in(M.root);
    M.hill_ring_mat = glow_mat(GOLD, 0.9f);
    M.hill_disc_mat = glow_mat(GOLD, 0.1f);
    M.hill_wall_mat = glow_mat(GOLD, 0.16f);
    M.hill_ring = mesh_in(M.hill, ring, M.hill_ring_mat, false);
    M.hill_disc = mesh_in(M.hill, disc, M.hill_disc_mat, false);
    M.hill_wall = mesh_in(M.hill, wall, M.hill_wall_mat, false);
    M.hill_ring2 = mesh_in(M.hill, ring, M.hill_ring_mat, false);
    M.hill_i = -1;
  }
  M.built = true;
}

/* where kart k is drawn this frame (between its last two ticks) */
static t3_vec3 drawn_at(const kart *k, float alpha) { return v3sub(k->p, v3mul(k->v, (1.0f - alpha) / (float)TICK_HZ)); }

static void place_flat(t3_object *o, t3_vec3 p, float r) {
  t3_object_set_position(o, p.x, p.y, p.z);
  t3_object_set_scale(o, r, 1, r);
}

static void tele_frame(const sim *s, float t) {
  /* a pad that just took a kart flares (the events of the ticks since the last frame) */
  if (s->tick != M.tele_tick) {
    M.tele_tick = s->tick;
    for (int e = 0; e < s->ev_n; e++)
      if (s->ev[e].kind == EV_TELE && s->ev[e].b >= 0 && s->ev[e].b < M.ntele) M.tele_kick[s->ev[e].b] = 1.0f;
  }
  for (int i = 0; i < M.ntele; i++) {
    const struct arena_tele_rt *p = &s->arena->tele[i];
    float kick = M.tele_kick[i];
    M.tele_kick[i] = fmaxf(kick - 1.0f / 45.0f, 0);
    M.tele_beam_mat[i]->opacity = 0.05f + 0.02f * sinf(t * 2.3f + (float)i) + 0.35f * kick;
    t3_object_set_scale(M.tele_beam[i], p->r * (1.0f + 0.25f * kick), 4.5f + 3.0f * kick, p->r * (1.0f + 0.25f * kick));
    for (int k = 0; k < 2; k++) {
      float u = fmodf(t * 0.55f + (float)k * 0.5f + (float)i * 0.13f, 1.0f);
      t3_object_set_position(M.tele_ring[i][k], p->at.x, p->at.y + 0.2f + u * 4.2f, p->at.z);
      float r = p->r * (1.0f - 0.25f * u);
      t3_object_set_scale(M.tele_ring[i][k], r, 1, r);
    }
    M.tele_ring_mat[i]->opacity = 0.5f + 0.4f * kick;
  }
}

/* assault: the markers of the objectives that count now, flashing when hit; a hold's wall rising with the count; the gates
 * that have gone sinking into the ground (and back up when the halves swap) */
static void assault_frame(const sim *s, float t) {
  const assault_def *d = s->arena ? s->arena->def->assault : NULL;
  if (!d) return;
  if (s->tick != M.as_tick) {
    M.as_tick = s->tick;
    for (int e = 0; e < s->ev_n; e++)
      if (s->ev[e].kind == EV_OBJ && s->ev[e].b == OE_HIT) {
        int o = (int)s->ev[e].k;
        if (o >= 0 && o < ASSAULT_MAXO) {
          if (fx_blast_calm) M.as_hold[o] = 12;
          else M.as_hit[o] = 1.0f;
        }
      }
  }
  for (int o = 0; o < d->nobjs && o < ASSAULT_MAXO; o++) {
    if (!M.as_mark[o]) continue;
    const assault_obj *b = &d->objs[o];
    bool live = b->stage == s->as_stage && !s->as_done[o] && s->as_break == 0;
    M.as_mark[o]->visible = live;
    if (!live) continue;
    float hit = M.as_hit[o];
    /* (sw blast_calm) a hit swells the marker in over 6 ticks and holds it lit while the shots keep landing, then it fades
     * over most of a second: it snapped to white at every shot, and a pump under fire from a pack flashed several times a
     * second by the camera. sw blast_calm 0: as before */
    if (fx_blast_calm) {
      if (s->tick != M.as_step[o]) {
        M.as_step[o] = s->tick;
        if (M.as_hold[o] > 0) M.as_hold[o]--, M.as_hit[o] = fminf(1, hit + 1.0f / 6.0f);
        else M.as_hit[o] = fmaxf(hit - 1.0f / 45.0f, 0);
      }
      hit = M.as_hit[o] * M.as_hit[o] * (3 - 2 * M.as_hit[o]) * 0.6f;
    } else M.as_hit[o] = fmaxf(hit - 1.0f / 20.0f, 0);
    float c[3] = { 1.0f, 0.78f, 0.22f };
    if (b->kind == AO_HOLD && s->as_holder[o] == -2) { /* contested: a 1.5 Hz pulse toward red, never a switch */
      float on = 0.5f + 0.5f * sinf(t * 9.4f);
      c[0] = 1.0f, c[1] = 0.78f - 0.63f * on, c[2] = 0.22f - 0.12f * on;
    } else if (b->kind == AO_HOLD && s->as_holder[o] >= 0) memcpy(c, TEAM_RGB[s->as_att & 1], sizeof c);
    t3_color lc = lin(c[0] + hit, c[1] + hit, c[2] + hit);
    M.as_ring_mat[o]->color = lc, M.as_wall_mat[o]->color = lc, M.as_beam_mat[o]->color = lc;
    float frac = b->kind == AO_DESTROY && b->hp > 0 ? (float)s->as_hp[o] / (float)b->hp : 1.0f;
    float rate = 2.0f + 6.0f * (1.0f - frac);
    /* (sw glow_disc) the ring on the deck is fainter while a camera is over it or by it: a chase camera running round a
     * pump on Deepwell swept its pale gold band across the bottom of the view, with the pump's housing and its glowing
     * foot (arena.c) four flashes in a second (the flash sweep: Deepwell, 33 s). Whole from 12 m outside it */
    float rr = b->kind == AO_DESTROY ? b->r + 2.5f : b->r, near_k = 1;
    if (arena_glow_disc) {
      float cd = sqrtf(fx_cam_dist2((t3_vec3){ b->x, b->y, b->z + ARENA_CZ }));
      near_k = 0.4f + 0.6f * cw_clampf((cd - rr) / 12.0f, 0, 1);
    }
    M.as_ring_mat[o]->opacity = (0.6f + 0.3f * sinf(t * rate) + 0.3f * hit) * near_k;
    M.as_beam_mat[o]->opacity = 0.12f + 0.06f * sinf(t * rate * 0.7f) + 0.3f * hit;
    if (M.as_wall[o]) {
      float held = b->kind == AO_HOLD && b->hp > 0 ? (float)s->as_hp[o] / (float)(b->hp * TICK_HZ) : 0;
      float r = b->r * (1.0f + 0.03f * sinf(t * 2.5f));
      t3_object_set_scale(M.as_wall[o], r, 1.5f + 6.0f * held + 0.3f * sinf(t * 2.0f), r);
      M.as_wall_mat[o]->opacity = 0.12f + 0.2f * held;
    }
  }
  for (int k = 0; k < M.ngate; k++) {
    int g = M.gate[k];
    bool open = g > 0 ? g - 1 < ASSAULT_MAXO && s->as_done[g - 1] : s->as_stage > -1 - g;
    cw_node n = arena_gate_node(g);
    if (!cw_node_valid(n)) continue;
    if (!open) {
      if (M.gate_t[k] != 0) M.gate_t[k] = 0, cw_node3d_set_position(n, (t3_vec3){ 0, 0, 0 });
      continue;
    }
    /* down into the ground in a second and a half, a shudder first, then out of sight */
    if (M.gate_t[k] == 0) M.gate_t[k] = t;
    float u = t - M.gate_t[k], y = u < 0.25f ? 0.15f * sinf(u * 90.0f) : -(u - 0.25f) * (u - 0.25f) * 9.0f;
    if (u > 2.5f) y = -400.0f;
    cw_node3d_set_position(n, (t3_vec3){ 0.08f * sinf(u * 70.0f) * (u < 1.2f), y, 0 });
  }
}

void modes_gfx_frame(const sim *s, float alpha) {
  if (!M.built || !s) return;
  float t = ((float)s->tick + alpha) / (float)TICK_HZ;
  if (M.ntele > 0 && s->arena) tele_frame(s, t);
  if (s->amode == AM_BALLOON) return;
  if (s->amode == AM_ASSAULT) {
    assault_frame(s, t);
    return;
  }
  if (s->amode == AM_CTF) {
    for (int tm = 0; tm < 2; tm++) {
      const struct ctf_flag *f = &s->flag[tm];
      t3_vec3 b = s->base[tm];
      float pulse = 0.85f + 0.15f * sinf(t * 3.0f + (float)tm);
      place_flat(M.base_ring[tm], v3add(b, v3(0, 0.06f, 0)), 7.0f * pulse);
      place_flat(M.base_disc[tm], v3add(b, v3(0, 0.05f, 0)), 7.0f);
      M.ring_mat[tm]->opacity = 0.55f + 0.35f * (f->state == FL_HOME ? 1.0f : 0.5f + 0.5f * sinf(t * 8.0f));
      t3_object_set_position(M.pedestal[tm], b.x, b.y, b.z);
      /* the flag: home on its pedestal, on its carrier's back, or on the floor */
      t3_vec3 at = v3add(b, v3(0, 0.62f, 0));
      t3_quat q = { 0, 0, 0, 1 };
      float sc = 1.0f;
      if (f->state == FL_CARRIED && f->carrier >= 0 && f->carrier < MAXK) {
        const kart *k = &s->k[f->carrier];
        t3_vec3 kf = kart_fwd(k), ku = kart_up(k);
        at = v3add(v3add(drawn_at(k, alpha), v3mul(kf, -VEH[k->veh].len * 0.75f)), v3mul(ku, 0.2f));
        float yaw = atan2f(kf.x, kf.z);
        q = t3_quat_from_axis_angle(v3(0, 1, 0), yaw - PI * 0.5f);
        sc = 0.75f;
      } else if (f->state == FL_DROPPED) {
        at = v3add(f->p, v3(0, 0.05f + 0.15f * fabsf(sinf(t * 4.0f)), 0));
        q = t3_quat_from_axis_angle(v3(0, 0, 1), 0.25f);
      }
      t3_object_set_position(M.flag[tm], at.x, at.y, at.z);
      t3_object_set_quaternion(M.flag[tm], q);
      t3_object_set_scale(M.flag[tm], sc, sc, sc);
      /* the cloth waves (faster on the move) */
      float flap = f->state == FL_CARRIED ? 9.0f : 3.0f;
      t3_object_set_rotation(M.cloth[tm], 0, 0.35f * sinf(t * flap + (float)tm), 0.05f * sinf(t * flap * 1.7f));
      t3_object_set_scale(M.cloth[tm], 1.0f + 0.06f * sinf(t * flap * 1.3f), 1, 1);
      /* the beam: up from wherever the flag is */
      t3_object_set_position(M.beam[tm], at.x, at.y, at.z);
      t3_object_set_scale(M.beam[tm], 1, f->state == FL_CARRIED ? 14.0f : 22.0f, 1);
      M.beam_mat[tm]->opacity = f->state == FL_HOME ? 0.16f : 0.22f + 0.12f * sinf(t * 6.0f);
      M.drop_ring[tm]->visible = f->state == FL_DROPPED;
      if (f->state == FL_DROPPED) {
        float u = fmodf(t * 1.2f, 1.0f);
        place_flat(M.drop_ring[tm], v3add(f->p, v3(0, 0.07f, 0)), 1.0f + 2.6f * u);
        M.drop_mat[tm]->opacity = 0.9f * (1.0f - u);
      }
    }
    return;
  }
  /* the hill */
  if (s->hill_i != M.hill_i) M.hill_i = s->hill_i, M.hill_pop = 0;
  M.hill_pop = fminf(M.hill_pop + 1.0f / 40.0f, 1.0f);
  float grow = M.hill_pop < 1 ? 1.0f - (1.0f - M.hill_pop) * (1.0f - M.hill_pop) * (1.0f - M.hill_pop) : 1.0f;
  t3_object_set_position(M.hill, s->hill.x, s->hill.y + 0.06f, s->hill.z);
  float r = HILL_R * (0.3f + 0.7f * grow);
  t3_object_set_scale(M.hill_ring, r, 1, r);
  t3_object_set_scale(M.hill_disc, r, 1, r);
  float wall_h = 2.2f + 0.4f * sinf(t * 2.0f);
  t3_object_set_scale(M.hill_wall, r, wall_h * grow + 0.01f, r);
  float u = fmodf(t * 0.6f, 1.0f);
  t3_object_set_position(M.hill_ring2, 0, u * 4.0f, 0);
  t3_object_set_scale(M.hill_ring2, r * (1.0f - 0.08f * u), 1, r * (1.0f - 0.08f * u));
  float c[3] = { 1.0f, 0.8f, 0.25f };
  if (s->hill_holder >= 0 && s->hill_holder < MAXK) memcpy(c, KART_RGB[s->k[s->hill_holder].colour & 7], sizeof c);
  else if (s->hill_holder == -2) {
    float on = 0.5f + 0.5f * sinf(t * 9.4f); /* contested: it pulses red and pale, 1.5 Hz, a swell not a switch */
    c[0] = 1.0f, c[1] = 0.5f - 0.35f * on, c[2] = 0.2f - 0.1f * on;
  }
  /* about to move: it blinks */
  float blink = s->hill_left < 5 * TICK_HZ ? 0.675f + 0.325f * cosf(t * 12.57f) : 1.0f; /* a 2 Hz pulse, never a strobe */
  t3_color lc = lin(c[0], c[1], c[2]);
  M.hill_ring_mat->color = lc, M.hill_disc_mat->color = lc, M.hill_wall_mat->color = lc;
  M.hill_ring_mat->opacity = 0.9f * blink;
  M.hill_disc_mat->opacity = 0.12f * blink;
  M.hill_wall_mat->opacity = (0.14f + 0.04f * sinf(t * 3.0f)) * blink;
}
