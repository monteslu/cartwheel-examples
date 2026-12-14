/* BikeMesa models: the bicycle and its rider in three.c, built here in C and
 * driven every frame by bike_pose (the bodies, interpolated). Riding, the 2D
 * world is the z = 0 plane: frame tubes and wheels sit on it, the rider's
 * left limbs a little toward the camera, the right ones away. In a crash
 * every piece takes its 3D pose from the crash world (crash.c).
 *
 *   bikes   16-inch folding frame, 26-inch ornamented cruiser and 27.5-inch
 *           mid-bar e-bike, plus the articulated DJ cargo tricycle. Shared fit points keep wheels and rider contacts
 *           aligned with bike.c's Box2D bodies.
 *   rider   three skinned figures sculpted by tools/riders/make-riders.mjs
 *           (assets/riders/r<n>.rider): bodies and faces, hands closed on
 *           the grips, shirts, cargo shorts or jeans, socks, shoes, hair.
 *           The first: a black cotton t-shirt, khaki cargo shorts with
 *           pockets, bare arms and shins, short white socks, black shoes,
 *           a black baseball cap worn backwards (it flies off in a crash),
 *           warm medium-brown skin. Each is bound to the bones below (the
 *           torso, the head, two an arm, two a leg, the feet, the cap)
 * Frame coordinates come from game.h; the meshes themselves are render-only. */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "cartwheel/platform.h"
#include "cartwheel/pipeline.h"

static t3_color lin(float r, float g, float b) {
  float c[3] = { r, g, b };
  for (int i = 0; i < 3; i++) c[i] = c[i] <= 0.04045f ? c[i] / 12.92f : cw_pow((c[i] + 0.055f) / 1.055f, 2.4f);
  return (t3_color){ c[0], c[1], c[2] };
}

typedef struct model_t {
  t3_object *root;
  t3_object *cargo, *fork, *alien[ALIEN_PARTS];
  t3_object *frame, *rear, *front, *rear_guard, *front_guard, *crank, *pedal[2], *cap;
  t3_object *limb[RAG_COUNT];  /* each a group placed by its 2D xform; the mesh inside runs along +x */
  t3_object *limb_r[RAG_COUNT]; /* the right arm / leg copies while riding (same pose, other side) */
  t3_object *foot[2];         /* ankle hinges: shoes turn independently of the shins */
  /* what is drawn: skinned meshes over the parts above (their bones), one per
   * material, and the far look, one for it all */
  t3_object *near_mesh[48], *far_mesh;
  uint8_t near_lod[48]; /* 0: drawn whenever the near look is; 1: only up close (the pick screen); 2: only in play */
  int near_n;
  cw_node node, decal_receiver;
  bool chocolate_pending, chocolate_stamped;
  t3_vec3 chocolate_hits[4], chocolate_normals[4];
  int chocolate_hit_count, chocolate_hit_total;
} model_t;
static model_t MS[MAX_RIDERS];
static model_t *Mc = MS;
static const track_desc *model_track;
void models_set_track(const track_desc *t) { model_track = t; }
#define M (*Mc)
/* each rider's paint and shirt, so split screen tells them apart */
#define PAINT BIKE_PAINT
static bool person_only[MAX_RIDERS];
void models_person_only(int idx,bool person) {person_only[idx]=person;}
static const float SHIRT[MAX_RIDERS][3] = { { 0.07f, 0.07f, 0.075f }, { 0.85f, 0.85f, 0.82f }, { 0.75f, 0.42f, 0.1f }, { 0.12f, 0.3f, 0.5f } };
static int rider_ix;
/* each rider's character, frame and paint */
static int selected_character[MAX_RIDERS], selected_bike[MAX_RIDERS], selected_color[MAX_RIDERS] = { 0, 1, 2, 3 };
static bool slim_rider(void) { return selected_character[rider_ix] == 1; }
static bool jeans_rider(void) { return selected_character[rider_ix] == 2; }
static bool bare_hair_rider(void) { return selected_character[rider_ix] != 0; }
void models_set_selection(int idx, int character, int bike, int color) {
  idx = CW_CLAMP(idx, 0, MAX_RIDERS - 1);
  selected_character[idx] = character;
  selected_bike[idx] = CW_CLAMP(bike, 0, BIKE_MODEL_COUNT - 1);
  selected_color[idx] = CW_CLAMP(color, 0, BIKE_COLOR_COUNT - 1);
}

/* frame-local points (bike.c's frame: origin at the bottom bracket). A
 * classic folding bike: 16-inch wheels, one curved main tube from the head
 * tube down to the seat tube with a fold hinge in its middle, a rear triangle
 * that pivots under the seat tube, a long telescoping seat post and a tall
 * folding stem to flat bars. No names, logos or decals. */
static const t3_vec2 BB = { 0, 0 }, RA = { -0.46f, -0.05f }, FA = { 0.56f, -0.05f }, ST = { -.055f, .20f },
                     SADDLE = { -0.2f, 0.76f }, HT_TOP = { 0.44f, 0.31f }, HT_BOT = { 0.48f, 0.195f }, BARS = { 0.42f, 1.0f },
                     PIVOT = { -0.065f, 0.01f };

static t3_mesh *mesh(t3_object *parent, t3_geometry *g, t3_material *m) {
  t3_mesh *me = t3_mesh_new(g, m);
  me->base.cast_shadow = true;
  me->base.receive_shadow = true;
  t3_object_add(parent, me);
  t3_release(me);
  return me;
}

/* a tube of radius r from a to b (frame plane, at depth z) */
static void tube(t3_object *parent, t3_geometry *unit_cyl, t3_material *m, t3_vec2 a, t3_vec2 b, float r, float z);
/* a curved tube: a quadratic bend through c, in segments */
static void bent_tube(t3_object *parent, t3_geometry *unit_cyl, t3_material *m, t3_vec2 a, t3_vec2 c, t3_vec2 b, float r, float z, int seg) {
  t3_vec2 prev = a;
  for (int i = 1; i <= seg; i++) {
    float t = (float)i / seg, u = 1 - t;
    t3_vec2 p = { u * u * a.x + 2 * u * t * c.x + t * t * b.x, u * u * a.y + 2 * u * t * c.y + t * t * b.y };
    tube(parent, unit_cyl, m, prev, p, r, z);
    prev = p;
  }
}

static void tube(t3_object *parent, t3_geometry *unit_cyl, t3_material *m, t3_vec2 a, t3_vec2 b, float r, float z) {
  float dx = b.x - a.x, dy = b.y - a.y, len = sqrtf(dx * dx + dy * dy);
  t3_mesh *me = mesh(parent, unit_cyl, m);
  me->base.position = (t3_vec3){ (a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, z };
  me->base.scale = (t3_vec3){ r, len, r };
  t3_object_set_rotation(&me->base, 0, 0, cw_atan2(dy, dx) - 1.5707963f);
}

static void tube3(t3_object *parent, t3_geometry *unit_cyl, t3_material *m, t3_vec3 a, t3_vec3 b, float r) {
  t3_vec3 d = { b.x-a.x, b.y-a.y, b.z-a.z };
  float len = sqrtf(d.x*d.x+d.y*d.y+d.z*d.z);
  if (len < .0001f) return;
  t3_vec3 u = { d.x/len,d.y/len,d.z/len };
  t3_quat q = { u.z,0,-u.x,1+u.y };
  float qlen = sqrtf(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w);
  if (qlen > .0001f) q = (t3_quat){q.x/qlen,q.y/qlen,q.z/qlen,q.w/qlen};
  t3_mesh *me = mesh(parent,unit_cyl,m);
  me->base.position=(t3_vec3){(a.x+b.x)*.5f,(a.y+b.y)*.5f,(a.z+b.z)*.5f};
  me->base.scale=(t3_vec3){r,len,r};
  t3_object_set_quaternion(&me->base,q);
}

/* spokes: thin boxes from the hub flange to the rim, crossing (one geometry) */
static t3_geometry *geo_spokes(float hub_r, float rim_r, int count) {
  int nv = count * 8, ni = count * 36;
  float *pos = malloc(sizeof(float) * 3 * (size_t)nv), *nor = malloc(sizeof(float) * 3 * (size_t)nv);
  uint32_t *idx = malloc(sizeof(uint32_t) * (size_t)ni);
  const float w = 0.0035f;
  for (int s = 0; s < count; s++) {
    float a0 = s * 6.2831853f / count, side = (s & 1) ? 1.0f : -1.0f;
    float a1 = a0 + side * 0.35f; /* tangential lacing */
    float z0 = 0.028f * side, z1 = 0.004f * side;
    t3_vec3 A = { hub_r * cw_cos(a1), hub_r * cw_sin(a1), z0 }, Bv = { rim_r * cw_cos(a0), rim_r * cw_sin(a0), z1 };
    t3_vec3 d = { Bv.x - A.x, Bv.y - A.y, Bv.z - A.z };
    float l = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
    d = (t3_vec3){ d.x / l, d.y / l, d.z / l };
    t3_vec3 u = { -d.y, d.x, 0 }; /* in plane, across */
    float ul = sqrtf(u.x * u.x + u.y * u.y);
    u = (t3_vec3){ u.x / ul, u.y / ul, 0 };
    t3_vec3 v = { 0, 0, 1 };
    t3_vec3 corner[4] = { { u.x * w + v.x * w, u.y * w + v.y * w, v.z * w }, { -u.x * w + v.x * w, -u.y * w + v.y * w, v.z * w },
                          { -u.x * w - v.x * w, -u.y * w - v.y * w, -v.z * w }, { u.x * w - v.x * w, u.y * w - v.y * w, -v.z * w } };
    for (int e = 0; e < 2; e++)
      for (int c = 0; c < 4; c++) {
        t3_vec3 base = e ? Bv : A;
        int vi = s * 8 + e * 4 + c;
        pos[vi * 3] = base.x + corner[c].x;
        pos[vi * 3 + 1] = base.y + corner[c].y;
        pos[vi * 3 + 2] = base.z + corner[c].z;
        float nl = sqrtf(corner[c].x * corner[c].x + corner[c].y * corner[c].y + corner[c].z * corner[c].z);
        nor[vi * 3] = corner[c].x / nl;
        nor[vi * 3 + 1] = corner[c].y / nl;
        nor[vi * 3 + 2] = corner[c].z / nl;
      }
    for (int c = 0; c < 4; c++) {
      int a = s * 8 + c, b = s * 8 + (c + 1) % 4, a2 = a + 4, b2 = b + 4, k = s * 36 + c * 6;
      idx[k] = (uint32_t)a, idx[k + 1] = (uint32_t)b, idx[k + 2] = (uint32_t)b2;
      idx[k + 3] = (uint32_t)a, idx[k + 4] = (uint32_t)b2, idx[k + 5] = (uint32_t)a2;
    }
    /* end caps: two triangles each */
    int k = s * 36 + 24, a = s * 8, b = s * 8 + 4;
    uint32_t caps[12] = { (uint32_t)a, (uint32_t)a + 2, (uint32_t)a + 1, (uint32_t)a, (uint32_t)a + 3, (uint32_t)a + 2,
                          (uint32_t)b, (uint32_t)b + 1, (uint32_t)b + 2, (uint32_t)b, (uint32_t)b + 2, (uint32_t)b + 3 };
    memcpy(idx + k, caps, sizeof caps);
  }
  t3_geometry *g = t3_geometry_new();
  set_attr(g, T3_ATTR_POSITION, t3_attribute_new(T3_FLOAT32, pos, nv, 3));
  set_attr(g, T3_ATTR_NORMAL, t3_attribute_new(T3_FLOAT32, nor, nv, 3));
  /* Alloy uses a normal/roughness map. WebGPU requires its UV input even on
   * thin spokes; without it this entire skinned draw disappears. */
  float *uv=malloc(sizeof(float)*(size_t)nv*2);
  for(int i=0;i<nv;i++) {uv[i*2]=pos[i*3]/(2*rim_r)+.5f;uv[i*2+1]=pos[i*3+1]/(2*rim_r)+.5f;}
  set_attr(g,T3_ATTR_UV,t3_attribute_new(T3_FLOAT32,uv,nv,2));free(uv);
  set_index(g, t3_attribute_new(T3_UINT32, idx, ni, 1));
  free(pos);
  free(nor);
  free(idx);
  return g;
}

typedef struct mats {
  t3_material *paint, *alloy, *rubber, *black, *saddle, *shirt, *shorts, *skin, *gear, *hair, *haircard, *eye, *guard, *sole;
} mats;

static t3_object *build_wheel(const mats *m, t3_geometry *spokes, float radius, int model) {
  t3_object *w = t3_group_new();
  float tyre_width = model == BIKE_PENNY ? .017f : model == BIKE_EBIKE ? .023f : model == BIKE_CRUISER ? .029f : .025f;
  t3_geometry *tyre = t3_torus_geometry_new(radius - tyre_width, tyre_width, 14, model == BIKE_PENNY ? 96 : 48, 6.2831853f);
  t3_geometry *rim = t3_torus_geometry_new(radius - tyre_width * 2.0f, 0.009f, 8, model == BIKE_PENNY ? 96 : 48, 6.2831853f);
  t3_geometry *hub = t3_cylinder_geometry_new(0.022f, 0.022f, 0.08f, 16, 1, false);
  mesh(w, tyre, m->rubber);
  mesh(w, rim, model == BIKE_EBIKE ? m->black : m->alloy);
  if (model == BIKE_CRUISER) {
    t3_geometry *wall = t3_torus_geometry_new(radius - .040f, .014f, 8, 48, 6.2831853f);
    for (int s = -1; s <= 1; s += 2) {
      t3_mesh *wm = mesh(w, wall, m->sole);
      wm->base.position.z = .018f * s;
    }
    t3_release(wall);
  }
  if (model == BIKE_EBIKE) {
    t3_geometry *disc = t3_torus_geometry_new(.075f, .004f, 6, 32, 6.2831853f);
    t3_mesh *dm = mesh(w, disc, m->alloy);
    dm->base.position.z = .04f;
    t3_release(disc);
  }
  t3_mesh *h = mesh(w, hub, m->alloy);
  t3_object_set_rotation(&h->base, 1.5707963f, 0, 0);
  mesh(w, spokes, m->alloy);
  t3_release(tyre);
  t3_release(rim);
  t3_release(hub);
  return w;
}

static t3_object *limb_group(t3_object *root) {
  t3_object *grp = t3_group_new();
  t3_object_add(root, grp);
  t3_release(grp);
  return grp;
}

/* the riders' hair texture and its normal map (tools/riders/hair-tex.mjs), decoded once */
static t3_texture *hair_tex[2];
static t3_texture *hair_texture(bool normal) {
  if (!hair_tex[normal]) {
    size_t size = 0;
    void *bytes = cw_asset_load(normal ? "riders/hair_n.png" : "riders/hair.png", &size);
    t3_texture *tx = bytes ? t3_texture_load_memory(bytes, size) : NULL;
    free(bytes);
    if (tx) {
      tx->wrap_s = tx->wrap_t = T3_REPEAT;
      tx->color_space = normal ? T3_NO_COLOR_SPACE : T3_SRGB_COLOR_SPACE;
      tx->generate_mipmaps = true, tx->min_filter = T3_LINEAR_MIPMAP_LINEAR;
      tx->version++;
    }
    hair_tex[normal] = tx;
  }
  return hair_tex[normal];
}
static void make_mats(mats *m) {
  /* deep racing green, metallic, a fine flake under a thick clear coat */
  m->paint = t3_mesh_physical_material_new(0xffffff);
  int paint_ix = selected_color[rider_ix];
  m->paint->color = lin(PAINT[paint_ix][0], PAINT[paint_ix][1], PAINT[paint_ix][2]);
  m->paint->metalness = 0.6f;
  m->paint->roughness = 0.32f;
  m->paint->clearcoat = 1;
  m->paint->clearcoat_roughness = 0.04f;
  tex_apply(m->paint, TEX_FLAKE, 6, 6, 0.35f, 1);
  m->alloy = t3_mesh_standard_material_new(0xffffff);
  m->alloy->color = lin(0.82f, 0.84f, 0.87f);
  m->alloy->metalness = 1;
  m->alloy->roughness = 0.28f;
  tex_apply(m->alloy, TEX_METAL, 1, 1, 0.3f, 1);
  m->rubber = t3_mesh_standard_material_new(0xffffff);
  m->rubber->color = lin(0.11f, 0.105f, 0.1f);
  m->rubber->roughness = 0.88f;
  tex_apply(m->rubber, TEX_ASPHALT, 3, 1, 1.4f, 1);
  m->black = t3_mesh_standard_material_new(0xffffff);
  m->black->color = lin(0.06f, 0.06f, 0.065f);
  m->black->roughness = 0.5f;
  m->black->metalness = 0.3f;
  m->guard = t3_mesh_physical_material_new(0xffffff);
  m->guard->color = lin(0.08f, 0.08f, 0.09f);
  m->guard->roughness = 0.35f;
  m->guard->clearcoat = 0.6f;
  m->guard->clearcoat_roughness = 0.2f;
  m->saddle = t3_mesh_physical_material_new(0xffffff);
  m->saddle->color = lin(0.09f, 0.08f, 0.08f);
  m->saddle->roughness = 0.45f;
  m->saddle->clearcoat = 0.5f;
  m->saddle->clearcoat_roughness = 0.3f;
  /* the rider's materials; each mesh's vertex colours carry its shading, seams and the colours of its parts */
  /* a plain cotton shirt in the player's colour: soft sheen, the weave in the normal map */
  m->shirt = t3_mesh_physical_material_new(0xffffff);
  m->shirt->color = jeans_rider() ? lin(.035f,.035f,.04f) :
                    slim_rider() && rider_ix == 0 ? lin(0.85f, 0.11f, 0.095f) : lin(SHIRT[rider_ix][0], SHIRT[rider_ix][1], SHIRT[rider_ix][2]);
  m->shirt->roughness = 0.9f;
  m->shirt->sheen = 0.63f;
  m->shirt->sheen_color = lin(0.38f, 0.38f, 0.42f);
  m->shirt->sheen_roughness = 0.6f;
  m->shirt->vertex_colors = true;
  tex_apply(m->shirt, TEX_COTTON, 1, 1, 0.9f, 1);
  /* khaki cargo shorts (cotton twill) or blue jeans: their colour is in the mesh */
  m->shorts = t3_mesh_physical_material_new(0xffffff);
  m->shorts->roughness = jeans_rider() ? .95f : 0.85f;
  m->shorts->sheen = jeans_rider() ? .16f : 0.6f;
  m->shorts->sheen_color = jeans_rider() ? lin(.08f,.14f,.3f) : lin(0.85f, 0.8f, 0.65f);
  m->shorts->sheen_roughness = 0.6f;
  m->shorts->vertex_colors = true;
  tex_apply(m->shorts, TEX_FABRIC, 1, 1, 0.8f, 1);
  /* warm medium-brown skin (#9E6A45): a soft warm sheen stands in for
   * subsurface glow */
  m->skin = t3_mesh_physical_material_new(0xffffff);
  m->skin->color = lin(0.62f, 0.416f, 0.27f);
  m->skin->roughness = 0.61f;
  m->skin->sheen = 0.27f;
  m->skin->sheen_color = lin(0.95f, 0.55f, 0.4f);
  m->skin->sheen_roughness = 0.45f;
  m->skin->specular_intensity = 0.6f;
  m->skin->vertex_colors = true;
  /* socks, canvas shoes (an off-white midsole, a dark tread, a worn toe, dark laces) and the cap: matte cloth */
  m->gear = t3_mesh_physical_material_new(0xffffff);
  m->gear->roughness = 0.84f;
  m->gear->sheen = 0.5f;
  m->gear->sheen_color = lin(0.3f, 0.3f, 0.32f);
  m->gear->sheen_roughness = 0.6f;
  m->gear->vertex_colors = true;
  tex_apply(m->gear, TEX_FABRIC, 2, 2, 0.6f, 1);
  /* hair, brows and the beard: black hair, matte, with a soft cool sheen. The solid shell takes the strand texture's
   * shades; the cards over it (one clump of strands each) are cut to tapering strands by its alpha and drawn two-sided */
  for (int k = 0; k < 2; k++) {
    t3_material *h = t3_mesh_physical_material_new(0xffffff);
    h->roughness = 0.84f;
    h->sheen = 0.62f;
    h->sheen_color = lin(0.42f, 0.45f, 0.54f);
    h->sheen_roughness = 0.45f;
    h->specular_intensity = 0.16f;
    h->vertex_colors = true;
    t3_material_set_texture(h, T3_MAP, hair_texture(false));
    t3_material_set_texture(h, T3_NORMAL_MAP, hair_texture(true));
    h->normal_scale = (t3_vec2){ 0.35f, 0.35f };
    if (k) h->alpha_test = 0.42f, h->side = T3_DOUBLE_SIDE;
    *(k ? &m->haircard : &m->hair) = h;
  }
  /* the eyes up close: their colours are in the mesh (white, iris, pupil, a catch light); smooth and wet */
  m->eye = t3_mesh_physical_material_new(0xffffff);
  m->eye->roughness = 0.16f;
  m->eye->sheen = 0.02f;
  m->eye->sheen_color = lin(1, 1, 1);
  m->eye->vertex_colors = true;
  m->sole = t3_mesh_standard_material_new(0xffffff);
  m->sole->color = lin(0.86f, 0.85f, 0.8f);
  m->sole->roughness = 0.7f;
}
static void free_mats(mats *m) {
  t3_material *all[] = { m->paint, m->alloy, m->rubber, m->black, m->saddle, m->shirt, m->shorts, m->skin, m->gear, m->hair, m->haircard, m->eye, m->guard, m->sole };
  for (int i = 0; i < (int)CW_ARRAY_LEN(all); i++) t3_release(all[i]);
}

/* a mudguard: a slice of a torus over the top of a wheel */
static void mudguard(t3_object *f, const mats *m, t3_vec2 axle, float a0, float arc) {
  int model = selected_bike[rider_ix];
  float r = bike_fit_for(model).wheel_r + (model == BIKE_FOLDING ? .025f : .021f);
  t3_geometry *g = t3_torus_geometry_new(r, model == BIKE_CRUISER ? .017f : .013f, 6, 28, arc);
  t3_mesh *me = mesh(f, g, model == BIKE_CRUISER ? m->paint : m->guard);
  me->base.position = (t3_vec3){ axle.x, axle.y, 0 };
  me->base.scale = (t3_vec3){ 1, 1, 0.9f };
  t3_object_set_rotation(&me->base, 0, 0, a0);
  t3_release(g);
}

/* the frame: curved main tube with its hinge, the rear triangle, the seat
 * post, stem and bars, guards, the carrier block and the drivetrain */
static t3_object *build_frame(const mats *m, t3_geometry *cyl) {
  t3_object *f = t3_group_new();
  /* C Line profile: the low beam rises from the seat tube and levels
   * out before the hinge. The short brace meets it above the crank. */
  t3_vec2 mid = { .30f, .27f }, collar = { -.088f, .32f };
  bent_tube(f, cyl, m->paint, ST, (t3_vec2){ .07f, .28f }, mid, .028f, 0, 8);
  tube(f, cyl, m->paint, mid, (t3_vec2){ .46f, .264f }, .028f, 0);
  tube(f, cyl, m->paint, BB, (t3_vec2){ .075f, .25f }, .018f, 0);
  /* the fold hinge: a clamp block and its lever on the near side */
  t3_geometry *hinge = t3_box_geometry_new(0.07f, 0.075f, 0.075f, 1, 1, 1);
  t3_mesh *hb = mesh(f, hinge, m->alloy);
  hb->base.position = (t3_vec3){ mid.x, mid.y, 0 };
  t3_object_set_rotation(&hb->base, 0, 0, -0.1f);
  t3_geometry *lever = t3_box_geometry_new(0.12f, 0.018f, 0.02f, 1, 1, 1);
  t3_mesh *lv = mesh(f, lever, m->black);
  lv->base.position = (t3_vec3){ mid.x + 0.02f, mid.y - 0.02f, 0.05f };
  t3_object_set_rotation(&lv->base, 0, 0, -0.25f);
  tube(f, cyl, m->paint, BB, collar, .026f, 0);
  tube(f, cyl, m->black, (t3_vec2){ -.084f, .305f }, collar, .031f, 0);
  /* the head tube with the carrier block on its front */
  tube(f, cyl, m->paint, HT_BOT, HT_TOP, 0.03f, 0);
  t3_geometry *block = t3_box_geometry_new(0.06f, 0.07f, 0.11f, 1, 1, 1);
  t3_mesh *cb = mesh(f, block, m->black);
  cb->base.position = (t3_vec3){ HT_TOP.x + 0.05f, HT_TOP.y - 0.04f, 0 };
  /* The rear triangle folds at the crank. An elastomer bridges its
   * upper end to the back of the seat tube. */
  t3_vec2 bridge = { -.15f, .184f };
  tube(f, cyl, m->rubber, bridge, ST, .029f, 0);
  tube3(f, cyl, m->paint, (t3_vec3){ bridge.x, bridge.y, -.048f }, (t3_vec3){ bridge.x, bridge.y, .048f }, .016f);
  tube3(f, cyl, m->alloy, (t3_vec3){ PIVOT.x, PIVOT.y, -.05f }, (t3_vec3){ PIVOT.x, PIVOT.y, .05f }, .019f);
  for (int side = -1; side <= 1; side += 2) {
    float z = .048f * side;
    tube(f, cyl, m->paint, PIVOT, RA, .014f, z);
    tube(f, cyl, m->paint, bridge, RA, .012f, z);
    tube(f, cyl, m->paint, HT_BOT, FA, .015f, z);
  }
  tube3(f, cyl, m->paint, (t3_vec3){ HT_BOT.x, HT_BOT.y, -.05f }, (t3_vec3){ HT_BOT.x, HT_BOT.y, .05f }, .021f);
  tube(f, cyl, m->alloy, collar, (t3_vec2){ -.16f, .60f }, .017f, 0);
  tube(f, cyl, m->alloy, (t3_vec2){ -.16f, .60f }, SADDLE, .014f, 0);
  t3_mesh *sh = mesh(f, hinge, m->alloy);
  sh->base.position = (t3_vec3){ .434f, .33f, 0 };
  sh->base.scale = (t3_vec3){ .75f, .68f, .75f };
  bent_tube(f, cyl, m->paint, (t3_vec2){ .43f, .34f }, (t3_vec2){ .33f, .81f }, BARS, .019f, 0, 8);
  /* flat bars across, grips at the ends */
  t3_geometry *bar = t3_cylinder_geometry_new(0.012f, 0.012f, 0.56f, 12, 1, false);
  t3_mesh *b = mesh(f, bar, m->black);
  b->base.position = (t3_vec3){ BARS.x, BARS.y, 0 };
  t3_object_set_rotation(&b->base, 1.5707963f, 0, 0);
  t3_geometry *grip = t3_cylinder_geometry_new(0.018f, 0.018f, 0.11f, 12, 1, false);
  for (int s2 = -1; s2 <= 1; s2 += 2) {
    t3_mesh *g = mesh(f, grip, m->rubber);
    g->base.position = (t3_vec3){ BARS.x, BARS.y, 0.23f * s2 };
    t3_object_set_rotation(&g->base, 1.5707963f, 0, 0);
  }
  /* the saddle */
  t3_vec2 sp[6] = { { 0.0f, -0.02f }, { 0.07f, -0.015f }, { 0.08f, 0.0f }, { 0.07f, 0.015f }, { 0.03f, 0.02f }, { 0.0f, 0.021f } };
  t3_geometry *sad = t3_lathe_geometry_new(sp, 6, 16, 0, 6.2831853f);
  t3_mesh *s = mesh(f, sad, m->saddle);
  s->base.position = (t3_vec3){ SADDLE.x, SADDLE.y, 0 };
  s->base.scale = (t3_vec3){ 1.6f, 1, 0.75f };
  /* the drivetrain on the far (right) side: a big chainring behind a guard
   * disc, the chain to a small sprocket */
  t3_geometry *ring = t3_torus_geometry_new(0.1f, 0.008f, 6, 32, 6.2831853f);
  t3_mesh *r = mesh(f, ring, m->alloy);
  r->base.position = (t3_vec3){ BB.x, BB.y, -0.06f };
  t3_geometry *gd = t3_cylinder_geometry_new(0.115f, 0.115f, 0.006f, 32, 1, false);
  t3_mesh *gm = mesh(f, gd, m->guard);
  gm->base.position = (t3_vec3){ BB.x, BB.y, -0.075f };
  t3_object_set_rotation(&gm->base, 1.5707963f, 0, 0);
  t3_geometry *cog = t3_torus_geometry_new(0.03f, 0.007f, 6, 16, 6.2831853f);
  t3_mesh *cg = mesh(f, cog, m->alloy);
  cg->base.position = (t3_vec3){ RA.x, RA.y, -0.06f };
  for (int s2 = -1; s2 <= 1; s2 += 2) tube(f, cyl, m->black, (t3_vec2){ BB.x, BB.y + 0.1f * s2 }, (t3_vec2){ RA.x, RA.y + 0.03f * s2 }, 0.004f, -0.06f);
  t3_geometry *shell = t3_cylinder_geometry_new(0.028f, 0.028f, 0.1f, 16, 1, false);
  t3_mesh *bs = mesh(f, shell, m->paint);
  t3_object_set_rotation(&bs->base, 1.5707963f, 0, 0);
  tube(f, cyl, m->paint, BB, PIVOT, 0.026f, 0);
  t3_geometry *rel[] = { hinge, lever, block, bar, grip, sad, ring, gd, cog, shell };
  for (int i = 0; i < (int)CW_ARRAY_LEN(rel); i++) t3_release(rel[i]);
  return f;
}

/* Full-size frames use the same wheel, saddle and hand coordinates as Box2D.
 * All the static detail is merged into the existing material skins below. */
static t3_object *build_full_frame(const mats *m, t3_geometry *cyl, int model, bike_fit fit) {
  t3_object *f = t3_group_new();
  bool cruiser = model == BIKE_CRUISER;
  t3_vec2 ra = { fit.rear_axle.x, fit.rear_axle.y }, fa = { fit.front_axle.x, fit.front_axle.y };
  t3_vec2 seat = cruiser ? (t3_vec2){-.13f,.43f} : (t3_vec2){-.173f,.56f};
  t3_vec2 head_lo = cruiser ? (t3_vec2){.50f,.38f} : (t3_vec2){.56f,.39f};
  t3_vec2 head_hi = cruiser ? (t3_vec2){.57f,.61f} : (t3_vec2){.50f,.66f};
  if (cruiser) {
    /* The reference's two sweeping red beams and inset cream tank. */
    bent_tube(f,cyl,m->paint,head_hi,(t3_vec2){.10f,.68f},seat,.027f,.00f,8);
    bent_tube(f,cyl,m->paint,head_lo,(t3_vec2){-.08f,-.07f},seat,.026f,.00f,10);
    bent_tube(f,cyl,m->paint,seat,(t3_vec2){-.36f,.43f},ra,.020f,.05f,6);
    t3_geometry *tank=t3_sphere_geometry_new(1,20,12);
    t3_mesh *tm=mesh(f,tank,m->sole);
    tm->base.position=(t3_vec3){.19f,.48f,.018f};
    tm->base.scale=(t3_vec3){.32f,.093f,.025f};
    t3_object_set_rotation(&tm->base,0,0,-.14f);
    t3_release(tank);
    for (int i=0;i<5;i++)
      tube(f,cyl,m->black,(t3_vec2){.03f+i*.025f,.445f-i*.004f},
           (t3_vec2){.06f+i*.025f,.486f-i*.004f},.004f,.049f);
    /* Tall swept handlebar, upholstered saddle, rear parcel rack and lamp. */
    tube(f,cyl,m->alloy,head_hi,(t3_vec2){.60f,.91f},.016f,0);
    /* Two raised, swept branches instead of a flat crossbar. Electra's
     * cruiser bars use about 200 mm of rise; the sweep pulls grips back. */
    for (int side=-1;side<=1;side+=2) {
      t3_vec3 a={.60f,.91f,0}, b={.57f,.95f,.08f*side};
      t3_vec3 c={.48f,1.035f,.18f*side}, d={fit.bars.x,fit.bars.y,.245f*side};
      t3_vec3 e={.34f,1.09f,.31f*side};
      tube3(f,cyl,m->alloy,a,b,.014f);
      tube3(f,cyl,m->alloy,b,c,.014f);
      tube3(f,cyl,m->alloy,c,d,.013f);
      tube3(f,cyl,m->black,d,e,.018f);
    }
    tube(f,cyl,m->paint,ra,(t3_vec2){-.67f,.42f},.013f,.05f);
    tube(f,cyl,m->paint,(t3_vec2){-.80f,.43f},(t3_vec2){-.38f,.43f},.015f,.04f);
    tube(f,cyl,m->paint,(t3_vec2){-.80f,.43f},ra,.012f,.06f);
    t3_geometry *lamp=t3_sphere_geometry_new(.055f,12,8);
    t3_mesh *lm=mesh(f,lamp,m->alloy);lm->base.position=(t3_vec3){.62f,.62f,.035f};
    t3_release(lamp);
    /* A few narrow streamers at the bar ends read clearly without particles. */
    for (int side=-1;side<=1;side+=2)
      for (int i=0;i<4;i++) {
        t3_vec2 a={(float)(fit.bars.x+.012f*i),fit.bars.y-.015f};
        t3_vec2 b={(float)(fit.bars.x+.03f*i-.025f),fit.bars.y-.19f-.035f*(i&1)};
        tube(f,cyl,i&1?m->paint:m->sole,a,b,.0027f,.27f*side);
      }
  } else {
    /* RadMission mid-step. Keep the top tube clear of the battery,
     * which sits on a rail parallel to the down tube. */
    tube(f,cyl,m->paint,(t3_vec2){seat.x*.5f,seat.y*.5f},(t3_vec2){.51f,.62f},.020f,0);
    tube(f,cyl,m->paint,head_lo,BB,.031f,0);
    tube(f,cyl,m->paint,seat,BB,.023f,0);
    float angle = cw_atan2(head_lo.y, head_lo.x);
    float dx = cw_cos(angle), dy = cw_sin(angle);
    tube(f,cyl,m->black,(t3_vec2){.022f,.058f},(t3_vec2){.39f,.315f},.014f,0);
    t3_geometry *battery=t3_box_geometry_new(.42f,.092f,.105f,1,1,1);
    t3_mesh *bm=mesh(f,battery,m->black);
    bm->base.position=(t3_vec3){.33f*dx-.085f*dy,.33f*dy+.085f*dx,0};
    t3_object_set_rotation(&bm->base,0,0,angle);
    t3_release(battery);
    tube(f,cyl,m->black,(t3_vec2){-.036f,.05f},(t3_vec2){-.094f,.24f},.033f,0);
    t3_geometry *motor=t3_cylinder_geometry_new(.066f,.066f,.094f,20,1,false);
    t3_mesh *mm=mesh(f,motor,m->black);mm->base.position=(t3_vec3){ra.x,ra.y,0};
    t3_object_set_rotation(&mm->base,1.5707963f,0,0);t3_release(motor);
    /* Short reach stem, headlight bracket and control cables. */
    t3_vec2 stem = { .45f, .89f }, bars = { fit.bars.x, fit.bars.y };
    tube(f,cyl,m->black,head_hi,stem,.020f,0);
    tube(f,cyl,m->black,stem,bars,.019f,0);
    tube(f,cyl,m->black,head_lo,(t3_vec2){.62f,.46f},.008f,0);
    bent_tube(f,cyl,m->black,bars,(t3_vec2){.73f,.89f},head_lo,.003f,.015f,8);
    bent_tube(f,cyl,m->black,bars,(t3_vec2){.76f,.72f},head_hi,.003f,.018f,8);
    t3_geometry *light=t3_box_geometry_new(.048f,.036f,.055f,1,1,1);
    t3_mesh *front_light=mesh(f,light,m->black);
    front_light->base.position=(t3_vec3){.62f,.46f,0};
    t3_mesh *rear_light=mesh(f,light,m->guard);
    rear_light->base.position=(t3_vec3){-.245f,.69f,0};
    tube3(f,cyl,m->paint,(t3_vec3){seat.x,seat.y,-.048f},(t3_vec3){seat.x,seat.y,.048f},.016f);
    tube3(f,cyl,m->paint,(t3_vec3){head_lo.x,head_lo.y,-.05f},(t3_vec3){head_lo.x,head_lo.y,.05f},.024f);
    tube3(f,cyl,m->paint,(t3_vec3){0,0,-.05f},(t3_vec3){0,0,.05f},.033f);
    t3_release(light);
  }
  for (int side=-1;side<=1;side+=2) {
    float z=.048f*side;
    tube(f,cyl,m->paint,seat,ra,.012f,z);
    tube(f,cyl,m->paint,(t3_vec2){0,0},ra,.015f,z);
    tube(f,cyl,cruiser?m->alloy:m->paint,head_lo,fa,.018f,z);
  }
  tube(f,cyl,cruiser?m->alloy:m->black,seat,(t3_vec2){fit.saddle.x,fit.saddle.y-.025f},.015f,0);
  tube(f,cyl,m->paint,head_lo,head_hi,.031f,0);
  if (!cruiser) {
    t3_geometry *bar=t3_cylinder_geometry_new(.013f,.013f,.54f,12,1,false);
    t3_mesh *bb=mesh(f,bar,m->black);
    bb->base.position=(t3_vec3){fit.bars.x,fit.bars.y,0};t3_object_set_rotation(&bb->base,1.5707963f,0,0);
    t3_release(bar);
  }
  t3_geometry *sad=t3_sphere_geometry_new(1,16,10);
  t3_mesh *sm=mesh(f,sad,m->saddle);
  sm->base.position=(t3_vec3){fit.saddle.x,fit.saddle.y,0};
  sm->base.scale=(t3_vec3){cruiser?.155f:.13f,.032f,cruiser?.12f:.085f};
  t3_release(sad);
  t3_geometry *chainring=t3_torus_geometry_new(.105f,.008f,6,32,6.2831853f);
  t3_mesh *cm=mesh(f,chainring,cruiser?m->alloy:m->black);cm->base.position.z=-.07f;
  t3_release(chainring);
  for(int s=-1;s<=1;s+=2)tube(f,cyl,m->black,(t3_vec2){0,.105f*s},(t3_vec2){ra.x,ra.y+.035f*s},.0035f,-.075f);
  return f;
}

static t3_object *build_crank(const mats *m) {
  t3_object *c = t3_group_new();
  t3_geometry *arm = t3_box_geometry_new(0.17f, 0.022f, 0.014f, 1, 1, 1);
  t3_geometry *pedal = t3_box_geometry_new(0.1f, 0.022f, 0.1f, 1, 1, 1);
  for (int s = -1; s <= 1; s += 2) {
    /* left crank (toward the camera, +z) points along +x; the right one opposite */
    t3_mesh *a = mesh(c, arm, m->alloy);
    a->base.position = (t3_vec3){ 0.085f * -s, 0, 0.075f * -s };
    t3_object *pivot = M.pedal[s > 0] = t3_group_new();
    t3_object_add(c, pivot);
    t3_release(pivot);
    mesh(pivot, pedal, m->black);
    pivot->position = (t3_vec3){ 0.17f * -s, 0, 0.13f * -s };
  }
  t3_release(arm);
  t3_release(pedal);
  return c;
}

/* ── one draw per material ────────────────────────────────────────────
 * The rider and the bike are built as a hundred-odd small meshes in a couple
 * of dozen moving parts (the frame, the wheels, the crank, each limb...).
 * They are drawn as skinned meshes instead, one per material, each part a
 * bone: the same picture in a fifth of the draws. The far look (split
 * screen's other riders) is one, each part in its material's colour. Every view of every rider costs draws, so this is
 * what keeps split screen cheap. */
#define MAX_BONES 48
#define MAX_PARTS 1024
typedef struct part { t3_mesh *m; int bone; } part;
/* geometries placed by their matrices, as one indexed geometry: the
 * attributes in mask (bits of MERGE_SLOTS, float32 in every one) */
static const t3_attr_slot MERGE_SLOTS[] = { T3_ATTR_POSITION, T3_ATTR_NORMAL, T3_ATTR_UV, T3_ATTR_COLOR, T3_ATTR_UV1 };
enum { MERGE_SLOT_COUNT = (int)CW_ARRAY_LEN(MERGE_SLOTS) };
unsigned geo_merge_mask(const t3_geometry *g) {
  unsigned m = 0;
  for (int k = 0; k < MERGE_SLOT_COUNT; k++)
    if (g->attributes[MERGE_SLOTS[k]]) m |= 1u << k;
  return m;
}
bool geo_mergeable(const t3_geometry *g) {
  if (!g->attributes[T3_ATTR_POSITION] || g->morph_count || g->named_count || g->attributes[T3_ATTR_TANGENT] || g->draw_start != 0 ||
      (g->draw_count >= 0 && g->draw_count != (g->index ? g->index->count : g->attributes[T3_ATTR_POSITION]->count)))
    return false;
  for (int k = 0; k < MERGE_SLOT_COUNT; k++)
    if (g->attributes[MERGE_SLOTS[k]] && g->attributes[MERGE_SLOTS[k]]->type != T3_FLOAT32) return false;
  return true;
}
t3_geometry *geo_merge(const t3_geometry *const *gs, const t3_mat4 *const *mats, int n, unsigned mask) {
  int nv = 0, ni = 0;
  for (int i = 0; i < n; i++) {
    int c = gs[i]->attributes[T3_ATTR_POSITION]->count;
    nv += c;
    ni += gs[i]->index ? gs[i]->index->count : c;
  }
  float *data[MERGE_SLOT_COUNT] = { 0 };
  int size[MERGE_SLOT_COUNT] = { 0 };
  for (int k = 0; k < MERGE_SLOT_COUNT; k++)
    if (mask & (1u << k)) {
      size[k] = gs[0]->attributes[MERGE_SLOTS[k]]->item_size;
      data[k] = malloc(sizeof(float) * (size_t)(nv * size[k]));
    }
  uint32_t *idx = malloc(sizeof(uint32_t) * (size_t)ni);
  int v0 = 0, i0 = 0;
  for (int i = 0; i < n; i++) {
    const t3_geometry *src = gs[i];
    int c = src->attributes[T3_ATTR_POSITION]->count;
    t3_geometry *g = t3_geometry_new(); /* a copy to place */
    for (int k = 0; k < MERGE_SLOT_COUNT; k++)
      if (mask & (1u << k)) {
        const t3_attribute *at = src->attributes[MERGE_SLOTS[k]];
        set_attr(g, MERGE_SLOTS[k], t3_attribute_new(T3_FLOAT32, at->array, at->count, at->item_size));
      }
    t3_geometry_apply_matrix4(g, mats[i]);
    for (int k = 0; k < MERGE_SLOT_COUNT; k++)
      if (mask & (1u << k)) memcpy(data[k] + (size_t)v0 * size[k], g->attributes[MERGE_SLOTS[k]]->array, sizeof(float) * (size_t)(c * size[k]));
    t3_release(g);
    const float *e = mats[i]->e; /* a mirrored piece's triangles turn the other way */
    float det = e[0] * (e[5] * e[10] - e[9] * e[6]) - e[4] * (e[1] * e[10] - e[9] * e[2]) + e[8] * (e[1] * e[6] - e[5] * e[2]);
    int m = src->index ? src->index->count : c;
    for (int t = 0; t < m; t++) {
      uint32_t v = !src->index ? (uint32_t)t
                 : src->index->type == T3_UINT16 ? ((const uint16_t *)src->index->array)[t] : ((const uint32_t *)src->index->array)[t];
      idx[i0 + t] = (uint32_t)v0 + v;
    }
    if (det < 0)
      for (int t = 0; t + 2 < m; t += 3) {
        uint32_t tmp = idx[i0 + t + 1];
        idx[i0 + t + 1] = idx[i0 + t + 2];
        idx[i0 + t + 2] = tmp;
      }
    v0 += c;
    i0 += m;
  }
  t3_geometry *g = t3_geometry_new();
  for (int k = 0; k < MERGE_SLOT_COUNT; k++)
    if (mask & (1u << k)) {
      set_attr(g, MERGE_SLOTS[k], t3_attribute_new(T3_FLOAT32, data[k], nv, size[k]));
      free(data[k]);
    }
  set_index(g, t3_attribute_new(T3_UINT32, idx, ni, 1));
  free(idx);
  return g;
}

typedef struct { int frame, rear, front; } axle_bones;

/* the parts' meshes as one skinned geometry (world space at the bind pose,
 * each vertex on its part's bone); far: position and normal, and each
 * part's material colour */
static t3_geometry *skin_geometry(const part *ps, int n, bool far, axle_bones ax) {
  const t3_geometry *gs[MAX_PARTS];
  const t3_mat4 *ms[MAX_PARTS];
  n = CW_MIN(n, MAX_PARTS);
  for (int i = 0; i < n; i++) gs[i] = ps[i].m->geometry, ms[i] = &ps[i].m->base.matrix_world;
  t3_geometry *g = geo_merge(gs, ms, n, far ? 3u : geo_merge_mask(gs[0]));
  int nv = g->attributes[T3_ATTR_POSITION]->count, v0 = 0;
  const float *pos = g->attributes[T3_ATTR_POSITION]->array;
  float *col = far ? malloc(sizeof(float) * (size_t)nv * 3) : NULL;
  float *si = calloc((size_t)nv * 4, sizeof(float)), *sw = calloc((size_t)nv * 4, sizeof(float));
  for (int i = 0; i < n; i++) {
    int c = gs[i]->attributes[T3_ATTR_POSITION]->count;
    t3_color mc = ps[i].m->materials[0]->color;
    for (int v = v0; v < v0 + c; v++) {
      si[v * 4] = (float)ps[i].bone;
      sw[v * 4] = 1;
      /* Move the entire dropout, sprocket and motor with the hub. The
       * other ends of the stays, fork and chain stay on the frame. */
      if (ps[i].bone == ax.frame) {
        for (int end = 0; end < 2; end++) {
          int bone = end ? ax.front : ax.rear;
          if (!bone) continue;
          t3_vec3 hub = (end ? M.front_guard : M.rear_guard)->position;
          float dx = pos[3*v] - hub.x, dy = pos[3*v+1] - hub.y;
          if (dx*dx + dy*dy < .09f*.09f) si[v * 4] = (float)bone;
        }
      }
      if (col) col[v * 3] = mc.r, col[v * 3 + 1] = mc.g, col[v * 3 + 2] = mc.b;
    }
    v0 += c;
  }
  if (col) set_attr(g, T3_ATTR_COLOR, t3_attribute_new(T3_FLOAT32, col, nv, 3));
  set_attr(g, T3_ATTR_SKIN_INDEX, t3_attribute_new(T3_FLOAT32, si, nv, 4));
  set_attr(g, T3_ATTR_SKIN_WEIGHT, t3_attribute_new(T3_FLOAT32, sw, nv, 4));
  free(col), free(si), free(sw);
  return g;
}
/* ── the riders' files (tools/riders/write.mjs): meshes in the rest pose, each vertex on up to four of these bones ── */
enum { RB_TORSO, RB_HEAD, RB_UARM_L, RB_FARM_L, RB_UARM_R, RB_FARM_R, RB_THIGH_L, RB_SHIN_L, RB_THIGH_R, RB_SHIN_R, RB_FOOT_L, RB_FOOT_R, RB_CAP, RB_COUNT };
enum { RM_SKIN, RM_SHIRT, RM_BOTTOMS, RM_GEAR, RM_HAIR, RM_HAIRCARD, RM_EYE, RM_COUNT };
#define REST_LEG 0.44f /* the legs the files were made with (bike_leg_length of most bikes) */
static uint8_t *rider_bytes; /* the rider being built: its file, its materials */
static size_t rider_size;
static t3_material *rider_mats[RM_COUNT];
static t3_object *rider_bone(int b) {
  switch (b) {
  case RB_TORSO: return M.limb[RAG_TORSO];
  case RB_HEAD: return M.limb[RAG_HEAD];
  case RB_UARM_L: return M.limb[RAG_UARM_L];
  case RB_FARM_L: return M.limb[RAG_FARM_L];
  case RB_UARM_R: return M.limb[RAG_UARM_R];
  case RB_FARM_R: return M.limb[RAG_FARM_R];
  case RB_THIGH_L: return M.limb[RAG_THIGH_L];
  case RB_SHIN_L: return M.limb[RAG_SHIN_L];
  case RB_THIGH_R: return M.limb[RAG_THIGH_R];
  case RB_SHIN_R: return M.limb[RAG_SHIN_R];
  case RB_FOOT_L: return M.foot[0];
  case RB_FOOT_R: return M.foot[1];
  default: return M.cap ? M.cap : M.limb[RAG_HEAD];
  }
}
/* a bone's place in the rest pose (the pick screen's standing figure, main.c person_preview_pose) with legs of a length:
 * where it is and the turn of its +x about z */
static void rider_rest(int b, float leg, t3_mat4 *out) {
  float hip = 2 * leg + 0.1f, sh = hip + 0.52f;
  t3_vec3 p = { 0, hip, 0 };
  float a = 0;
  switch (b) {
  case RB_TORSO: a = 1.5707963f; break;
  case RB_HEAD: p.y = sh + 0.22f; break;
  case RB_UARM_L: case RB_UARM_R: p.y = sh, a = -1.65f; break;
  case RB_FARM_L: case RB_FARM_R: p.x = -0.024f, p.y = sh - 0.299f, a = -1.4f; break;
  case RB_THIGH_L: case RB_THIGH_R: a = -1.5707963f; break;
  case RB_SHIN_L: case RB_SHIN_R: p.y = hip - leg, a = -1.5707963f; break;
  case RB_FOOT_L: p.y = 0.1f, p.z = 0.12f; break;
  case RB_FOOT_R: p.y = 0.1f, p.z = -0.12f; break;
  default: p.x = -0.005f, p.y = sh + 0.245f; break;
  }
  t3_mat4_compose(out, p, t3_quat_from_axis_angle((t3_vec3){ 0, 0, 1 }, a), (t3_vec3){ 1, 1, 1 });
}
/* how far up a vertex at height y on bone b moves when the legs are longer than the file's (the tall bike's rider) */
static float rider_lift(int b, float y, float leg) {
  float d = leg - REST_LEG;
  switch (b) {
  case RB_FOOT_L: case RB_FOOT_R: return 0;
  case RB_SHIN_L: case RB_SHIN_R: return d * cw_clampf((y - 0.1f) / REST_LEG, 0, 1);
  case RB_THIGH_L: case RB_THIGH_R: return d * (1 + cw_clampf((y - 0.1f - REST_LEG) / REST_LEG, 0, 1));
  default: return 2 * d;
  }
}
static float rider_srgb(uint8_t v) { float c = v / 255.0f; return c <= 0.04045f ? c / 12.92f : cw_pow((c + 0.055f) / 1.055f, 2.4f); }
/* the mesh at *at (moved past it): its material and level of detail, and its geometry on the skeleton's bones bone_ix.
 * tint: the far mesh's colours are each vertex's own times its material's */
static t3_geometry *rider_geometry(const uint8_t **at, const uint8_t *end, const int *bone_ix, float leg, const t3_color *tint, uint32_t *mat, uint32_t *lod) {
  const uint8_t *p = *at;
  uint32_t h[4];
  if (end - p < 16) return NULL;
  memcpy(h, p, 16), p += 16;
  uint32_t nv = h[2], ni = h[3];
  if ((size_t)(end - p) < (size_t)nv * 44 + (size_t)ni * 4) return NULL;
  *mat = h[0], *lod = h[1];
  const uint8_t *pos = p, *nrm = pos + (size_t)nv * 12, *uv = nrm + (size_t)nv * 12, *col = uv + (size_t)nv * 8, *jn = col + (size_t)nv * 4, *wt = jn + (size_t)nv * 4,
                *ix = wt + (size_t)nv * 4;
  *at = ix + (size_t)ni * 4;
  float *fp = malloc(sizeof(float) * 3 * nv), *fc = malloc(sizeof(float) * 3 * nv), *fj = malloc(sizeof(float) * 4 * nv), *fw = malloc(sizeof(float) * 4 * nv);
  memcpy(fp, pos, sizeof(float) * 3 * nv);
  for (uint32_t v = 0; v < nv; v++) {
    float lift = 0;
    for (int k = 0; k < 4; k++) {
      int b = jn[v * 4 + k] < RB_COUNT ? jn[v * 4 + k] : 0;
      float w = wt[v * 4 + k] / 255.0f;
      fj[v * 4 + k] = (float)bone_ix[b], fw[v * 4 + k] = w;
      lift += w * rider_lift(b, fp[v * 3 + 1], leg);
    }
    fp[v * 3 + 1] += lift;
    t3_color t = tint && col[v * 4 + 3] < RM_COUNT ? tint[col[v * 4 + 3]] : (t3_color){ 1, 1, 1 };
    fc[v * 3] = rider_srgb(col[v * 4]) * t.r, fc[v * 3 + 1] = rider_srgb(col[v * 4 + 1]) * t.g, fc[v * 3 + 2] = rider_srgb(col[v * 4 + 2]) * t.b;
  }
  t3_geometry *g = t3_geometry_new();
  set_attr(g, T3_ATTR_POSITION, t3_attribute_new(T3_FLOAT32, fp, (int)nv, 3));
  set_attr(g, T3_ATTR_NORMAL, t3_attribute_new(T3_FLOAT32, nrm, (int)nv, 3));
  if (!tint) set_attr(g, T3_ATTR_UV, t3_attribute_new(T3_FLOAT32, uv, (int)nv, 2));
  set_attr(g, T3_ATTR_COLOR, t3_attribute_new(T3_FLOAT32, fc, (int)nv, 3));
  set_attr(g, T3_ATTR_SKIN_INDEX, t3_attribute_new(T3_FLOAT32, fj, (int)nv, 4));
  set_attr(g, T3_ATTR_SKIN_WEIGHT, t3_attribute_new(T3_FLOAT32, fw, (int)nv, 4));
  set_index(g, t3_attribute_new(T3_UINT32, ix, (int)ni, 1));
  free(fp), free(fc), free(fj), free(fw);
  return g;
}
/* two skinned geometries (position, normal, colour, bones) as one; either may be NULL */
static t3_geometry *skin_join(t3_geometry *a, t3_geometry *b) {
  if (!a || !b) return a ? a : b;
  static const t3_attr_slot SL[] = { T3_ATTR_POSITION, T3_ATTR_NORMAL, T3_ATTR_COLOR, T3_ATTR_SKIN_INDEX, T3_ATTR_SKIN_WEIGHT };
  int na = a->attributes[T3_ATTR_POSITION]->count, nb = b->attributes[T3_ATTR_POSITION]->count;
  t3_geometry *g = t3_geometry_new();
  for (int k = 0; k < (int)CW_ARRAY_LEN(SL); k++) {
    const t3_attribute *x = a->attributes[SL[k]], *y = b->attributes[SL[k]];
    int sz = x->item_size;
    float *d = malloc(sizeof(float) * (size_t)((na + nb) * sz));
    memcpy(d, x->array, sizeof(float) * (size_t)(na * sz));
    memcpy(d + na * sz, y->array, sizeof(float) * (size_t)(nb * sz));
    set_attr(g, SL[k], t3_attribute_new(T3_FLOAT32, d, na + nb, sz));
    free(d);
  }
  int ia = a->index->count, ib = b->index->count;
  uint32_t *ix = malloc(sizeof(uint32_t) * (size_t)(ia + ib));
  memcpy(ix, a->index->array, sizeof(uint32_t) * (size_t)ia);
  for (int i = 0; i < ib; i++) ix[ia + i] = ((const uint32_t *)b->index->array)[i] + (uint32_t)na;
  set_index(g, t3_attribute_new(T3_UINT32, ix, ia + ib, 1));
  free(ix);
  t3_release(a), t3_release(b);
  return g;
}
static t3_object *skin_mesh(t3_geometry *g, t3_material *mat, t3_skeleton *sk, const t3_object *like) {
  t3_skinned_mesh *sm = t3_skinned_mesh_new(g, mat);
  t3_release(g);
  /* the parts carry the rider's place in the world: bounds at the bind pose mean nothing */
  sm->mesh.base.frustum_culled = false;
  sm->mesh.base.cast_shadow = like ? like->cast_shadow : true;
  sm->mesh.base.receive_shadow = like ? like->receive_shadow : true;
  sm->mesh.base.render_order = like ? like->render_order : 0;
  t3_object_add(M.root, sm);
  t3_release(sm);
  t3_object_update_world_matrix(sm, false, false);
  t3_skinned_mesh_bind(sm, sk, NULL);
  return &sm->mesh.base;
}
static void skin_build(void) {
  t3_object *bones[MAX_BONES];
  int nb = 0;
  bones[nb++] = M.root; /* for the pieces no part moves */
  t3_object *moving[] = { M.frame, M.rear, M.front, M.rear_guard, M.front_guard, M.crank, M.pedal[0], M.pedal[1], M.cap, M.foot[0], M.foot[1], M.cargo, M.fork };
  axle_bones ax = {0};
  for (int i = 0; i < (int)CW_ARRAY_LEN(moving); i++) {
    if (!moving[i]) continue;
    if (moving[i] == M.frame) ax.frame = nb;
    if (moving[i] == M.rear_guard && !M.fork) ax.rear = nb;
    if (moving[i] == M.front_guard && !M.fork && !M.cargo) ax.front = nb;
    bones[nb++] = moving[i];
  }
  for (int i = 0; i < RAG_COUNT; i++) {
    if (M.limb[i]) bones[nb++] = M.limb[i];
    if (M.limb_r[i]) bones[nb++] = M.limb_r[i];
  }
  for(int i=0;i<ALIEN_PARTS;i++)if(M.alien[i])bones[nb++]=M.alien[i];
  t3_object_update_world_matrix(M.root, false, true);
  /* every mesh, on the bone of the nearest part that holds it */
  part *ps = malloc(sizeof *ps * MAX_PARTS);
  int np = 0;
  t3_object *st[MAX_PARTS];
  int sp = 0;
  for (int c = M.root->child_count - 1; c >= 0; c--) st[sp++] = M.root->children[c];
  while (sp) {
    t3_object *o = st[--sp];
    for (int c = o->child_count - 1; c >= 0 && sp < MAX_PARTS; c--) st[sp++] = o->children[c];
    if(person_only[rider_ix] && o->type==T3_MESH) {
      bool bicycle=false;
      for(t3_object *a=o;a&&a!=M.root;a=a->parent) {
        bicycle |= a==M.frame||a==M.rear||a==M.front||a==M.rear_guard||a==M.front_guard||a==M.cargo||a==M.fork;
        for(int j=0;j<ALIEN_PARTS;j++)bicycle |= M.alien[j]&&a==M.alien[j];
      }
      if(bicycle){o->visible=false;continue;}
    }
    if (o->type != T3_MESH || !o->visible || np == MAX_PARTS || !geo_mergeable(((t3_mesh *)o)->geometry) || ((t3_mesh *)o)->material_count != 1) continue;
    int bone = 0;
    for (const t3_object *a = o; a && a != M.root && !bone; a = a->parent)
      for (int k = 1; k < nb; k++)
        if (bones[k] == a) bone = k;
    ps[np++] = (part){ (t3_mesh *)o, bone };
  }
  /* the bike's parts are bound where they were built; the rider's bones at the rider's rest pose */
  t3_mat4 *inv = malloc(sizeof *inv * (size_t)nb);
  for (int k = 0; k < nb; k++) t3_mat4_invert(&inv[k], &bones[k]->matrix_world);
  int bone_ix[RB_COUNT] = { 0 };
  float leg = bike_leg_length(selected_bike[rider_ix]);
  for (int b = 0; b < RB_COUNT; b++) {
    const t3_object *o = rider_bone(b);
    for (int k = 1; k < nb; k++)
      if (bones[k] == o) bone_ix[b] = k;
    if (b == RB_CAP && !M.cap) continue;
    t3_mat4 rest;
    rider_rest(b, leg, &rest);
    t3_mat4_invert(&inv[bone_ix[b]], &rest);
  }
  t3_skeleton *sk = t3_skeleton_new(bones, nb, inv);
  free(inv);
  /* near: a skinned mesh per material (and shadow flags, attribute set) */
  part *run = malloc(sizeof *run * (size_t)np);
  bool *done = calloc((size_t)np, 1);
  M.near_n = 0;
  for (int i = 0; i < np; i++) {
    if (done[i]) continue;
    int nr = 0;
    for (int j = i; j < np; j++) {
      const t3_object *a = &ps[i].m->base, *b = &ps[j].m->base;
      if (!done[j] && ps[j].m->materials[0] == ps[i].m->materials[0] && a->cast_shadow == b->cast_shadow && a->receive_shadow == b->receive_shadow &&
          a->render_order == b->render_order && geo_merge_mask(ps[j].m->geometry) == geo_merge_mask(ps[i].m->geometry))
        run[nr++] = ps[j], done[j] = true;
    }
    if (M.near_n < (int)CW_ARRAY_LEN(M.near_mesh))
      M.near_mesh[M.near_n++] = skin_mesh(skin_geometry(run, nr, false, ax), ps[i].m->materials[0], sk, &ps[i].m->base);
  }
  /* the rider: a mesh a material, and its far mesh */
  t3_geometry *far_rider = NULL;
  if (rider_bytes && rider_size > 8 && !memcmp(rider_bytes, "BMR1", 4)) {
    const uint8_t *at = rider_bytes + 8, *end = rider_bytes + rider_size;
    uint32_t count;
    t3_geometry *standing_skin = NULL;
    memcpy(&count, rider_bytes + 4, 4);
    t3_color tint[RM_COUNT];
    for (int k = 0; k < RM_COUNT; k++) tint[k] = rider_mats[k]->color;
    for (uint32_t i = 0; i < count; i++) {
      uint32_t mi, lod;
      const uint8_t *was = at;
      t3_geometry *g = rider_geometry(&at, end, bone_ix, leg, NULL, &mi, &lod);
      if (!g) break;
      if (lod == 1) { /* the far mesh: again, with its colours tinted */
        t3_release(g);
        at = was;
        far_rider = rider_geometry(&at, end, bone_ix, leg, tint, &mi, &lod);
      } else if (mi < RM_COUNT && M.near_n < (int)CW_ARRAY_LEN(M.near_mesh)) {
        if (!lod && mi == RM_SKIN && person_only[rider_ix]) standing_skin = g;
        M.near_lod[M.near_n] = lod == 2 ? 2 : 1; /* the file's close meshes, and the same in fewer triangles for play */
        M.near_mesh[M.near_n++] = skin_mesh(g, rider_mats[mi], sk, NULL);
      }
      else t3_release(g);
    }
    /* Apply the optional relaxed hand shape once, before the close mesh
     * uploads. On the bike all three levels keep their original grip. */
    if (standing_skin && end-at >= 8 && !memcmp(at, "HND1", 4)) {
      uint32_t n;
      memcpy(&n, at+4, 4);
      at += 8;
      t3_attribute *xyz = standing_skin->attributes[T3_ATTR_POSITION];
      float *pos = xyz->array, *normal = standing_skin->attributes[T3_ATTR_NORMAL]->array;
      for (uint32_t j=0; j<n && end-at>=28; j++,at+=28) {
        uint32_t v;
        float offset[3];
        memcpy(&v, at, 4);
        if (v >= (uint32_t)xyz->count) continue;
        memcpy(offset, at+4, sizeof offset);
        for (int k=0; k<3; k++) pos[3*v+k] += offset[k];
        memcpy(normal+3*v, at+16, sizeof offset);
      }
    }
  }
  /* far: everything in one, each part in its material's colour */
  t3_material *mat = t3_mesh_standard_material_new(0xffffff);
  mat->vertex_colors = true;
  mat->roughness = 0.7f;
  t3_geometry *far_g = skin_join(np ? skin_geometry(ps, np, true, ax) : NULL, far_rider);
  M.far_mesh = far_g ? skin_mesh(far_g, mat, sk, np ? &ps[0].m->base : NULL) : NULL;
  if (M.far_mesh) M.far_mesh->visible = false;
  t3_release(mat);
  for (int i = 0; i < np; i++) ps[i].m->base.visible = false; /* the parts stay, as bones */
  t3_release(sk);
  free(done);
  free(run);
  free(ps);
}

/* rider idx near (every material) in the split screen views of near, far (one draw) in the others; CW_VIEWS_ALL:
 * one view, near only (masks apply with two views or more, so the far look is hidden instead) */
static bool riders_close; /* the pick screen: the riders' close meshes */
void models_close(bool close) { riders_close = close; }
void models_views(int idx, uint32_t near) {
  model_t *mm = &MS[CW_CLAMP(idx, 0, MAX_RIDERS - 1)];
  if (!mm->root) return;
  bool solo = near == CW_VIEWS_ALL;
  for (int i = 0; i < mm->near_n; i++) {
    mm->near_mesh[i]->visible = (solo || near != 0) && (!mm->near_lod[i] || mm->near_lod[i] == (riders_close ? 1 : 2));
    cw_object_set_views(mm->near_mesh[i], near);
  }
  if (mm->far_mesh) {
    mm->far_mesh->visible = !solo;
    cw_object_set_views(mm->far_mesh, solo || !near ? CW_VIEWS_ALL : ~near);
  }
}

#include "djbike.inc"
#include "penny.inc"
#include "bigwheel.inc"
#include "bmx.inc"

void models_build(cw_node parent) { models_build_rider(parent, 0); }

void models_build_rider(cw_node parent, int idx) {
  Mc = &MS[CW_CLAMP(idx, 0, MAX_RIDERS - 1)];
  rider_ix = (int)(Mc - MS);
  bool slim = slim_rider();
  bool jeans = jeans_rider(), bare_hair = bare_hair_rider();
  memset(&M, 0, sizeof M);
  mats m;
  make_mats(&m);
  if(selected_bike[rider_ix]==BIKE_PENNY) {
    m.saddle->color=lin(.24f,.105f,.045f);
    m.saddle->roughness=.65f;
    m.saddle->clearcoat=.15f;
  }
  M.root = t3_group_new();
  t3_geometry *cyl = t3_cylinder_geometry_new(1, 1, 1, 14, 1, false);
  int model = selected_bike[rider_ix];
  bike_fit fit = bike_fit_for(model);
  t3_geometry *spokes = geo_spokes(0.024f, model == BIKE_FOLDING ? .152f : fit.wheel_r - .045f,
                                    model == BIKE_FOLDING ? 16 : 32);
  M.frame = model == BIKE_BIGWHEEL ? build_bigwheel_frame(&m,cyl,fit) : model == BIKE_BMX ? build_bmx_frame(&m,cyl,fit) : model == BIKE_PENNY ? build_penny_frame(&m,cyl,fit) : model == BIKE_DJ ? build_dj_frame(&m,cyl,fit) : model == BIKE_FOLDING ? build_frame(&m, cyl) : build_full_frame(&m, cyl, model, fit);
  if (model == BIKE_FOLDING || model == BIKE_EBIKE) {
    /* Through axles span both dropouts. */
    for (int i = 0; i < 2; i++) {
      cw_vec2 a = i ? fit.front_axle : fit.rear_axle;
      tube3(M.frame,cyl,m.alloy,(t3_vec3){a.x,a.y,-.065f},(t3_vec3){a.x,a.y,.065f},.012f);
    }
  }
  t3_object_add(M.root, M.frame);
  t3_release(M.frame);
  if(model==BIKE_PENNY||model==BIKE_BIGWHEEL) {
    M.fork=model==BIKE_BIGWHEEL?build_bigwheel_fork(&m,cyl):build_penny_fork(&m,cyl);
    t3_object_add(M.root,M.fork);t3_release(M.fork);
  }
  if(model==BIKE_BMX)build_bmx_alien(cyl);
  M.crank = build_crank(&m);
  t3_object_add(M.fork ? M.fork : M.frame, M.crank);
  t3_release(M.crank);
  M.rear = model==BIKE_BIGWHEEL?build_bigwheel_rear(&m,cyl):build_wheel(&m, spokes, fit.wheel_r, model);
  if (model == BIKE_DJ) {
    M.front=t3_group_new();
    t3_geometry *small=geo_spokes(.024f,fit.front_r-.045f,32);
    for(int side=-1;side<=1;side+=2) {
      t3_object *wheel=build_wheel(&m,small,fit.front_r,model);
      wheel->position.z=side*.49f;t3_object_add(M.front,wheel);t3_release(wheel);
    }
    t3_release(small);
    M.cargo=build_dj_cargo(&m,cyl);t3_object_add(M.root,M.cargo);t3_release(M.cargo);
  } else if (model == BIKE_BIGWHEEL) {
    t3_geometry *front_spokes=geo_spokes(.024f,fit.front_r-.05f,36);
    M.front=build_wheel(&m,front_spokes,fit.front_r,model);t3_release(front_spokes);
  } else if (model == BIKE_PENNY) {
    t3_geometry *large=geo_spokes(.024f,fit.front_r-.034f,56);
    M.front=build_wheel(&m,large,fit.front_r,model);
    t3_release(large);
  } else M.front = build_wheel(&m, spokes, fit.wheel_r, model);
  if (model == BIKE_CRUISER) {
    /* The reference cruiser has a large red and cream concentric front hub. */
    t3_geometry *disc=t3_cylinder_geometry_new(.105f,.105f,.008f,40,1,false);
    t3_mesh *dm=mesh(M.front,disc,m.paint);dm->base.position.z=.055f;
    t3_object_set_rotation(&dm->base,1.5707963f,0,0);
    t3_release(disc);
    for (int k=0;k<3;k++) {
      t3_geometry *ring=t3_torus_geometry_new(.034f+k*.028f,.007f,6,40,6.2831853f);
      t3_mesh *rm=mesh(M.front,ring,m.sole);rm->base.position.z=.063f;
      t3_release(ring);
    }
    /* Layered rear spoke cover mirrors the fan-shaped metalwork. */
    for (int k=0;k<3;k++) {
      t3_geometry *arc=t3_torus_geometry_new(.12f+k*.032f,.006f,6,22,2.7f);
      t3_mesh *am=mesh(M.rear,arc,k&1?m.paint:m.sole);
      am->base.position.z=.057f;t3_object_set_rotation(&am->base,0,0,-.95f);
      t3_release(arc);
    }
  }
  t3_object_add(M.root, M.rear);
  t3_object_add(M.root, M.front);
  t3_release(M.rear);
  t3_release(M.front);
  M.rear_guard = t3_group_new();
  M.front_guard = t3_group_new();
  /* Guards follow the hubs without spinning. Bind at the rest axles so
   * their skin matrices also carry the frame ends through wheel travel. */
  M.rear_guard->position = (t3_vec3){ fit.rear_axle.x, fit.rear_axle.y, 0 };
  M.front_guard->position = (t3_vec3){ fit.front_axle.x, fit.front_axle.y, 0 };
  if (model != BIKE_EBIKE && model != BIKE_PENNY && model != BIKE_BMX && model != BIKE_BIGWHEEL) {
    mudguard(M.rear_guard, &m, (t3_vec2){ 0, 0 }, 0.35f, 2.3f);
    if(model != BIKE_DJ) mudguard(M.front_guard, &m, (t3_vec2){ 0, 0 }, 0.5f, 2.0f);
  }
  t3_object_add(M.root, M.rear_guard);
  t3_object_add(M.root, M.front_guard);
  t3_release(M.rear_guard);
  t3_release(M.front_guard);

  /* All three riders share the same bones, driven by the pose every frame: the limbs (each runs along its +x), the
   * feet (ankle hinges: the shoes turn independently of the shins) and, for the first rider, the cap (its own piece: it
   * flies off in a crash). The figure itself is the rider's file, skinned to them in skin_build. */
  for (int i = 0; i < RAG_COUNT; i++) M.limb[i] = limb_group(M.root);
  for (int side = 0; side < 2; side++) M.foot[side] = limb_group(M.root);
  if (!bare_hair) M.cap = limb_group(M.root);
  char file[32];
  snprintf(file, sizeof file, "riders/r%d.rider", jeans ? 2 : slim ? 1 : 0);
  rider_bytes = cw_asset_load(file, &rider_size);
  if (!rider_bytes) cw_error("bikemesa: no %s", file);
  rider_mats[RM_SKIN] = m.skin, rider_mats[RM_SHIRT] = m.shirt, rider_mats[RM_BOTTOMS] = m.shorts, rider_mats[RM_GEAR] = m.gear, rider_mats[RM_HAIR] = m.hair, rider_mats[RM_HAIRCARD] = m.haircard, rider_mats[RM_EYE] = m.eye;

  skin_build();
  free(rider_bytes);
  rider_bytes = NULL;
  char nm[16];
  snprintf(nm, sizeof nm, rider_ix ? "Bike%d" : "Bike", rider_ix + 1);
  M.node = cw_node_new("Node3D", nm);
  cw_node_add_child(parent, M.node);
  cw_node3d_set_object(M.node, M.root);
  /* Only drawable skins receive stains; hidden construction meshes are bones,
   * and must not consume the decal clipping budget before the visible skin. */
  M.decal_receiver=cw_node_new("Node3D","Skin");cw_node_add_child(M.node,M.decal_receiver);
  t3_object *receiver=cw_node3d_object(M.decal_receiver);
  for(int i=0;i<=M.near_n;i++) {
    t3_object *o=i==0?M.far_mesh:M.near_mesh[i-1];if(!o)continue;
    t3_retain(o);t3_object_remove(o->parent,o);t3_object_add(receiver,o);t3_release(o);
  }
  t3_release(M.root);
  t3_release(cyl);
  t3_release(spokes);
  free_mats(&m);
}

static void put(t3_object *o, cw_xform2 x) {
  o->position = (t3_vec3){ x.p.x, x.p.y, 0 };
  t3_object_set_rotation(o, 0, 0, cw_atan2(x.q.s, x.q.c));
}

static void put3(t3_object *o, cw_xform3 x) {
  o->position = x.p;
  t3_object_set_quaternion(o, x.q);
}

static t3_vec3 neck_rot(t3_quat q, t3_vec3 v) {
  t3_vec3 t = { 2 * (q.y * v.z - q.z * v.y), 2 * (q.z * v.x - q.x * v.z), 2 * (q.x * v.y - q.y * v.x) };
  return (t3_vec3){ v.x + q.w * t.x + q.y * t.z - q.z * t.y,
                    v.y + q.w * t.y + q.z * t.x - q.x * t.z,
                    v.z + q.w * t.z + q.x * t.y - q.y * t.x };
}
void models_sync(const bike_pose *p) { models_sync_rider(0, p, p->z); }

void models_chocolate(int rider) { MS[CW_CLAMP(rider,0,MAX_RIDERS-1)].chocolate_pending=true; }
void models_chocolate_hit(int rider,t3_vec3 point,t3_vec3 normal) {
  model_t *m=&MS[CW_CLAMP(rider,0,MAX_RIDERS-1)];
  /* Keep persistent stains bounded; the broad river coating remains too. */
  if(m->chocolate_hit_count>=4||m->chocolate_hit_total>=12)return;
  int i=m->chocolate_hit_count++;
  m->chocolate_hits[i]=point;m->chocolate_normals[i]=normal;m->chocolate_hit_total++;
}
/* rider idx's model at its pose, its lane z across the track */
static void models_sync_rider_(const bike_pose *p, float z);
void models_sync_rider(int idx, const bike_pose *p, float z) {
  Mc = &MS[CW_CLAMP(idx, 0, MAX_RIDERS - 1)];
  if (M.root) models_sync_rider_(p, z);
  if(M.root && M.alien[0]) {
    t3_quat q=M.root->quaternion, inv={-q.x,-q.y,-q.z,q.w};
    for(int i=0;i<ALIEN_PARTS;i++) {
      t3_vec3 a=p->alien[i].p, b=M.root->position;
      M.alien[i]->position=neck_rot(inv,(t3_vec3){a.x-b.x,a.y-b.y,a.z-b.z});
      t3_object_set_quaternion(M.alien[i],t3_quat_multiply(inv,p->alien[i].q));
    }
  }
  if(M.root&&M.chocolate_hit_count) {
    t3_object_update_world_matrix(M.root,true,true);
    for(int i=0;i<M.chocolate_hit_count;i++) {
      t3_vec3 at=M.chocolate_hits[i],n=M.chocolate_normals[i];
      /* Riding models have a lane offset; ragdolls use world coordinates. */
      if(!p->ragdoll)at.z-=z;
      cw_node d=cw_node_new("Decal3D","Chocolate impact");cw_node_add_child(M.node,d);
      cw_node_set(d,"mode",cw_val_enum("MESH"));cw_node_set(d,"target",cw_val_string("../Skin"));
      cw_node_set(d,"blend",cw_val_enum("MIX"));
      cw_node_set(d,"color",cw_val_color(.055f,.012f,.004f,.94f));
      cw_node_set(d,"size",cw_val_vec3(.36f,.42f,.45f));
      cw_node_set(d,"normal_fade",cw_val_float(0));
      cw_node_set(d,"max_triangles",cw_val_int(768));
      cw_node3d_set_position(d,at);
      t3_vec3 up=fabsf(n.y)>.9f?(t3_vec3){0,0,1}:(t3_vec3){0,1,0};
      cw_node3d_look_at(d,(t3_vec3){at.x-n.x,at.y-n.y,at.z-n.z},up);
    }
    M.chocolate_hit_count=0;
  }
  if(M.root&&M.chocolate_pending&&!M.chocolate_stamped) {
    M.chocolate_pending=false;M.chocolate_stamped=true;
    t3_object_update_world_matrix(M.root,true,true);
    float x=p->ragdoll?p->frame3.p.x:p->frame.p.x;
    float y=p->ragdoll?p->frame3.p.y:p->frame.p.y;
    float depth=p->ragdoll?p->frame3.p.z:0;
    /* Split the same triangle budget between bike and posed clothing.
     * Frame-only projectors can miss a separated ragdoll. Skin weights
     * keep the resulting stains attached throughout the tumble. */
    for(int j=0;j<6;j++) {
      t3_vec3 at={x+(j-1)*.42f,y+(j%2)*.65f,depth+.15f};
      if(j>=3) {
        const int limbs[]={RAG_TORSO,RAG_THIGH_L,RAG_THIGH_R};
        int limb=limbs[j-3];
        if(p->ragdoll)at=p->limb3[limb].p;
        else at=(t3_vec3){p->limb[limb].p.x,p->limb[limb].p.y,0};
        at.z+=.08f;
      }
      cw_node d=cw_node_new("Decal3D","Chocolate splash");cw_node_add_child(M.node,d);
      cw_node_set(d,"mode",cw_val_enum("MESH"));cw_node_set(d,"target",cw_val_string("../Skin"));
      cw_node_set(d,"blend",cw_val_enum("MIX"));
      cw_node_set(d,"color",cw_val_color(.055f,.012f,.004f,.88f));
      cw_node_set(d,"size",cw_val_vec3(j<3?.72f:.62f,j<3?.82f:.68f,1.6f));
      cw_node_set(d,"normal_fade",cw_val_float(0));
      cw_node_set(d,"max_triangles",cw_val_int(2048));
      cw_node3d_set_position(d,at);
    }
  }
}
void models_refresh(int idx) {
  model_t *mm = &MS[CW_CLAMP(idx, 0, MAX_RIDERS - 1)];
  if (mm->root) t3_object_update_world_matrix(mm->root, true, true);
}
/* Place an arm segment by its visible centre line (its construction mesh
 * carries a lateral offset). This keeps the hands on the articulated bar. */
static void dj_arm_segment(t3_object *o,t3_vec3 a,t3_vec3 b,float depth) {
  t3_vec3 d={b.x-a.x,b.y-a.y,b.z-a.z};
  float len=sqrtf(d.x*d.x+d.y*d.y+d.z*d.z);
  if(len<.0001f)return;
  d=(t3_vec3){d.x/len,d.y/len,d.z/len};
  t3_quat q={0,-d.z,d.y,1+d.x};
  float n=sqrtf(q.y*q.y+q.z*q.z+q.w*q.w);
  if(n<.0001f)q=(t3_quat){0,1,0,0};
  else q=(t3_quat){0,q.y/n,q.z/n,q.w/n};
  t3_vec3 offset=neck_rot(q,(t3_vec3){0,0,depth});
  o->position=(t3_vec3){a.x-offset.x,a.y-offset.y,a.z-offset.z};
  t3_object_set_quaternion(o,q);
}
static void dj_hands(const bike_pose *p) {
  if(!M.cargo || p->ragdoll || p->hands_free)return;
  for(int side=0;side<2;side++) {
    float sign=side?-1:1;
    int ua=side?RAG_UARM_R:RAG_UARM_L,fa=side?RAG_FARM_R:RAG_FARM_L;
    t3_vec3 shoulder={p->limb[ua].p.x,p->limb[ua].p.y,sign*.20f};
    t3_vec3 local=neck_rot(M.cargo->quaternion,(t3_vec3){-.56f,1.18f,sign*.25f});
    t3_vec3 hand={M.cargo->position.x+local.x,M.cargo->position.y+local.y,local.z};
    t3_vec3 d={hand.x-shoulder.x,hand.y-shoulder.y,hand.z-shoulder.z};
    float len=sqrtf(d.x*d.x+d.y*d.y+d.z*d.z);
    if(len<.001f)continue;
    t3_vec3 axis={d.x/len,d.y/len,d.z/len};
    t3_vec3 bend={axis.x*axis.y,-1+axis.y*axis.y,axis.z*axis.y};
    float bn=sqrtf(bend.x*bend.x+bend.y*bend.y+bend.z*bend.z);
    float h=sqrtf(fmaxf(0,.3f*.3f-len*len*.25f))/fmaxf(bn,.001f);
    t3_vec3 elbow={shoulder.x+d.x*.5f+bend.x*h,shoulder.y+d.y*.5f+bend.y*h,shoulder.z+d.z*.5f+bend.z*h};
    dj_arm_segment(M.limb[ua],shoulder,elbow,sign*.20f);
    dj_arm_segment(M.limb[fa],elbow,hand,sign*.22f);
  }
}
/* Equal-length two-bone IK in 3D. The old elbow/knee picks the bend side;
 * hands and shoes stay attached while the large wheel yaws between the legs. */
static t3_vec3 penny_joint(t3_vec3 a,t3_vec3 b,t3_vec3 hint,float bone) {
  t3_vec3 d={b.x-a.x,b.y-a.y,b.z-a.z};
  float len=sqrtf(d.x*d.x+d.y*d.y+d.z*d.z);
  t3_vec3 axis={d.x/fmaxf(len,.001f),d.y/fmaxf(len,.001f),d.z/fmaxf(len,.001f)};
  t3_vec3 mid={(a.x+b.x)*.5f,(a.y+b.y)*.5f,(a.z+b.z)*.5f};
  t3_vec3 v={hint.x-mid.x,hint.y-mid.y,hint.z-mid.z};
  float along=v.x*axis.x+v.y*axis.y+v.z*axis.z;
  v=(t3_vec3){v.x-axis.x*along,v.y-axis.y*along,v.z-axis.z*along};
  float n=sqrtf(v.x*v.x+v.y*v.y+v.z*v.z);
  float h=sqrtf(fmaxf(0,bone*bone-len*len*.25f))/fmaxf(n,.001f);
  return (t3_vec3){mid.x+v.x*h,mid.y+v.y*h,mid.z+v.z*h};
}
static void penny_steer(const bike_pose *p) {
  if(!M.fork || p->ragdoll)return;
  int model=selected_bike[(int)(Mc-MS)];
  bike_fit fit=bike_fit_for(model);
  t3_quat pitch=t3_quat_from_axis_angle((t3_vec3){0,0,1},cw_atan2(p->frame.q.s,p->frame.q.c));
  t3_quat turn=t3_quat_from_axis_angle((t3_vec3){0,1,0},p->steering);
  t3_quat q=t3_quat_multiply(pitch,turn);
  M.fork->position=(t3_vec3){p->front.p.x,p->front.p.y,0};
  t3_object_set_quaternion(M.fork,q);
  t3_object_set_quaternion(M.front,t3_quat_multiply(q,t3_quat_from_axis_angle((t3_vec3){0,0,1},p->crank)));
  for(int side=0;side<2;side++) {
    float sign=side?-1:1;
    int ua=side?RAG_UARM_R:RAG_UARM_L,fa=side?RAG_FARM_R:RAG_FARM_L;
    int th=side?RAG_THIGH_R:RAG_THIGH_L,sn=side?RAG_SHIN_R:RAG_SHIN_L;
    if(!p->hands_free) {
      t3_vec3 a={p->limb[ua].p.x,p->limb[ua].p.y,sign*.20f};
      t3_vec3 v=neck_rot(q,(t3_vec3){fit.bars.x,fit.bars.y,sign*.245f});
      t3_vec3 b={p->front.p.x+v.x,p->front.p.y+v.y,v.z};
      t3_vec3 hint={p->limb[fa].p.x,p->limb[fa].p.y,sign*.22f};
      t3_vec3 joint=penny_joint(a,b,hint,.3f);
      dj_arm_segment(M.limb[ua],a,joint,sign*.20f);dj_arm_segment(M.limb[fa],joint,b,sign*.22f);
    }
    if(!p->feet_free) {
      t3_vec3 hip={p->limb[th].p.x,p->limb[th].p.y,sign*.10f};
      float sa,ca;cw_sincos(p->crank,&sa,&ca);
      t3_vec3 v=neck_rot(q,(t3_vec3){sign*.17f*ca,sign*.17f*sa+.105f,sign*.12f});
      t3_vec3 foot={p->front.p.x+v.x,p->front.p.y+v.y,v.z};
      t3_vec3 hint={p->limb[sn].p.x,p->limb[sn].p.y,sign*.12f};
      t3_vec3 knee=penny_joint(hip,foot,hint,bike_leg_length(model));
      dj_arm_segment(M.limb[th],hip,knee,sign*.10f);dj_arm_segment(M.limb[sn],knee,foot,sign*.12f);
      M.foot[side]->position=foot;t3_object_set_quaternion(M.foot[side],q);
    }
  }
}
/* The physics pose is planar. Swivel the rendered arm around its shoulder
 * to grip axis to give the elbows clearance as the rider folds forward.
 * The shoulder and grip are fixed points of the rotation. Their depths
 * match the authored joints in tools/riders/body.mjs. */
static void riding_elbows(const bike_pose *p, int rider) {
  float swivel = (rider == 0 ? .24f : rider == 1 ? .15f : .19f) + .08f*p->lean;
  for (int side = 0; side < 2; side++) {
    float sign = side ? -1 : 1;
    int ua = side ? RAG_UARM_R : RAG_UARM_L, fa = side ? RAG_FARM_R : RAG_FARM_L;
    cw_xform2 upper = p->limb[ua], lower = p->limb[fa];
    t3_vec3 shoulder = { upper.p.x, upper.p.y, sign*(rider == 0 ? .216f : .2f) };
    t3_vec3 delta = { lower.p.x + .3f*lower.q.c - shoulder.x,
                      lower.p.y + .3f*lower.q.s - shoulder.y, sign*.225f - shoulder.z };
    float len = sqrtf(delta.x*delta.x + delta.y*delta.y + delta.z*delta.z);
    if (len < .05f) continue;
    t3_vec3 axis = { delta.x/len, delta.y/len, delta.z/len };
    t3_quat twist = t3_quat_from_axis_angle(axis, -sign*swivel + .105f*p->drive);
    for (int j = 0; j < 2; j++) {
      t3_object *bone = M.limb[j ? fa : ua];
      t3_vec3 v = neck_rot(twist, (t3_vec3){ bone->position.x-shoulder.x, bone->position.y-shoulder.y, -shoulder.z });
      bone->position = (t3_vec3){ shoulder.x+v.x, shoulder.y+v.y, shoulder.z+v.z };
      t3_object_set_quaternion(bone, t3_quat_multiply(twist, bone->quaternion));
    }
  }
}

/* The gaze follows the grade more slowly than the frame. The sine is
 * continuous through a loop, and the neck flexes with the riding effort.
 * Keep the cap on the same pivot right up until the physical crash. */
static void riding_gaze(const bike_pose *p, int rider) {
  t3_object *head = M.limb[RAG_HEAD];
  float pitch = -.31f*p->frame.q.s + .054f*p->lean - (rider == 0 ? .056f : rider == 1 ? .016f : .037f);
  t3_quat q = t3_quat_multiply(head->quaternion, t3_quat_from_axis_angle((t3_vec3){0,0,1}, pitch));
  if (p->steering != 0)
    q = t3_quat_multiply(q, t3_quat_from_axis_angle((t3_vec3){0,1,0}, .46f*p->steering));
  t3_object_set_quaternion(head,q);
  if (M.cap) {
    t3_vec3 off = neck_rot(q, (t3_vec3){-.005f,.025f,0});
    M.cap->position = (t3_vec3){head->position.x+off.x, head->position.y+off.y, head->position.z+off.z};
    t3_object_set_quaternion(M.cap,q);
  }
}

static void models_sync_rider_(const bike_pose *p, float z) {
  float leg_length=bike_leg_length(selected_bike[(int)(Mc-MS)]);
  for (int side = 0; side < 2; side++)
    t3_object_set_rotation(M.pedal[side], 0, 0, p->ankle[side] - p->crank);
  if (p->ragdoll) { /* a crash: every piece where the crash world has it (world space) */
    if (cw_node_valid(M.node)) cw_node3d_set_position(M.node, (t3_vec3){ 0, 0, 0 });
    if (cw_node_valid(M.node)) cw_node3d_set_rotation(M.node, (t3_vec3){ 0, 0, 0 });
    M.root->position = (t3_vec3){ 0, 0, 0 };
    t3_object_set_rotation(M.root, 0, 0, 0);
    put3(M.frame, p->frame3);
    put3(M.rear, p->rear3);
    put3(M.front, p->front3);
    if(M.fork) put3(M.fork,p->frame3);
    if(M.cargo) put3(M.cargo,(cw_xform3){p->front3.p,p->frame3.q});
    put3(M.rear_guard, (cw_xform3){ p->rear3.p, p->frame3.q });
    put3(M.front_guard, (cw_xform3){ p->front3.p, p->frame3.q });
    t3_object_set_rotation(M.crank, 0, 0, p->crank);
    for (int i = 0; i < RAG_COUNT; i++)
      if (M.limb[i]) put3(M.limb[i], p->limb3[i]);
    for (int side = 0; side < 2; side++) {
      int sn = side ? RAG_SHIN_R : RAG_SHIN_L;
      cw_xform3 leg = p->limb3[sn];
      float depth = side ? -0.12f : 0.12f;
      t3_vec3 tip = neck_rot(leg.q, (t3_vec3){ leg_length, 0, depth });
      M.foot[side]->position = (t3_vec3){ leg.p.x + tip.x, leg.p.y + tip.y, leg.p.z + tip.z };
      t3_object_set_quaternion(M.foot[side], t3_quat_multiply(leg.q,
        t3_quat_from_axis_angle((t3_vec3){ 0, 0, 1 }, 1.5707963f)));
    }
    if (M.cap) put3(M.cap, p->cap3);
    return;
  }
  t3_vec3 transformed;
  float roll;
  if (track_corkscrew_pose(model_track, p->frame.p.x, 0, z, &transformed, &roll)) {
    t3_vec3 pos = { 0, transformed.y, transformed.z };
    if (cw_node_valid(M.node)) cw_node3d_set_position(M.node, pos);
    if (cw_node_valid(M.node)) cw_node3d_set_rotation(M.node, (t3_vec3){ roll, 0, 0 });
    M.root->position = pos;
    t3_object_set_rotation(M.root, roll, 0, 0);
  } else {
    if (cw_node_valid(M.node)) cw_node3d_set_position(M.node, (t3_vec3){ 0, 0, z });
    if (cw_node_valid(M.node)) cw_node3d_set_rotation(M.node, (t3_vec3){ 0, 0, 0 });
    M.root->position = (t3_vec3){ 0, 0, z };
    t3_object_set_rotation(M.root, 0, 0, 0);
  }
  put(M.frame, p->frame);
  put(M.rear, p->rear);
  put(M.front, p->front);
  if(M.cargo) {
    put(M.cargo,(cw_xform2){p->front.p,p->frame.q});
    t3_quat pitch=t3_quat_from_axis_angle((t3_vec3){0,0,1},cw_atan2(p->frame.q.s,p->frame.q.c));
    t3_quat turn=t3_quat_from_axis_angle((t3_vec3){0,1,0},p->steering);
    t3_quat assembly=t3_quat_multiply(pitch,turn);
    t3_object_set_quaternion(M.cargo,assembly);
    float spin=cw_atan2(p->front.q.s,p->front.q.c)-cw_atan2(p->frame.q.s,p->frame.q.c);
    t3_object_set_quaternion(M.front,t3_quat_multiply(assembly,
      t3_quat_from_axis_angle((t3_vec3){0,0,1},spin)));
  }
  put(M.rear_guard, (cw_xform2){ p->rear.p, p->frame.q });
  put(M.front_guard, (cw_xform2){ p->front.p, p->frame.q });
  t3_object_set_rotation(M.crank, 0, 0, p->crank);
  M.crank->position = (t3_vec3){ 0, 0, 0 };
  for (int i = 0; i < RAG_COUNT; i++)
    if (M.limb[i]) put(M.limb[i], p->limb[i]);
  for (int side = 0; side < 2; side++) {
    int sn = side ? RAG_SHIN_R : RAG_SHIN_L;
    cw_xform2 leg = p->limb[sn];
    put(M.foot[side], (cw_xform2){ { leg.p.x + leg_length * leg.q.c,
                                    leg.p.y + leg_length * leg.q.s }, cw_rot2_from_angle(cw_rot2_angle(p->frame.q) + p->ankle[side]) });
    M.foot[side]->position.z = side ? -0.12f : 0.12f;
  }
  if (M.cap) put(M.cap, p->cap);
  int seat = (int)(Mc-MS);
  if (!person_only[seat]) {
    /* Counterbalance the loaded pedal. Roll the chest about the hips,
     * let the neck follow part way, and keep both grips planted. */
    if (p->drive != 0) {
      t3_object *torso = M.limb[RAG_TORSO], *head = M.limb[RAG_HEAD];
      t3_quat roll = t3_quat_from_axis_angle((t3_vec3){p->frame.q.c,p->frame.q.s,0}, .039f*p->drive);
      t3_object_set_quaternion(torso, t3_quat_multiply(roll, torso->quaternion));
      head->position.z += .016f*p->drive;
    }
    riding_gaze(p, selected_character[seat]);
    if (!M.cargo && !M.fork) riding_elbows(p, selected_character[seat]);
    dj_hands(p);
    penny_steer(p);
  }
}

/* before the scene goes: a rider's skinned meshes hold its skeleton, the skeleton holds its bones and the first bone is the
 * root the meshes hang from. That ring of references never reaches zero, so every load left a rider behind (8 MB on the
 * first track, until the cart ran out of memory at its 1 GB cap about 84 loads in). Unbinding breaks the ring */
void models_unbind(void) {
  for (int r = 0; r < MAX_RIDERS; r++)
    for (int i = 0; i <= MS[r].near_n; i++) {
      t3_object *o = i == 0 ? MS[r].far_mesh : MS[r].near_mesh[i - 1];
      if (!o) continue;
      cw_object_set_views(o, CW_VIEWS_ALL); /* the mask table holds the mesh too */
      t3_skinned_mesh *sm = (t3_skinned_mesh *)o;
      t3_release(sm->skeleton);
      sm->skeleton = NULL;
    }
}

void models_forget(void) {
  memset(MS, 0, sizeof MS);
  Mc = MS;
}

void models_turntable(int idx, float angle, float center_x) {
  t3_object *root = MS[CW_CLAMP(idx, 0, MAX_RIDERS - 1)].root;
  if (!root) return;
  float sn, cs;
  cw_sincos(angle, &sn, &cs);
  t3_object_set_rotation(root, 0, angle, 0);
  root->position = (t3_vec3){ center_x * (1 - cs), 0, center_x * sn };
}

