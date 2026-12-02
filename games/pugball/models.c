/* pugball models, built with three.c (three.js r186) Physical materials.
 *
 *   pugs   cartoon pugs sculpted from lofts and tubes: a cobby body in one
 *          piece, a short neck with its roll, a big round head with a flat
 *          wrinkled face, a dark muzzle and a wet nose, big glossy eyes with
 *          two catchlights, button ears folded on the skull and a tail
 *          curled on the hip on pivots (world.c animates them), legs that
 *          bend at the elbow and hock down to paws with toes, a tongue for
 *          full boost, a collar and girth strap in the team colour carrying
 *          a twin-canister jet pack whose nozzles glow and flame when it
 *          boosts, and a hat
 *   cat    the ball: a round, furry, deeply unimpressed tabby rolled into a
 *          sphere, a round face with fluffy cheeks, whisker pads and a chin,
 *          tall cupped ears with pink linings, paws tucked with toes and
 *          beans, a thick tail wrapped round, three faces (grumpy, outraged,
 *          dizzy) and whiskers
 * Pugs face +z; the cat's face looks along +z of its own frame. */
#include <stdlib.h>
#include <string.h>

#include "cartwheel/math.h"
#include "world.h"

const char *const PUG_COAT_NAME[PUG_KINDS] = { "Fawn", "Black", "Apricot", "Silver" };
const char *const HAT_NAME[HAT_KINDS] = { "No hat", "Ball cap", "Crown", "Party hat", "Beanie", "Top hat" };
const char *const TRAIL_NAME[TRAIL_KINDS] = { "Fire", "Bubbles", "Rainbow", "Stardust", "Hearts" };
const float TEAM_RGB[2][3] = { { 0.2f, 0.55f, 1 }, { 1, 0.3f, 0.25f } };

static const float COAT[PUG_KINDS][3] = { { 0.84f, 0.74f, 0.58f }, { 0.13f, 0.12f, 0.12f }, { 0.92f, 0.62f, 0.36f }, { 0.74f, 0.74f, 0.76f } };
static const float CHEST[PUG_KINDS][3] = { { 0.93f, 0.86f, 0.72f }, { 0.2f, 0.19f, 0.19f }, { 0.98f, 0.78f, 0.55f }, { 0.86f, 0.86f, 0.88f } };

static t3_material *phys(t3_color c, float rough, float metal) {
  t3_material *m = t3_mesh_physical_material_new(0xffffff);
  m->color = c;
  m->roughness = rough;
  m->metalness = metal;
  return m;
}
static t3_mesh *part(t3_object *parent, t3_geometry *g, t3_material *m, float x, float y, float z) {
  t3_mesh *me = t3_mesh_new(g, m);
  me->base.position = (t3_vec3){ x, y, z };
  me->base.cast_shadow = true;
  me->base.receive_shadow = true;
  t3_object_add(parent, me);
  t3_release(me);
  return me;
}
/* the light stand-ins of the round shapes (a fraction of the triangles),
 * made once and kept for good: what a model's far copy is built from
 * (model_far) */
#define LOD_PAIRS 8
typedef struct lod_pair { t3_geometry *full, *light; } lod_pair;
static lod_pair LODG[LOD_PAIRS];
static int nlodg;
static t3_geometry *with_light(t3_geometry *full, t3_geometry *light) {
  if (nlodg < LOD_PAIRS) LODG[nlodg++] = (lod_pair){ full, light };
  return full;
}
static t3_geometry *light_of(const t3_geometry *full) {
  for (int i = 0; i < nlodg; i++)
    if (LODG[i].full == full) return LODG[i].light;
  return NULL;
}

/* geometry appended, transformed by m (normals by its normal matrix), one
 * colour per vertex */
typedef struct bake_buf { float *pos, *nor, *col; uint32_t *idx; int nv, ni, cv, ci; } bake_buf;
static void bake_add(bake_buf *b, const t3_geometry *g, const t3_mat4 *m, const float rgb[3]) {
  const t3_attribute *pa = g->attributes[T3_ATTR_POSITION], *na = g->attributes[T3_ATTR_NORMAL], *ia = g->index;
  if (!pa || !na || !ia) return;
  if (b->nv + pa->count > b->cv) {
    b->cv = (b->nv + pa->count) * 2;
    b->pos = realloc(b->pos, sizeof(float) * 3 * (size_t)b->cv);
    b->nor = realloc(b->nor, sizeof(float) * 3 * (size_t)b->cv);
    b->col = realloc(b->col, sizeof(float) * 3 * (size_t)b->cv);
  }
  if (b->ni + ia->count > b->ci) {
    b->ci = (b->ni + ia->count) * 2;
    b->idx = realloc(b->idx, sizeof(uint32_t) * (size_t)b->ci);
  }
  const float *e = m->e;
  t3_mat3 nm;
  t3_mat3_normal_matrix(&nm, m);
  const float *q = nm.e;
  float det = e[0] * (e[5] * e[10] - e[9] * e[6]) - e[4] * (e[1] * e[10] - e[9] * e[2]) + e[8] * (e[1] * e[6] - e[5] * e[2]);
  const float *P = pa->array, *N = na->array;
  for (int i = 0; i < pa->count; i++) {
    float x = P[i * 3], y = P[i * 3 + 1], z = P[i * 3 + 2], a = N[i * 3], bb = N[i * 3 + 1], c = N[i * 3 + 2];
    float *d = b->pos + (size_t)(b->nv + i) * 3, *dn = b->nor + (size_t)(b->nv + i) * 3, *dc = b->col + (size_t)(b->nv + i) * 3;
    d[0] = e[0] * x + e[4] * y + e[8] * z + e[12];
    d[1] = e[1] * x + e[5] * y + e[9] * z + e[13];
    d[2] = e[2] * x + e[6] * y + e[10] * z + e[14];
    float nx = q[0] * a + q[3] * bb + q[6] * c, ny = q[1] * a + q[4] * bb + q[7] * c, nz = q[2] * a + q[5] * bb + q[8] * c;
    float l = sqrtf(nx * nx + ny * ny + nz * nz);
    if (l > 0) nx /= l, ny /= l, nz /= l;
    dn[0] = nx, dn[1] = ny, dn[2] = nz;
    dc[0] = rgb[0], dc[1] = rgb[1], dc[2] = rgb[2];
  }
  for (int i = 0; i < ia->count; i++) {
    uint32_t ix = ia->type == T3_UINT16 ? ((const uint16_t *)ia->array)[i] : ((const uint32_t *)ia->array)[i];
    b->idx[b->ni + i] = (uint32_t)b->nv + ix;
  }
  if (det < 0) /* a mirrored part: its triangles wind the other way */
    for (int i = 0; i + 2 < ia->count; i += 3) {
      uint32_t t = b->idx[b->ni + i + 1];
      b->idx[b->ni + i + 1] = b->idx[b->ni + i + 2];
      b->idx[b->ni + i + 2] = t;
    }
  b->nv += pa->count;
  b->ni += ia->count;
}
static t3_geometry *bake_done(bake_buf *b, bool colours) {
  t3_geometry *g = t3_geometry_new();
  t3_attribute *a = t3_attribute_new(T3_FLOAT32, b->pos, b->nv, 3);
  t3_geometry_set_attribute(g, T3_ATTR_POSITION, a);
  t3_release(a);
  a = t3_attribute_new(T3_FLOAT32, b->nor, b->nv, 3);
  t3_geometry_set_attribute(g, T3_ATTR_NORMAL, a);
  t3_release(a);
  if (colours) {
    a = t3_attribute_new(T3_FLOAT32, b->col, b->nv, 3);
    t3_geometry_set_attribute(g, T3_ATTR_COLOR, a);
    t3_release(a);
  }
  a = t3_attribute_new(T3_UINT32, b->idx, b->ni, 1);
  t3_geometry_set_index(g, a);
  t3_release(a);
  free(b->pos), free(b->nor), free(b->col), free(b->idx);
  memset(b, 0, sizeof *b);
  return g;
}

/* ── the far copy ───────────────────────────────────────────────────────
 * Split screen draws every view on its own, and a pug or the cat far from
 * a view's camera is a few dozen pixels there. For it the whole model in its
 * rest pose is one mesh of the light shapes, each part in its material's
 * colour (a textured part in its texture's average): one draw instead of
 * fifty. Built before the parts are merged, it rides on the model's root
 * (hidden until a view wants it: world_view_detail). */
static void texture_mean(const t3_texture *t, float out[3]) {
  out[0] = out[1] = out[2] = 1;
  if (!t || !t->pixels || t->type != T3_UNSIGNED_BYTE_TYPE || t->width <= 0 || t->height <= 0) return;
  double s[3] = { 0, 0, 0 };
  long n = (long)t->width * t->height;
  for (long i = 0; i < n; i++)
    for (int k = 0; k < 3; k++) s[k] += t->pixels[i * 4 + k];
  t3_color c = lin((float)(s[0] / n / 255), (float)(s[1] / n / 255), (float)(s[2] / n / 255));
  out[0] = c.r, out[1] = c.g, out[2] = c.b;
}
static void far_walk(bake_buf *b, t3_object *o, const t3_mat4 *parent, bool top) {
  if (!o->visible) return;
  t3_mat4 m = *parent;
  if (!top) {
    t3_object_update_matrix(o);
    t3_mat4_multiply(&m, parent, &o->matrix);
  }
  if (o->type == T3_MESH) {
    t3_mesh *me = (t3_mesh *)o;
    t3_material *mat = me->materials[0];
    if (mat && !mat->transparent && me->material_count == 1) {
      float rgb[3];
      texture_mean(mat->map, rgb);
      rgb[0] *= mat->color.r, rgb[1] *= mat->color.g, rgb[2] *= mat->color.b;
      const t3_geometry *lg = light_of(me->geometry);
      bake_add(b, lg ? lg : me->geometry, &m, rgb);
    }
  }
  for (int i = 0; i < o->child_count; i++) far_walk(b, o->children[i], &m, false);
}
static t3_object *model_far(t3_object *root) {
  static t3_material *fm;
  if (!fm) {
    fm = phys(lin(1, 1, 1), 0.6f, 0);
    fm->vertex_colors = true;
    fm->sheen = 0.6f;
    fm->sheen_color = lin(0.8f, 0.8f, 0.8f);
  }
  bake_buf b = { 0 };
  t3_mat4 id;
  t3_mat4_identity(&id);
  far_walk(&b, root, &id, true);
  t3_geometry *g = bake_done(&b, true);
  t3_mesh *me = t3_mesh_new(g, fm);
  t3_release(g);
  me->base.cast_shadow = me->base.receive_shadow = true;
  me->base.visible = false;
  t3_object_add(root, me);
  t3_release(me);
  return &me->base;
}

/* ── merging the parts ──────────────────────────────────────────────────
 * A pug is some seventy meshes and the cat forty, most of them small round
 * parts that never move against their pivot: the leaves under one pivot
 * that share a material become one mesh (one draw), baked in the pivot's
 * space. The pivots, which the animation moves, stay. */
static bool mergeable(const t3_object *o) {
  if (o->type != T3_MESH || o->child_count || !o->visible) return false;
  const t3_mesh *me = (const t3_mesh *)o;
  const t3_geometry *g = me->geometry;
  return me->material_count == 1 && g->group_count == 0 && !g->morph_count && !g->named_count && g->index &&
         g->attributes[T3_ATTR_POSITION] && g->attributes[T3_ATTR_NORMAL] && !g->attributes[T3_ATTR_TANGENT] && !g->attributes[T3_ATTR_UV1] &&
         !g->attributes[T3_ATTR_COLOR] && !me->materials[0]->map && !me->materials[0]->normal_map;
}
static bool same_kind(const t3_mesh *a, const t3_mesh *b) {
  return a->materials[0] == b->materials[0] && a->base.cast_shadow == b->base.cast_shadow && a->base.receive_shadow == b->base.receive_shadow &&
         a->base.render_order == b->base.render_order && a->base.frustum_culled == b->base.frustum_culled && a->base.layers == b->base.layers;
}
static void merge_leaves(t3_object *parent) {
  for (int i = 0; i < parent->child_count; i++)
    if (parent->children[i]->child_count) merge_leaves(parent->children[i]);
  enum { MAXK = 96 };
  t3_mesh *leaf[MAXK];
  int n = 0;
  for (int i = 0; i < parent->child_count && n < MAXK; i++)
    if (mergeable(parent->children[i])) leaf[n++] = (t3_mesh *)parent->children[i];
  bool done[MAXK] = { false };
  for (int a = 0; a < n; a++) {
    if (done[a]) continue;
    t3_mesh *group[MAXK];
    int g = 0;
    for (int b = a; b < n; b++)
      if (!done[b] && same_kind(leaf[a], leaf[b])) group[g++] = leaf[b], done[b] = true;
    if (g == 1) continue;
    bake_buf bb = { 0 };
    static const float white[3] = { 1, 1, 1 };
    for (int k = 0; k < g; k++) {
      t3_object_update_matrix(&group[k]->base);
      bake_add(&bb, group[k]->geometry, &group[k]->base.matrix, white);
    }
    t3_geometry *full = bake_done(&bb, false);
    t3_mesh *me = t3_mesh_new(full, group[0]->materials[0]);
    t3_release(full);
    me->base.cast_shadow = group[0]->base.cast_shadow;
    me->base.receive_shadow = group[0]->base.receive_shadow;
    me->base.render_order = group[0]->base.render_order;
    me->base.frustum_culled = group[0]->base.frustum_culled;
    me->base.layers = group[0]->base.layers;
    for (int k = 0; k < g; k++) t3_object_remove(parent, group[k]);
    t3_object_add(parent, me);
    t3_release(me);
  }
}

static void weld_normals(t3_geometry *g);
static t3_geometry *welded(t3_geometry *g) { /* a sphere's seam shaded as one surface */
  weld_normals(g);
  return g;
}
static t3_geometry *SPH;
static t3_mesh *blob(t3_object *g, t3_material *m, float rx, float ry, float rz, float x, float y, float z) {
  if (!SPH) SPH = with_light(welded(t3_sphere_geometry_new(1, 32, 24)), welded(t3_sphere_geometry_new(1, 12, 8)));
  t3_mesh *me = part(g, SPH, m, x, y, z);
  me->base.scale = (t3_vec3){ rx, ry, rz };
  return me;
}
static t3_object *pivot(t3_object *parent, float x, float y, float z) {
  t3_object *p = t3_group_new();
  p->position = (t3_vec3){ x, y, z };
  t3_object_add(parent, p);
  t3_release(p);
  return p;
}
static void rot(t3_object *o, float x, float y, float z) { t3_object_set_rotation(o, x, y, z); }
static t3_material *emissive(float r, float g, float b, float k) {
  t3_material *m = phys(lin(r, g, b), 0.4f, 0);
  m->emissive = lin(r, g, b);
  m->emissive_intensity = k;
  return m;
}
static t3_material *fur(const float rgb[3], float sheen) {
  t3_material *m = phys(lin(rgb[0], rgb[1], rgb[2]), 0.82f, 0);
  tex_apply(m, TEX_FUR, 2, 0.45f, 1);
  m->sheen = sheen;
  m->sheen_color = lin(0.45f + rgb[0] * 0.55f, 0.45f + rgb[1] * 0.55f, 0.45f + rgb[2] * 0.55f);
  m->sheen_roughness = 0.45f;
  return m;
}

/* ── pugs ───────────────────────────────────────────────────────────── */

static void build_hat(pug_model *m, int hat, t3_color tc) {
  if (hat == HAT_NONE) return;
  t3_object *h = pivot(m->head, 0, 0.27f, -0.02f);
  m->hat = h;
  switch (hat) {
  case HAT_CAP: {
    t3_material *c = phys(tc, 0.5f, 0);
    c->sheen = 0.6f;
    c->sheen_color = lin(1, 1, 1);
    t3_geometry *dome = t3_sphere_geometry_new_ex(0.2f, 24, 12, 0, 6.2831853f, 0, 1.5707963f);
    part(h, dome, c, 0, 0, 0);
    t3_release(dome);
    blob(h, c, 0.17f, 0.018f, 0.14f, 0, 0.01f, 0.17f); /* the bill */
    t3_material *w = phys(lin(1, 1, 1), 0.5f, 0);
    blob(h, w, 0.03f, 0.02f, 0.03f, 0, 0.2f, 0);
    t3_release(w);
    t3_release(c);
    break;
  }
  case HAT_CROWN: {
    t3_material *gold = phys(lin(1, 0.78f, 0.3f), 0.22f, 1);
    t3_geometry *ring = t3_cylinder_geometry_new(0.15f, 0.14f, 0.1f, 24, 1, false);
    part(h, ring, gold, 0, 0.04f, 0);
    t3_release(ring);
    t3_geometry *stud = t3_cone_geometry_new(0.035f, 0.1f, 8, 1, false);
    t3_material *gem = phys(lin(0.9f, 0.1f, 0.2f), 0.05f, 0);
    gem->iridescence = 0.6f;
    gem->clearcoat = 1;
    for (int k = 0; k < 5; k++) {
      float a = k * 1.2566371f;
      part(h, stud, gold, 0.145f * cw_sin(a), 0.13f, 0.145f * cw_cos(a));
      blob(h, gem, 0.022f, 0.022f, 0.022f, 0.15f * cw_sin(a), 0.05f, 0.15f * cw_cos(a));
    }
    t3_release(stud);
    t3_release(gem);
    t3_release(gold);
    break;
  }
  case HAT_PARTY: {
    t3_material *c = phys(lin(1, 0.45f, 0.75f), 0.4f, 0);
    c->clearcoat = 0.8f;
    t3_geometry *cone = t3_cone_geometry_new(0.11f, 0.32f, 24, 1, false);
    t3_mesh *k = part(h, cone, c, 0, 0.15f, 0);
    rot(&k->base, -0.15f, 0, 0.12f);
    t3_release(cone);
    t3_material *pom = phys(lin(1, 0.9f, 0.3f), 0.8f, 0);
    pom->sheen = 1;
    pom->sheen_color = lin(1, 1, 0.8f);
    blob(h, pom, 0.05f, 0.05f, 0.05f, 0.04f, 0.31f, -0.05f);
    t3_release(pom);
    t3_release(c);
    break;
  }
  case HAT_BEANIE: {
    t3_material *c = phys(tc, 0.9f, 0);
    tex_apply(c, TEX_FUR, 4, 0.8f, 1);
    c->sheen = 1;
    c->sheen_color = lin(1, 1, 1);
    t3_geometry *dome = t3_sphere_geometry_new_ex(0.21f, 24, 12, 0, 6.2831853f, 0, 1.6f);
    part(h, dome, c, 0, -0.03f, 0);
    t3_release(dome);
    t3_material *w = phys(lin(0.97f, 0.97f, 0.95f), 0.95f, 0);
    w->sheen = 1;
    w->sheen_color = lin(1, 1, 1);
    blob(h, w, 0.075f, 0.075f, 0.075f, 0, 0.2f, 0);
    t3_geometry *cuff = t3_torus_geometry_new(0.2f, 0.035f, 10, 32, 6.2831853f);
    t3_mesh *cm = part(h, cuff, w, 0, -0.01f, 0);
    rot(&cm->base, 1.5707963f, 0, 0);
    t3_release(cuff);
    t3_release(w);
    t3_release(c);
    break;
  }
  case HAT_TOPHAT: {
    t3_material *c = phys(lin(0.05f, 0.05f, 0.06f), 0.35f, 0);
    c->sheen = 0.8f;
    c->sheen_color = lin(0.4f, 0.4f, 0.45f);
    t3_geometry *brim = t3_cylinder_geometry_new(0.22f, 0.22f, 0.02f, 32, 1, false);
    part(h, brim, c, 0, 0.01f, 0);
    t3_geometry *crown = t3_cylinder_geometry_new(0.13f, 0.14f, 0.24f, 32, 1, false);
    part(h, crown, c, 0, 0.13f, 0);
    t3_material *band = phys(tc, 0.3f, 0);
    band->clearcoat = 1;
    t3_geometry *bg = t3_cylinder_geometry_new(0.142f, 0.142f, 0.04f, 32, 1, false);
    part(h, bg, band, 0, 0.04f, 0);
    t3_release(bg);
    t3_release(band);
    t3_release(brim);
    t3_release(crown);
    t3_release(c);
    break;
  }
  default: break;
  }
}

/* ── shapes: lofts, tubes and flaps ────────────────────────────────────
 * The pug and the cat are sculpted from a few smooth shapes rather than
 * spheres and cylinders stuck together: a loft (a run of rounded
 * cross-sections, the body), a tube along a smooth path with rounded ends
 * (legs, the tail, harness straps) and deformed spheres (the head, ears).
 * Every shape's seam (where its uv wraps) gets one normal on both sides, so
 * no shape shows a crease along it. */
typedef struct wkey { int32_t x, y, z, i; } wkey;
static int wkey_cmp(const void *a, const void *b) {
  const wkey *p = a, *q = b;
  if (p->x != q->x) return p->x < q->x ? -1 : 1;
  if (p->y != q->y) return p->y < q->y ? -1 : 1;
  if (p->z != q->z) return p->z < q->z ? -1 : 1;
  return p->i < q->i ? -1 : p->i > q->i;
}
static void weld_normals(t3_geometry *g) {
  t3_attribute *pa = g->attributes[T3_ATTR_POSITION], *na = g->attributes[T3_ATTR_NORMAL];
  if (!pa || !na) return;
  int n = pa->count;
  const float *P = pa->array;
  float *N = na->array;
  wkey *k = malloc(sizeof *k * (size_t)n);
  for (int i = 0; i < n; i++)
    k[i] = (wkey){ (int32_t)lrintf(P[i * 3] * 2e4f), (int32_t)lrintf(P[i * 3 + 1] * 2e4f), (int32_t)lrintf(P[i * 3 + 2] * 2e4f), i };
  qsort(k, (size_t)n, sizeof *k, wkey_cmp);
  for (int a = 0; a < n;) {
    int b = a;
    float s[3] = { 0, 0, 0 };
    while (b < n && k[b].x == k[a].x && k[b].y == k[a].y && k[b].z == k[a].z) {
      for (int c = 0; c < 3; c++) s[c] += N[k[b].i * 3 + c];
      b++;
    }
    float l = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
    if (b - a > 1 && l > 1e-8f)
      for (int j = a; j < b; j++)
        for (int c = 0; c < 3; c++) N[k[j].i * 3 + c] = s[c] / l;
    a = b;
  }
  free(k);
  na->version++;
}
static t3_geometry *geo_make(float *pos, float *uv, int nv, uint32_t *idx, int ni) {
  t3_geometry *g = t3_geometry_new();
  t3_attribute *a = t3_attribute_new(T3_FLOAT32, pos, nv, 3);
  t3_geometry_set_attribute(g, T3_ATTR_POSITION, a);
  t3_release(a);
  a = t3_attribute_new(T3_FLOAT32, uv, nv, 2);
  t3_geometry_set_attribute(g, T3_ATTR_UV, a);
  t3_release(a);
  a = t3_attribute_new(T3_UINT32, idx, ni, 1);
  t3_geometry_set_index(g, a);
  t3_release(a);
  t3_geometry_compute_vertex_normals(g);
  weld_normals(g);
  free(pos), free(uv), free(idx);
  return g;
}
/* the grid's triangles: rows of (cols + 1) vertices, outward when a row's
 * points turn from its first axis to its second and the rows run along the
 * third (x, y, z) */
static uint32_t *grid_index(int rows, int cols, int *ni) {
  uint32_t *ix = malloc(sizeof *ix * (size_t)(rows - 1) * cols * 6);
  int n = 0;
  for (int i = 0; i + 1 < rows; i++)
    for (int j = 0; j < cols; j++) {
      uint32_t a = (uint32_t)(i * (cols + 1) + j), b = a + 1, c = a + (uint32_t)(cols + 1), d = c + 1;
      ix[n++] = a, ix[n++] = b, ix[n++] = c;
      ix[n++] = b, ix[n++] = d, ix[n++] = c;
    }
  *ni = n;
  return ix;
}
static float sq(float x) { return x * x; }
static float gs(float t, float c, float s) { return cw_exp(-sq((t - c) / s)); }
static float se(float c, float e) { return c < 0 ? -cw_pow(-c, 2 / e) : cw_pow(c, 2 / e); } /* a superellipse's coordinate */

/* a loft along z: each section a superellipse (half width w, its top ht and
 * its bottom hb from cy), the ends closed to a point; section(t) for t 0..1 */
typedef struct sect { float z, cy, w, ht, hb; } sect;
typedef void (*sect_fn)(float t, sect *o);
static t3_geometry *geo_loft(sect_fn f, int rows, int cols, float ex) {
  int nv = rows * (cols + 1);
  float *p = malloc(sizeof *p * 3 * (size_t)nv), *uv = malloc(sizeof *uv * 2 * (size_t)nv);
  for (int i = 0; i < rows; i++) {
    float t = 0.5f - 0.5f * cw_cos(3.1415927f * (float)i / (float)(rows - 1)); /* closer rows at the ends */
    sect s;
    f(t, &s);
    for (int j = 0; j <= cols; j++) {
      int jj = j == cols ? 0 : j; /* the seam: the very same point */
      float th = -1.5707963f + 6.2831853f * (float)jj / (float)cols, c = cw_cos(th), sn = cw_sin(th);
      float *q = p + (size_t)(i * (cols + 1) + j) * 3, *w = uv + (size_t)(i * (cols + 1) + j) * 2;
      q[0] = s.w * se(c, ex);
      q[1] = s.cy + (sn > 0 ? s.ht : s.hb) * se(sn, ex);
      q[2] = s.z;
      w[0] = t * 3, w[1] = 0.5f + 0.5f * sn; /* v: belly (0) to back (1), as the coat map runs */
    }
  }
  int ni;
  uint32_t *ix = grid_index(rows, cols, &ni);
  return geo_make(p, uv, nv, ix, ni);
}

/* a tube along a Catmull-Rom path through ctrl (radius rad at each), sub
 * samples a span, rounded ends where asked; flat < 1 squashes the section
 * along the path's first normal (a strap: n0 is that normal at the start) */
static t3_vec3 v3_(float x, float y, float z) { return (t3_vec3){ x, y, z }; }
static t3_vec3 vadd(t3_vec3 a, t3_vec3 b) { return v3_(a.x + b.x, a.y + b.y, a.z + b.z); }
static t3_vec3 vsub(t3_vec3 a, t3_vec3 b) { return v3_(a.x - b.x, a.y - b.y, a.z - b.z); }
static t3_vec3 vmul(t3_vec3 a, float k) { return v3_(a.x * k, a.y * k, a.z * k); }
static float vdot(t3_vec3 a, t3_vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static t3_vec3 vcross(t3_vec3 a, t3_vec3 b) { return v3_(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static t3_vec3 vnorm(t3_vec3 a) {
  float l = sqrtf(vdot(a, a));
  return l > 1e-9f ? vmul(a, 1 / l) : v3_(0, 1, 0);
}
static t3_vec3 crom(t3_vec3 p0, t3_vec3 p1, t3_vec3 p2, t3_vec3 p3, float t) {
  float t2 = t * t, t3 = t2 * t;
  t3_vec3 r;
  r.x = 0.5f * (2 * p1.x + (-p0.x + p2.x) * t + (2 * p0.x - 5 * p1.x + 4 * p2.x - p3.x) * t2 + (-p0.x + 3 * p1.x - 3 * p2.x + p3.x) * t3);
  r.y = 0.5f * (2 * p1.y + (-p0.y + p2.y) * t + (2 * p0.y - 5 * p1.y + 4 * p2.y - p3.y) * t2 + (-p0.y + 3 * p1.y - 3 * p2.y + p3.y) * t3);
  r.z = 0.5f * (2 * p1.z + (-p0.z + p2.z) * t + (2 * p0.z - 5 * p1.z + 4 * p2.z - p3.z) * t2 + (-p0.z + 3 * p1.z - 3 * p2.z + p3.z) * t3);
  return r;
}
enum { TUBE_MAX = 256, CAP_ROWS = 6 };
static t3_geometry *geo_tube(const t3_vec3 *ctrl, const float *rad, int nc, int sub, int cols, bool cap0, bool cap1, float flat, t3_vec3 n0) {
  t3_vec3 P[TUBE_MAX];
  float R[TUBE_MAX];
  int np = 0;
  for (int k = 0; k + 1 < nc; k++)
    for (int s = 0; s < sub && np < TUBE_MAX - 1; s++) {
      float t = (float)s / (float)sub;
      t3_vec3 a = ctrl[k > 0 ? k - 1 : 0], b = ctrl[k], c = ctrl[k + 1], d = ctrl[k + 2 < nc ? k + 2 : nc - 1];
      P[np] = crom(a, b, c, d, t);
      float h = t * t * (3 - 2 * t);
      R[np++] = rad[k] + (rad[k + 1] - rad[k]) * h;
    }
  P[np] = ctrl[nc - 1], R[np++] = rad[nc - 1];
  /* frames carried along the path (no twist) */
  t3_vec3 T[TUBE_MAX], N[TUBE_MAX];
  for (int i = 0; i < np; i++) T[i] = vnorm(vsub(P[i + 1 < np ? i + 1 : i], P[i > 0 ? i - 1 : i]));
  t3_vec3 nn = vsub(n0, vmul(T[0], vdot(n0, T[0])));
  if (vdot(nn, nn) < 1e-6f) nn = fabsf(T[0].y) < 0.9f ? v3_(0, 1, 0) : v3_(1, 0, 0), nn = vsub(nn, vmul(T[0], vdot(nn, T[0])));
  N[0] = vnorm(nn);
  for (int i = 1; i < np; i++) N[i] = vnorm(vsub(N[i - 1], vmul(T[i], vdot(N[i - 1], T[i]))));
  /* the rows: the caps' shrinking rings, then the path's */
  int rows = np + (cap0 ? CAP_ROWS : 0) + (cap1 ? CAP_ROWS : 0);
  int nv = rows * (cols + 1);
  float *p = malloc(sizeof *p * 3 * (size_t)nv), *uv = malloc(sizeof *uv * 2 * (size_t)nv);
  int row = 0;
  float along = 0;
  for (int part = 0; part < 3; part++) {
    int count = part == 1 ? np : (part == 0 ? (cap0 ? CAP_ROWS : 0) : (cap1 ? CAP_ROWS : 0));
    for (int q = 0; q < count; q++) {
      int i;
      float r, off;
      if (part == 0) { /* the start cap, from its tip in */
        float a = 1.5707963f * (float)(CAP_ROWS - q) / (float)CAP_ROWS;
        i = 0, r = R[0] * cw_cos(a), off = -R[0] * cw_sin(a);
      } else if (part == 2) {
        float a = 1.5707963f * (float)(q + 1) / (float)CAP_ROWS;
        i = np - 1, r = R[np - 1] * cw_cos(a), off = R[np - 1] * cw_sin(a);
      } else {
        i = q, r = R[q], off = 0;
        if (q > 0) along += sqrtf(vdot(vsub(P[q], P[q - 1]), vsub(P[q], P[q - 1])));
      }
      t3_vec3 B = vcross(T[i], N[i]), c = vadd(P[i], vmul(T[i], off));
      for (int j = 0; j <= cols; j++) {
        int jj = j == cols ? 0 : j;
        float ph = 6.2831853f * (float)jj / (float)cols;
        t3_vec3 o = vadd(vmul(N[i], cw_cos(ph) * r * flat), vmul(B, cw_sin(ph) * r));
        float *d = p + (size_t)(row * (cols + 1) + j) * 3, *w = uv + (size_t)(row * (cols + 1) + j) * 2;
        d[0] = c.x + o.x, d[1] = c.y + o.y, d[2] = c.z + o.z;
        w[0] = (float)j / (float)cols, w[1] = (along + off) * 6;
      }
      row++;
    }
  }
  int ni;
  uint32_t *ix = grid_index(rows, cols, &ni);
  return geo_make(p, uv, nv, ix, ni);
}

/* ── pugs ─────────────────────────────────────────────────────────────
 * A cartoon pug with real anatomy: a cobby body sculpted in one piece (a
 * deep chest, a tucked waist, round haunches, a straight topline), a short
 * thick neck with its roll, a big round head (about the shoulders' width:
 * the stylised part) with a flat wrinkled face, a short black muzzle in two
 * pads, a big wet nose, big round glossy eyes set wide with two catchlights,
 * folded button ears, legs that bend at the elbow and the hock down to round
 * paws with toes, and a tail curled tight over the hip. The harness is a
 * collar and a girth strap in the team colour on a back plate carrying the
 * jet pack. Origin: the body's centre, RIDE above the ground; faces +z.
 * The whole pug is drawn PUG_VIS times its build size (world.h): it fills
 * more of its hitbox (PHX/PHY/PHZ), which never changed. */
/* the skull: a sphere pushed into a pug's head. Broad, flat on top, a flat
 * face, a brow ridge over the eyes, cheek pads, the forehead creases cut in.
 * The seam is at the back; the uv stays the sphere's, so the head map's mask
 * lands on the face. */
static float pug_skull_r(float x, float y, float z) { /* the skull's radius along the unit direction (x, y, z) */
  float r = 1;
    if (y > 0) r -= 0.1f * y * y * y;                                      /* a round dome, a little flat on top */
    r += 0.08f * (1 - y * y) * x * x;                                      /* broad cheeks */
    if (z > 0.55f) r -= 0.5f * (z - 0.55f) * (z - 0.55f);                  /* the flat face */
    if (y < -0.3f && z < 0.3f) r -= 0.12f * (-0.3f - y) * (0.3f - z);       /* the jaw tucks under */
    for (int sd = -1; sd <= 1; sd += 2) {
      float bx = x - sd * 0.42f, by = y - 0.38f, bz = z - 0.8f;            /* the brow ridge */
      r += 0.06f * cw_exp(-(bx * bx * 1.4f + by * by * 6 + bz * bz) / 0.05f);
      float cx = x - sd * 0.6f, cy = y + 0.3f, cz = z - 0.66f;             /* cheek pads */
      r += 0.1f * cw_exp(-(cx * cx + cy * cy + cz * cz) / 0.07f);
      float mx = x - sd * 0.2f, my = y + 0.42f, mz = z - 0.88f;            /* the muzzle: two pads */
      r += 0.22f * cw_exp(-(mx * mx * 1.6f + my * my + mz * mz) / 0.05f);
      float sx = x - sd * 0.42f, sy = y - 0.12f, sz = z - 0.86f;           /* the eye sockets */
      r -= 0.05f * cw_exp(-(sx * sx + sy * sy * 1.3f + sz * sz) / 0.03f);
    }
    r -= 0.05f * pug_crease(x, y, z);                                      /* the creases */
  return r;
}
static t3_geometry *pug_skull_at(int ws, int hs) {
  t3_geometry *g = t3_sphere_geometry_new_ex(1, ws, hs, 4.712389f, 6.2831853f, 0, 3.1415927f);
  t3_attribute *pa = g->attributes[T3_ATTR_POSITION];
  float *p = pa->array;
  for (int i = 0; i < pa->count; i++) {
    float x = p[i * 3], y = p[i * 3 + 1], z = p[i * 3 + 2];
    float r = pug_skull_r(x, y, z);
    p[i * 3] = x * r, p[i * 3 + 1] = y * r, p[i * 3 + 2] = z * r;
  }
  t3_geometry_compute_vertex_normals(g);
  weld_normals(g);
  return g;
}
static t3_geometry *pug_skull(void) {
  static t3_geometry *skull;
  if (!skull) skull = with_light(pug_skull_at(96, 72), pug_skull_at(32, 24));
  return t3_retain(skull);
}

/* a fur material over a coat map, with the fine fur normal and ao */
static t3_material *coat_mat(t3_texture *map, const float rgb[3], float ru, float rv) {
  t3_material *m = phys(lin(1, 1, 1), 0.8f, 0);
  tex_apply_uv(m, TEX_FUR, ru, rv, 0.5f, 1);
  t3_material_set_texture(m, T3_MAP, map);
  m->sheen = 1;
  m->sheen_color = lin(0.45f + rgb[0] * 0.5f, 0.45f + rgb[1] * 0.5f, 0.45f + rgb[2] * 0.5f);
  m->sheen_roughness = 0.45f;
  return m;
}

/* the body: rump (t 0) to the chest's front (t 1) */
static void pug_body_sect(float t, sect *o) {
  float eb = t < 0.26f ? sqrtf(1 - sq(1 - t / 0.26f)) : 1;          /* the round rump */
  float ef = t > 0.72f ? sqrtf(fmaxf(0, 1 - sq((t - 0.72f) / 0.28f))) : 1; /* the chest's front */
  float e = eb * ef;
  o->z = -0.4f + 0.7f * t;
  o->w = e * (0.168f + 0.04f * gs(t, 0.7f, 0.17f) + 0.02f * gs(t, 0.17f, 0.13f) - 0.012f * gs(t, 0.44f, 0.1f));
  o->ht = e * (0.145f + 0.02f * gs(t, 0.74f, 0.18f));
  o->hb = e * (0.12f + 0.065f * gs(t, 0.74f, 0.15f) - 0.03f * gs(t, 0.42f, 0.13f));
  o->cy = 0.035f + 0.04f * gs(t, 1.0f, 0.24f);
}
static t3_geometry *pug_body_geo(void) {
  static t3_geometry *g;
  if (!g) g = with_light(geo_loft(pug_body_sect, 40, 48, 2.3f), geo_loft(pug_body_sect, 12, 14, 2.3f));
  return t3_retain(g);
}
/* a strap round the body at t, out by gap: its centre line on the body's section */
static t3_geometry *pug_girth(float t, float gap, float width, int cols) {
  sect s;
  pug_body_sect(t, &s);
  enum { K = 24 };
  t3_vec3 c[K + 1];
  float r[K + 1];
  for (int j = 0; j <= K; j++) {
    float th = -1.5707963f + 6.2831853f * (float)(j % K) / K, co = cw_cos(th), sn = cw_sin(th);
    c[j] = v3_((s.w + gap) * se(co, 2.3f), s.cy + ((sn > 0 ? s.ht : s.hb) + gap) * se(sn, 2.3f), s.z);
    r[j] = width;
  }
  return geo_tube(c, r, K + 1, 3, cols, false, false, 0.3f, v3_(0, -1, 0));
}
/* legs, in their pivot's space: front (elbow back, the wrist under it) and
 * hind (the knee forward, the hock back); the paw's sole at -foot */
static t3_geometry *pug_leg_geo(bool front, bool light) {
  static t3_geometry *G[2][2];
  t3_geometry **g = &G[front][light];
  if (!*g) {
    int cols = light ? 8 : 18, sub = light ? 2 : 6;
    if (front) {
      const t3_vec3 c[] = { { 0, 0.03f, 0.0f }, { 0, -0.1f, -0.012f }, { 0, -0.2f, 0.004f }, { 0, -0.255f, 0.018f } };
      const float r[] = { 0.07f, 0.056f, 0.045f, 0.043f };
      *g = geo_tube(c, r, 4, sub, cols, true, true, 1, v3_(0, 0, 1));
    } else {
      const t3_vec3 c[] = { { 0, 0.02f, -0.01f }, { 0, -0.1f, 0.045f }, { 0, -0.19f, -0.035f }, { 0, -0.265f, -0.012f } };
      const float r[] = { 0.075f, 0.058f, 0.043f, 0.042f };
      *g = geo_tube(c, r, 4, sub, cols, true, true, 1, v3_(0, 0, 1));
    }
    if (!light) with_light(*g, pug_leg_geo(front, true));
  }
  return t3_retain(*g);
}
/* the tail: up off the rump and round in a tight curl lying on the hip */
static t3_geometry *pug_tail_geo(bool light) {
  static t3_geometry *G[2];
  if (!G[light]) {
    enum { K = 20 };
    t3_vec3 c[K];
    float r[K];
    for (int k = 0; k < K; k++) {
      float s = (float)k / (K - 1), ph = s * 6.2831853f * 1.2f, R = 0.062f * (1 - 0.62f * s);
      c[k] = v3_(0.03f * s, 0.07f - R * cw_cos(ph), 0.025f - R * cw_sin(ph) * -1);
      r[k] = 0.04f * (1 - 0.5f * s);
    }
    c[0] = v3_(0, 0.0f, 0.03f);
    G[light] = geo_tube(c, r, K, light ? 1 : 3, light ? 8 : 14, true, true, 1, v3_(1, 0, 0));
    if (!light) with_light(G[0], pug_tail_geo(true));
  }
  return t3_retain(G[light]);
}
/* a button ear, in the head's space (unscaled): a soft flap that lies on the
 * skull from its root at the top corner down and forward to its tip beside
 * the brow, its root folded up off the head. Built on the skull's own
 * surface (pug_skull_r), so it hugs the head from every side. */
#define SKULL_SX 0.172f
#define SKULL_SY 0.152f
#define SKULL_SZ 0.16f
#define SKULL_DY 0.02f
static t3_vec3 skull_at(t3_vec3 d, float out) { /* the point on the skull along d, out of it by out (head units) */
  d = vnorm(d);
  float r = pug_skull_r(d.x, d.y, d.z);
  t3_vec3 p = v3_(d.x * r * SKULL_SX, d.y * r * SKULL_SY + SKULL_DY, d.z * r * SKULL_SZ);
  t3_vec3 n = vnorm(v3_(d.x / SKULL_SX, d.y / SKULL_SY, d.z / SKULL_SZ));
  return vadd(p, vmul(n, out));
}
static t3_geometry *pug_ear_geo(int sd, bool light) {
  static t3_geometry *G[2][2];
  t3_geometry **g = &G[sd > 0][light];
  if (!*g) {
    enum { K = 7 };
    const t3_vec3 root = v3_(sd * 0.66f, 0.7f, 0.12f), tip = v3_(sd * 0.9f, 0.18f, 0.42f);
    t3_vec3 c[K];
    float r[K];
    for (int k = 0; k < K; k++) {
      float v = (float)k / (K - 1);
      t3_vec3 d = vadd(vmul(root, 1 - v), vmul(tip, v));
      c[k] = skull_at(d, 0.006f + 0.008f * (1 - v) * (1 - v) + 0.004f * v * v); /* the root's fold a little up off the head */
      r[k] = 0.042f * (1 - 0.7f * v * v) + 0.004f;
    }
    t3_vec3 n0 = vnorm(v3_(root.x / SKULL_SX, root.y / SKULL_SY, root.z / SKULL_SZ));
    *g = geo_tube(c, r, K, light ? 1 : 4, light ? 8 : 16, true, true, 0.24f, n0);
    if (!light) with_light(*g, pug_ear_geo(sd, true));
  }
  return t3_retain(*g);
}

void pug_build(pug_model *m, int team, pug_look look) {
  memset(m, 0, sizeof *m);
  m->look = look;
  m->team = team;
  m->root = t3_group_new();
  int coat = look.coat % PUG_KINDS;
  bool black = coat == PUG_BLACK;
  const float *cc = COAT[coat];
  t3_material *skin = coat_mat(tex_pug_body(coat, cc, CHEST[coat], black), cc, 6, 5);
  t3_material *plain = fur(cc, 1);
  t3_material *chest = fur(CHEST[coat], 1);
  t3_material *head_m = coat_mat(tex_pug_head(coat, cc, black), cc, 10, 6);
  float mk = black ? 0.12f : 0.3f;
  t3_material *mask = phys(lin(mk, mk * 0.82f, mk * 0.76f), 0.6f, 0);
  tex_apply(mask, TEX_FUR, 4, 0.35f, 1);
  mask->sheen = 1;
  mask->sheen_color = lin(0.32f, 0.28f, 0.28f);
  mask->sheen_roughness = 0.3f;
  /* the ears: dark velvet, the light comes through warm at the edges */
  t3_material *ear_m = phys(lin(mk * 1.15f, mk * 0.98f, mk * 0.92f), 0.68f, 0);
  ear_m->sheen = 1;
  ear_m->sheen_color = lin(0.55f, 0.34f, 0.28f);
  ear_m->sheen_roughness = 0.25f;
  /* the nose: wet leather */
  t3_material *nose = phys(lin(0.02f, 0.018f, 0.02f), 0.25f, 0);
  nose->clearcoat = 1;
  nose->clearcoat_roughness = 0.08f;
  t3_material *dark = phys(lin(0.004f, 0.004f, 0.005f), 0.5f, 0);
  /* the eye: a warm brown iris under a wet cornea, a big black pupil, white
   * at the corners, two catchlights */
  t3_material *eye = phys(lin(0.42f, 0.22f, 0.09f), 0.04f, 0);
  eye->clearcoat = 1;
  eye->clearcoat_roughness = 0.01f;
  t3_material *pupil = phys(lin(0.006f, 0.005f, 0.005f), 0.04f, 0);
  pupil->clearcoat = 1;
  pupil->clearcoat_roughness = 0.01f;
  t3_material *white = phys(lin(0.9f, 0.86f, 0.8f), 0.12f, 0);
  white->clearcoat = 1;
  t3_material *glint = emissive(1, 1, 1, 2.5f);
  m->eye_glint = glint;
  t3_material *pink = phys(lin(0.95f, 0.42f, 0.48f), 0.3f, 0);
  pink->clearcoat = 0.7f;
  t3_material *nail = phys(lin(0.1f, 0.085f, 0.08f), 0.35f, 0);
  nail->clearcoat = 0.5f;
  t3_material *pad = phys(lin(0.06f, 0.05f, 0.05f), 0.55f, 0);
  t3_color tc = lin(TEAM_RGB[team][0], TEAM_RGB[team][1], TEAM_RGB[team][2]);
  float hk = look.harness == 0 ? 1 : look.harness == 1 ? 0.55f : 1.25f;
  t3_material *lacquer = phys((t3_color){ tc.r * hk, tc.g * hk, tc.b * hk }, 0.38f, 0.05f);
  lacquer->clearcoat = 0.8f;
  lacquer->clearcoat_roughness = 0.12f;
  t3_material *steel = phys(lin(0.85f, 0.86f, 0.9f), 0.22f, 1);
  tex_apply(steel, TEX_METAL, 1, 0.3f, 1);
  steel->roughness = 0.3f;
  t3_material *buckle = phys(lin(0.95f, 0.85f, 0.55f), 0.25f, 1);

  /* the body on a squash pivot at the ground (drawn PUG_VIS times its size),
   * and a roll pivot for turns */
  m->body = pivot(m->root, 0, -RIDE, 0);
  m->body->scale = (t3_vec3){ PUG_VIS, PUG_VIS, PUG_VIS };
  m->roll = pivot(m->body, 0, RIDE, 0);
  t3_object *b = m->roll;
  t3_geometry *bg = pug_body_geo();
  part(b, bg, skin, 0, 0, 0);
  t3_release(bg);
  /* the chest's lighter bib and the neck, a short thick one with a roll */
  blob(b, chest, 0.15f, 0.13f, 0.1f, 0, -0.03f, 0.22f);
  blob(b, plain, 0.155f, 0.15f, 0.14f, 0, 0.13f, 0.22f);
  t3_geometry *roll = t3_torus_geometry_new(0.15f, 0.026f, 12, 36, 6.2831853f);
  t3_mesh *nr = part(b, roll, plain, 0, 0.15f, 0.27f);
  t3_object_set_rotation(&nr->base, -0.55f, 0, 0);
  t3_release(roll);
  if (!black) blob(b, mask, 0.022f, 0.008f, 0.2f, 0, 0.19f, -0.15f); /* the trace down the spine */
  /* legs: shoulder and thigh, the leg bending down to a paw with four toes */
  for (int k = 0; k < 4; k++) {
    float sx = k & 1 ? 1.0f : -1.0f;
    bool front = k < 2;
    float py = front ? -0.05f : -0.03f, foot = 0.36f + py; /* the sole on the ground */
    m->leg[k] = pivot(b, sx * (front ? 0.118f : 0.122f), py, front ? 0.17f : -0.26f);
    t3_object *L = m->leg[k];
    if (front) blob(L, plain, 0.072f, 0.1f, 0.085f, 0, 0.02f, 0);   /* the shoulder */
    else blob(L, skin, 0.085f, 0.11f, 0.1f, sx * 0.008f, 0.03f, 0.0f); /* the thigh */
    t3_geometry *lg = pug_leg_geo(front, false);
    part(L, lg, plain, 0, 0, 0);
    t3_release(lg);
    t3_material *pm = black ? plain : chest;
    float pz = front ? 0.03f : 0.0f;
    blob(L, pm, 0.05f, 0.032f, 0.06f, 0, -foot + 0.032f, pz);                     /* the paw */
    blob(L, pad, 0.04f, 0.006f, 0.045f, 0, -foot + 0.006f, pz);                   /* its pad */
    for (int t = 0; t < 4; t++) {
      float tx = (t - 1.5f) * 0.022f, tz = pz + 0.048f - fabsf(t - 1.5f) * 0.008f;
      blob(L, pm, 0.016f, 0.02f, 0.02f, tx, -foot + 0.02f, tz);
      blob(L, nail, 0.006f, 0.006f, 0.008f, tx, -foot + 0.012f, tz + 0.018f);
    }
  }
  /* the tail: a tight curl over the hip */
  m->tail = pivot(b, 0, 0.15f, -0.36f);
  t3_geometry *tg = pug_tail_geo(false);
  t3_mesh *tm = part(m->tail, tg, plain, 0, 0, 0);
  t3_object_set_rotation(&tm->base, -0.25f, 0, 0.95f); /* the curl lies over to one side, on the hip */
  t3_release(tg);
  /* the harness: a collar, a girth strap behind the front legs, a back
   * plate between them and a buckle on the chest */
  t3_geometry *gb = pug_girth(0.6f, 0.006f, 0.046f, 10);
  part(b, gb, lacquer, 0, 0, 0);
  t3_release(gb);
  t3_geometry *col = t3_torus_geometry_new(0.16f, 0.028f, 10, 40, 6.2831853f);
  t3_mesh *cm = part(b, col, lacquer, 0, 0.13f, 0.25f);
  cm->base.scale = (t3_vec3){ 1, 1, 0.7f };
  t3_object_set_rotation(&cm->base, -0.6f, 0, 0);
  t3_release(col);
  blob(b, buckle, 0.028f, 0.028f, 0.012f, 0, 0.02f, 0.37f);
  t3_geometry *plate = geo_rounded_box(0.22f, 0.035f, 0.3f, 0.016f, 2);
  t3_mesh *pl = part(b, plate, lacquer, 0, 0.195f, -0.06f);
  t3_object_set_rotation(&pl->base, 0.02f, 0, 0);
  t3_release(plate);
  /* the jet pack: twin canisters on the plate, nozzles glowing, a flame behind */
  m->pack = pivot(b, 0, 0.27f, -0.06f);
  t3_geometry *can = t3_cylinder_geometry_new(0.06f, 0.06f, 0.26f, 18, 1, false);
  t3_geometry *nozzle = t3_cylinder_geometry_new(0.042f, 0.06f, 0.065f, 16, 1, false);
  t3_material *noz = phys(lin(0.25f, 0.25f, 0.28f), 0.35f, 1);
  noz->emissive = lin(1, 0.45f, 0.1f);
  noz->emissive_intensity = 0.4f;
  m->flame_mat = noz;
  for (int sd = -1; sd <= 1; sd += 2) {
    t3_mesh *c = part(m->pack, can, steel, sd * 0.075f, 0.0f, 0);
    t3_object_set_rotation(&c->base, 1.5707963f, 0, 0);
    blob(m->pack, steel, 0.06f, 0.06f, 0.06f, sd * 0.075f, 0.0f, 0.13f);
    t3_mesh *n = part(m->pack, nozzle, noz, sd * 0.075f, 0.0f, -0.16f);
    t3_object_set_rotation(&n->base, 1.5707963f, 0, 0);
    blob(m->pack, lacquer, 0.062f, 0.062f, 0.024f, sd * 0.075f, 0.0f, 0.05f);
  }
  t3_release(can);
  t3_release(nozzle);
  m->flame = pivot(m->pack, 0, 0.0f, -0.21f);
  t3_material *fl = t3_mesh_basic_material_new(0xffffff);
  fl->color = lin(1, 0.55f, 0.15f);
  fl->transparent = true;
  fl->opacity = 0.9f;
  fl->blending = T3_ADDITIVE_BLENDING;
  fl->depth_write = false;
  t3_material *core = t3_mesh_basic_material_new(0xffffff);
  core->color = lin(1, 0.95f, 0.75f);
  core->transparent = true;
  core->blending = T3_ADDITIVE_BLENDING;
  core->depth_write = false;
  t3_geometry *cone = t3_cone_geometry_new(0.055f, 0.4f, 16, 1, true);
  t3_geometry *cone2 = t3_cone_geometry_new(0.032f, 0.25f, 12, 1, true);
  for (int sd = -1; sd <= 1; sd += 2) {
    t3_mesh *f1 = part(m->flame, cone, fl, sd * 0.075f, 0, -0.2f);
    t3_object_set_rotation(&f1->base, -1.5707963f, 0, 0);
    f1->base.cast_shadow = false;
    f1->base.render_order = 5;
    t3_mesh *f2 = part(m->flame, cone2, core, sd * 0.075f, 0, -0.12f);
    t3_object_set_rotation(&f2->base, -1.5707963f, 0, 0);
    f2->base.cast_shadow = false;
    f2->base.render_order = 6;
  }
  t3_release(cone);
  t3_release(cone2);
  t3_release(fl);
  t3_release(core);
  m->flame->visible = false;

  /* the head: big and round (the cartoon's part), on the neck. Its pieces
   * are laid out at the old head's size and the pivot scales them by
   * PUG_HEAD_K (world.c never scales it) */
  m->head = pivot(b, 0, PUG_HEAD_Y, PUG_HEAD_Z);
  m->head->scale = (t3_vec3){ PUG_HEAD_K, PUG_HEAD_K, PUG_HEAD_K };
  t3_object *h = m->head;
  t3_geometry *skull = pug_skull();
  t3_mesh *sk = part(h, skull, head_m, 0, 0.02f, 0.0f);
  sk->base.scale = (t3_vec3){ 0.172f, 0.152f, 0.16f };
  t3_release(skull);
  /* the nose: big, wet, two nostrils, a dark valley under the nose roll */
  blob(h, nose, 0.036f, 0.024f, 0.02f, 0, -0.006f, 0.16f);
  for (int sd = -1; sd <= 1; sd += 2) blob(h, dark, 0.009f, 0.0065f, 0.005f, sd * 0.014f, -0.01f, 0.177f);
  blob(h, glint, 0.008f, 0.003f, 0.002f, 0.008f, 0.012f, 0.172f)->base.cast_shadow = false;
  t3_geometry *fold = t3_torus_geometry_new(0.044f, 0.014f, 8, 24, 3.1415927f);
  t3_mesh *nf = part(h, fold, mask, 0, 0.016f, 0.146f);
  t3_object_set_rotation(&nf->base, -0.4f, 0, 0);
  nf->base.scale = (t3_vec3){ 1, 0.8f, 1 };
  t3_release(fold);
  blob(h, dark, 0.04f, 0.008f, 0.015f, 0, 0.016f, 0.15f);
  /* jowls: they hang below the jaw line */
  for (int sd = -1; sd <= 1; sd += 2) blob(h, mask, 0.034f, 0.032f, 0.03f, sd * 0.05f, -0.07f, 0.112f);
  /* the underbite: a jaw that juts a touch, a lower lip, the tongue tip */
  m->jaw = pivot(h, 0, -0.088f, 0.09f);
  blob(m->jaw, mask, 0.05f, 0.022f, 0.05f, 0, 0, 0.03f);
  blob(m->jaw, dark, 0.04f, 0.008f, 0.014f, 0, 0.01f, 0.07f);
  m->tongue = pivot(m->jaw, 0.01f, 0.008f, 0.066f);
  blob(m->tongue, pink, 0.022f, 0.008f, 0.022f, 0, 0, 0.004f);
  /* eyes: big and round, set wide in the flat face under the brow, wet;
   * lids that droop a little (the upper one blinks and squints) */
  static t3_geometry *EYE, *LID_UP, *LID_LO; /* shared by every pug, with light stand-ins */
  if (!EYE) {
    EYE = with_light(t3_sphere_geometry_new(1, 28, 20), t3_sphere_geometry_new(1, 8, 6));
    LID_UP = with_light(t3_sphere_geometry_new_ex(1, 28, 10, 0, 6.2831853f, 0, 1.5707963f), t3_sphere_geometry_new_ex(1, 8, 3, 0, 6.2831853f, 0, 1.5707963f));
    LID_LO = with_light(t3_sphere_geometry_new_ex(1, 28, 10, 0, 6.2831853f, 1.5707963f, 1.5707963f),
                        t3_sphere_geometry_new_ex(1, 8, 3, 0, 6.2831853f, 1.5707963f, 1.5707963f));
  }
  t3_geometry *eg = t3_retain(EYE), *upper = t3_retain(LID_UP), *lower = t3_retain(LID_LO);
  for (int sd = -1; sd <= 1; sd += 2) {
    float ex = sd * 0.076f, ey = 0.036f, ez = 0.106f;
    t3_object *ep = pivot(h, ex, ey, ez);
    t3_object_set_rotation(ep, 0, sd * 0.36f, 0); /* they look out a little */
    t3_mesh *wc = part(ep, eg, white, 0, -0.002f, 0.004f);
    wc->base.scale = (t3_vec3){ 0.042f, 0.035f, 0.034f };
    t3_mesh *e = part(ep, eg, eye, 0, 0, 0.008f);
    e->base.scale = (t3_vec3){ 0.036f, 0.036f, 0.032f };
    t3_mesh *pu = part(ep, eg, pupil, 0, 0, 0.0395f);
    pu->base.scale = (t3_vec3){ 0.019f, 0.019f, 0.002f };
    t3_mesh *g = part(ep, eg, glint, 0.011f, 0.012f, 0.039f);
    g->base.scale = (t3_vec3){ 0.0075f, 0.0065f, 0.002f };
    g->base.cast_shadow = false;
    t3_mesh *g2 = part(ep, eg, glint, -0.008f, -0.01f, 0.039f);
    g2->base.scale = (t3_vec3){ 0.0035f, 0.003f, 0.0015f };
    g2->base.cast_shadow = false;
    t3_object *ul = pivot(ep, 0, 0, 0.008f);
    t3_mesh *lu = part(ul, upper, mask, 0, 0, 0);
    lu->base.scale = (t3_vec3){ 0.039f, 0.037f, 0.034f };
    m->lids[sd > 0] = ul;
    t3_mesh *ll = part(ep, lower, mask, 0, 0, 0.008f);
    ll->base.scale = (t3_vec3){ 0.038f, 0.035f, 0.033f };
    t3_object_set_rotation(&ll->base, 0.66f, 0, 0);
  }
  t3_release(eg);
  t3_release(upper);
  t3_release(lower);
  /* button ears at the skull's top corners, folded forward down the head;
   * each swings on its root (world.c flaps them) */
  for (int sd = -1; sd <= 1; sd += 2) {
    t3_vec3 at = skull_at(v3_(sd * 0.66f, 0.7f, 0.12f), 0.01f);
    t3_object *e = pivot(h, at.x, at.y, at.z);
    m->ear[sd > 0] = e;
    t3_geometry *eg2 = pug_ear_geo(sd, false);
    part(e, eg2, ear_m, -at.x, -at.y, -at.z);
    t3_release(eg2);
  }
  build_hat(m, look.hat, tc);
  if (m->hat) {
    m->hat->position = (t3_vec3){ 0, 0.16f, 0.0f };
    m->hat->scale = (t3_vec3){ 0.78f, 0.78f, 0.78f };
  }
  t3_release(skin);
  t3_release(plain);
  t3_release(chest);
  t3_release(head_m);
  t3_release(mask);
  t3_release(ear_m);
  t3_release(nose);
  t3_release(dark);
  t3_release(eye);
  t3_release(pupil);
  t3_release(white);
  t3_release(pink);
  t3_release(nail);
  t3_release(pad);
  t3_release(lacquer);
  t3_release(steel);
  t3_release(buckle);
  /* glint and flame_mat stay referenced by the meshes (the model reads them) */
  m->flame->visible = false; /* the far copy has no flame (world_tick shows it while boosting) */
  m->far = model_far(m->root);
  m->flame->visible = true;
  merge_leaves(m->root);
}

/* ── the cat ────────────────────────────────────────────────────────── */

/* the cat's head, a unit sphere shaped: broad fluffy cheeks, a round crown,
 * a softly flat face with a brow over the eyes and a little muzzle */
static t3_geometry *cat_head_at(int ws, int hs) {
  t3_geometry *g = t3_sphere_geometry_new(1, ws, hs);
  t3_attribute *pa = g->attributes[T3_ATTR_POSITION];
  float *p = pa->array;
  for (int i = 0; i < pa->count; i++) {
    float x = p[i * 3], y = p[i * 3 + 1], z = p[i * 3 + 2], r = 1;
    if (y > 0) r -= 0.08f * y * y * y;
    if (z > 0.62f) r -= 0.35f * sq(z - 0.62f);
    r += 0.06f * (1 - y * y) * x * x;
    for (int sd = -1; sd <= 1; sd += 2) {
      r += 0.1f * gs(sqrtf(sq(x - sd * 0.72f) + sq(y + 0.3f) + sq(z - 0.35f)), 0, 0.32f);  /* cheek ruff */
      r += 0.04f * gs(sqrtf(sq(x - sd * 0.4f) + sq(y - 0.42f) * 3 + sq(z - 0.78f)), 0, 0.22f); /* the brow */
      r -= 0.035f * gs(sqrtf(sq(x - sd * 0.38f) + sq(y - 0.15f) + sq(z - 0.86f)), 0, 0.2f);  /* the eye sockets */
    }
    r += 0.07f * gs(sqrtf(sq(x) * 2 + sq(y + 0.35f) + sq(z - 0.9f)), 0, 0.3f); /* the muzzle */
    p[i * 3] = x * r, p[i * 3 + 1] = y * r, p[i * 3 + 2] = z * r;
  }
  t3_geometry_compute_vertex_normals(g);
  weld_normals(g);
  return g;
}
static t3_geometry *cat_head_geo(void) {
  static t3_geometry *g;
  if (!g) g = with_light(cat_head_at(64, 48), cat_head_at(20, 14));
  return t3_retain(g);
}
/* a cat's ear: a tall rounded triangle, thick at its root, its front cupped
 * (the edges forward of the middle); inner: the pink lining, smaller */
static t3_geometry *cat_ear_at(bool inner, int ws, int hs) {
  t3_geometry *g = t3_sphere_geometry_new(1, ws, hs);
  t3_attribute *pa = g->attributes[T3_ATTR_POSITION];
  float *p = pa->array;
  float k = inner ? 0.7f : 1;
  for (int i = 0; i < pa->count; i++) {
    float x = p[i * 3], y = p[i * 3 + 1], z = p[i * 3 + 2];
    float t = 0.5f + 0.5f * y; /* 0 at the root, 1 at the tip */
    float w = 0.2f * k * cw_pow(1 - t, 0.75f) * (1 + 0.15f * t) + 0.012f;
    float d = (inner ? 0.02f : 0.07f) * (1 - 0.7f * t) + 0.01f;
    p[i * 3] = x * w;
    p[i * 3 + 1] = (inner ? 0.03f : -0.04f) + t * 0.4f * k;
    p[i * 3 + 2] = z * d + 0.05f * x * x * (1 - t) - 0.02f * t;
  }
  t3_geometry_compute_vertex_normals(g);
  weld_normals(g);
  return g;
}
static t3_geometry *cat_ear_geo(bool inner) {
  static t3_geometry *G[2];
  if (!G[inner]) G[inner] = with_light(cat_ear_at(inner, 20, 16), cat_ear_at(inner, 8, 6));
  return t3_retain(G[inner]);
}
/* the tail: round the body's side and back, thick and fluffy to a round tip */
static t3_geometry *cat_tail_at(bool light) {
  enum { K = 12 };
  t3_vec3 c[K];
  float r[K];
  for (int k = 0; k < K; k++) {
    float s = (float)k / (K - 1), a = 2.2f + 2.6f * s, R = RB_BASE * 0.85f;
    c[k] = v3_(RB_BASE * 0.55f + R * cw_cos(a), 0.06f * cw_sin(s * 3.1415927f), RB_BASE * 0.15f + R * cw_sin(a));
    r[k] = 0.2f - 0.05f * s + 0.02f * cw_sin(s * 9.4f);
  }
  return geo_tube(c, r, K, light ? 2 : 4, light ? 8 : 20, true, true, 1, v3_(0, 1, 0));
}
static t3_geometry *cat_tail_geo(void) {
  static t3_geometry *g;
  if (!g) g = with_light(cat_tail_at(false), cat_tail_at(true));
  return t3_retain(g);
}

void cat_build(cat_model *c) {
  memset(c, 0, sizeof *c);
  c->root = t3_group_new();
  c->body = pivot(c->root, 0, 0, 0);
  t3_material *tabby = phys(lin(1, 1, 1), 0.85f, 0);
  tex_apply_uv(tabby, TEX_TABBY, 1, 1, 0.5f, 1);
  tabby->sheen = 1;
  tabby->sheen_color = lin(1, 0.85f, 0.65f);
  tabby->sheen_roughness = 0.5f;
  t3_material *cream = phys(lin(1, 0.93f, 0.82f), 0.85f, 0);
  tex_apply(cream, TEX_FUR, 2, 0.4f, 1);
  cream->sheen = 1;
  cream->sheen_color = lin(1, 1, 0.95f);
  cream->sheen_roughness = 0.5f;
  t3_material *pink = phys(lin(1, 0.55f, 0.6f), 0.4f, 0);
  pink->clearcoat = 0.5f;
  t3_material *eye = phys(lin(0.72f, 0.85f, 0.25f), 0.05f, 0);
  eye->clearcoat = 1;
  eye->emissive = lin(0.6f, 0.75f, 0.15f);
  eye->emissive_intensity = 0.25f;
  t3_material *black = phys(lin(0.02f, 0.02f, 0.02f), 0.1f, 0);
  black->clearcoat = 1;
  t3_material *glint = emissive(1, 1, 1, 3);
  t3_material *white = phys(lin(1, 1, 1), 0.5f, 0);
  t3_material *dark = phys(lin(0.25f, 0.1f, 0.08f), 0.6f, 0);
  t3_material *mouth = phys(lin(0.45f, 0.08f, 0.1f), 0.5f, 0);

  /* the chonk: very nearly the physics sphere */
  static t3_geometry *CAT_BODY;
  if (!CAT_BODY) CAT_BODY = with_light(welded(t3_sphere_geometry_new(RB_BASE * 0.98f, 64, 40)), welded(t3_sphere_geometry_new(RB_BASE * 0.98f, 24, 16)));
  t3_geometry *bodyg = t3_retain(CAT_BODY);
  t3_mesh *bm = part(c->body, bodyg, tabby, 0, 0, 0);
  rot(&bm->base, 1.5707963f, 0, 0); /* the stripes wrap round its middle */
  t3_release(bodyg);
  blob(c->body, cream, RB_BASE * 0.72f, RB_BASE * 0.6f, RB_BASE * 0.55f, 0, -RB_BASE * 0.42f, RB_BASE * 0.38f); /* belly */
  /* tucked paws peeping out underneath, front pair forward */
  for (int k = 0; k < 4; k++) {
    float sx = k & 1 ? 1.0f : -1.0f, front = k < 2 ? 1.0f : -1.0f;
    c->paw[k] = pivot(c->body, sx * RB_BASE * 0.42f, -RB_BASE * 0.82f, front * RB_BASE * 0.45f);
    blob(c->paw[k], cream, 0.25f, 0.17f, 0.3f, 0, 0, front * 0.06f);
    for (int t = -1; t <= 1; t++) { /* toes over the front of the paw, a pink bean under each */
      blob(c->paw[k], cream, 0.075f, 0.07f, 0.075f, t * 0.085f, 0.0f, front * 0.3f);
      blob(c->paw[k], pink, 0.045f, 0.025f, 0.04f, t * 0.085f, -0.15f, front * 0.24f);
    }
    blob(c->paw[k], pink, 0.09f, 0.03f, 0.08f, 0, -0.16f, front * 0.08f);
  }
  /* the tail: thick and fluffy, wrapped round its side, a dark tip (it splays in the air) */
  c->tail = pivot(c->body, -RB_BASE * 0.55f, -RB_BASE * 0.55f, -RB_BASE * 0.7f);
  t3_geometry *tg = cat_tail_geo();
  part(c->tail, tg, tabby, 0, 0, 0);
  t3_release(tg);
  /* the head: big, round, bulging out of the front; a round face with fluffy
   * cheeks, two whisker pads and a chin, a small pink nose */
  c->head = pivot(c->body, 0, RB_BASE * 0.38f, RB_BASE * 0.6f);
  t3_object *h = c->head;
  t3_geometry *hg = cat_head_geo();
  t3_mesh *hm = part(h, hg, tabby, 0, 0, 0);
  hm->base.scale = (t3_vec3){ 0.66f, 0.56f, 0.55f };
  t3_release(hg);
  for (int s = -1; s <= 1; s += 2) {
    blob(h, cream, 0.15f, 0.12f, 0.11f, s * 0.115f, -0.2f, 0.47f);  /* whisker pads */
    blob(h, cream, 0.2f, 0.15f, 0.12f, s * 0.36f, -0.24f, 0.34f);   /* cheek fluff */
  }
  blob(h, cream, 0.12f, 0.07f, 0.09f, 0, -0.33f, 0.44f);            /* the chin */
  t3_mesh *nz = blob(h, pink, 0.065f, 0.04f, 0.04f, 0, -0.085f, 0.565f); /* the nose */
  rot(&nz->base, -0.35f, 0, 0);
  /* ears: tall, cupped, pink inside with pale tufts */
  for (int s = -1; s <= 1; s += 2) {
    t3_object *e = pivot(h, s * 0.34f, 0.38f, -0.02f);
    c->ear[s > 0] = e;
    t3_geometry *eo = cat_ear_geo(false), *ei = cat_ear_geo(true);
    t3_mesh *o = part(e, eo, tabby, 0, 0, 0);
    rot(&o->base, 0, -s * 0.3f, 0);
    t3_mesh *in = part(e, ei, pink, 0, 0.0f, 0.028f);
    rot(&in->base, 0, -s * 0.3f, 0);
    t3_release(eo);
    t3_release(ei);
    t3_mesh *tuft = blob(e, cream, 0.035f, 0.1f, 0.03f, s * 0.02f, 0.1f, 0.06f);
    rot(&tuft->base, 0, 0, -s * 0.3f);
  }
  /* eyes: open (half-lidded, unimpressed), angry (wide, tiny pupils), dizzy (spirals) */
  c->eyes_open = pivot(h, 0, 0, 0);
  c->eyes_angry = pivot(h, 0, 0, 0);
  c->eyes_dizzy = pivot(h, 0, 0, 0);
  t3_geometry *spiral = t3_torus_geometry_new(0.07f, 0.014f, 6, 24, 9.0f);
  for (int s = -1; s <= 1; s += 2) {
    float ex = s * 0.24f, ey = 0.1f, ez = 0.44f;
    blob(c->eyes_open, eye, 0.145f, 0.135f, 0.085f, ex, ey, ez);
    blob(c->eyes_open, black, 0.03f, 0.1f, 0.03f, ex, ey, ez + 0.07f);
    blob(c->eyes_open, glint, 0.022f, 0.022f, 0.01f, ex + 0.04f, ey + 0.04f, ez + 0.085f);
    t3_mesh *lid = blob(c->eyes_open, tabby, 0.142f, 0.07f, 0.09f, ex, ey + 0.065f, ez + 0.012f);
    rot(&lid->base, 0, 0, s * 0.18f);
    blob(c->eyes_angry, eye, 0.15f, 0.15f, 0.09f, ex, ey + 0.01f, ez);
    blob(c->eyes_angry, black, 0.022f, 0.06f, 0.02f, ex, ey, ez + 0.085f);
    blob(c->eyes_angry, glint, 0.02f, 0.02f, 0.01f, ex + 0.05f, ey + 0.05f, ez + 0.09f);
    t3_geometry *brow = geo_rounded_box(0.22f, 0.05f, 0.06f, 0.02f, 2);
    t3_mesh *bw = part(c->eyes_angry, brow, dark, ex, ey + 0.18f, ez + 0.03f);
    rot(&bw->base, 0, 0, s * 0.45f);
    t3_release(brow);
    blob(c->eyes_dizzy, white, 0.13f, 0.13f, 0.07f, ex, ey, ez);
    t3_mesh *sp = part(c->eyes_dizzy, spiral, black, ex, ey, ez + 0.07f);
    sp->base.cast_shadow = false;
  }
  t3_release(spiral);
  c->eyes_angry->visible = c->eyes_dizzy->visible = false;
  /* mouths: a small grumpy frown, or an open yowl */
  c->mouth_grump = pivot(h, 0, -0.27f, 0.52f);
  t3_geometry *frown = t3_torus_geometry_new(0.07f, 0.014f, 6, 16, 3.1415927f);
  part(c->mouth_grump, frown, dark, 0, 0, 0);
  t3_release(frown);
  c->mouth_yowl = pivot(h, 0, -0.28f, 0.5f);
  blob(c->mouth_yowl, mouth, 0.1f, 0.11f, 0.06f, 0, 0, 0);
  blob(c->mouth_yowl, pink, 0.06f, 0.03f, 0.04f, 0, -0.06f, 0.02f);
  t3_geometry *fang = t3_cone_geometry_new(0.018f, 0.05f, 6, 1, false);
  for (int s = -1; s <= 1; s += 2) {
    t3_mesh *fm = part(c->mouth_yowl, fang, white, s * 0.05f, 0.08f, 0.04f);
    rot(&fm->base, 3.1415927f, 0, 0);
  }
  t3_release(fang);
  c->mouth_yowl->visible = false;
  /* whiskers */
  c->whisk = pivot(h, 0, -0.16f, 0.5f);
  t3_geometry *wg = t3_cylinder_geometry_new(0.006f, 0.004f, 0.55f, 4, 1, false);
  for (int s = -1; s <= 1; s += 2)
    for (int k = 0; k < 3; k++) {
      t3_mesh *w = part(c->whisk, wg, white, s * 0.3f, -0.02f + k * 0.035f, 0);
      rot(&w->base, 0, 0, s * (1.5707963f + (k - 1) * 0.15f));
      w->base.cast_shadow = false;
    }
  t3_release(wg);
  t3_release(tabby);
  t3_release(cream);
  t3_release(pink);
  t3_release(eye);
  t3_release(black);
  t3_release(glint);
  t3_release(white);
  t3_release(dark);
  t3_release(mouth);
  c->eyes_angry->visible = c->eyes_dizzy->visible = c->mouth_yowl->visible = false; /* the far copy: its calm face */
  c->far = model_far(c->root);
  merge_leaves(c->root);
}

