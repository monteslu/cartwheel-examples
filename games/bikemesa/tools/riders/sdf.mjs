// Signed distance modelling and a surface-nets mesher, for the elves and the props: every shape is a distance function
// sculpted from smooth unions of rounded solids, and meshed with smooth normals taken from the function itself.
// Units are whatever the caller models in (the elf is modelled in the alley's px, bowl.h).

export const v3 = (x, y, z) => [x, y, z];
export const add = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
export const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
export const mul = (a, s) => [a[0] * s, a[1] * s, a[2] * s];
export const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
export const len = (a) => Math.hypot(a[0], a[1], a[2]);
export const norm = (a) => { const l = len(a) || 1; return [a[0] / l, a[1] / l, a[2] / l]; };
export const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
export const lerp = (a, b, t) => a + (b - a) * t;
export const clamp = (x, a = 0, b = 1) => (x < a ? a : x > b ? b : x);
export const smooth = (a, b, x) => { const t = clamp((x - a) / (b - a)); return t * t * (3 - 2 * t); };

// ── primitives: (p) => distance ─────────────────────────────────────────
export const sphere = (c, r) => (p) => Math.hypot(p[0] - c[0], p[1] - c[1], p[2] - c[2]) - r;
/** an ellipsoid (a close bound, iq's) */
export const ellipsoid = (c, r) => (p) => {
  const x = (p[0] - c[0]) / r[0], y = (p[1] - c[1]) / r[1], z = (p[2] - c[2]) / r[2];
  const k0 = Math.hypot(x, y, z), k1 = Math.hypot(x / r[0], y / r[1], z / r[2]);
  return k1 > 1e-9 ? (k0 * (k0 - 1)) / k1 : -Math.min(r[0], r[1], r[2]);
};
export const capsule = (a, b, r) => (p) => {
  const pa = sub(p, a), ba = sub(b, a), h = clamp(dot(pa, ba) / dot(ba, ba));
  return len(sub(pa, mul(ba, h))) - r;
};
/** a cone with rounded ends, radius r1 at a and r2 at b (iq's round cone) */
export const roundCone = (a, b, r1, r2) => {
  const ba = sub(b, a), l2 = dot(ba, ba), rr = r1 - r2, a2 = l2 - rr * rr, il2 = 1 / l2;
  return (p) => {
    const pa = sub(p, a), y = dot(pa, ba), z = y - l2;
    const xv = sub(mul(pa, l2), mul(ba, y)), x2 = dot(xv, xv), y2 = y * y * l2, z2 = z * z * l2;
    const k = Math.sign(rr) * rr * rr * x2;
    if (Math.sign(z) * a2 * z2 > k) return Math.sqrt(x2 + z2) * il2 - r2;
    if (Math.sign(y) * a2 * y2 < k) return Math.sqrt(x2 + y2) * il2 - r1;
    return (Math.sqrt(x2 * a2 * il2) + y * rr) * il2 - r1;
  };
};
/** a torus about the y axis through c (major R, minor r) */
export const torusY = (c, R, r) => (p) => {
  const q = Math.hypot(p[0] - c[0], p[2] - c[2]) - R;
  return Math.hypot(q, p[1] - c[1]) - r;
};
/** a box with rounded edges, centre c, half sizes h, radius r */
export const roundBox = (c, h, r) => (p) => {
  const qx = Math.abs(p[0] - c[0]) - h[0] + r, qy = Math.abs(p[1] - c[1]) - h[1] + r, qz = Math.abs(p[2] - c[2]) - h[2] + r;
  return Math.hypot(Math.max(qx, 0), Math.max(qy, 0), Math.max(qz, 0)) + Math.min(Math.max(qx, qy, qz), 0) - r;
};
/** capsules through a chain of points, radius r (a number, or one a point) */
export const chain = (pts, r) => {
  const segs = [];
  for (let i = 0; i + 1 < pts.length; i++) {
    const r0 = Array.isArray(r) ? r[i] : r, r1 = Array.isArray(r) ? r[i + 1] : r;
    segs.push(Math.abs(r0 - r1) < 1e-6 ? capsule(pts[i], pts[i + 1], r0) : roundCone(pts[i], pts[i + 1], r0, r1));
  }
  return (p) => { let d = Infinity; for (const s of segs) d = Math.min(d, s(p)); return d; };
};

// ── operators ─────────────────────────────────────────────────────────
export const smin = (a, b, k) => { if (k <= 0) return Math.min(a, b); const h = clamp(0.5 + (0.5 * (b - a)) / k); return lerp(b, a, h) - k * h * (1 - h); };
export const smax = (a, b, k) => -smin(-a, -b, k);
export const union = (fs, k = 0) => (p) => { let d = fs[0](p); for (let i = 1; i < fs.length; i++) d = smin(d, fs[i](p), k); return d; };
export const subtract = (f, g, k = 0) => (p) => smax(f(p), -g(p), k);
export const intersect = (f, g, k = 0) => (p) => smax(f(p), g(p), k);
export const offset = (f, o) => (p) => f(p) - o;
/** f moved by t */
export const moved = (f, t) => (p) => f(sub(p, t));
/** f scaled about the origin by s per axis (distance kept a bound by the smallest scale) */
export const scaled = (f, s) => (p) => f([p[0] / s[0], p[1] / s[1], p[2] / s[2]]) * Math.min(s[0], s[1], s[2]);
/** f turned about the y axis by a (radians) */
export const turnedY = (f, a) => { const c = Math.cos(-a), s = Math.sin(-a); return (p) => f([c * p[0] + s * p[2], p[1], -s * p[0] + c * p[2]]); };
export const turnedX = (f, a) => { const c = Math.cos(-a), s = Math.sin(-a); return (p) => f([p[0], c * p[1] - s * p[2], s * p[1] + c * p[2]]); };
export const turnedZ = (f, a) => { const c = Math.cos(-a), s = Math.sin(-a); return (p) => f([c * p[0] - s * p[1], s * p[0] + c * p[1], p[2]]); };

/** value noise in 3D (seeded, no tiling) for fuzz and felt */
export function noise3(seed = 1) {
  const h = (x, y, z) => {
    let n = (Math.imul(x, 374761393) + Math.imul(y, 668265263) + Math.imul(z, 2147483647 & 1274126177) + Math.imul(seed, 1442695041)) | 0;
    n = Math.imul(n ^ (n >>> 13), 1274126177);
    return ((n ^ (n >>> 16)) >>> 0) / 4294967296;
  };
  return (x, y, z) => {
    const xi = Math.floor(x), yi = Math.floor(y), zi = Math.floor(z), fx = x - xi, fy = y - yi, fz = z - zi;
    const u = fx * fx * (3 - 2 * fx), v = fy * fy * (3 - 2 * fy), w = fz * fz * (3 - 2 * fz);
    const L = (a, b, t) => a + (b - a) * t;
    return L(L(L(h(xi, yi, zi), h(xi + 1, yi, zi), u), L(h(xi, yi + 1, zi), h(xi + 1, yi + 1, zi), u), v),
      L(L(h(xi, yi, zi + 1), h(xi + 1, yi, zi + 1), u), L(h(xi, yi + 1, zi + 1), h(xi + 1, yi + 1, zi + 1), u), v), w);
  };
}

/** the gradient of f at p (central differences), normalised */
export function gradient(f, p, e = 0.02) {
  const g = [
    f([p[0] + e, p[1], p[2]]) - f([p[0] - e, p[1], p[2]]),
    f([p[0], p[1] + e, p[2]]) - f([p[0], p[1] - e, p[2]]),
    f([p[0], p[1], p[2] + e]) - f([p[0], p[1], p[2] - e]),
  ];
  return norm(g);
}

/** the point where a ray from `from` along `dir` first meets f's surface (sphere tracing) */
export function trace(f, from, dir, maxT = 200) {
  let t = 0;
  for (let i = 0; i < 400 && t < maxT; i++) {
    const d = f(add(from, mul(dir, t)));
    if (Math.abs(d) < 1e-4) break;
    t += d * 0.8;
  }
  return add(from, mul(dir, t));
}

/**
 * Mesh f's zero surface inside the box lo..hi with cells of size h (naive surface nets), each vertex projected onto
 * the surface and given the function's gradient as its normal. color(p, n) -> [r, g, b] (0..1) gives vertex colours.
 * Returns {pos, nrm, col, idx}, triangles wound counter-clockwise seen from outside.
 */
export function mesh(f, lo, hi, h, color = null) {
  const nx = Math.ceil((hi[0] - lo[0]) / h) + 1, ny = Math.ceil((hi[1] - lo[1]) / h) + 1, nz = Math.ceil((hi[2] - lo[2]) / h) + 1;
  const val = new Float32Array(nx * ny * nz);
  const I = (x, y, z) => x + nx * (y + ny * z);
  // a narrow band: a coarse grid first (every 4th sample); a fine sample whose coarse neighbour is further from the
  // surface than the two are apart takes that neighbour's value (only its sign matters there)
  const K = 4, cx = Math.ceil((nx - 1) / K) + 1, cy = Math.ceil((ny - 1) / K) + 1, cz = Math.ceil((nz - 1) / K) + 1;
  const coarse = new Float32Array(cx * cy * cz);
  for (let z = 0; z < cz; z++) for (let y = 0; y < cy; y++) for (let x = 0; x < cx; x++) coarse[x + cx * (y + cy * z)] = f([lo[0] + x * K * h, lo[1] + y * K * h, lo[2] + z * K * h]);
  const far = K * h * 1.2;
  for (let z = 0; z < nz; z++) for (let y = 0; y < ny; y++) for (let x = 0; x < nx; x++) {
    const c = coarse[Math.round(x / K) + cx * (Math.round(y / K) + cy * Math.round(z / K))];
    val[I(x, y, z)] = Math.abs(c) > far ? c : f([lo[0] + x * h, lo[1] + y * h, lo[2] + z * h]);
  }
  const vid = new Int32Array((nx - 1) * (ny - 1) * (nz - 1)).fill(-1);
  const C = (x, y, z) => x + (nx - 1) * (y + (ny - 1) * z);
  const pos = [], nrm = [], col = [], idx = [];
  const EDGES = [[0, 1], [2, 3], [4, 5], [6, 7], [0, 2], [1, 3], [4, 6], [5, 7], [0, 4], [1, 5], [2, 6], [3, 7]];
  for (let z = 0; z < nz - 1; z++) for (let y = 0; y < ny - 1; y++) for (let x = 0; x < nx - 1; x++) {
    const c = [];
    for (let k = 0; k < 8; k++) c.push(val[I(x + (k & 1), y + ((k >> 1) & 1), z + ((k >> 2) & 1))]);
    let inside = 0;
    for (const v of c) if (v < 0) inside++;
    if (inside === 0 || inside === 8) continue;
    let sx = 0, sy = 0, sz = 0, n = 0;
    for (const [a, b] of EDGES) {
      if ((c[a] < 0) === (c[b] < 0)) continue;
      const t = c[a] / (c[a] - c[b]);
      const ax = a & 1, ay = (a >> 1) & 1, az = (a >> 2) & 1, bx = b & 1, by = (b >> 1) & 1, bz = (b >> 2) & 1;
      sx += ax + (bx - ax) * t; sy += ay + (by - ay) * t; sz += az + (bz - az) * t; n++;
    }
    let p = [lo[0] + (x + sx / n) * h, lo[1] + (y + sy / n) * h, lo[2] + (z + sz / n) * h];
    // onto the surface: two Newton steps along the gradient
    for (let k = 0; k < 2; k++) { const d = f(p), g = gradient(f, p, h * 0.25); p = sub(p, mul(g, d)); }
    const g = gradient(f, p, h * 0.25);
    vid[C(x, y, z)] = pos.length / 3;
    pos.push(...p); nrm.push(...g);
    col.push(...(color ? color(p, g) : [1, 1, 1]));
  }
  // a quad round each grid edge the surface crosses
  for (let z = 1; z < nz - 1; z++) for (let y = 1; y < ny - 1; y++) for (let x = 1; x < nx - 1; x++) {
    const v0 = val[I(x, y, z)];
    for (let axis = 0; axis < 3; axis++) {
      const nxp = axis === 0 ? [x + 1, y, z] : axis === 1 ? [x, y + 1, z] : [x, y, z + 1];
      if (nxp[0] >= nx || nxp[1] >= ny || nxp[2] >= nz) continue;
      const v1 = val[I(nxp[0], nxp[1], nxp[2])];
      if ((v0 < 0) === (v1 < 0)) continue;
      // the four cells sharing this edge
      let q;
      if (axis === 0) q = [C(x, y - 1, z - 1), C(x, y, z - 1), C(x, y, z), C(x, y - 1, z)];
      else if (axis === 1) q = [C(x - 1, y, z - 1), C(x - 1, y, z), C(x, y, z), C(x, y, z - 1)];
      else q = [C(x - 1, y - 1, z), C(x, y - 1, z), C(x, y, z), C(x - 1, y, z)];
      const a = vid[q[0]], b = vid[q[1]], cc = vid[q[2]], d = vid[q[3]];
      if (a < 0 || b < 0 || cc < 0 || d < 0) continue;
      const flip = v0 < 0;
      if (flip) idx.push(a, b, cc, a, cc, d);
      else idx.push(a, cc, b, a, d, cc);
    }
  }
  // wind every triangle so its face normal agrees with the vertex normals (the axes' handedness differ)
  for (let i = 0; i < idx.length; i += 3) {
    const A = idx[i] * 3, B = idx[i + 1] * 3, Cc = idx[i + 2] * 3;
    const e1 = [pos[B] - pos[A], pos[B + 1] - pos[A + 1], pos[B + 2] - pos[A + 2]], e2 = [pos[Cc] - pos[A], pos[Cc + 1] - pos[A + 1], pos[Cc + 2] - pos[A + 2]];
    const fn = cross(e1, e2), vn = [nrm[A] + nrm[B] + nrm[Cc], nrm[A + 1] + nrm[B + 1] + nrm[Cc + 1], nrm[A + 2] + nrm[B + 2] + nrm[Cc + 2]];
    if (dot(fn, vn) < 0) { const t = idx[i + 1]; idx[i + 1] = idx[i + 2]; idx[i + 2] = t; }
  }
  return { pos, nrm, col, idx };
}

/** moves a mesh's vertices by -o and scales by s (into a pivot's frame and render units) */
export function rebase(m, o, s) {
  const pos = m.pos.slice();
  for (let i = 0; i < pos.length; i += 3) { pos[i] = (pos[i] - o[0]) * s; pos[i + 1] = (pos[i + 1] - o[1]) * s; pos[i + 2] = (pos[i + 2] - o[2]) * s; }
  return { ...m, pos };
}

/**
 * Fewer triangles where the surface is flat: meshoptimizer's simplifier (meshopt_simplifier.module.js beside this file, MIT)
 * with the normals and colours as attributes, collapsing edges until the surface would move more than `err` (the
 * mesh's own units). Returns the mesh with its unused vertices dropped.
 */
export async function simplify(m, err, attrWeights = [0.05, 0.05, 0.05, 0.5, 0.5, 0.5]) {
  const { MeshoptSimplifier: M } = await import('./meshopt_simplifier.module.js');
  await M.ready;
  const n = m.pos.length / 3, attr = new Float32Array(n * 6);
  for (let i = 0; i < n; i++) for (let k = 0; k < 3; k++) { attr[i * 6 + k] = m.nrm[i * 3 + k]; attr[i * 6 + 3 + k] = m.col[i * 3 + k]; }
  const [idx] = M.simplifyWithAttributes(new Uint32Array(m.idx), new Float32Array(m.pos), 3, attr, 6, attrWeights, null, 0, err, ['ErrorAbsolute']);
  const remap = new Int32Array(n).fill(-1), out = { pos: [], nrm: [], col: [], idx: [] };
  for (const v of idx) {
    if (remap[v] < 0) {
      remap[v] = out.pos.length / 3;
      for (let k = 0; k < 3; k++) { out.pos.push(m.pos[v * 3 + k]); out.nrm.push(m.nrm[v * 3 + k]); out.col.push(m.col[v * 3 + k]); }
    }
    out.idx.push(remap[v]);
  }
  return out;
}
