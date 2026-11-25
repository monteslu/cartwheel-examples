/* racer's kart modelling kit (meshes built from code) and the kart rig: materials, wheels, driver, plates, flames.
 * The six vehicles' shapes are in models_veh.c; the motion is in kartgfx.c.
 *
 * Each vehicle is a handful of merged meshes (one per material slot, models.h) built once and shared by every kart
 * of that vehicle. Paint, the one thing that differs, is a material per kart. Vertex colours carry grime, rust, decals
 * and the colours of the driver, so a whole kart is a few draws. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cartwheel/math.h"
#include "cartwheel/rim_light.h"
#include "models.h"

const float KART_RGB[8][3] = { { 0.95f, 0.25f, 0.2f }, { 0.2f, 0.55f, 0.95f }, { 0.95f, 0.8f, 0.15f }, { 0.3f, 0.8f, 0.35f },
                               { 0.85f, 0.4f, 0.9f }, { 0.95f, 0.55f, 0.15f }, { 0.25f, 0.85f, 0.85f }, { 0.9f, 0.9f, 0.9f } };

const float C_STEEL[3] = { 0.55f, 0.56f, 0.58f }, C_RUST[3] = { 0.5f, 0.28f, 0.16f }, C_DARK[3] = { 0.1f, 0.1f, 0.11f };
const float C_CHROME[3] = { 0.9f, 0.92f, 0.95f }, C_BRASS[3] = { 0.8f, 0.6f, 0.25f }, C_WHITE[3] = { 0.92f, 0.92f, 0.9f };
const float C_BLACK[3] = { 0.04f, 0.04f, 0.045f }, C_YELLOW[3] = { 0.95f, 0.78f, 0.1f }, C_RED[3] = { 0.8f, 0.12f, 0.1f };

void rgb_mix(float out[3], const float a[3], const float b[3], float t) {
  for (int i = 0; i < 3; i++) out[i] = a[i] + (b[i] - a[i]) * t;
}
void rgb_mul(float out[3], const float a[3], float k) {
  for (int i = 0; i < 3; i++) out[i] = a[i] * k;
}

/* ── transforms ─────────────────────────────────────────────────────── */

xf xf_at(float x, float y, float z) { return (xf){ { x, y, z }, { 0, 0, 0, 1 }, { 1, 1, 1 } }; }
xf xf_rot(float x, float y, float z, float rx, float ry, float rz) {
  return (xf){ { x, y, z }, t3_quat_from_euler((t3_euler){ rx, ry, rz, T3_XYZ }), { 1, 1, 1 } };
}
xf xf_scaled(xf a, float sx, float sy, float sz) {
  a.s = (t3_vec3){ a.s.x * sx, a.s.y * sy, a.s.z * sz };
  return a;
}
static t3_quat quat_from_to(t3_vec3 f, t3_vec3 t) {
  f = v3norm(f), t = v3norm(t);
  float d = v3dot(f, t);
  if (d > 0.99999f) return (t3_quat){ 0, 0, 0, 1 };
  if (d < -0.99999f) {
    t3_vec3 ax = fabsf(f.x) < 0.9f ? v3(1, 0, 0) : v3(0, 0, 1);
    return t3_quat_from_axis_angle(v3norm(v3cross(f, ax)), 3.14159265f);
  }
  return t3_quat_from_axis_angle(v3norm(v3cross(f, t)), acosf(d));
}
xf xf_between(t3_vec3 a, t3_vec3 b, float rs) {
  t3_vec3 d = v3sub(b, a);
  float l = v3len(d);
  xf x = { v3mul(v3add(a, b), 0.5f), { 0, 0, 0, 1 }, { rs, l, rs } };
  if (l > 1e-6f) x.q = quat_from_to(v3(0, 1, 0), d);
  return x;
}
t3_vec3 xf_apply(const xf *x, t3_vec3 p) {
  p = (t3_vec3){ p.x * x->s.x, p.y * x->s.y, p.z * x->s.z };
  return v3add(t3_vec3_apply_quat(p, x->q), x->p);
}
void place_tube(t3_object *o, t3_vec3 a, t3_vec3 b) {
  xf x = xf_between(a, b, 1);
  t3_object_set_position(o, x.p.x, x.p.y, x.p.z);
  t3_object_set_quaternion(o, x.q);
  t3_object_set_scale(o, 1, x.s.y, 1);
}

/* ── the builder ────────────────────────────────────────────────────── */

static float hash3(t3_vec3 p) {
  uint32_t h = (uint32_t)((int)floorf(p.x * 37.0f) * 73856093) ^ (uint32_t)((int)floorf(p.y * 37.0f) * 19349663) ^ (uint32_t)((int)floorf(p.z * 37.0f) * 83492791);
  h ^= h >> 13, h *= 0x5bd1e995u, h ^= h >> 15;
  return (float)(h & 0xffff) / 65535.0f;
}

int mb_vert(mb *b, t3_vec3 p, t3_vec3 n, const float rgb[3]) {
  if (b->nv == b->cv) {
    b->cv = b->cv ? b->cv * 2 : 512;
    b->p = realloc(b->p, sizeof(float) * 3 * (size_t)b->cv);
    b->n = realloc(b->n, sizeof(float) * 3 * (size_t)b->cv);
    b->c = realloc(b->c, sizeof(float) * 3 * (size_t)b->cv);
  }
  float k = 1.0f;
  if (b->jit > 0) k = 1.0f - b->jit * 0.45f * hash3(p);
  float *P = b->p + b->nv * 3, *N = b->n + b->nv * 3, *C = b->c + b->nv * 3;
  P[0] = p.x, P[1] = p.y, P[2] = p.z;
  N[0] = n.x, N[1] = n.y, N[2] = n.z;
  C[0] = rgb[0] * k, C[1] = rgb[1] * k, C[2] = rgb[2] * k;
  return b->nv++;
}
void mb_tri(mb *b, int a, int c, int d) {
  if (b->ni + 3 > b->ci) {
    b->ci = b->ci ? b->ci * 2 : 1536;
    b->i = realloc(b->i, sizeof(uint32_t) * (size_t)b->ci);
  }
  b->i[b->ni++] = (uint32_t)a, b->i[b->ni++] = (uint32_t)c, b->i[b->ni++] = (uint32_t)d;
}
t3_geometry *mb_done(mb *b) {
  if (!b->nv || !b->ni) {
    free(b->p), free(b->n), free(b->c), free(b->i);
    float j = b->jit;
    memset(b, 0, sizeof *b);
    b->jit = j;
    return NULL;
  }
  t3_geometry *g = t3_geometry_new();
  t3_attribute *a = t3_attribute_new(T3_FLOAT32, b->p, b->nv, 3);
  t3_geometry_set_attribute(g, T3_ATTR_POSITION, a);
  t3_release(a);
  a = t3_attribute_new(T3_FLOAT32, b->n, b->nv, 3);
  t3_geometry_set_attribute(g, T3_ATTR_NORMAL, a);
  t3_release(a);
  float *uv = calloc((size_t)b->nv * 2, sizeof(float));
  for (int i = 0; i < b->nv; i++) uv[i * 2] = b->p[i * 3] * 2, uv[i * 2 + 1] = b->p[i * 3 + 2] * 2;
  a = t3_attribute_new(T3_FLOAT32, uv, b->nv, 2);
  t3_geometry_set_attribute(g, T3_ATTR_UV, a);
  t3_release(a);
  free(uv);
  a = t3_attribute_new(T3_FLOAT32, b->c, b->nv, 3);
  t3_geometry_set_attribute(g, T3_ATTR_COLOR, a);
  t3_release(a);
  a = t3_attribute_new(T3_UINT32, b->i, b->ni, 1);
  t3_geometry_set_index(g, a);
  t3_release(a);
  if (getenv("RACER_MBTRIS")) cw_info("mb: %d tris", b->ni / 3);
  free(b->p), free(b->n), free(b->c), free(b->i);
  float j = b->jit;
  memset(b, 0, sizeof *b);
  b->jit = j;
  return g;
}

void mb_geo(mb *b, t3_geometry *g, xf x, const float rgb[3]) {
  t3_attribute *P = g->attributes[T3_ATTR_POSITION], *Nn = g->attributes[T3_ATTR_NORMAL];
  const float *p = P->array, *n = Nn->array;
  int base = b->nv;
  for (int i = 0; i < P->count; i++) {
    t3_vec3 q = xf_apply(&x, (t3_vec3){ p[i * 3], p[i * 3 + 1], p[i * 3 + 2] });
    t3_vec3 nn = { n[i * 3] / x.s.x, n[i * 3 + 1] / x.s.y, n[i * 3 + 2] / x.s.z };
    nn = v3norm(t3_vec3_apply_quat(nn, x.q));
    mb_vert(b, q, nn, rgb);
  }
  if (g->index) {
    const uint32_t *ix = g->index->array;
    const uint16_t *ix16 = g->index->array;
    bool flip = x.s.x * x.s.y * x.s.z < 0;
    for (int i = 0; i + 2 < g->index->count; i += 3) {
      int a, c, d;
      if (g->index->type == T3_UINT16) a = ix16[i], c = ix16[i + 1], d = ix16[i + 2];
      else a = (int)ix[i], c = (int)ix[i + 1], d = (int)ix[i + 2];
      if (flip) mb_tri(b, base + a, base + d, base + c);
      else mb_tri(b, base + a, base + c, base + d);
    }
  }
  t3_release(g);
}

void mb_cyl(mb *b, xf x, float r0, float r1, float h, int seg, const float rgb[3]) {
  mb_geo(b, t3_cylinder_geometry_new(r0, r1, h, seg, 1, false), x, rgb);
}
void mb_cone(mb *b, xf x, float r, float h, int seg, const float rgb[3]) { mb_geo(b, t3_cone_geometry_new(r, h, seg, 1, false), x, rgb); }
void mb_torus(mb *b, xf x, float r, float tube, int rs, int ts, const float rgb[3]) {
  mb_geo(b, t3_torus_geometry_new(r, tube, rs, ts, 6.2831853f), x, rgb);
}
void mb_lathe(mb *b, xf x, const t3_vec2 *pts, int n, int seg, const float rgb[3]) {
  mb_geo(b, t3_lathe_geometry_new(pts, n, seg, 0, 6.2831853f), x, rgb);
}
void mb_ball(mb *b, t3_vec3 c, float r, const float rgb[3]) { mb_geo(b, t3_sphere_geometry_new(r, 10, 7), xf_at(c.x, c.y, c.z), rgb); }
void mb_ballxyz(mb *b, t3_vec3 c, t3_vec3 r, const float rgb[3]) {
  xf x = xf_at(c.x, c.y, c.z);
  x.s = r;
  mb_geo(b, t3_sphere_geometry_new(1, 12, 8), x, rgb);
}
void mb_tube(mb *b, t3_vec3 a, t3_vec3 c, float r, int seg, const float rgb[3]) {
  mb_geo(b, t3_cylinder_geometry_new(1, 1, 1, seg, 1, false), xf_between(a, c, r), rgb);
}
void mb_tube_cap(mb *b, t3_vec3 a, t3_vec3 c, float r0, float r1, int seg, const float rgb[3]) {
  /* r0 at a, r1 at c */
  xf x = xf_between(a, c, 1);
  mb_geo(b, t3_cylinder_geometry_new(r1, r0, 1, seg, 1, false), x, rgb);
}
void mb_bolt(mb *b, t3_vec3 at, t3_vec3 dir, float r, const float rgb[3]) {
  t3_vec3 d = v3norm(dir);
  mb_geo(b, t3_cylinder_geometry_new(1, 1, 1, 6, 1, false), xf_between(v3sub(at, v3mul(d, r * 0.15f)), v3add(at, v3mul(d, r * 0.35f)), r), rgb);
}
void mb_polyline(mb *b, const t3_vec3 *pts, int n, float r, int seg, const float rgb[3]) {
  for (int i = 0; i + 1 < n; i++) mb_tube(b, pts[i], pts[i + 1], r, seg, rgb);
  for (int i = 1; i + 1 < n; i++) mb_ball(b, pts[i], r * 1.02f, rgb);
}

/* the grid lines of a rounded box side: flat in the middle, a few rows round each bevel */
static int box_lines(float *out, float h, float r, int steps) {
  int n = 0;
  if (r <= 0 || steps <= 0) {
    out[n++] = -h, out[n++] = h;
    return n;
  }
  static const float f1[2] = { 0, 1 }, f2[3] = { 0, 0.4f, 1 };
  const float *f = steps == 1 ? f1 : f2;
  int nf = steps == 1 ? 2 : 3;
  for (int i = 0; i < nf; i++) out[n++] = -h + r * f[i];
  for (int i = nf - 1; i >= 0; i--) out[n++] = h - r * f[i];
  return n;
}

void mb_rbox(mb *b, xf x, float w, float h, float d, float r, int steps, const float rgb[3]) {
  float half[3] = { w * 0.5f, h * 0.5f, d * 0.5f };
  float rr = fminf(r, fminf(half[0], fminf(half[1], half[2])) * 0.98f);
  float ln[3][8];
  int nl[3];
  for (int a = 0; a < 3; a++) nl[a] = box_lines(ln[a], half[a], rr, steps);
  for (int a = 0; a < 3; a++) {
    int ua = (a + 1) % 3, va = (a + 2) % 3;
    for (int s = -1; s <= 1; s += 2) {
      int base = b->nv;
      for (int j = 0; j < nl[va]; j++)
        for (int i = 0; i < nl[ua]; i++) {
          float pc[3];
          pc[a] = (float)s * half[a], pc[ua] = ln[ua][i], pc[va] = ln[va][j];
          float in[3], dd[3];
          for (int k = 0; k < 3; k++) {
            float lim = half[k] - rr;
            in[k] = pc[k] < -lim ? -lim : pc[k] > lim ? lim : pc[k];
            dd[k] = pc[k] - in[k];
          }
          t3_vec3 n = { dd[0], dd[1], dd[2] };
          float l = v3len(n);
          t3_vec3 lp;
          if (rr > 0 && l > 1e-6f) {
            n = v3mul(n, 1.0f / l);
            lp = (t3_vec3){ in[0] + n.x * rr, in[1] + n.y * rr, in[2] + n.z * rr };
          } else {
            lp = (t3_vec3){ pc[0], pc[1], pc[2] };
            float nv[3] = { 0, 0, 0 };
            nv[a] = (float)s;
            n = (t3_vec3){ nv[0], nv[1], nv[2] };
          }
          t3_vec3 wn = v3norm(t3_vec3_apply_quat((t3_vec3){ n.x / x.s.x, n.y / x.s.y, n.z / x.s.z }, x.q));
          mb_vert(b, xf_apply(&x, lp), wn, rgb);
        }
      for (int j = 0; j + 1 < nl[va]; j++)
        for (int i = 0; i + 1 < nl[ua]; i++) {
          int v00 = base + j * nl[ua] + i, v10 = v00 + 1, v01 = v00 + nl[ua], v11 = v01 + 1;
          if (s > 0) mb_tri(b, v00, v10, v11), mb_tri(b, v00, v11, v01);
          else mb_tri(b, v00, v11, v10), mb_tri(b, v00, v01, v11);
        }
    }
  }
}

static float spow(float v, float e) { return v < 0 ? -powf(-v, e) : powf(v, e); }

void mb_loft(mb *b, const sect *s, int ns, int ring, float a0, float a1, float inflate, const float bot[3], const float top[3]) {
  bool closed = a1 - a0 > 6.2f;
  int nr = closed ? ring : ring + 1;
  int base = b->nv;
  t3_vec3 *pos = malloc(sizeof(t3_vec3) * (size_t)(ns * nr));
  float *tt = malloc(sizeof(float) * (size_t)(ns * nr));
  for (int i = 0; i < ns; i++) {
    float cy = (s[i].yb + s[i].yt) * 0.5f, hh = (s[i].yt - s[i].yb) * 0.5f + inflate, ww = s[i].w + inflate;
    float e = 2.0f / s[i].n;
    for (int j = 0; j < nr; j++) {
      float th = a0 + (a1 - a0) * (float)j / (float)ring;
      float sx = sinf(th), cyv = cosf(th);
      pos[i * nr + j] = (t3_vec3){ s[i].x + ww * spow(sx, e), cy + hh * spow(cyv, e), s[i].z };
      tt[i * nr + j] = hh > 1e-5f ? (pos[i * nr + j].y - s[i].yb) / (s[i].yt - s[i].yb + 2 * inflate + 1e-6f) : 1;
    }
  }
  for (int i = 0; i < ns; i++)
    for (int j = 0; j < nr; j++) {
      int j0 = closed ? (j + nr - 1) % nr : (j > 0 ? j - 1 : j), j1 = closed ? (j + 1) % nr : (j + 1 < nr ? j + 1 : j);
      int i0 = i > 0 ? i - 1 : i, i1 = i + 1 < ns ? i + 1 : i;
      t3_vec3 dth = v3sub(pos[i * nr + j1], pos[i * nr + j0]), dz = v3sub(pos[i1 * nr + j], pos[i0 * nr + j]);
      t3_vec3 n = v3cross(dz, dth);
      if (v3len(n) < 1e-9f) n = v3(0, 1, 0);
      n = v3norm(n);
      float t = tt[i * nr + j];
      float rgb[3];
      if (bot) rgb_mix(rgb, bot, top, cw_clampf(t * 1.6f, 0, 1));
      else memcpy(rgb, top, sizeof rgb);
      mb_vert(b, pos[i * nr + j], n, rgb);
    }
  for (int i = 0; i + 1 < ns; i++) {
    int jn = closed ? nr : nr - 1;
    for (int j = 0; j < jn; j++) {
      int a = base + i * nr + j, c = base + i * nr + (j + 1) % nr, d = base + (i + 1) * nr + (j + 1) % nr, e = base + (i + 1) * nr + j;
      mb_tri(b, a, d, c);
      mb_tri(b, a, e, d);
    }
  }
  if (closed) {
    for (int end = 0; end < 2; end++) {
      int i = end ? ns - 1 : 0;
      float cy = (s[i].yb + s[i].yt) * 0.5f;
      t3_vec3 nz = v3(0, 0, end ? 1.0f : -1.0f);
      float rgb[3];
      memcpy(rgb, top, sizeof rgb);
      int c = mb_vert(b, v3(s[i].x, cy, s[i].z), nz, bot ? bot : top);
      int r0 = b->nv;
      for (int j = 0; j < nr; j++) mb_vert(b, pos[i * nr + j], nz, rgb);
      for (int j = 0; j < nr; j++) {
        int j2 = (j + 1) % nr;
        if (end) mb_tri(b, c, r0 + j2, r0 + j);
        else mb_tri(b, c, r0 + j, r0 + j2);
      }
    }
  }
  free(pos);
  free(tt);
}

void mb_arch(mb *b, t3_vec3 c, float r, float x0, float x1, float a0, float a1, int seg, const float rgb[3]) {
  float th = 0.03f;
  for (int layer = 0; layer < 2; layer++) {
    float rad = layer ? r : r - th;
    int base = b->nv;
    for (int j = 0; j <= seg; j++) {
      float a = a0 + (a1 - a0) * (float)j / (float)seg;
      t3_vec3 dir = { 0, cosf(a), sinf(a) };
      t3_vec3 nn = layer ? dir : v3mul(dir, -1);
      for (int k = 0; k < 2; k++) mb_vert(b, v3(k ? x1 : x0, c.y + dir.y * rad, c.z + dir.z * rad), nn, rgb);
    }
    for (int j = 0; j < seg; j++) {
      int a = base + j * 2, d = base + j * 2 + 1, e = base + j * 2 + 2, f = base + j * 2 + 3;
      if (layer) mb_tri(b, a, f, d), mb_tri(b, a, e, f);
      else mb_tri(b, a, d, f), mb_tri(b, a, f, e);
    }
  }
  /* the two edges: a flange strip so the shell has a thickness */
  for (int k = 0; k < 2; k++) {
    int base = b->nv;
    t3_vec3 nn = v3(k ? 1.0f : -1.0f, 0, 0);
    for (int j = 0; j <= seg; j++) {
      float a = a0 + (a1 - a0) * (float)j / (float)seg;
      t3_vec3 dir = { 0, cosf(a), sinf(a) };
      mb_vert(b, v3(k ? x1 : x0, c.y + dir.y * r, c.z + dir.z * r), nn, rgb);
      mb_vert(b, v3(k ? x1 : x0, c.y + dir.y * (r - th), c.z + dir.z * (r - th)), nn, rgb);
    }
    for (int j = 0; j < seg; j++) {
      int a = base + j * 2, d = base + j * 2 + 1, e = base + j * 2 + 2, f = base + j * 2 + 3;
      if (k) mb_tri(b, a, e, f), mb_tri(b, a, f, d);
      else mb_tri(b, a, f, e), mb_tri(b, a, d, f);
    }
  }
}

void mb_quad(mb *b, t3_vec3 a, t3_vec3 c, t3_vec3 d, t3_vec3 e, const float rgb[3]) {
  t3_vec3 n = v3norm(v3cross(v3sub(c, a), v3sub(e, a)));
  int i0 = mb_vert(b, a, n, rgb), i1 = mb_vert(b, c, n, rgb), i2 = mb_vert(b, d, n, rgb), i3 = mb_vert(b, e, n, rgb);
  mb_tri(b, i0, i1, i2);
  mb_tri(b, i0, i2, i3);
}

void mb_digit(mb *b, xf x, int digit, float h, const float rgb[3]) {
  static const uint8_t seg[10] = { 63, 6, 91, 79, 102, 109, 125, 7, 127, 111 };
  int m = seg[digit % 10];
  float w = h * 0.55f, t = h * 0.15f, hh = h * 0.5f;
  /* centre, size of each of a b c d e f g */
  float cx[7] = { 0, w * 0.5f, w * 0.5f, 0, -w * 0.5f, -w * 0.5f, 0 };
  float cy[7] = { hh, hh * 0.5f, -hh * 0.5f, -hh, -hh * 0.5f, hh * 0.5f, 0 };
  bool horiz[7] = { true, false, false, true, false, false, true };
  for (int i = 0; i < 7; i++) {
    if (!(m & (1 << i))) continue;
    xf sx = x;
    sx.p = xf_apply(&x, v3(cx[i], cy[i], 0));
    float sw = horiz[i] ? w + t : t, sh = horiz[i] ? t : hh + t * 0.5f;
    mb_rbox(b, sx, sw, sh, t * 0.6f, 0, 0, rgb);
  }
}

/* ── wheels ─────────────────────────────────────────────────────────── */

/* axis x: turn a lathe (axis y) about z onto the x axis */
static xf along_x(float px) { return xf_rot(px, 0, 0, 0, 0, -1.5707963f); }

static void build_wheel(veh_geo *vg, const vehicle_def *vd) {
  const wheel_look *wl = &vg->wl;
  float R = vd->wheel_r, w = wl->width, lug = wl->lug, Rb = R - lug;
  float rr = R * wl->rim_r;
  /* the tyre: a rounded profile, then the tread blocks */
  mb t = { .jit = 0.25f };
  float body[3] = { 0.09f, 0.09f, 0.095f };
  t3_vec2 prof[10] = { { rr * 0.92f, -w * 0.42f }, { Rb * 0.8f, -w * 0.5f }, { Rb * 0.95f, -w * 0.44f }, { Rb, -w * 0.3f }, { Rb, w * 0.3f },
                       { Rb * 0.95f, w * 0.44f }, { Rb * 0.8f, w * 0.5f }, { rr * 0.92f, w * 0.42f } };
  mb_lathe(&t, along_x(0), prof, 8, 28, body);
  int N = wl->lugs;
  float chunk = 6.2831853f * Rb / (float)N;
  for (int i = 0; i < N; i++) {
    float a = 6.2831853f * (float)i / (float)N;
    float side = (i & 1) ? 1.0f : -1.0f;
    float lw = wl->wide_lug ? w * 0.52f : w * 0.44f;
    float cy = cosf(a) * (Rb + lug * 0.45f), cz = sinf(a) * (Rb + lug * 0.45f);
    xf lx = xf_rot(side * w * (wl->wide_lug ? 0.1f : 0.14f), cy, cz, a, 0, 0);
    /* a block elongated across the tread, its leading edge a touch narrower: a knobby zig-zag */
    mb_rbox(&t, lx, lw, lug * 1.1f, chunk * 0.42f, 0, 0, body);
  }
  vg->tyre = mb_done(&t);
  {
    /* the plain tyre for a kart seen from far: the same profile with fewer sides and no tread blocks */
    mb tl = { .jit = 0 };
    mb_lathe(&tl, along_x(0), prof, 8, 12, body);
    vg->tyre_lo = mb_done(&tl);
  }
  /* the rim, one per side: a barrel, a dished face, spokes and a hub */
  for (int side = 0; side < 2; side++) {
    float sg = side == 0 ? 1.0f : -1.0f; /* outward along x */
    mb m = { .jit = 0.2f };
    float face = sg * w * 0.34f;
    float dark[3] = { 0.16f, 0.16f, 0.17f };
    /* barrel (open ring) */
    t3_vec2 br[4] = { { rr, -w * 0.46f }, { rr, w * 0.46f }, { rr * 0.9f, w * 0.46f }, { rr * 0.9f, -w * 0.46f } };
    mb_lathe(&m, along_x(0), br, 4, 22, wl->rim);
    /* dished face (a dark disc recessed behind the spokes) */
    t3_vec2 dish[3] = { { 0.001f, face * 0.85f }, { rr * 0.55f, face * 0.8f }, { rr * 0.9f, sg * w * 0.45f } };
    if (sg > 0) {
      t3_vec2 t0 = dish[0];
      dish[0] = dish[2], dish[2] = t0;
    }
    mb_lathe(&m, along_x(0), dish, 3, 22, dark);
    for (int i = 0; i < wl->spokes; i++) {
      float a = 6.2831853f * (float)i / (float)wl->spokes;
      float len = rr * 0.86f;
      const float *col = i == 0 ? wl->mark : wl->rim;
      xf sx = xf_at(face + sg * w * 0.04f, cosf(a) * len * 0.5f, sinf(a) * len * 0.5f);
      sx.q = t3_quat_from_axis_angle(v3(1, 0, 0), a);
      mb_rbox(&m, sx, w * 0.1f, len, rr * (i == 0 ? 0.22f : 0.16f), 0.008f, 1, col);
    }
    xf hx = along_x(face + sg * w * 0.1f);
    mb_cyl(&m, hx, rr * 0.2f, rr * 0.24f, w * 0.18f, 10, C_CHROME);
    vg->rim[side] = mb_done(&m);
    mb ml = { .jit = 0 };
    t3_vec2 pl[3] = { dish[0], dish[1], dish[2] };
    mb_lathe(&ml, along_x(0), pl, 3, 12, wl->rim);
    vg->rim_lo[side] = mb_done(&ml);

    /* the rim turning too fast to follow (rig_wheel_roll): no grime wobble (it would turn too), the spokes first smeared
     * over part of their gap, a bright core and dimmer trails each side, then blurred to a disc whose rings carry the
     * colour the spokes average out to at that radius (the marked spoke a tint of its own) */
    for (int blur = 0; blur < 2; blur++) {
      mb bm = { .jit = 0 };
      mb_lathe(&bm, along_x(0), br, 4, 22, wl->rim);
      mb_lathe(&bm, along_x(0), dish, 3, 22, dark);
      mb_cyl(&bm, hx, rr * 0.2f, rr * 0.24f, w * 0.18f, 10, C_CHROME);
      float gap = 6.2831853f / (float)wl->spokes;
      if (!blur) {
        for (int i = 0; i < wl->spokes; i++) {
          const float *col = i == 0 ? wl->mark : wl->rim;
          for (int t = -1; t <= 1; t++) {
            float a = gap * ((float)i + 0.13f * (float)t), len = rr * 0.86f;
            float c[3];
            rgb_mix(c, col, dark, t == 0 ? 0.2f : 0.55f);
            xf sx = xf_at(face + sg * w * (0.04f - 0.005f * (float)(t * t)), cosf(a) * len * 0.5f, sinf(a) * len * 0.5f);
            sx.q = t3_quat_from_axis_angle(v3(1, 0, 0), a);
            mb_rbox(&bm, sx, w * 0.1f, len, rr * (i == 0 ? 0.22f : 0.16f), 0.008f, 1, c);
          }
        }
      } else {
        float x = face + sg * w * 0.06f;
        float edge[5] = { 0.18f, 0.32f, 0.48f, 0.66f, 0.86f };
        for (int k = 0; k < 4; k++) {
          float r0 = rr * edge[k], r1 = rr * edge[k + 1], rm = 0.5f * (r0 + r1), ring = 6.2831853f * rm;
          float cover = fminf(rr * (0.16f * (float)(wl->spokes - 1) + 0.22f) / ring, 1.0f), mk = rr * 0.22f / ring;
          float c[3];
          for (int j = 0; j < 3; j++) c[j] = dark[j] * (1 - cover) + wl->rim[j] * (cover - mk) + wl->mark[j] * mk;
          t3_vec2 an[2] = { { r0, x }, { r1, x } };
          if (sg > 0) {
            t3_vec2 t0 = an[0];
            an[0] = an[1], an[1] = t0;
          }
          mb_lathe(&bm, along_x(0), an, 2, 22, c);
        }
      }
      if (blur) vg->rim_blur[side] = mb_done(&bm);
      else vg->rim_mid[side] = mb_done(&bm);
    }
  }
  /* the tyre turning too fast to see its tread: one rounded profile out to the blocks' tops across the tread (the blocks
   * smeared into a ring), the shoulders rolling into the sidewalls */
  {
    mb tb = { .jit = 0 };
    float top = Rb + lug * 0.98f, mid = Rb + lug * 0.55f; /* (the blocks reach R: the ring touches the road where they did) */
    t3_vec2 pr[10] = { { rr * 0.92f, -w * 0.42f }, { Rb * 0.8f, -w * 0.5f }, { Rb * 0.95f, -w * 0.47f }, { mid, -w * 0.41f }, { top, -w * 0.3f },
                       { top, w * 0.3f }, { mid, w * 0.41f }, { Rb * 0.95f, w * 0.47f }, { Rb * 0.8f, w * 0.5f }, { rr * 0.92f, w * 0.42f } };
    float c[3];
    rgb_mul(c, body, 0.92f); /* the grooves between the blocks darken it a little */
    mb_lathe(&tb, along_x(0), pr, 10, 28, c);
    vg->tyre_blur = mb_done(&tb);
  }
}

/* ── per-vehicle shared geometry ────────────────────────────────────── */

static veh_geo *VG[NVEH];

static const float JIT[S_COUNT] = { 0.0f, 0.04f, 0.3f, 0.18f, 0, 0, 0 };

const veh_geo *kit_geo(int veh) {
  veh %= NVEH;
  if (VG[veh]) return VG[veh];
  veh_geo *vg = calloc(1, sizeof *vg);
  kit k;
  memset(&k, 0, sizeof k);
  k.vg = vg;
  k.vd = &VEH[veh];
  for (int i = 0; i < S_COUNT; i++) k.m[i].jit = JIT[i];
  vg->driver_scale = 1;
  vg->shield_r = 1.6f;
  vg->shield_c = v3(0, 0.3f, 0);
  vg->scarf_len = 0.16f;
  veh_build(veh, &k);
  for (int i = 0; i < S_COUNT; i++) vg->g[i] = mb_done(&k.m[i]);
  build_wheel(vg, &VEH[veh]);
  VG[veh] = vg;
  return vg;
}

void kit_free(void) {
  for (int v = 0; v < NVEH; v++) {
    if (!VG[v]) continue;
    for (int i = 0; i < S_COUNT; i++)
      if (VG[v]->g[i]) t3_release(VG[v]->g[i]);
    if (VG[v]->tyre) t3_release(VG[v]->tyre);
    if (VG[v]->tyre_lo) t3_release(VG[v]->tyre_lo);
    for (int i = 0; i < 2; i++)
      if (VG[v]->rim[i]) t3_release(VG[v]->rim[i]);
    for (int i = 0; i < 2; i++)
      if (VG[v]->rim_lo[i]) t3_release(VG[v]->rim_lo[i]);
    if (VG[v]->tyre_blur) t3_release(VG[v]->tyre_blur);
    for (int i = 0; i < 2; i++) {
      if (VG[v]->rim_mid[i]) t3_release(VG[v]->rim_mid[i]);
      if (VG[v]->rim_blur[i]) t3_release(VG[v]->rim_blur[i]);
    }
    free(VG[v]);
    VG[v] = NULL;
  }
}

/* ── a kart's rig ───────────────────────────────────────────────────── */

static t3_material *mat_vc(t3_color c, float rough, float metal) {
  t3_material *m = phys(c, rough, metal);
  m->vertex_colors = true;
  return m;
}

static t3_mesh *add_mesh_to(t3_object *parent, t3_geometry *g, t3_material *m, bool cast) {
  t3_mesh *me = t3_mesh_new(g, m);
  me->base.cast_shadow = cast;
  me->base.receive_shadow = true;
  t3_object_add(parent, me);
  t3_release(me);
  return me;
}

static t3_object *pivot_at(t3_object *parent, t3_vec3 p) {
  t3_object *o = t3_group_new();
  t3_object_set_position(o, p.x, p.y, p.z);
  t3_object_add(parent, o);
  t3_release(o);
  return o;
}

static t3_geometry *flame_geo(void) {
  /* a cone from its base at the origin to the tip along +z */
  t3_geometry *g = t3_cone_geometry_new(0.5f, 1.0f, 12, 1, true);
  t3_geometry_translate(g, 0, 0.5f, 0);
  t3_geometry_rotate_x(g, 1.5707963f);
  return g;
}

/* a soft body of rings stacked up y: half width w, half depth d, squareness n (2 an ellipse, 3 a soft box), shifted z forward.
 * A colour per ring, the side panels in side (NULL: none), closed at both ends */
typedef struct body_ring {
  float y, w, d, z, n;
  const float *col;
} body_ring;
#define BODY_SEG 18
static void body_rings(mb *b, const body_ring *R, int nr, const float *side, float ds) {
  t3_vec3 *P = malloc(sizeof(t3_vec3) * (size_t)(nr * BODY_SEG));
  for (int i = 0; i < nr; i++)
    for (int j = 0; j < BODY_SEG; j++) {
      float th = 6.2831853f * (float)j / BODY_SEG, c = cosf(th), s = sinf(th), e = 2.0f / R[i].n;
      P[i * BODY_SEG + j] = v3((c < 0 ? -1.0f : 1.0f) * powf(fabsf(c), e) * R[i].w * ds, R[i].y * ds, (R[i].z + (s < 0 ? -1.0f : 1.0f) * powf(fabsf(s), e) * R[i].d) * ds);
    }
  int base = b->nv;
  for (int i = 0; i < nr; i++)
    for (int j = 0; j < BODY_SEG; j++) {
      t3_vec3 up = v3sub(P[(i < nr - 1 ? i + 1 : i) * BODY_SEG + j], P[(i > 0 ? i - 1 : i) * BODY_SEG + j]);
      t3_vec3 ar = v3sub(P[i * BODY_SEG + (j + 1) % BODY_SEG], P[i * BODY_SEG + (j + BODY_SEG - 1) % BODY_SEG]);
      t3_vec3 p = P[i * BODY_SEG + j];
      /* the panels down the flanks */
      bool panel = side && fabsf(p.z - R[i].z * ds) < R[i].d * ds * 0.42f;
      mb_vert(b, p, v3norm(v3cross(up, ar)), panel ? side : R[i].col);
    }
  for (int i = 0; i + 1 < nr; i++)
    for (int j = 0; j < BODY_SEG; j++) {
      int a0 = base + i * BODY_SEG + j, a1 = base + i * BODY_SEG + (j + 1) % BODY_SEG, c0 = a0 + BODY_SEG, c1 = a1 + BODY_SEG;
      mb_tri(b, a0, c0, a1);
      mb_tri(b, a1, c0, c1);
    }
  for (int e = 0; e < 2; e++) {
    int ri = e ? nr - 1 : 0, cn = mb_vert(b, v3(0, R[ri].y * ds, R[ri].z * ds), v3(0, e ? 1.0f : -1.0f, 0), R[ri].col);
    for (int j = 0; j < BODY_SEG; j++) {
      int a0 = base + ri * BODY_SEG + j, a1 = base + ri * BODY_SEG + (j + 1) % BODY_SEG;
      if (e) mb_tri(b, cn, a1, a0);
      else mb_tri(b, cn, a0, a1);
    }
  }
  free(P);
}

/* a cone from its base at a to its tip, base radius r: a spike, or with four sides a pyramid stud. flat < 1 squeezes it
 * across (a hair spike, a fin), which keeps world x when the cone stands in the yz plane */
static float spike_lift; /* dev aid (`kfloat lift <mm>`): every spike and stud lifted off its surface, the float check's control */
static void spike(mb *b, t3_vec3 a, t3_vec3 tip, float r, int seg, float flat, const float rgb[3]) {
  if (spike_lift > 0) {
    t3_vec3 d = v3mul(v3norm(v3sub(tip, a)), spike_lift);
    a = v3add(a, d), tip = v3add(tip, d);
  }
  xf x = xf_between(a, tip, r);
  x.s.x *= flat;
  mb_geo(b, t3_cone_geometry_new(1, 1, seg, 1, false), x, rgb);
}

/* a point on a stack of rings (body_rings' shape, unscaled) at height y and angle th (0 = +x, pi/2 = +z, the front) */
static t3_vec3 ring_pt(const body_ring *R, int nr, float y, float th) {
  int i = 0;
  while (i < nr - 2 && y > R[i + 1].y) i++;
  float t = cw_clampf((y - R[i].y) / (R[i + 1].y - R[i].y), 0, 1);
  float w = R[i].w + (R[i + 1].w - R[i].w) * t, d = R[i].d + (R[i + 1].d - R[i].d) * t, zc = R[i].z + (R[i + 1].z - R[i].z) * t,
        n = R[i].n + (R[i + 1].n - R[i].n) * t, e = 2.0f / n;
  float c = cosf(th), s = sinf(th);
  float px = (c < 0 ? -1.0f : 1.0f) * powf(fabsf(c), e) * w, pz = (s < 0 ? -1.0f : 1.0f) * powf(fabsf(s), e) * d;
  return v3(px, y, zc + pz);
}

/* the point on the rings at (y, th) pushed out by off along the surface's normal (*nrm: up the slope too), scaled by ds */
static t3_vec3 torso_at(const body_ring *R, int nr, float y, float th, float off, float ds, t3_vec3 *nrm) {
  const float e = 0.004f;
  t3_vec3 p = ring_pt(R, nr, y, th);
  t3_vec3 ty = v3sub(ring_pt(R, nr, y + e, th), ring_pt(R, nr, y - e, th)), tt = v3sub(ring_pt(R, nr, y, th + e), ring_pt(R, nr, y, th - e));
  t3_vec3 cr = v3cross(ty, tt);
  t3_vec3 nn = v3len(cr) > 1e-9f ? v3norm(cr) : v3norm(v3(p.x, 0, p.z));
  if (nrm) *nrm = nn;
  return v3mul(v3add(p, v3mul(nn, off)), ds);
}

/* a vest over the torso: rings at the heights ys round the body but for the open front (gap radians each side of the
 * chest), close together over the shoulders where the body turns in to the neck */
#define VEST_SEG 18
static void vest_shell(mb *b, const body_ring *R, int nr, const float *ys, int rows, float gap, float off, const float rgb[3], float ds) {
  int base = b->nv;
  for (int i = 0; i < rows; i++) {
    float y = ys[i];
    for (int j = 0; j <= VEST_SEG; j++) {
      float th = 1.5707963f + gap + (6.2831853f - 2 * gap) * (float)j / VEST_SEG;
      t3_vec3 nn, p = torso_at(R, nr, y, th, off, ds, &nn);
      mb_vert(b, p, nn, rgb);
    }
  }
  for (int i = 0; i + 1 < rows; i++)
    for (int j = 0; j < VEST_SEG; j++) {
      int a0 = base + i * (VEST_SEG + 1) + j, a1 = a0 + 1, c0 = a0 + VEST_SEG + 1, c1 = c0 + 1;
      mb_tri(b, a0, c0, a1);
      mb_tri(b, a1, c0, c1);
    }
}

/* a sticker or a patch: a thin box flat on a surface at p facing nrm, turned by spin about it */
static void decal(mb *b, t3_vec3 p, t3_vec3 nrm, float spin, float w, float h, float t, const float rgb[3]) {
  xf x = { p, t3_quat_multiply(quat_from_to(v3(0, 0, 1), nrm), t3_quat_from_axis_angle(v3(0, 0, 1), spin)), { 1, 1, 1 } };
  mb_rbox(b, x, w, h, t, t * 0.4f, 0, rgb);
}

/* the helmet shells (painted white, the kart's paint tints them): an open dome, and a closed one with a chin bar */
static const float HP[3] = { 1, 1, 1 };
static const body_ring HR_OPEN[] = {
  { -0.05f, 0.106f, 0.116f, -0.018f, 2.2f, HP }, { 0.0f, 0.117f, 0.128f, -0.012f, 2.2f, HP }, { 0.05f, 0.116f, 0.13f, -0.004f, 2.2f, HP },
  { 0.09f, 0.098f, 0.112f, 0, 2.1f, HP }, { 0.115f, 0.066f, 0.076f, 0, 2, HP }, { 0.127f, 0.024f, 0.028f, 0, 2, HP },
};
static const body_ring HR_CLOSED[] = {
  { -0.105f, 0.082f, 0.094f, 0, 2.2f, HP }, { -0.07f, 0.105f, 0.126f, 0.01f, 2.3f, HP }, { -0.025f, 0.113f, 0.133f, 0.006f, 2.3f, HP },
  { 0.03f, 0.117f, 0.135f, 0, 2.2f, HP }, { 0.075f, 0.105f, 0.122f, -0.002f, 2.1f, HP }, { 0.105f, 0.072f, 0.086f, -0.004f, 2, HP }, { 0.122f, 0.026f, 0.03f, -0.004f, 2, HP },
};
#define NHR(a) ((int)(sizeof a / sizeof a[0]))

static void driver_build(kart_rig *r, const veh_geo *vg, t3_object *body) {
  float ds = vg->driver_scale;
  const float *su = vg->suit, *su2 = vg->suit2, *acc = vg->accent, *jk = vg->jacket_rgb;
  float skin[3] = { 0.72f, 0.5f, 0.38f };
  float glove[3] = { 0.1f, 0.09f, 0.09f }, web[3] = { 0.07f, 0.07f, 0.08f }, under[3] = { 0.06f, 0.06f, 0.07f };
  float leather[3] = { 0.05f, 0.045f, 0.045f }, stud_grey[3] = { 0.55f, 0.56f, 0.58f };
  const float PI = 3.14159265f;
  /* torso: a racing suit over a person, hips to shoulders, the chest deeper than the waist and the shoulders falling to the
   * neck; harness straps over the shoulders and down the chest, a padded collar */
  r->torso = pivot_at(body, v3add(vg->seat, v3(0, 0.1f * ds, -0.02f * ds)));
  mb tm = { .jit = 0.06f };
  mb tmet = { .jit = 0.1f }; /* the chrome on the driver: studs, spikes, the chain, pins */
  const body_ring TR[] = {
    { -0.04f, 0.13f, 0.09f, 0, 2.6f, su2 }, { 0.02f, 0.165f, 0.112f, 0, 2.6f, su2 }, { 0.08f, 0.158f, 0.105f, 0.003f, 2.6f, su2 },
    { 0.11f, 0.146f, 0.098f, 0.005f, 2.6f, su }, { 0.19f, 0.15f, 0.104f, 0.008f, 2.6f, su }, { 0.28f, 0.172f, 0.118f, 0.012f, 2.6f, su },
    { 0.35f, 0.186f, 0.116f, 0.008f, 2.8f, su }, { 0.4f, 0.17f, 0.098f, 0, 2.8f, su }, { 0.44f, 0.115f, 0.08f, -0.006f, 2.4f, su },
    { 0.47f, 0.066f, 0.066f, -0.008f, 2, su },
  };
  const int NTR = sizeof TR / sizeof TR[0];
  body_rings(&tm, TR, NTR, su2, ds);
  /* the shoulders round into the arms */
  mb_ballxyz(&tm, v3(0.185f * ds, 0.355f * ds, 0), v3(0.062f * ds, 0.058f * ds, 0.066f * ds), su);
  mb_ballxyz(&tm, v3(-0.185f * ds, 0.355f * ds, 0), v3(0.062f * ds, 0.058f * ds, 0.066f * ds), su);
  /* the harness: from the seat behind, over each shoulder, down the chest to the belt */
  for (int s = -1; s <= 1; s += 2) {
    float x = (float)s * ds;
    t3_vec3 st[5] = { v3(x * 0.095f, 0.2f * ds, -0.112f * ds), v3(x * 0.09f, 0.37f * ds, -0.103f * ds), v3(x * 0.088f, 0.442f * ds, -0.02f * ds), v3(x * 0.09f, 0.37f * ds, 0.113f * ds), v3(x * 0.05f, 0.08f * ds, 0.114f * ds) };
    mb_polyline(&tm, st, 5, 0.013f * ds, 5, web);
  }
  mb_rbox(&tm, xf_at(0, 0.09f * ds, 0.112f * ds), 0.07f * ds, 0.055f * ds, 0.018f * ds, 0.006f * ds, 1, C_STEEL); /* the buckle */
  mb_cyl(&tm, xf_at(0, 0.5f * ds, -0.005f * ds), 0.052f * ds, 0.062f * ds, 0.09f * ds, 10, under); /* neck, under a fire hood */
  mb_torus(&tm, xf_rot(0, 0.463f * ds, -0.008f * ds, 1.5707963f, 0, 0), 0.066f * ds, 0.017f * ds, vg->collar ? 6 : 12, vg->collar ? 16 : 6, vg->collar ? leather : su2); /* collar */
  if (vg->collar) {
    /* a spiked leather collar: spikes round the sides and the back (none under the chin, none at the nape where a
     * reclined driver lies back on the kart) */
    static const float CA[6] = { -1.3f, -0.85f, -0.4f, 0.4f, 0.85f, 1.3f };
    for (int i = 0; i < 6; i++) {
      float th = -PI * 0.5f + CA[i];
      t3_vec3 d = v3(cosf(th), 0, sinf(th));
      t3_vec3 a = v3add(v3(0, 0.463f * ds, -0.008f * ds), v3mul(d, 0.074f * ds));
      spike(&tmet, a, v3add(a, v3mul(d, 0.04f * ds)), 0.011f * ds, 6, 1, C_CHROME);
    }
  }
  /* the vest: open down the front, the shoulders out through its armholes */
  if (vg->jacket) {
    bool denim = vg->jacket == 2;
    float gap = denim ? 0.34f : 0.4f, off = 0.014f;
    static const float VY[] = { -0.02f, 0.05f, 0.12f, 0.19f, 0.25f, 0.3f, 0.34f, 0.37f, 0.395f, 0.415f, 0.43f };
    vest_shell(&tm, TR, NTR, VY, (int)(sizeof VY / sizeof VY[0]), gap, off, jk, ds);
    float edge[3];
    if (denim) rgb_mul(edge, jk, 1.9f); /* a frayed cut */
    else memcpy(edge, acc, sizeof edge); /* leather: bound in the neon */
    for (int s = -1; s <= 1; s += 2) {
      t3_vec3 e[5];
      for (int i = 0; i < 5; i++) e[i] = torso_at(TR, NTR, -0.02f + 0.1125f * (float)i, 1.5707963f + (float)s * gap, off, ds, NULL);
      mb_polyline(&tm, e, 5, 0.007f * ds, 5, edge);
      mb_torus(&tm, xf_rot((float)s * 0.19f * ds, 0.355f * ds, 0, 0, 1.5707963f, 0), 0.062f * ds, 0.009f * ds, 5, 14, edge); /* the armhole */
    }
    if (denim) {
      /* patches sewn on the back and the chest, safety pins at their corners */
      static const float P1[3] = { 1.0f, 0.1f, 0.48f }, P2[3] = { 0.55f, 0.95f, 0.06f }, P3[3] = { 0.9f, 0.88f, 0.82f }, P4[3] = { 0.04f, 0.04f, 0.045f };
      struct { float y, th, w, h, spin; const float *c; } P[] = {
        { 0.36f, -1.5707963f, 0.15f, 0.08f, 0.05f, P4 }, { 0.37f, -1.5707963f, 0.11f, 0.045f, 0.05f, P1 }, { 0.3f, -2.25f, 0.05f, 0.05f, 0.3f, P2 },
        { 0.31f, -0.9f, 0.05f, 0.045f, -0.25f, P3 }, { 0.3f, 1.5707963f + 0.75f, 0.045f, 0.045f, 0.2f, P2 }, { 0.26f, 1.5707963f - 0.72f, 0.04f, 0.05f, -0.15f, P1 },
      };
      for (int i = 0; i < 6; i++) {
        t3_vec3 nn, p = torso_at(TR, NTR, P[i].y, P[i].th, off + (i == 1 ? 0.003f : 0), ds, &nn);
        decal(&tm, p, nn, P[i].spin, P[i].w * ds, P[i].h * ds, 0.008f * ds, P[i].c);
        if (i == 1) continue;
        t3_vec3 q = torso_at(TR, NTR, P[i].y + P[i].h * 0.42f, P[i].th + 0.25f * P[i].w / 0.11f, off + 0.0035f, ds, &nn);
        mb_tube(&tmet, q, v3add(q, v3(0.018f * ds, -0.004f * ds, 0)), 0.0028f * ds, 4, C_CHROME);
      }
    } else {
      /* leather: a back patch in the neon, rows of pyramid studs over the yoke and down the front edges */
      t3_vec3 nn, p = torso_at(TR, NTR, 0.372f, -1.5707963f, off, ds, &nn);
      decal(&tm, p, nn, 0, 0.14f * ds, 0.055f * ds, 0.008f * ds, acc);
      for (int row = 0; row < 2; row++) {
        int n = row ? 9 : 11;
        float y = row ? 0.417f : 0.394f, span = row ? 2.2f : 2.6f;
        for (int i = 0; i < n; i++) {
          float th = -1.5707963f + span * ((float)i / (float)(n - 1) - 0.5f);
          t3_vec3 a = torso_at(TR, NTR, y, th, off - 0.003f, ds, &nn); /* a stud's foot sunk in the leather */
          spike(&tmet, a, v3add(a, v3mul(nn, 0.014f * ds)), 0.009f * ds, 4, 1, C_CHROME);
        }
      }
      for (int s = -1; s <= 1; s += 2)
        for (int i = 0; i < 4; i++) {
          t3_vec3 a = torso_at(TR, NTR, 0.12f + 0.075f * (float)i, 1.5707963f + (float)s * (gap + 0.12f), off - 0.003f, ds, &nn);
          spike(&tmet, a, v3add(a, v3mul(nn, 0.013f * ds)), 0.008f * ds, 4, 1, C_CHROME);
        }
    }
  }
  /* shoulder pads: black leather plates over the shoulders, chrome spikes standing out of them */
  if (vg->pads) {
    for (int s = -1; s <= 1; s += 2) {
      float sx = (float)s;
      bool big = vg->pads == 2;
      if (big && s < 0) continue; /* the big one is on the left alone */
      float k = big ? 1.25f : 1.0f;
      xf px = xf_rot(sx * 0.2f * ds, 0.408f * ds, 0, 0, 0, sx * -0.38f);
      px.s = v3(0.078f * k * ds, 0.03f * k * ds, 0.088f * k * ds);
      mb_geo(&tm, t3_sphere_geometry_new(1, 14, 8), px, leather);
      if (big) {
        /* a second plate under it, down the arm, edged in the neon */
        xf p2 = xf_rot(sx * 0.255f * ds, 0.37f * ds, 0, 0, 0, sx * -0.8f);
        p2.s = v3(0.07f * ds, 0.026f * ds, 0.09f * ds);
        mb_geo(&tm, t3_sphere_geometry_new(1, 12, 7), p2, leather);
        for (int i = 0; i < 8; i++) {
          float a = 6.2831853f * (float)i / 8.0f;
          t3_vec3 lp = xf_apply(&px, v3(0.72f * cosf(a), 0.66f, 0.72f * sinf(a)));
          t3_vec3 up = t3_vec3_apply_quat(v3(0, 1, 0), px.q);
          spike(&tmet, lp, v3add(lp, v3mul(up, 0.012f * ds)), 0.01f * ds, 4, 1, C_CHROME);
        }
        for (int i = 0; i < 2; i++) {
          t3_vec3 a = xf_apply(&px, v3(0.15f, 0.9f, -0.35f + 0.7f * (float)i));
          spike(&tmet, a, v3add(a, v3mul(v3norm(v3(sx * 0.55f, 1, 0)), 0.085f * ds)), 0.017f * ds, 6, 1, C_CHROME);
        }
      } else {
        for (int i = 0; i < 3; i++) {
          t3_vec3 a = xf_apply(&px, v3(0.1f, 0.85f, -0.5f + 0.5f * (float)i));
          float len = (i == 1 ? 0.08f : 0.062f) * ds;
          spike(&tmet, a, v3add(a, v3mul(v3norm(v3(sx * 0.6f, 1, (float)(i - 1) * 0.25f)), len)), 0.016f * ds, 6, 1, C_CHROME);
        }
      }
    }
  }
  /* a chain across the chest, from the left shoulder down to the right hip, its links turned alternately */
  if (vg->chain) {
    const int NL = 11;
    for (int i = 0; i < NL; i++) {
      float u = (float)i / (float)(NL - 1);
      float y = 0.4f - 0.3f * u, th = 1.5707963f - 0.62f + 1.2f * u;
      /* a link flat on the body sits a tube's width out, one stood on its edge a link's radius (both just touching) */
      float lo = (vg->jacket ? 0.014f : 0.0f) + (i & 1 ? 0.0f : 0.0125f);
      t3_vec3 nn, p = torso_at(TR, NTR, y, th, lo, ds, &nn);
      t3_vec3 q = torso_at(TR, NTR, y - 0.03f, th + 0.12f, lo, ds, NULL);
      t3_vec3 along = v3norm(v3sub(q, p));
      t3_vec3 axis = i & 1 ? nn : v3norm(v3cross(along, nn));
      xf lx = { p, quat_from_to(v3(0, 0, 1), axis), { ds, ds, ds } };
      mb_geo(&tmet, t3_torus_geometry_new(0.0125f, 0.0036f, 3, 6, 6.2831853f), lx, C_CHROME);
    }
  }
  t3_geometry *g = mb_done(&tm);
  add_mesh_to(r->torso, g, r->mat[S_DARK], true);
  t3_release(g);
  g = mb_done(&tmet);
  if (g) {
    add_mesh_to(r->torso, g, r->mat[S_METAL], true);
    t3_release(g);
  }
  /* head: a closed racing helmet; an open one with goggles and a wrap (or a bandana) over the face (kinds 0 and 4); or
   * no helmet, the goggles over the hair (kind 5) */
  r->head = pivot_at(r->torso, v3(0, 0.595f * ds, 0));
  bool bare = vg->helmet == 5, open_face = vg->helmet == 0 || vg->helmet == 4 || bare;
  mb hm = { .jit = 0.03f };
  float visor[3] = { 0.03f, 0.035f, 0.05f }, glint[3] = { 0.2f, 0.26f, 0.34f }, strap[3] = { 0.07f, 0.07f, 0.08f }, gframe[3] = { 0.11f, 0.11f, 0.12f };
  float wrap[3] = { 0.05f, 0.05f, 0.055f };
  if (open_face) {
    mb_ballxyz(&hm, v3(0, -0.015f * ds, 0.03f * ds), v3(0.09f * ds, 0.105f * ds, 0.1f * ds), skin);
    const float *wc = vg->bandana ? acc : wrap;
    mb_ballxyz(&hm, v3(0, -0.058f * ds, 0.026f * ds), v3(0.093f * ds, 0.062f * ds, 0.095f * ds), wc); /* the wrap over the mouth */
    if (vg->bandana) mb_ballxyz(&hm, v3(0, -0.105f * ds, 0.075f * ds), v3(0.05f * ds, 0.04f * ds, 0.03f * ds), wc); /* its point under the chin */
    mb_rbox(&hm, xf_at(0, 0.028f * ds, 0.1f * ds), 0.165f * ds, 0.06f * ds, 0.05f * ds, 0.024f * ds, 1, gframe);
    mb_ballxyz(&hm, v3(0.04f * ds, 0.028f * ds, 0.123f * ds), v3(0.033f * ds, 0.025f * ds, 0.012f * ds), visor);
    mb_ballxyz(&hm, v3(-0.04f * ds, 0.028f * ds, 0.123f * ds), v3(0.033f * ds, 0.025f * ds, 0.012f * ds), visor);
    mb_ballxyz(&hm, v3(0.038f * ds, 0.038f * ds, 0.133f * ds), v3(0.012f * ds, 0.006f * ds, 0.004f * ds), glint);
    mb_ballxyz(&hm, v3(-0.042f * ds, 0.038f * ds, 0.133f * ds), v3(0.012f * ds, 0.006f * ds, 0.004f * ds), glint);
    mb_torus(&hm, xf_rot(0, 0.028f * ds, 0.004f * ds, 1.5707963f, 0, 0), (bare ? 0.1f : 0.112f) * ds, 0.007f * ds, 16, 4, strap); /* the goggle strap */
  } else {
    /* the visor: a dark band across the front, a strip of sky along its top */
    mb_ballxyz(&hm, v3(0, 0.012f * ds, 0.018f * ds), v3(0.107f * ds, 0.044f * ds, 0.127f * ds), visor);
    mb_ballxyz(&hm, v3(0, 0.038f * ds, 0.045f * ds), v3(0.082f * ds, 0.009f * ds, 0.1f * ds), glint);
  }
  if (!bare) mb_torus(&hm, xf_rot(0, -0.112f * ds, -0.006f * ds, 1.5707963f, 0, 0), 0.08f * ds, 0.014f * ds, 12, 5, under); /* the helmet's neck roll */
  /* the hair: a mohawk up the middle of an open helmet, or liberty spikes off a bare head */
  if (vg->hair == 1) {
    for (int i = 0; i < 7; i++) {
      float ph = 0.85f - 0.32f * (float)i; /* from the brow back over the crown to the nape */
      t3_vec3 a = v3(0, (0.105f * cosf(ph) - 0.002f) * ds, (-0.008f + 0.118f * sinf(ph)) * ds);
      float pd = ph * 0.75f - 0.3f, len = (0.08f + 0.045f * sinf(PI * (float)i / 6.0f)) * ds;
      spike(&hm, a, v3add(a, v3(0, cosf(pd) * len, sinf(pd) * len)), 0.036f * ds, 6, 0.5f, acc); /* thick enough to read from behind */
    }
  } else if (vg->hair == 2) {
    float root[3];
    rgb_mul(root, acc, 0.55f);
    mb_ballxyz(&hm, v3(0, 0.03f * ds, -0.01f * ds), v3(0.094f * ds, 0.09f * ds, 0.104f * ds), root);
    /* spikes round the crown and over the back, none down over the goggles: the cage's top rails stay clear */
    static const float LS[][3] = { { 0, 0.12f, 0.15f }, { 0.6f, 0.8f, 0.14f }, { 1.2f, 0.62f, 0.13f }, { 1.9f, 0.55f, 0.12f }, { 2.5f, 0.5f, 0.12f },
                                   { 3.14159f, 0.55f, 0.12f }, { -0.6f, 0.8f, 0.14f }, { -1.2f, 0.62f, 0.13f }, { -1.9f, 0.55f, 0.12f },
                                   { -2.5f, 0.5f, 0.12f } }; /* the front and side ones steeper and shorter: they clear the cage's top rails as the driver leans */
    for (int i = 0; i < 10; i++) {
      float az = LS[i][0], el = LS[i][1], len = LS[i][2] * ds; /* az 0 = straight back, el from the vertical */
      t3_vec3 d = v3(sinf(az) * sinf(el), cosf(el), -cosf(az) * sinf(el));
      t3_vec3 a = v3add(v3(0, 0.03f * ds, -0.01f * ds), v3(d.x * 0.08f * ds, d.y * 0.075f * ds, d.z * 0.09f * ds));
      spike(&hm, a, v3add(a, v3mul(d, len)), 0.024f * ds, 5, 1, acc);
    }
  }
  /* the crest: a row of spikes, a swept fin, or a pair of horns, in the neon */
  if (vg->crest == 1) {
    /* black spikes standing out all over the crown (a mohawk is a ridge; this is a burr), whatever the kart's paint */
    static const float SPK[7][4] = { { 0, 1, 0.05f, 0.095f }, { 0.72f, 0.69f, 0, 0.078f }, { -0.72f, 0.69f, 0, 0.078f }, { 0.42f, 0.62f, -0.66f, 0.072f },
                                     { -0.42f, 0.62f, -0.66f, 0.072f }, { 0, 0.55f, -0.84f, 0.07f }, { 0, 0.85f, 0.53f, 0.07f } };
    static const float INK[3] = { 0.045f, 0.04f, 0.04f };
    for (int i = 0; i < 7; i++) {
      t3_vec3 d = v3norm(v3(SPK[i][0], SPK[i][1], SPK[i][2]));
      t3_vec3 a = v3(d.x * 0.1f * ds, (0.008f + d.y * 0.1f) * ds, d.z * 0.115f * ds);
      spike(&hm, a, v3add(a, v3mul(d, (SPK[i][3] + 0.02f) * ds)), 0.022f * ds, 6, 1, INK);
    }
  } else if (vg->crest == 2) {
    mb_ballxyz(&hm, v3(0, 0.112f * ds, -0.012f * ds), v3(0.012f * ds, 0.034f * ds, 0.128f * ds), acc);
    for (int i = 0; i < 5; i++) {
      float ph = 0.7f - 0.36f * (float)i;
      t3_vec3 a = v3(0, 0.105f * cosf(ph) * ds, 0.12f * sinf(ph) * ds);
      float pd = ph * 0.6f - 0.75f, len = (0.12f + 0.025f * (float)(i < 3 ? i : 4 - i)) * ds;
      spike(&hm, a, v3add(a, v3(0, cosf(pd) * len, sinf(pd) * len)), 0.05f * ds, 6, 0.24f, acc);
    }
  } else if (vg->crest == 3) {
    for (int s = -1; s <= 1; s += 2) {
      float sx = (float)s;
      t3_vec3 a = v3(sx * 0.07f * ds, 0.09f * ds, 0.005f * ds), m = v3(sx * 0.118f * ds, 0.148f * ds, 0.012f * ds), t = v3(sx * 0.125f * ds, 0.215f * ds, 0.03f * ds);
      mb_tube_cap(&hm, a, m, 0.026f * ds, 0.017f * ds, 8, acc);
      mb_ball(&hm, m, 0.0172f * ds, acc);
      spike(&hm, m, t, 0.017f * ds, 8, 1, acc);
    }
  }
  /* stickers over the shell: the league's colours, slapped on at angles (none over the face or the visor) */
  if (vg->stickers) {
    static const float SC[6][3] = { { 1.0f, 0.1f, 0.48f }, { 0.55f, 0.95f, 0.06f }, { 0.04f, 0.78f, 0.95f }, { 0.92f, 0.9f, 0.84f }, { 0.98f, 0.88f, 0.04f }, { 0.04f, 0.04f, 0.045f } };
    /* (height on the shell, angle round it: -pi/2 the back, pi/2 the face; the turn of the sticker) */
    static const float ST[8][3] = { { 0.065f, -1.57f, 0.3f }, { 0.005f, -0.9f, -0.4f }, { 0.02f, -2.3f, 0.5f }, { 0.035f, 0.12f, 0.2f },
                                    { 0.02f, 3.02f, -0.3f }, { 0.095f, 0.65f, 0.6f }, { 0.095f, 2.5f, -0.2f }, { -0.035f, -1.57f, 0.9f } };
    const body_ring *HR = open_face ? HR_OPEN : HR_CLOSED;
    int nhr = open_face ? NHR(HR_OPEN) : NHR(HR_CLOSED);
    for (int i = 0; i < 8; i++) {
      t3_vec3 nn, p = torso_at(HR, nhr, ST[i][0], ST[i][1], -0.0005f, ds, &nn); /* sunk a little: flat on a round shell */
      decal(&hm, p, nn, ST[i][2], (0.04f + 0.008f * (float)(i % 3)) * ds, (0.028f + 0.006f * (float)(i % 2)) * ds, 0.006f * ds, SC[(i + vg->helmet) % 6]);
    }
  }
  g = mb_done(&hm);
  add_mesh_to(r->head, g, r->mat[S_DARK], true);
  t3_release(g);
  /* the shell, in the kart's paint */
  mb pm = { 0 };
  const float *hp = HP;
  float hdark[3] = { 0.16f, 0.16f, 0.17f }, hstripe[3] = { 0.42f, 0.42f, 0.44f };
  if (bare) {
  } else if (open_face) {
    body_rings(&pm, HR_OPEN, NHR(HR_OPEN), NULL, ds);
  } else {
    body_rings(&pm, HR_CLOSED, NHR(HR_CLOSED), NULL, ds);
    mb_ballxyz(&pm, v3(0, -0.066f * ds, 0.084f * ds), v3(0.084f * ds, 0.04f * ds, 0.062f * ds), hp); /* the chin bar */
    for (int s = -1; s <= 1; s += 2) mb_ballxyz(&pm, v3((float)s * 0.113f * ds, 0.012f * ds, 0.03f * ds), v3(0.009f * ds, 0.016f * ds, 0.016f * ds), hdark); /* visor pivots */
  }
  /* what you see from behind: a sprayed stripe over the crown (the mohawk and the fin stand there instead) */
  if (!bare && !vg->hair && vg->crest != 2) mb_ballxyz(&pm, v3(0, 0.03f * ds, -0.006f * ds), v3(0.024f * ds, 0.102f * ds, 0.136f * ds), hstripe);
  g = mb_done(&pm);
  if (g) {
    add_mesh_to(r->head, g, r->mat[S_PAINT], true);
    t3_release(g);
  }
  /* the scarf trailing back from the neck */
  {
    t3_object *par = r->torso;
    t3_vec3 at = v3(0, 0.44f * ds, -0.1f * ds);
    float sl = vg->scarf_len * ds;
    for (int i = 0; i < 4; i++) {
      r->scarf[i] = pivot_at(par, at);
      mb sm = { 0 };
      mb_rbox(&sm, xf_at(0, 0, -sl * 0.5f), (0.072f - 0.01f * (float)i) * ds, 0.006f, sl, 0.002f, 1, vg->suit2);
      g = mb_done(&sm);
      add_mesh_to(r->scarf[i], g, r->mat[S_DARK], false);
      t3_release(g);
      par = r->scarf[i];
      at = v3(0, 0, -sl * 0.95f);
    }
  }
  /* arms: an upper arm and a forearm each (stretched by place_tube each frame) and a glove */
  /* each is a unit long along y and stretched to the arm's length, so a joint's y radius is divided by it */
  const float seg_l = 0.25f * ds;
  mb ar = { .jit = 0.05f };
  mb_tube_cap(&ar, v3(0, -0.5f, 0), v3(0, 0.5f, 0), 0.05f * ds, 0.039f * ds, 10, su);
  t3_geometry *ag = mb_done(&ar);
  mb fa = { .jit = 0.05f };
  mb_tube_cap(&fa, v3(0, -0.5f, 0), v3(0, 0.26f, 0), 0.039f * ds, 0.03f * ds, 10, su);
  mb_tube_cap(&fa, v3(0, 0.26f, 0), v3(0, 0.5f, 0), 0.033f * ds, 0.031f * ds, 10, glove); /* the glove's cuff */
  mb_ballxyz(&fa, v3(0, -0.5f, 0), v3(0.041f * ds, 0.041f * ds / seg_l, 0.041f * ds), su); /* the elbow */
  if (vg->cuffs) {
    /* a studded leather wrist cuff over the glove's (the studs matte: the arms are one cloth and leather draw) */
    mb_tube_cap(&fa, v3(0, 0.1f, 0), v3(0, 0.3f, 0), 0.04f * ds, 0.038f * ds, 10, leather);
    /* pyramid studs: an octahedron half in the cuff, its y squeezed by the arm's stretch (seg_l) undone */
    for (int row = 0; row < 2; row++)
      for (int i = 0; i < 6; i++) {
        float a = 6.2831853f * ((float)i + 0.5f * (float)row) / 6.0f, rr = 0.039f * ds;
        xf sx = { v3(cosf(a) * rr, 0.15f + 0.1f * (float)row, sinf(a) * rr), t3_quat_from_axis_angle(v3(0, 1, 0), -a), v3(0.01f * ds, 0.008f * ds / seg_l, 0.008f * ds) };
        mb_geo(&fa, t3_sphere_geometry_new(1, 4, 2), sx, stud_grey);
      }
  }
  t3_geometry *fg = mb_done(&fa);
  /* a gloved fist round the wheel: the back of the hand, four knuckles, a thumb */
  mb hd = { 0 };
  mb_ballxyz(&hd, v3(0, 0, -0.006f * ds), v3(0.038f * ds, 0.042f * ds, 0.032f * ds), glove);
  for (int i = 0; i < 4; i++) mb_ballxyz(&hd, v3((-0.027f + 0.018f * (float)i) * ds, 0.012f * ds, 0.024f * ds), v3(0.0115f * ds, 0.017f * ds, 0.015f * ds), glove);
  mb_tube_cap(&hd, v3(0.03f * ds, -0.02f * ds, 0.004f * ds), v3(0.012f * ds, -0.012f * ds, 0.034f * ds), 0.014f * ds, 0.01f * ds, 6, glove);
  t3_geometry *hg = mb_done(&hd);
  for (int s = 0; s < 2; s++) {
    r->arm_up[s] = &t3_mesh_new(ag, r->mat[S_DARK])->base;
    r->arm_lo[s] = &t3_mesh_new(fg, r->mat[S_DARK])->base;
    r->hand[s] = &t3_mesh_new(hg, r->mat[S_DARK])->base;
    t3_object *three[3] = { r->arm_up[s], r->arm_lo[s], r->hand[s] };
    for (int i = 0; i < 3; i++) {
      three[i]->cast_shadow = true;
      t3_object_add(body, three[i]);
      t3_release(three[i]);
    }
  }
  t3_release(ag), t3_release(fg), t3_release(hg);
  /* the steering wheel */
  r->steer_wheel = pivot_at(body, vg->wheel_hub);
  t3_object_set_rotation(r->steer_wheel, vg->wheel_tilt, 0, 0);
  mb sw = { 0 };
  float wc[3] = { 0.12f, 0.12f, 0.13f };
  mb_torus(&sw, xf_at(0, 0, 0), vg->wheel_r, 0.016f, 6, 18, wc);
  mb_tube(&sw, v3(-vg->wheel_r, 0, 0), v3(vg->wheel_r, 0, 0), 0.01f, 5, C_STEEL);
  mb_tube(&sw, v3(0, 0, 0), v3(0, -vg->wheel_r, 0), 0.01f, 5, C_STEEL);
  mb_cyl(&sw, xf_rot(0, 0, 0.012f, 1.5707963f, 0, 0), 0.03f, 0.03f, 0.02f, 8, C_BRASS);
  g = mb_done(&sw);
  add_mesh_to(r->steer_wheel, g, r->mat[S_METAL], true);
  t3_release(g);
}

/* the far kart: every part the rig shows at rest, merged into one mesh per material slot (the materials are the rig's
 * own, so the paint flash and a team rim show on it too). The arms are left out: they are only placed when posed */
typedef struct far_ctx {
  kart_rig *r;
  mb b[S_COUNT];
} far_ctx;
static void far_visit(t3_object *o, void *ud) {
  far_ctx *c = ud;
  kart_rig *r = c->r;
  if (o->type != T3_MESH || !o->visible) return;
  for (int s = 0; s < 2; s++)
    if (o == r->arm_up[s] || o == r->arm_lo[s] || o == r->hand[s]) return;
  t3_mesh *me = (t3_mesh *)o;
  if (!me->geometry || me->material_count < 1) return;
  int slot = -1;
  for (int i = 0; i < S_COUNT; i++)
    if (r->mat[i] && me->materials[0] == r->mat[i]) slot = i;
  if (slot < 0) return;
  const t3_geometry *g = me->geometry;
  const t3_attribute *P = g->attributes[T3_ATTR_POSITION], *N = g->attributes[T3_ATTR_NORMAL], *C = g->attributes[T3_ATTR_COLOR];
  if (!P || !N) return;
  const float *e = o->matrix_world.e, *p = P->array, *n = N->array, *col = C ? C->array : NULL;
  mb *b = &c->b[slot];
  int base = b->nv;
  static const float white[3] = { 1, 1, 1 };
  for (int i = 0; i < P->count; i++) {
    float x = p[i * 3], y = p[i * 3 + 1], z = p[i * 3 + 2];
    t3_vec3 q = { e[0] * x + e[4] * y + e[8] * z + e[12], e[1] * x + e[5] * y + e[9] * z + e[13], e[2] * x + e[6] * y + e[10] * z + e[14] };
    x = n[i * 3], y = n[i * 3 + 1], z = n[i * 3 + 2];
    t3_vec3 nn = v3norm((t3_vec3){ e[0] * x + e[4] * y + e[8] * z, e[1] * x + e[5] * y + e[9] * z, e[2] * x + e[6] * y + e[10] * z });
    mb_vert(b, q, nn, col && C->item_size >= 3 ? col + i * C->item_size : white);
  }
  float det = e[0] * (e[5] * e[10] - e[9] * e[6]) - e[4] * (e[1] * e[10] - e[9] * e[2]) + e[8] * (e[1] * e[6] - e[5] * e[2]);
  if (g->index) {
    const uint32_t *ix = g->index->array;
    const uint16_t *ix16 = g->index->array;
    for (int i = 0; i + 2 < g->index->count; i += 3) {
      int a, bb, d;
      if (g->index->type == T3_UINT16) a = ix16[i], bb = ix16[i + 1], d = ix16[i + 2];
      else a = (int)ix[i], bb = (int)ix[i + 1], d = (int)ix[i + 2];
      if (det < 0) mb_tri(b, base + a, base + d, base + bb);
      else mb_tri(b, base + a, base + bb, base + d);
    }
  } else {
    for (int i = 0; i + 2 < P->count; i += 3) {
      if (det < 0) mb_tri(b, base + i, base + i + 2, base + i + 1);
      else mb_tri(b, base + i, base + i + 1, base + i + 2);
    }
  }
}

static void rig_build_sets(kart_rig *r);

static void rig_build_far(kart_rig *r) {
  /* everything built so far moves under near; the far version is merged from it at rest */
  r->near = t3_group_new();
  /* (the shield bubble stays out of it: it shows at any distance) */
  for (int i = 0; i < r->root->child_count;) {
    if (r->root->children[i] == r->shield) i++;
    else t3_object_add(r->near, r->root->children[i]);
  }
  t3_object_update_matrix_world(r->near, true);
  far_ctx c = { .r = r };
  t3_object_traverse(r->near, far_visit, &c);
  r->far = t3_group_new();
  for (int i = 0; i < S_COUNT; i++) {
    t3_geometry *g = mb_done(&c.b[i]);
    if (!g) continue;
    t3_mesh *me = t3_mesh_new(g, r->mat[i]);
    me->base.cast_shadow = i != S_GLASS && i != S_LAMP && i != S_TAIL;
    me->base.receive_shadow = true;
    t3_object_add(r->far, me);
    t3_release(me), t3_release(g);
  }
  r->lod = t3_lod_new();
  t3_lod_add_level(r->lod, r->near, 0);
  t3_lod_add_level(r->lod, r->far, 1e9f);
  t3_release(r->near), t3_release(r->far);
  t3_object_add(r->root, r->lod);
  t3_release(r->lod);
  rig_build_sets(r);
}

static t3_instanced_mesh *part_set(t3_object *parent, t3_geometry *g, t3_material *m, int n) {
  t3_instanced_mesh *im = t3_instanced_mesh_new(g, m, n);
  im->mesh.base.cast_shadow = true;
  im->mesh.base.receive_shadow = true;
  /* culled as the kart: a fixed sphere round it (its copies move every frame, but never out of it) */
  t3_instanced_mesh_set_bounding_sphere(im, &(t3_sphere){ { 0, 0, 0 }, 2.6f });
  t3_object_add(parent, im);
  t3_release(im);
  return im;
}

/* the repeated parts as instanced sets (after the far version is merged: it reads the parts themselves) */
static void rig_build_sets(kart_rig *r) {
  const veh_geo *vg = r->vg;
  r->im_tyre = part_set(r->near, vg->tyre, r->mat[S_DARK], 4);
  for (int sd = 0; sd < 2; sd++) r->im_rim[sd] = part_set(r->near, vg->rim[sd], r->mat[S_METAL], 2);
  r->im_tyre_blur = part_set(r->near, vg->tyre_blur, r->mat[S_DARK], 4);
  for (int sd = 0; sd < 2; sd++) {
    r->im_rim_mid[sd] = part_set(r->near, vg->rim_mid[sd], r->mat[S_METAL], 2);
    r->im_rim_blur[sd] = part_set(r->near, vg->rim_blur[sd], r->mat[S_METAL], 2);
  }
  if (r->arm_up[0]) {
    t3_object *body = r->arm_up[0]->parent;
    r->im_arm_up = part_set(body, ((t3_mesh *)r->arm_up[0])->geometry, r->mat[S_DARK], 2);
    r->im_arm_lo = part_set(body, ((t3_mesh *)r->arm_lo[0])->geometry, r->mat[S_DARK], 2);
    r->im_hand = part_set(body, ((t3_mesh *)r->hand[0])->geometry, r->mat[S_DARK], 2);
    /* the part objects keep their place and their visible flag, but no camera draws them (no layer) */
    for (int s = 0; s < 2; s++) r->arm_up[s]->layers = r->arm_lo[s]->layers = r->hand[s]->layers = 0;
  }
  for (int w = 0; w < 4; w++)
    for (int p = 0; p < 2; p++) r->wheel_hi[w][p]->base.layers = r->wheel_lo[w][p]->base.layers = 0;
  rig_sync_parts(r);
}

static void set_from(t3_instanced_mesh *im, int i, const t3_object *o) {
  t3_mat4 m;
  t3_mat4_compose(&m, o->position, o->quaternion, o->scale);
  t3_instanced_mesh_set_matrix_at(im, i, &m);
}

void rig_wheel_roll(kart_rig *r, int w, float step) {
  const wheel_look *wl = &r->vg->wl;
  float gap[2] = { 6.2831853f / (float)wl->spokes, 6.2831853f / (float)wl->lugs };
  for (int p = 0; p < 2; p++) {
    float f = fabsf(step) / gap[p]; /* this frame's turn, in spoke (or tread block) gaps */
    uint8_t *lk = &r->roll_look[w][p];
    if (*lk == WHEEL_CRISP && f > WHEEL_SMEAR_AT) *lk = p ? WHEEL_BLUR : WHEEL_SMEAR; /* a tyre has no smeared look */
    if (*lk == WHEEL_SMEAR && f > WHEEL_BLUR_AT) *lk = WHEEL_BLUR;
    if (*lk == WHEEL_BLUR && f < (p ? WHEEL_SMEAR_AT : WHEEL_BLUR_AT) - WHEEL_HYST) *lk = p ? WHEEL_CRISP : WHEEL_SMEAR;
    if (*lk == WHEEL_SMEAR && f < WHEEL_SMEAR_AT - WHEEL_HYST) *lk = WHEEL_CRISP;
    /* crisp turns with the wheel (under WHEEL_SMEAR_AT a gap a frame: forward); the rest forward, at most the cap */
    if (kartgfx_wheel_alias) *lk = WHEEL_CRISP; /* the control: the old way */
    float cap = WHEEL_STEP_CAP * gap[p], d = *lk == WHEEL_CRISP ? step : fmaxf(fminf(step, cap), -cap);
    r->roll_d[w][p] = d;
    float a = r->roll[w][p] + d;
    r->roll[w][p] = a - floorf(a / 6.2831853f) * 6.2831853f;
  }
}

/* an instanced copy from a part object turned about its axle by roll, or folded to nothing when this look is not shown */
static void set_wheel(t3_instanced_mesh *im, int i, const t3_object *o, float roll, bool on) {
  t3_mat4 m;
  t3_quat q = t3_quat_multiply(o->quaternion, t3_quat_from_axis_angle(v3(1, 0, 0), roll));
  t3_mat4_compose(&m, o->position, q, on ? o->scale : v3(0, 0, 0));
  t3_instanced_mesh_set_matrix_at(im, i, &m);
}

void rig_sync_parts(kart_rig *r) {
  if (!r->im_tyre) return;
  bool any[5] = { false };
  for (int w = 0; w < 4; w++) {
    int sd = w & 1, i = w >> 1, rl = r->roll_look[w][0], tl = r->roll_look[w][1];
    set_wheel(r->im_tyre, w, r->wheel[w], r->roll[w][1], tl == WHEEL_CRISP);
    set_wheel(r->im_tyre_blur, w, r->wheel[w], r->roll[w][1], tl != WHEEL_CRISP);
    set_wheel(r->im_rim[sd], i, r->wheel[w], r->roll[w][0], rl == WHEEL_CRISP);
    set_wheel(r->im_rim_mid[sd], i, r->wheel[w], r->roll[w][0], rl == WHEEL_SMEAR);
    set_wheel(r->im_rim_blur[sd], i, r->wheel[w], r->roll[w][0], rl == WHEEL_BLUR);
    any[0] |= tl == WHEEL_CRISP, any[1] |= tl != WHEEL_CRISP, any[2] |= rl == WHEEL_CRISP, any[3] |= rl == WHEEL_SMEAR, any[4] |= rl == WHEEL_BLUR;
  }
  /* a look no wheel shows is not drawn at all (the usual case: all four wheels of a kart in one look) */
  t3_instanced_mesh *set[8] = { r->im_tyre, r->im_tyre_blur, r->im_rim[0], r->im_rim[1], r->im_rim_mid[0], r->im_rim_mid[1], r->im_rim_blur[0], r->im_rim_blur[1] };
  int use[8] = { 0, 1, 2, 2, 3, 3, 4, 4 };
  for (int j = 0; j < 8; j++) {
    set[j]->instance_matrix->version++;
    set[j]->mesh.base.visible = any[use[j]];
  }
  if (r->im_arm_up) {
    for (int s = 0; s < 2; s++) set_from(r->im_arm_up, s, r->arm_up[s]), set_from(r->im_arm_lo, s, r->arm_lo[s]), set_from(r->im_hand, s, r->hand[s]);
    r->im_arm_up->instance_matrix->version++, r->im_arm_lo->instance_matrix->version++, r->im_hand->instance_matrix->version++;
    /* the parts say whether their set shows (kartgfx hides the arms of a kart far from every view) */
    r->im_arm_up->mesh.base.visible = r->arm_up[0]->visible;
    r->im_arm_lo->mesh.base.visible = r->arm_lo[0]->visible;
    r->im_hand->mesh.base.visible = r->hand[0]->visible;
  }
}

void rig_far_distance(kart_rig *r, float metres) {
  if (r->lod && r->lod->level_count > 1) r->lod->levels[1].distance = metres;
}

void rig_build(kart_rig *r, int veh, int colour, int number) {
  memset(r, 0, sizeof *r);
  veh %= NVEH;
  r->veh = veh, r->colour = colour & 7, r->number = number;
  const veh_geo *vg = kit_geo(veh);
  r->vg = vg;
  const float *c = KART_RGB[colour & 7];
  /* the second paint: near-black on a light kart, cream on a dark or saturated one */
  float lum = 0.3f * c[0] + 0.59f * c[1] + 0.11f * c[2];
  t3_color paint2 = lum > 0.6f ? lin(0.1f, 0.1f, 0.12f) : lin(0.93f, 0.9f, 0.8f);
  r->mat[S_PAINT] = mat_vc(lin(c[0], c[1], c[2]), 0.3f, 0.1f);
  r->mat[S_PAINT]->clearcoat = 0.8f;
  r->mat[S_PAINT]->clearcoat_roughness = 0.15f;
  r->mat[S_PAINT2] = mat_vc(paint2, 0.4f, 0.1f);
  r->mat[S_METAL] = mat_vc(lin(1, 1, 1), 0.48f, 0.75f);
  r->mat[S_DARK] = mat_vc(lin(1, 1, 1), 0.8f, 0.05f);
  r->mat[S_DARK]->diffuse_roughness = rough_diffuse(); /* rubber and cloth, soft at grazing angles */
  r->mat[S_LAMP] = phys(lin(1, 0.95f, 0.8f), 0.2f, 0);
  r->mat[S_LAMP]->emissive = lin(1, 0.9f, 0.6f);
  r->mat[S_LAMP]->emissive_intensity = 2.5f;
  r->mat[S_TAIL] = phys(lin(0.8f, 0.1f, 0.08f), 0.3f, 0);
  r->mat[S_TAIL]->emissive = lin(1, 0.1f, 0.06f);
  r->mat[S_TAIL]->emissive_intensity = 1.2f;
  r->mat[S_GLASS] = phys(lin(0.06f, 0.1f, 0.14f), 0.06f, 0.2f);
  r->mat[S_GLASS]->clearcoat = 1;
  r->mat[S_PAINT]->emissive = lin(0.4f, 0.7f, 1);
  r->mat[S_PAINT]->emissive_intensity = 0;
  r->root = t3_group_new();
  r->body = pivot_at(r->root, v3(0, 0, 0));
  for (int i = 0; i < S_COUNT; i++) {
    if (!vg->g[i]) continue;
    t3_mesh *me = add_mesh_to(r->body, vg->g[i], r->mat[i], i != S_LAMP && i != S_TAIL);
    if (i == S_GLASS) me->base.cast_shadow = false;
  }
  /* wheels: pivots under the root, the tyre and the rim of its side in each */
  for (int w = 0; w < 4; w++) {
    r->wheel[w] = pivot_at(r->root, v3(0, 0, 0));
    int sd = (w & 1) ? 1 : 0;
    r->wheel_hi[w][0] = add_mesh_to(r->wheel[w], vg->tyre, r->mat[S_DARK], true);
    r->wheel_hi[w][1] = add_mesh_to(r->wheel[w], vg->rim[sd], r->mat[S_METAL], true);
    r->wheel_lo[w][0] = add_mesh_to(r->wheel[w], vg->tyre_lo, r->mat[S_DARK], true);
    r->wheel_lo[w][1] = add_mesh_to(r->wheel[w], vg->rim_lo[sd], r->mat[S_METAL], true);
    r->wheel_lo[w][0]->base.visible = r->wheel_lo[w][1]->base.visible = false;
  }
  /* the number plates: a tail plate and a roundel on each flank */
  {
    mb pl = { .jit = 0.1f };
    float white[3] = { 0.93f, 0.92f, 0.86f }, ink[3] = { 0.06f, 0.06f, 0.07f };
    int digit = (number % 10 + 10) % 10;
    float pw = vg->plate_back_w;
    if (pw > 0) {
      xf px = xf_rot(vg->plate_back.p.x, vg->plate_back.p.y, vg->plate_back.p.z, 0, 3.14159265f, 0);
      px.q = t3_quat_from_axis_angle(v3(0, 1, 0), 3.14159265f);
      mb_rbox(&pl, px, pw, pw * 0.62f, 0.03f, 0.012f, 1, white);
      xf dx = px;
      dx.p = xf_apply(&px, v3(0, 0, 0.02f));
      mb_digit(&pl, dx, digit, pw * 0.5f, ink);
    }
    float sr = vg->plate_side_r;
    if (sr > 0) {
      for (int s = 0; s < 2; s++) {
        float sg = s == 0 ? 1.0f : -1.0f;
        xf cx = xf_rot(sg * vg->plate_side.p.x, vg->plate_side.p.y, vg->plate_side.p.z, 0, 0, sg * -1.5707963f);
        mb_cyl(&pl, cx, sr, sr, 0.03f, 16, white);
        xf dx = xf_rot(sg * (vg->plate_side.p.x + 0.02f), vg->plate_side.p.y, vg->plate_side.p.z, 0, sg * 1.5707963f, 0);
        mb_digit(&pl, dx, digit, sr * 1.15f, ink);
      }
    }
    t3_geometry *g = mb_done(&pl);
    if (g) {
      add_mesh_to(r->body, g, r->mat[S_DARK], false);
      t3_release(g);
    }
  }
  driver_build(r, vg, r->body);
  /* Pogo's spring legs: a coil from the body to each hub, stretched each frame */
  if (vg->struts) {
    mb sp = { .jit = 0.2f };
    float coil[3] = { 0.7f, 0.72f, 0.75f };
    int turns = 7;
    t3_vec3 prev = v3(0.07f, -0.5f, 0);
    for (int i = 1; i <= turns * 8; i++) {
      float u = (float)i / (float)(turns * 8), a = u * (float)turns * 6.2831853f;
      t3_vec3 q = v3(cosf(a) * 0.07f, -0.5f + u, sinf(a) * 0.07f);
      mb_tube(&sp, prev, q, 0.014f, 5, coil);
      prev = q;
    }
    mb_tube(&sp, v3(0, -0.5f, 0), v3(0, 0.5f, 0), 0.02f, 6, C_CHROME);
    t3_geometry *g = mb_done(&sp);
    for (int i = 0; i < 4; i++) {
      t3_mesh *me = t3_mesh_new(g, r->mat[S_METAL]);
      me->base.cast_shadow = true;
      t3_object_add(r->root, me);
      r->strut[i] = &me->base;
      t3_release(me);
    }
    t3_release(g);
  }
  /* the antenna whip and its pennant */
  if (vg->antenna.dir.y > 0) {
    r->antenna = pivot_at(r->body, vg->antenna.p);
    mb an = { 0 };
    float len = vg->antenna.dir.y;
    mb_tube_cap(&an, v3(0, 0, 0), v3(0, len, 0), 0.012f, 0.004f, 5, C_STEEL);
    mb_quad(&an, v3(0, len, 0), v3(0, len - 0.12f, 0), v3(0, len - 0.12f, -0.2f), v3(0, len, -0.1f), C_RED);
    mb_quad(&an, v3(0, len, 0), v3(0, len, -0.1f), v3(0, len - 0.12f, -0.2f), v3(0, len - 0.12f, 0), C_RED);
    t3_geometry *g = mb_done(&an);
    add_mesh_to(r->antenna, g, r->mat[S_DARK], false);
    t3_release(g);
  }
  /* exhaust flames: two nested cones each (additive), off until the boost lights them */
  r->flame_mat[0] = t3_mesh_basic_material_new(0xffffff);
  r->flame_mat[0]->color = lin(1.0f, 0.42f, 0.08f);
  r->flame_mat[1] = t3_mesh_basic_material_new(0xffffff);
  r->flame_mat[1]->color = lin(1.0f, 0.9f, 0.55f);
  for (int i = 0; i < 2; i++) {
    t3_material *m = r->flame_mat[i];
    m->transparent = true, m->depth_write = false, m->blending = T3_ADDITIVE_BLENDING, m->opacity = i ? 0.9f : 0.6f, m->fog = false;
    m->side = T3_DOUBLE_SIDE;
  }
  t3_geometry *fg = flame_geo();
  for (int f = 0; f < vg->nflame; f++) {
    t3_object *pv = pivot_at(r->body, vg->flame[f].p);
    t3_object_set_quaternion(pv, quat_from_to(v3(0, 0, 1), vg->flame[f].dir));
    for (int l = 0; l < 2; l++) {
      t3_mesh *me = t3_mesh_new(fg, r->flame_mat[l]);
      me->base.visible = false;
      me->base.frustum_culled = false;
      t3_object_add(pv, me);
      r->flame[f][l] = &me->base;
      t3_release(me);
    }
  }
  t3_release(fg);
  /* the shield bubble */
  r->shield_mat = t3_mesh_basic_material_new(0xffffff);
  r->shield_mat->color = lin(0.3f, 0.8f, 1.0f);
  r->shield_mat->transparent = true, r->shield_mat->depth_write = false, r->shield_mat->blending = T3_ADDITIVE_BLENDING;
  r->shield_mat->opacity = 0.22f, r->shield_mat->fog = false;
  t3_mesh *sh = t3_mesh_new(t3_sphere_geometry_new(vg->shield_r, 24, 16), r->shield_mat);
  sh->base.visible = false;
  sh->base.frustum_culled = false;
  t3_object_set_position(sh, vg->shield_c.x, vg->shield_c.y, vg->shield_c.z);
  t3_object_add(r->root, sh);
  r->shield = &sh->base;
  t3_release(sh);
  rig_build_far(r);
}

void rig_free(kart_rig *r) {
  for (int i = 0; i < S_COUNT; i++)
    if (r->mat[i]) cw_rim_light_remove(r->mat[i]), t3_release(r->mat[i]); /* a rim keeps its material alive */
  for (int i = 0; i < 2; i++)
    if (r->flame_mat[i]) t3_release(r->flame_mat[i]);
  if (r->shield_mat) t3_release(r->shield_mat);
  memset(r, 0, sizeof *r);
}

/* world.h's older entry: a kart as a plain model (the rig with a placeholder number) */
void kart_build(kart_model *m, int veh, int colour) {
  kart_rig r;
  rig_build(&r, veh, colour, veh + 1);
  memset(m, 0, sizeof *m);
  m->veh = veh, m->colour = colour;
  m->root = r.root;
  m->body = r.body;
  for (int i = 0; i < 4; i++) m->wheel[i] = r.wheel[i];
  rig_free(&r); /* the objects keep what they use */
}

/* what a kart costs to draw: the meshes (draws) and triangles of its near version (with the instanced parts, the hidden
 * part objects left out) and of its merged far version (dev aid: the debug command `kcost`) */
typedef struct cost_ctx {
  int draws, tris;
} cost_ctx;
static void cost_visit(t3_object *o, void *ud) {
  cost_ctx *c = ud;
  if ((o->type != T3_MESH && o->type != T3_INSTANCED_MESH) || !o->layers) return;
  const t3_geometry *g = ((t3_mesh *)o)->geometry;
  if (!g) return;
  int n = g->index ? g->index->count / 3 : g->attributes[T3_ATTR_POSITION]->count / 3;
  c->draws++;
  c->tris += n * (o->type == T3_INSTANCED_MESH ? ((t3_instanced_mesh *)o)->count : 1);
}
void rig_cost(kart_rig *r, int out[4]) {
  cost_ctx n = { 0 }, f = { 0 };
  if (r->near) t3_object_traverse(r->near, cost_visit, &n);
  if (r->far) t3_object_traverse(r->far, cost_visit, &f);
  out[0] = n.draws, out[1] = n.tris, out[2] = f.draws, out[3] = f.tris;
}

/* ── the float check (dev aid: the debug command `kfloat`) ──────────────
 * A kart at rest as its merged far version: every primitive (a connected run of triangles) touches another when a vertex
 * of one lies within tol of a triangle of the other or an edge of one passes through a triangle of the other. Touching
 * parts are joined; every part not joined, through others, to the biggest one (the body) floats. */
typedef struct fc_part {
  int t0, nt, slot;
  float lo[3], hi[3];
} fc_part;
typedef struct fc_ctx {
  float *p;
  int *tri, *tcomp, nv, nt;
} fc_ctx;

static int uf_find(int *u, int i) {
  while (u[i] != i) u[i] = u[u[i]], i = u[i];
  return i;
}
static float pt_tri_d2(t3_vec3 p, t3_vec3 a, t3_vec3 b, t3_vec3 c) {
  /* the closest point on triangle abc to p (Ericson, Real-Time Collision Detection 5.1.5) */
  t3_vec3 ab = v3sub(b, a), ac = v3sub(c, a), ap = v3sub(p, a), q;
  float d1 = v3dot(ab, ap), d2 = v3dot(ac, ap);
  if (d1 <= 0 && d2 <= 0) q = a;
  else {
    t3_vec3 bp = v3sub(p, b);
    float d3 = v3dot(ab, bp), d4 = v3dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) q = b;
    else {
      float vc = d1 * d4 - d3 * d2;
      if (vc <= 0 && d1 >= 0 && d3 <= 0) q = v3add(a, v3mul(ab, d1 / (d1 - d3)));
      else {
        t3_vec3 cp = v3sub(p, c);
        float d5 = v3dot(ab, cp), d6 = v3dot(ac, cp);
        if (d6 >= 0 && d5 <= d6) q = c;
        else {
          float vb = d5 * d2 - d1 * d6;
          if (vb <= 0 && d2 >= 0 && d6 <= 0) q = v3add(a, v3mul(ac, d2 / (d2 - d6)));
          else {
            float va = d3 * d6 - d5 * d4;
            if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) q = v3add(b, v3mul(v3sub(c, b), (d4 - d3) / ((d4 - d3) + (d5 - d6))));
            else {
              float den = 1.0f / (va + vb + vc);
              q = v3add(a, v3add(v3mul(ab, vb * den), v3mul(ac, vc * den)));
            }
          }
        }
      }
    }
  }
  t3_vec3 d = v3sub(p, q);
  return v3dot(d, d);
}
static bool seg_tri(t3_vec3 p0, t3_vec3 p1, t3_vec3 a, t3_vec3 b, t3_vec3 c) {
  t3_vec3 d = v3sub(p1, p0), e1 = v3sub(b, a), e2 = v3sub(c, a), h = v3cross(d, e2);
  float det = v3dot(e1, h);
  if (fabsf(det) < 1e-12f) return false;
  float f = 1.0f / det;
  t3_vec3 s = v3sub(p0, a);
  float u = f * v3dot(s, h);
  if (u < 0 || u > 1) return false;
  t3_vec3 q = v3cross(s, e1);
  float v = f * v3dot(d, q);
  if (v < 0 || u + v > 1) return false;
  float t = f * v3dot(e2, q);
  return t >= 0 && t <= 1;
}
static t3_vec3 fc_v(const fc_ctx *c, int i) { return v3(c->p[i * 3], c->p[i * 3 + 1], c->p[i * 3 + 2]); }
/* does part A touch part B (A's vertices near B's triangles, or A's edges through them) */
static bool fc_touch1(const fc_ctx *c, const int *order, const fc_part *A, const fc_part *B, float tol2) {
  for (int i = 0; i < A->nt; i++) {
    const int *ta = &c->tri[order[A->t0 + i] * 3];
    for (int k = 0; k < 3; k++) {
      t3_vec3 p = fc_v(c, ta[k]), p1 = fc_v(c, ta[(k + 1) % 3]);
      if (p.x < B->lo[0] - 0.01f || p.y < B->lo[1] - 0.01f || p.z < B->lo[2] - 0.01f || p.x > B->hi[0] + 0.01f || p.y > B->hi[1] + 0.01f || p.z > B->hi[2] + 0.01f) {
        /* an edge can still cross B with both ends outside its box: only skip the edge when the far end is out on the same side */
        if ((p.x < B->lo[0] && p1.x < B->lo[0]) || (p.x > B->hi[0] && p1.x > B->hi[0]) || (p.y < B->lo[1] && p1.y < B->lo[1]) ||
            (p.y > B->hi[1] && p1.y > B->hi[1]) || (p.z < B->lo[2] && p1.z < B->lo[2]) || (p.z > B->hi[2] && p1.z > B->hi[2]))
          continue;
        for (int j = 0; j < B->nt; j++) {
          const int *tb = &c->tri[order[B->t0 + j] * 3];
          if (seg_tri(p, p1, fc_v(c, tb[0]), fc_v(c, tb[1]), fc_v(c, tb[2]))) return true;
        }
        continue;
      }
      for (int j = 0; j < B->nt; j++) {
        const int *tb = &c->tri[order[B->t0 + j] * 3];
        t3_vec3 a = fc_v(c, tb[0]), b = fc_v(c, tb[1]), d = fc_v(c, tb[2]);
        if (pt_tri_d2(p, a, b, d) <= tol2 || seg_tri(p, p1, a, b, d)) return true;
      }
    }
  }
  return false;
}

int rig_floatcheck(kart_rig *r, float tol, bool driver_only, char *out, int outn) {
  /* gather the far version: one vertex and triangle list, the slot of each triangle */
  fc_ctx c = { 0 };
  int cap_v = 0, cap_t = 0;
  int *tslot = NULL;
  if (!r->far) return -1;
  for (int ci = 0; ci < r->far->child_count; ci++) {
    t3_object *o = r->far->children[ci];
    if (o->type != T3_MESH) continue;
    t3_mesh *me = (t3_mesh *)o;
    const t3_geometry *g = me->geometry;
    int slot = -1;
    for (int i = 0; i < S_COUNT; i++)
      if (me->materials[0] == r->mat[i]) slot = i;
    const t3_attribute *P = g->attributes[T3_ATTR_POSITION];
    int base = c.nv, nt = g->index ? g->index->count / 3 : P->count / 3;
    if (c.nv + P->count > cap_v) cap_v = (c.nv + P->count) * 2, c.p = realloc(c.p, sizeof(float) * 3 * (size_t)cap_v);
    if (c.nt + nt > cap_t) cap_t = (c.nt + nt) * 2, c.tri = realloc(c.tri, sizeof(int) * 3 * (size_t)cap_t), tslot = realloc(tslot, sizeof(int) * (size_t)cap_t);
    memcpy(c.p + c.nv * 3, P->array, sizeof(float) * 3 * (size_t)P->count);
    for (int i = 0; i < nt * 3; i++) {
      int ix = g->index ? (g->index->type == T3_UINT16 ? ((const uint16_t *)g->index->array)[i] : (int)((const uint32_t *)g->index->array)[i]) : i;
      c.tri[c.nt * 3 + i] = base + ix;
    }
    for (int i = 0; i < nt; i++) tslot[c.nt + i] = slot;
    c.nv += P->count, c.nt += nt;
  }
  /* parts: triangles joined through shared vertices */
  int *u = malloc(sizeof(int) * (size_t)c.nv);
  for (int i = 0; i < c.nv; i++) u[i] = i;
  for (int t = 0; t < c.nt; t++)
    for (int k = 1; k < 3; k++) {
      int a = uf_find(u, c.tri[t * 3]), b = uf_find(u, c.tri[t * 3 + k]);
      if (a != b) u[a] = b;
    }
  int *pid = malloc(sizeof(int) * (size_t)c.nv), np = 0;
  for (int i = 0; i < c.nv; i++) pid[i] = -1;
  int *tp = malloc(sizeof(int) * (size_t)c.nt);
  for (int t = 0; t < c.nt; t++) {
    int root = uf_find(u, c.tri[t * 3]);
    if (pid[root] < 0) pid[root] = np++;
    tp[t] = pid[root];
  }
  fc_part *pa = calloc((size_t)np, sizeof *pa);
  for (int i = 0; i < np; i++) pa[i].lo[0] = pa[i].lo[1] = pa[i].lo[2] = 1e9f, pa[i].hi[0] = pa[i].hi[1] = pa[i].hi[2] = -1e9f;
  for (int t = 0; t < c.nt; t++) pa[tp[t]].nt++;
  int *order = malloc(sizeof(int) * (size_t)c.nt), acc = 0;
  for (int i = 0; i < np; i++) pa[i].t0 = acc, acc += pa[i].nt, pa[i].nt = 0;
  for (int t = 0; t < c.nt; t++) {
    fc_part *q = &pa[tp[t]];
    order[q->t0 + q->nt++] = t;
    q->slot = tslot[t];
    for (int k = 0; k < 3; k++)
      for (int a = 0; a < 3; a++) {
        float v = c.p[c.tri[t * 3 + k] * 3 + a];
        q->lo[a] = fminf(q->lo[a], v), q->hi[a] = fmaxf(q->hi[a], v);
      }
  }
  /* join touching parts */
  int *g = malloc(sizeof(int) * (size_t)np);
  for (int i = 0; i < np; i++) g[i] = i;
  float tol2 = tol * tol;
  for (int i = 0; i < np; i++)
    for (int j = i + 1; j < np; j++) {
      if (uf_find(g, i) == uf_find(g, j)) continue;
      bool ov = true;
      for (int a = 0; a < 3; a++) ov = ov && pa[i].lo[a] <= pa[j].hi[a] + tol && pa[j].lo[a] <= pa[i].hi[a] + tol;
      if (!ov) continue;
      if (fc_touch1(&c, order, &pa[i], &pa[j], tol2) || fc_touch1(&c, order, &pa[j], &pa[i], tol2)) g[uf_find(g, i)] = uf_find(g, j);
    }
  int big = 0;
  for (int i = 1; i < np; i++)
    if (pa[i].nt > pa[big].nt) big = i;
  int rootb = uf_find(g, big), nfloat = 0, w = 0;
  /* the driver's box: from under the seat to over the helmet, the knees and boots in front */
  const veh_geo *vg = r->vg;
  float ds = vg->driver_scale;
  float dlo[3] = { -0.42f, vg->seat.y - 0.2f, vg->seat.z - 0.3f }, dhi[3] = { 0.42f, vg->seat.y + 1.05f * ds, vg->seat.z + 0.62f * ds };
  w += snprintf(out + w, (size_t)(outn - w), "\"parts\":%d,\"floating\":[", np);
  for (int i = 0; i < np; i++) {
    if (uf_find(g, i) == rootb) continue;
    float cx[3];
    for (int a = 0; a < 3; a++) cx[a] = (pa[i].lo[a] + pa[i].hi[a]) * 0.5f;
    if (driver_only && (cx[0] < dlo[0] || cx[0] > dhi[0] || cx[1] < dlo[1] || cx[1] > dhi[1] || cx[2] < dlo[2] || cx[2] > dhi[2])) continue;
    if (nfloat < 40 && w < outn - 120)
      w += snprintf(out + w, (size_t)(outn - w), "%s{\"slot\":%d,\"tris\":%d,\"at\":[%.3f,%.3f,%.3f]}", nfloat ? "," : "", pa[i].slot, pa[i].nt,
                    (pa[i].lo[0] + pa[i].hi[0]) * 0.5f, (pa[i].lo[1] + pa[i].hi[1]) * 0.5f, (pa[i].lo[2] + pa[i].hi[2]) * 0.5f);
    nfloat++;
  }
  if (w < outn - 2) w += snprintf(out + w, (size_t)(outn - w), "]");
  free(c.p), free(c.tri), free(tslot), free(u), free(pid), free(tp), free(pa), free(order), free(g);
  return nfloat;
}

void rig_spike_lift(float metres) { spike_lift = metres; }

/* ── the clip check (dev aid: the debug command `kclip`) ────────────────
 * While a kart is driven, every part of its driver's torso and head (posed as drawn) is tested each sampled frame
 * against the kart's own paint and metal (the cage, hoops, engine, panels) and the steering wheel: a part whose edges
 * pass through one of their triangles, or theirs through it, clips. The arms and the legs are left out (the hands hold
 * the wheel, the legs sit in the tub); the seat is cloth and vinyl (S_DARK) and is left out with them. */
typedef struct cl_part {
  int obj, t0, nt, hits, slot, last;
  t3_vec3 rest;
} cl_part;
static struct {
  kart_rig *r;
  int frame, every, samples;
  float *V;   /* driver vertices, local to their object (0 torso, 1 head) */
  int *vobj, nv, *T, nt;
  cl_part *P;
  int np;
  float *K;   /* kit triangles in body space (9 floats), with a slot and a box (6 floats) */
  int *kslot, nk, nk_static;
  float *KB;
  const t3_geometry *sw;
  float *W;
} CL;

static void cl_free(void) {
  free(CL.V), free(CL.vobj), free(CL.T), free(CL.P), free(CL.K), free(CL.kslot), free(CL.KB), free(CL.W);
  memset(&CL, 0, sizeof CL);
}
static void cl_add_geo(const t3_geometry *g, int obj) {
  const t3_attribute *P = g->attributes[T3_ATTR_POSITION];
  int nt = g->index ? g->index->count / 3 : P->count / 3, base = CL.nv;
  CL.V = realloc(CL.V, sizeof(float) * 3 * (size_t)(CL.nv + P->count));
  CL.vobj = realloc(CL.vobj, sizeof(int) * (size_t)(CL.nv + P->count));
  memcpy(CL.V + CL.nv * 3, P->array, sizeof(float) * 3 * (size_t)P->count);
  for (int i = 0; i < P->count; i++) CL.vobj[CL.nv + i] = obj;
  CL.nv += P->count;
  /* parts: triangles joined through shared vertices */
  int *u = malloc(sizeof(int) * (size_t)P->count), *pid = malloc(sizeof(int) * (size_t)P->count);
  for (int i = 0; i < P->count; i++) u[i] = i, pid[i] = -1;
  int *ix = malloc(sizeof(int) * 3 * (size_t)nt);
  for (int i = 0; i < nt * 3; i++)
    ix[i] = g->index ? (g->index->type == T3_UINT16 ? ((const uint16_t *)g->index->array)[i] : (int)((const uint32_t *)g->index->array)[i]) : i;
  for (int t = 0; t < nt; t++)
    for (int k = 1; k < 3; k++) {
      int a = uf_find(u, ix[t * 3]), b = uf_find(u, ix[t * 3 + k]);
      if (a != b) u[a] = b;
    }
  /* triangles sorted by part */
  int np0 = CL.np;
  for (int t = 0; t < nt; t++) {
    int root = uf_find(u, ix[t * 3]);
    if (pid[root] < 0) {
      pid[root] = CL.np++;
      CL.P = realloc(CL.P, sizeof(cl_part) * (size_t)CL.np);
      CL.P[CL.np - 1] = (cl_part){ .obj = obj, .slot = -1, .last = -1 };
    }
  }
  CL.T = realloc(CL.T, sizeof(int) * 3 * (size_t)(CL.nt + nt));
  for (int p = np0; p < CL.np; p++) {
    CL.P[p].t0 = CL.nt;
    t3_vec3 c = { 0, 0, 0 };
    int nc = 0;
    for (int t = 0; t < nt; t++)
      if (pid[uf_find(u, ix[t * 3])] == p) {
        for (int k = 0; k < 3; k++) {
          int vi = base + ix[t * 3 + k];
          CL.T[CL.nt * 3 + k] = vi;
          c = v3add(c, v3(CL.V[vi * 3], CL.V[vi * 3 + 1], CL.V[vi * 3 + 2])), nc++;
        }
        CL.nt++;
      }
    CL.P[p].nt = CL.nt - CL.P[p].t0;
    CL.P[p].rest = v3mul(c, 1.0f / (float)(nc ? nc : 1));
  }
  free(u), free(pid), free(ix);
}
static void cl_add_kit(const t3_geometry *g, int slot, const t3_mat4 *m) {
  if (!g) return;
  const t3_attribute *P = g->attributes[T3_ATTR_POSITION];
  const float *p = P->array;
  int nt = g->index ? g->index->count / 3 : P->count / 3;
  CL.K = realloc(CL.K, sizeof(float) * 9 * (size_t)(CL.nk + nt));
  CL.KB = realloc(CL.KB, sizeof(float) * 6 * (size_t)(CL.nk + nt));
  CL.kslot = realloc(CL.kslot, sizeof(int) * (size_t)(CL.nk + nt));
  for (int t = 0; t < nt; t++) {
    float *k = &CL.K[(CL.nk + t) * 9], *b = &CL.KB[(CL.nk + t) * 6];
    for (int c = 0; c < 3; c++) {
      int i = t * 3 + c;
      int vi = g->index ? (g->index->type == T3_UINT16 ? ((const uint16_t *)g->index->array)[i] : (int)((const uint32_t *)g->index->array)[i]) : i;
      float x = p[vi * 3], y = p[vi * 3 + 1], z = p[vi * 3 + 2];
      if (m) {
        const float *e = m->e;
        float X = e[0] * x + e[4] * y + e[8] * z + e[12], Y = e[1] * x + e[5] * y + e[9] * z + e[13], Z = e[2] * x + e[6] * y + e[10] * z + e[14];
        x = X, y = Y, z = Z;
      }
      k[c * 3] = x, k[c * 3 + 1] = y, k[c * 3 + 2] = z;
    }
    for (int a = 0; a < 3; a++) {
      b[a] = fminf(k[a], fminf(k[3 + a], k[6 + a]));
      b[3 + a] = fmaxf(k[a], fmaxf(k[3 + a], k[6 + a]));
    }
    CL.kslot[CL.nk + t] = slot;
  }
  CL.nk += nt;
}

void rig_clip_start(kart_rig *r, int every) {
  cl_free();
  if (!r || !r->torso || !r->head) return;
  CL.r = r, CL.every = every > 0 ? every : 4;
  t3_object *objs[2] = { r->torso, r->head };
  for (int o = 0; o < 2; o++)
    for (int i = 0; i < objs[o]->child_count; i++) {
      t3_object *c = objs[o]->children[i];
      if (c->type == T3_MESH && ((t3_mesh *)c)->geometry) cl_add_geo(((t3_mesh *)c)->geometry, o);
    }
  CL.W = malloc(sizeof(float) * 3 * (size_t)CL.nv);
  const veh_geo *vg = r->vg;
  cl_add_kit(vg->g[S_PAINT], S_PAINT, NULL);
  cl_add_kit(vg->g[S_PAINT2], S_PAINT2, NULL);
  cl_add_kit(vg->g[S_METAL], S_METAL, NULL);
  CL.nk_static = CL.nk;
  for (int i = 0; r->steer_wheel && i < r->steer_wheel->child_count; i++)
    if (r->steer_wheel->children[i]->type == T3_MESH) CL.sw = ((t3_mesh *)r->steer_wheel->children[i])->geometry;
}

static t3_mat4 obj_local(const t3_object *o) {
  t3_mat4 m;
  t3_mat4_compose(&m, o->position, o->quaternion, o->scale);
  return m;
}
static bool cl_tri_hit(const float *a, const float *b) {
  /* the edges of each triangle through the other */
  for (int k = 0; k < 3; k++) {
    t3_vec3 p0 = v3(a[k * 3], a[k * 3 + 1], a[k * 3 + 2]), p1 = v3(a[(k + 1) % 3 * 3], a[(k + 1) % 3 * 3 + 1], a[(k + 1) % 3 * 3 + 2]);
    if (seg_tri(p0, p1, v3(b[0], b[1], b[2]), v3(b[3], b[4], b[5]), v3(b[6], b[7], b[8]))) return true;
    p0 = v3(b[k * 3], b[k * 3 + 1], b[k * 3 + 2]), p1 = v3(b[(k + 1) % 3 * 3], b[(k + 1) % 3 * 3 + 1], b[(k + 1) % 3 * 3 + 2]);
    if (seg_tri(p0, p1, v3(a[0], a[1], a[2]), v3(a[3], a[4], a[5]), v3(a[6], a[7], a[8]))) return true;
  }
  return false;
}

void rig_clip_sample(kart_rig *r) {
  if (CL.r != r || !CL.np) return;
  if (CL.frame++ % CL.every) return;
  CL.samples++;
  t3_mat4 mt = obj_local(r->torso), mh0 = obj_local(r->head), mh;
  t3_mat4_multiply(&mh, &mt, &mh0);
  for (int i = 0; i < CL.nv; i++) {
    const float *e = CL.vobj[i] ? mh.e : mt.e, *v = &CL.V[i * 3];
    CL.W[i * 3] = e[0] * v[0] + e[4] * v[1] + e[8] * v[2] + e[12];
    CL.W[i * 3 + 1] = e[1] * v[0] + e[5] * v[1] + e[9] * v[2] + e[13];
    CL.W[i * 3 + 2] = e[2] * v[0] + e[6] * v[1] + e[10] * v[2] + e[14];
  }
  /* the steering wheel as it is turned now */
  CL.nk = CL.nk_static;
  if (CL.sw) {
    t3_mat4 ms = obj_local(r->steer_wheel);
    cl_add_kit(CL.sw, S_COUNT, &ms); /* slot S_COUNT: the steering wheel */
  }
  for (int p = 0; p < CL.np; p++) {
    cl_part *pp = &CL.P[p];
    float lo[3] = { 1e9f, 1e9f, 1e9f }, hi[3] = { -1e9f, -1e9f, -1e9f };
    for (int t = pp->t0; t < pp->t0 + pp->nt; t++)
      for (int k = 0; k < 3; k++)
        for (int a = 0; a < 3; a++) lo[a] = fminf(lo[a], CL.W[CL.T[t * 3 + k] * 3 + a]), hi[a] = fmaxf(hi[a], CL.W[CL.T[t * 3 + k] * 3 + a]);
    int hit = -1;
    for (int j = 0; j < CL.nk && hit < 0; j++) {
      const float *b = &CL.KB[j * 6];
      if (b[0] > hi[0] || b[3] < lo[0] || b[1] > hi[1] || b[4] < lo[1] || b[2] > hi[2] || b[5] < lo[2]) continue;
      for (int t = pp->t0; t < pp->t0 + pp->nt && hit < 0; t++) {
        float a[9];
        for (int k = 0; k < 3; k++) memcpy(&a[k * 3], &CL.W[CL.T[t * 3 + k] * 3], sizeof(float) * 3);
        if (cl_tri_hit(a, &CL.K[j * 9])) hit = CL.kslot[j];
      }
    }
    if (hit >= 0) pp->hits++, pp->slot = hit, pp->last = CL.frame;
  }
}

/* the report: JSON fields (samples, parts, the clipping parts: their object, where they sit at rest, what they hit) */
int rig_clip_report(char *out, int outn) {
  int w = snprintf(out, (size_t)outn, "\"samples\":%d,\"parts\":%d,\"kit_tris\":%d,\"clipping\":[", CL.samples, CL.np, CL.nk_static), n = 0;
  for (int p = 0; p < CL.np; p++) {
    cl_part *pp = &CL.P[p];
    if (!pp->hits) continue;
    if (w < outn - 160)
      w += snprintf(out + w, (size_t)(outn - w), "%s{\"obj\":\"%s\",\"tris\":%d,\"at\":[%.3f,%.3f,%.3f],\"slot\":%d,\"samples\":%d}", n ? "," : "", pp->obj ? "head" : "torso", pp->nt,
                    pp->rest.x, pp->rest.y, pp->rest.z, pp->slot, pp->hits);
    n++;
  }
  if (w < outn - 2) w += snprintf(out + w, (size_t)(outn - w), "]");
  return n;
}
