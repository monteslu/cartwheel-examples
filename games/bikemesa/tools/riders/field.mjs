// A signed distance field of a closed triangle mesh on a grid (for dressing a body: cloth is the body's field pushed out).
// Distances are exact inside a band round the surface and clamped beyond it; the sign comes from a flood fill of the
// outside, so pin holes in the mesh do not matter.
const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]], dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
function triDist2(p, a, b, c) { // Ericson's closest point on a triangle
  const ab = sub(b, a), ac = sub(c, a), ap = sub(p, a), d1 = dot(ab, ap), d2 = dot(ac, ap);
  let q;
  if (d1 <= 0 && d2 <= 0) q = a;
  else {
    const bp = sub(p, b), d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) q = b;
    else {
      const vc = d1 * d4 - d3 * d2;
      if (vc <= 0 && d1 >= 0 && d3 <= 0) { const v = d1 / (d1 - d3); q = [a[0] + ab[0] * v, a[1] + ab[1] * v, a[2] + ab[2] * v]; }
      else {
        const cp = sub(p, c), d5 = dot(ab, cp), d6 = dot(ac, cp);
        if (d6 >= 0 && d5 <= d6) q = c;
        else {
          const vb = d5 * d2 - d1 * d6;
          if (vb <= 0 && d2 >= 0 && d6 <= 0) { const w = d2 / (d2 - d6); q = [a[0] + ac[0] * w, a[1] + ac[1] * w, a[2] + ac[2] * w]; }
          else {
            const va = d3 * d6 - d5 * d4;
            if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) { const w = (d4 - d3) / (d4 - d3 + (d5 - d6)); q = [b[0] + (c[0] - b[0]) * w, b[1] + (c[1] - b[1]) * w, b[2] + (c[2] - b[2]) * w]; }
            else { const dn = 1 / (va + vb + vc), v = vb * dn, w = vc * dn; q = [a[0] + ab[0] * v + ac[0] * w, a[1] + ab[1] * v + ac[1] * w, a[2] + ab[2] * v + ac[2] * w]; }
          }
        }
      }
    }
  }
  const d = sub(p, q); return dot(d, d);
}
/** {pos, idx} -> {f(p): signed distance (trilinear), lo, hi, h}; tris(t) -> false leaves a triangle out */
export function meshField(pos, idx, h = 0.006, band = 0.05, keep = null, classOf = null, classes = 0, solid = []) {
  const lo = [Infinity, Infinity, Infinity], hi = [-Infinity, -Infinity, -Infinity];
  for (let i = 0; i < pos.length; i += 3) for (let k = 0; k < 3; k++) { lo[k] = Math.min(lo[k], pos[i + k]); hi[k] = Math.max(hi[k], pos[i + k]); }
  for (let k = 0; k < 3; k++) { lo[k] -= band + 2 * h; hi[k] += band + 2 * h; }
  const n = [0, 1, 2].map((k) => Math.ceil((hi[k] - lo[k]) / h) + 1), N = n[0] * n[1] * n[2];
  const d2 = new Float32Array(N).fill(band * band);
  const part = Array.from({ length: classes }, () => new Float32Array(N).fill(band * band));
  const I = (x, y, z) => x + n[0] * (y + n[1] * z), byClass = Array.from({ length: classes }, () => []);
  for (let t = 0; t < idx.length; t += 3) {
    if (keep && !keep(t / 3)) continue;
    const P = [0, 1, 2].map((k) => [pos[idx[t + k] * 3], pos[idx[t + k] * 3 + 1], pos[idx[t + k] * 3 + 2]]);
    const pc = classOf ? part[classOf(t / 3)] : null;
    if (classOf) byClass[classOf(t / 3)].push(t);
    const a = [0, 1, 2].map((k) => Math.max(0, Math.floor((Math.min(P[0][k], P[1][k], P[2][k]) - band - lo[k]) / h)));
    const b = [0, 1, 2].map((k) => Math.min(n[k] - 1, Math.ceil((Math.max(P[0][k], P[1][k], P[2][k]) + band - lo[k]) / h)));
    for (let z = a[2]; z <= b[2]; z++) for (let y = a[1]; y <= b[1]; y++) for (let x = a[0]; x <= b[0]; x++) {
      const i = I(x, y, z), q = triDist2([lo[0] + x * h, lo[1] + y * h, lo[2] + z * h], P[0], P[1], P[2]);
      if (q < d2[i]) d2[i] = q;
      if (pc && q < pc[i]) pc[i] = q;
    }
  }
  // the outside: a flood from a corner through every cell further than 0.75 cells from the surface
  const out = new Uint8Array(N), stack = [0], gate = (0.75 * h) ** 2;
  out[0] = 1;
  while (stack.length) {
    const i = stack.pop(), x = i % n[0], y = Math.floor(i / n[0]) % n[1], z = Math.floor(i / (n[0] * n[1]));
    for (const [dx, dy, dz] of [[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]]) {
      const X = x + dx, Y = y + dy, Z = z + dz;
      if (X < 0 || Y < 0 || Z < 0 || X >= n[0] || Y >= n[1] || Z >= n[2]) continue;
      const j = I(X, Y, Z);
      if (out[j] || d2[j] < gate) continue;
      out[j] = 1; stack.push(j);
    }
  }
  // cells next to the surface: outside when an outside neighbour is nearer the outside than the surface is
  const val = new Float32Array(N);
  for (let i = 0; i < N; i++) val[i] = Math.sqrt(d2[i]) * (out[i] ? 1 : -1);
  for (let z = 1; z < n[2] - 1; z++) for (let y = 1; y < n[1] - 1; y++) for (let x = 1; x < n[0] - 1; x++) {
    const i = I(x, y, z);
    if (out[i] || d2[i] >= gate) continue;
    // a thin shell of undecided cells hugs the surface on both sides: decide by the neighbours' values' slope
    let o = 0, c = 0;
    for (const j of [i + 1, i - 1, i + n[0], i - n[0], i + n[0] * n[1], i - n[0] * n[1]]) if (d2[j] >= gate) { c++; if (out[j]) o++; }
    if (c && o * 2 > c) val[i] = Math.sqrt(d2[i]);
  }
  const f = (p) => {
    const gx = (p[0] - lo[0]) / h, gy = (p[1] - lo[1]) / h, gz = (p[2] - lo[2]) / h;
    const x = Math.min(n[0] - 2, Math.max(0, Math.floor(gx))), y = Math.min(n[1] - 2, Math.max(0, Math.floor(gy))), z = Math.min(n[2] - 2, Math.max(0, Math.floor(gz)));
    const u = Math.min(1, Math.max(0, gx - x)), v = Math.min(1, Math.max(0, gy - y)), w = Math.min(1, Math.max(0, gz - z)), i = I(x, y, z), sx = 1, sy = n[0], sz = n[0] * n[1];
    const a = val[i] + (val[i + sx] - val[i]) * u, b = val[i + sy] + (val[i + sy + sx] - val[i + sy]) * u;
    const c = val[i + sz] + (val[i + sz + sx] - val[i + sz]) * u, d = val[i + sz + sy] + (val[i + sz + sy + sx] - val[i + sz + sy]) * u;
    const e = a + (b - a) * v, g = c + (d - c) * v;
    let r = e + (g - e) * w;
    // outside the grid: at least the distance to its box
    const ox = Math.max(lo[0] - p[0], p[0] - hi[0], 0), oy = Math.max(lo[1] - p[1], p[1] - hi[1], 0), oz = Math.max(lo[2] - p[2], p[2] - hi[2], 0);
    if (ox || oy || oz) r = Math.max(r, Math.hypot(ox, oy, oz) + band * 0.5);
    return r;
  };
  /** the field blurred over r metres (cloth bridges the hollows) */
  const blurred = (r) => {
    const k = Math.max(1, Math.round(r / h)), tmp = new Float32Array(N), b = new Float32Array(val);
    for (let pass = 0; pass < 2; pass++) for (const [st, len2] of [[1, n[0]], [n[0], n[1]], [n[0] * n[1], n[2]]]) {
      tmp.set(b);
      for (let i = 0; i < N; i++) {
        const c = Math.floor(i / st) % len2; let s = 0, m = 0;
        for (let q = -k; q <= k; q++) { if (c + q < 0 || c + q >= len2) continue; s += tmp[i + q * st]; m++; }
        b[i] = s / m;
      }
    }
    return { val: b };
  };
  const sampler = (arr) => (p) => {
    const gx = (p[0] - lo[0]) / h, gy = (p[1] - lo[1]) / h, gz = (p[2] - lo[2]) / h;
    const x = Math.min(n[0] - 2, Math.max(0, Math.floor(gx))), y = Math.min(n[1] - 2, Math.max(0, Math.floor(gy))), z = Math.min(n[2] - 2, Math.max(0, Math.floor(gz)));
    const u = Math.min(1, Math.max(0, gx - x)), v = Math.min(1, Math.max(0, gy - y)), w = Math.min(1, Math.max(0, gz - z)), i = I(x, y, z), sx = 1, sy = n[0], sz = n[0] * n[1];
    const a = arr[i] + (arr[i + sx] - arr[i]) * u, b = arr[i + sy] + (arr[i + sy + sx] - arr[i + sy]) * u;
    const c = arr[i + sz] + (arr[i + sz + sx] - arr[i + sz]) * u, d = arr[i + sz + sy] + (arr[i + sz + sy + sx] - arr[i + sz + sy]) * u;
    const e = a + (b - a) * v, g = c + (d - c) * v;
    return e + (g - e) * w;
  };
  // a part's field: the whole's where the part's surface is the nearest, else the distance to the part, positive. But where two
  // parts run into each other (a hanging arm pressed into the flank) a point inside both has the other's surface nearest, and
  // the part had hollows along the line they meet on. For the parts named in `solid` such a point is inside all the same when
  // a ray from it forward (+x) leaves through the part's surface an odd number of times.
  const B = 0.02, bucket = (y, z) => Math.floor(y / B) * 4096 + Math.floor(z / B);
  const rays = part.map((_, c) => { const m = new Map(); if (solid.includes(c)) for (const t of byClass[c]) { const P = [0, 1, 2].map((k) => [pos[idx[t + k] * 3], pos[idx[t + k] * 3 + 1], pos[idx[t + k] * 3 + 2]]); for (let y = Math.floor(Math.min(P[0][1], P[1][1], P[2][1]) / B); y <= Math.floor(Math.max(P[0][1], P[1][1], P[2][1]) / B); y++) for (let z = Math.floor(Math.min(P[0][2], P[1][2], P[2][2]) / B); z <= Math.floor(Math.max(P[0][2], P[1][2], P[2][2]) / B); z++) { const k = y * 4096 + z; if (!m.has(k)) m.set(k, []); m.get(k).push(P); } } return m; });
  const insidePart = (c, p) => {
    const y = p[1] + 1.3e-4, z = p[2] + 0.7e-4, list = rays[c].get(bucket(y, z)); let n = 0; // a hair off the grid's lines
    if (list) for (const [a, b, cc] of list) {
      const d = (b[1] - a[1]) * (cc[2] - a[2]) - (cc[1] - a[1]) * (b[2] - a[2]); if (Math.abs(d) < 1e-14) continue;
      const u = ((y - a[1]) * (cc[2] - a[2]) - (cc[1] - a[1]) * (z - a[2])) / d, v = ((b[1] - a[1]) * (z - a[2]) - (y - a[1]) * (b[2] - a[2])) / d;
      if (u < 0 || v < 0 || u + v > 1) continue;
      if (a[0] + u * (b[0] - a[0]) + v * (cc[0] - a[0]) > p[0]) n++;
    }
    return n % 2 === 1;
  };
  const parts = part.map((d, c) => {
    const v = new Float32Array(N), sol = solid.includes(c);
    for (let i = 0; i < N; i++) {
      const u = Math.sqrt(d[i]);
      if (u <= Math.abs(val[i]) + 0.5 * h) v[i] = val[i];
      else if (sol && val[i] < 0 && u < band * 0.8 && insidePart(c, [lo[0] + (i % n[0]) * h, lo[1] + (Math.floor(i / n[0]) % n[1]) * h, lo[2] + Math.floor(i / (n[0] * n[1])) * h])) v[i] = -u;
      else v[i] = u;
    }
    return sampler(v);
  });
  return { f, lo, hi, h, blur: (r) => sampler(blurred(r).val), parts };
}
