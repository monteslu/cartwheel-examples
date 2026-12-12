// What the riders wear, as signed distance functions round a body in the game's rest pose (body.mjs): a T-shirt or a
// long-sleeved shirt, cargo shorts or jeans, crew socks, low-top canvas shoes, a baseball cap worn backwards and the
// brows (the hair and the chin beard are hair.mjs). Each piece is {f, col(p, n), lo, hi, h, err, mat, weigh} for make-riders.mjs to mesh and skin.
//
// F is the body's field (field.mjs): F.full, F.trunk, F.head, F.arm[sz], F.leg[sz] (sz +1 / -1).
import { sub, add, mul, dot, norm, cross, len, clamp, smooth, lerp, joints, REST, HIP_Y, LEG, ANKLE_Y, SHOULDER_Y } from './body.mjs';
import { sphere, ellipsoid, capsule, roundCone, roundBox, smin, smax, noise3, trace, gradient } from './sdf.mjs';

const PI = Math.PI;
const nz = noise3(7), nz2 = noise3(23);
const N3 = (p, k, n = nz) => n(p[0] * k, p[1] * k, p[2] * k) - 0.5;
export const lin = (c) => c.map((x) => (x <= 0.04045 ? x / 12.92 : Math.pow((x + 0.055) / 1.055, 2.4)));
const mixc = (a, b, t) => [lerp(a[0], b[0], t), lerp(a[1], b[1], t), lerp(a[2], b[2], t)];
const scale = (c, k) => [c[0] * k, c[1] * k, c[2] * k];
/** how open the surface is at p (1 open, toward 0 in a crease), from the function itself */
const open = (f, p, n, d = 0.012) => clamp(f([p[0] + n[0] * d, p[1] + n[1] * d, p[2] + n[2] * d]) / d);
const shade = (f, d = 0.012, lo = 0.45) => (p, n) => lerp(lo, 1, open(f, p, n, d) ** 0.8);
/** distance from p to the line through a along unit d, and the place along it */
const along = (p, a, d) => dot(sub(p, a), d);
/** a soft groove or ridge along a line: 1 on it, 0 beyond w */
const band = (x, w) => { const t = clamp(1 - Math.abs(x) / w); return t * t * (3 - 2 * t); };

// ── the shirt ──
export function shirtOf(S, F, bottoms) {
  const long = S.top === 'long', slim = S.fit === 'slim';
  const off = slim ? 0.009 : 0.011, hemY = HIP_Y - 0.052;
  // the cloth hangs from the chest and the shoulder blades, falling in toward the waist as it goes down (a T-shirt drapes
  // over the trunk with a little ease: it neither follows every hollow nor drops straight from the chest like a box)
  // (a sturdy build is broader through the chest and the waist; at the hem the hanging hands are close beside it)
  const W = (y) => (slim ? 0.885 : S.fit === 'sturdy' ? lerp(1, 1.09, smooth(HIP_Y + 0.06, HIP_Y + 0.3, y)) : 1);
  const zlimAt = (y) => W(y) * (y < HIP_Y + 0.08 ? 0.152 : lerp(lerp(0.152, 0.14, smooth(HIP_Y + 0.08, HIP_Y + 0.2, y)), 0.155, smooth(HIP_Y + 0.22, HIP_Y + 0.42, y)));
  const FALL = 0.0042; // how far in the cloth comes for each 22 mm it hangs below what holds it up (a slope of about 0.19)
  // (it hangs from the chest and the back, not from the arm pit: what is above a point is looked up no further out than
  // the flank, or the ragged edge of the body's field where the arm joins it hung down the side as a torn strip)
  const hang1 = (p) => { const zlim = zlimAt(p[1]), zc = zlim - 0.012, az = Math.abs(p[2]), zq = az > zc ? Math.sign(p[2]) * zc : p[2], side = Math.max(0, az - zc), pit = side > 0 ? smooth(SHOULDER_Y - 0.4, SHOULDER_Y - 0.33, p[1]) * smooth(SHOULDER_Y - 0.02, SHOULDER_Y - 0.06, p[1]) : 0;
    const d0 = pit > 0 ? lerp(F.core(p), F.core([p[0], p[1], zq]) + side, pit) : F.core(p); let d = 1e9; for (let k = 1; k <= 10; k++) d = smin(d, F.core([p[0], p[1] + k * 0.022, zq]) + side + k * FALL, 0.012); return Math.min(d0, d + 1.5 * Math.max(0, Math.abs(p[2]) - zlim)); };
  // cloth does not print the muscles under it: the body's shape, evened out over a couple of centimetres
  const hang = (p) => { const e = 0.014; return 0.4 * hang1(p) + 0.15 * (hang1([p[0], p[1] + e, p[2]]) + hang1([p[0], p[1] - e, p[2]]) + hang1([p[0], p[1], p[2] + e]) + hang1([p[0], p[1], p[2] - e])); };
  const neckA = [0.004, SHOULDER_Y - 0.02, 0], neckB = [0.03, SHOULDER_Y + 0.14, 0], neckR = S.neckR ?? 0.064;
  const neck = (p) => { const q = [p[0], p[1], p[2] * 0.92]; return capsule(neckA, neckB, neckR)(q) - 0.75 * Math.max(0, p[1] - (SHOULDER_Y + 0.035)); };
  const arms = [1, -1].map((sz) => {
    const T = joints(sz), du = norm(sub(T.E, T.S)), df = norm(sub(T.G, T.E)), Lu = len(sub(T.E, T.S));
    const sl = long ? null : (S.sleeve ?? 0.17);
    const wrist = add(T.E, mul(df, S.wristAt ?? 0.165));
    // where the hanging arm lies beside the body, below the sleeve: a round about its line
    const rest = ((a, b) => (p) => Math.min(a(p), b(p)))(roundCone(add(T.S, mul(du, long ? 0.12 : sl + 0.03)), T.E, (slim ? 0.05 : 0.06) + (long ? 0.014 : 0), (slim ? 0.048 : 0.057) + (long ? 0.014 : 0)), roundCone(T.E, T.G, (slim ? 0.048 : 0.057) + (long ? 0.014 : 0), (slim ? 0.046 : 0.05) + (long ? 0.012 : 0)));
    return { sz, T, du, df, Lu, sl, wrist, rest };
  });
  const sleeve = (A, p) => {
    const t = along(p, A.T.S, A.du);
    if (!long) {
      const u = clamp(t / A.sl), d = F.arm[A.sz](p) - (off + 0.001 + 0.005 * u) - 0.0011 * band(t - A.sl + 0.009, 0.008);
      return smax(d, t - A.sl, 0.003);
    }
    const tf = along(p, A.T.E, A.df), d = F.arm[A.sz](p) - (off + 0.003 + 0.004 * smooth(0.0, 0.1, tf));
    const cuff = 0.0025 * band(tf - (S.wristAt ?? 0.165) + 0.016, 0.016);
    return smax(d - cuff, along(p, A.wrist, A.df), 0.003);
  };
  const folds = (p) => {
    // the drape: soft folds running down from the chest and the shoulder blades, fuller toward the hem where the cloth
    // hangs free; a little bunching just over the hem; drag lines from the arm pits; a slow unevenness everywhere
    const fall = smooth(SHOULDER_Y - 0.16, HIP_Y + 0.05, p[1]); // 0 under the chest, 1 toward the hem
    const ang = Math.atan2(p[2], p[0] - 0.015), dr = Math.sin(ang * 7 + 2.4 * N3([p[0], p[1] * 0.3, p[2]], 7) + 0.8 * N3(p, 4, nz2));
    const drape = Math.sign(dr) * Math.abs(dr) ** 1.6 * 0.0032 * fall;
    const waist = smooth(HIP_Y + 0.07, HIP_Y - 0.03, p[1]);
    const cr = Math.sin(p[1] * 44 + 6 * N3(p, 8) + 2.6 * Math.atan2(p[2], p[0])), a = Math.sign(cr) * Math.abs(cr) ** 0.8 * 0.0018 * waist * (0.5 + N3(p, 5, nz2) + 0.5);
    const pit = Math.exp(-(((p[1] - (SHOULDER_Y - 0.13)) / 0.1) ** 2)) * smooth(0.08, 0.16, Math.abs(p[2]));
    const b = Math.sin((p[1] * 0.75 + Math.abs(p[2]) * 0.6 - p[0] * 0.35) * 70 + 4 * N3(p, 11, nz2)) * 0.0018 * pit;
    return drape + a + b + 0.0016 * N3(p, 6) + 0.0005 * N3(p, 23, nz2);
  };
  const armFold = (A, p) => {
    const t = along(p, A.T.S, A.du), tf = along(p, A.T.E, A.df);
    if (!long) return 0.0013 * Math.sin(t * 95 + 6 * N3(p, 14)) * smooth(0.05, 0.12, t);
    const elbow = Math.exp(-((tf / 0.07) ** 2));
    return 0.003 * Math.sin((t + tf) * 85 + 6 * N3(p, 14)) * elbow + 0.0016 * Math.sin(tf * 120 + 5 * N3(p, 17, nz2)) * smooth(0.02, 0.1, tf) + 0.003 * N3(p, 16);
  };
  // the seam where a sleeve is set in: round the arm at the shoulder's point
  const seam = (A, p) => { const q = sub(p, A.T.S), t = dot(q, A.du), r = len(sub(q, mul(A.du, t))); return band(t + 0.012 - 0.25 * Math.max(0, p[1] - A.T.S[1]), 0.0035) * smooth(0.13, 0.1, r) * smooth(0.14, 0.17, Math.abs(p[2])); };
  // what the hem goes over: the shorts, and above their waistband a cone rising in from it (the cloth comes down off
  // the waist and out over the band in one sweep, no ledge where the band's top edge is)
  // (and the cloth spans the hollow down the middle of the seat and the front instead of following it in)
  const over0 = (p) => { let d = bottoms.f(p); for (let k = 1; k <= 12; k++) d = smin(d, bottoms.f([p[0], p[1] - k * 0.004, p[2]]) + k * 0.0022, 0.006); return d; };
  const over = (p) => { const d = over0(p), mid = smooth(0.06, 0.02, Math.abs(p[2])); if (mid <= 0) return d; const span = Math.min(over0([p[0], p[1], p[2] + 0.04]), over0([p[0], p[1], p[2] - 0.04])) + 0.004; return Math.min(d, lerp(d, span, mid)); };
  let DENT = true;
  const body = (p) => {
    let d = hang(p) - off;
    // over the waistband, not into it
    if (p[1] < HIP_Y + 0.16) d = smin(d, over(p) - 0.0065 + 0.25 * Math.max(0, p[1] - (HIP_Y - 0.02)), 0.026);
    d += folds(p) * smooth(HIP_Y - 0.06, HIP_Y + 0.06, p[1]);
    // the hanging arms rest against the cloth: it gives way to them instead of passing through
    // (a shallow, soft dent: a deep one was a dark ragged crease down the flank when the arms were on the bars)
    if (DENT) for (const A of arms) if (p[2] * A.sz > 0.08) d = Math.min(smax(d, -A.rest(p), 0.03), d + 0.008);
    // but never down to what it covers: a thin layer stays over the body and the waistband under the arm
    d = Math.min(d, hang(p) - 0.0045);
    if (p[1] < HIP_Y + 0.16) d = Math.min(d, over(p) - 0.004);
    d = smax(d, hemY - p[1], 0.005);
    // the hem: a turned edge, a stitch line above it
    d -= 0.0012 * band(p[1] - hemY - 0.008, 0.008);
    return d;
  };
  const SPLIT = 0.09; // how far down the upper arm a long sleeve's own piece starts
  const fSleeves = (p) => { let d = 0.5; for (const A of arms) if (p[2] * A.sz > 0.06) d = Math.min(d, smax(sleeve(A, p) - 0.0016 + armFold(A, p), SPLIT - along(p, A.T.S, A.du), 0.003)); return smax(d, -(F.trunk(p) + 0.004), 0.002); }; // (none of it inside the body: the arm's field is the body's where the two touch)
  const f = (p) => {
    let d = body(p);
    for (const A of arms) if (p[2] * A.sz > 0.06) {
      // joined to the body round the arm hole only: further down a sleeve is its own cloth, a gap from the body's
      // (a long sleeve is on the body only as far as the arm pit: the rest of it is a piece of its own, below, so no triangle joins
      // the cloth on the arm to the cloth on the flank it hangs against, to be pulled out into a tear when the arm goes to the bars)
      const t = along(p, A.T.S, A.du);
      const sl = sleeve(A, p) + armFold(A, p);
      d = smin(d, long ? smax(sl, t - SPLIT - 0.014, 0.003) : sl, 0.014 * smooth(0.13, 0.07, t));
      d += 0.0011 * seam(A, p);
    }
    const nk = neck(p);
    // the neck opening, and its ribbed band standing a little proud
    d -= 0.003 * band(nk - 0.008, 0.012) * smooth(SHOULDER_Y - 0.06, SHOULDER_Y - 0.01, p[1]);
    d = smax(d, -nk, 0.003);
    return smax(d, p[1] - (SHOULDER_Y + 0.105), 0.006);
  };
  // the shading in the folds is the cloth's own, not the dent's: the arm is not there when the rider rides
  const sh = shade((p) => { const was = DENT; DENT = false; const d = f(p); DENT = was; return d; }, 0.014, 0.5);
  const col = (p, n) => {
    let k = sh(p, n) * (0.94 + 0.12 * (N3(p, 30) + 0.5));
    const nk = neck(p);
    if (nk < 0.02 && p[1] > SHOULDER_Y - 0.04) k *= 0.93 + 0.07 * Math.cos(Math.atan2(p[2], p[0] - 0.01) * 60); // the rib
    if (Math.abs(p[1] - hemY - 0.017) < 0.0015) k *= 0.82;
    for (const A of arms) if (p[2] * A.sz > 0.06) {
      if (seam(A, p) > 0.5) k *= 0.86;
      if (!long && Math.abs(along(p, A.T.S, A.du) - A.sl + 0.017) < 0.0014 && F.arm[A.sz](p) < 0.03) k *= 0.82;
    }
    return [k, k, k];
  };
  /** is a point of the shirt's surface on a sleeve (its arm's side) rather than on the body */
  const onSleeve = (p) => { for (const A of arms) if (p[2] * A.sz > 0.06 && sleeve(A, p) < body(p) - 0.001) return true; return false; };
  const shS = shade(fSleeves, 0.014, 0.5);
  const extra = long ? [{ name: 'sleeves', f: fSleeves, col: (p, n) => { const k = shS(p, n) * (0.94 + 0.12 * (N3(p, 30) + 0.5)); return [k, k, k]; }, mat: 'shirt', lo: [-0.26, HIP_Y - 0.1, -0.36], hi: [0.3, SHOULDER_Y + 0.05, 0.36], h: 0.005, err: 0.0022, weigh: 'body' }] : [];
  return { extra, onSleeve, name: 'shirt', f, col, mat: 'shirt', lo: [-0.26, hemY - 0.02, -0.36], hi: [0.3, SHOULDER_Y + 0.11, 0.36], h: 0.004, err: 0.0013, weigh: 'body', hemY };
}

// ── shorts and jeans ──
export function bottomsOf(S, F) {
  const jeans = S.bottom === 'jeans', slim = S.fit === 'slim';
  const base = lin(S.bottomCol), waistY = HIP_Y + 0.045;
  const hemY = jeans ? ANKLE_Y + 0.004 : HIP_Y - LEG + 0.012;
  const R = jeans ? { hip: 0.102, knee: 0.079, ankle: 0.066 } : slim ? { hip: 0.09, knee: 0.08 } : { hip: 0.104, knee: 0.097 };
  const legs = [1, -1].map((sz) => {
    const T = joints(sz), top = [0, HIP_Y - 0.03, T.H[2]], knee = [0.006, HIP_Y - LEG, T.K[2]];
    const tube = jeans ? ((a, b) => (p) => Math.min(a(p), b(p)))(roundCone(top, knee, R.hip, R.knee), roundCone(knee, [0, ANKLE_Y + 0.02, T.A[2]], R.knee, R.ankle))
      : roundCone(top, [0.004, hemY, T.K[2] + 0.003 * sz], R.hip, R.knee);
    return { sz, T, tube, fist: roundCone(T.E, add(T.G, [0, -0.03, 0]), 0.046, 0.05) };
  });
  const pocketAt = (sz) => {
    const y = HIP_Y - 0.26, r = lerp(R.hip, R.knee, 0.26 / (LEG - 0.02)), z = sz * (0.1 + r);
    return { y, z, box: roundBox([0, y, z + sz * 0.002], [0.045, 0.062, 0.012], 0.007), flap: roundBox([0, y + 0.062, z + sz * 0.007], [0.048, 0.017, 0.011], 0.005),
      button: sphere([0, y + 0.052, z + sz * 0.019], 0.006) };
  };
  const pockets = jeans ? [] : [pocketAt(1), pocketAt(-1)];
  const folds = (p, sz) => {
    const t = (HIP_Y - p[1]) / LEG, a = Math.atan2(p[2] - sz * 0.108, p[0]);
    if (!jeans) return 0.0035 * Math.sin(a * 4 + 3 + 5 * N3(p, 8)) * smooth(0.1, 0.5, t) + 0.0028 * Math.sin(p[1] * 60 + 4 * N3(p, 10) + a) * smooth(0.4, 0.0, t) + 0.005 * N3(p, 9, nz2);
    const stack = smooth(ANKLE_Y + 0.17, ANKLE_Y + 0.03, p[1]), knee = Math.exp(-(((p[1] - (HIP_Y - LEG)) / 0.07) ** 2)) * smooth(0.02, -0.03, p[0]);
    return 0.0034 * Math.sin(p[1] * 95 + 5 * N3(p, 12) + a * 1.5) * stack + 0.003 * Math.sin((p[1] + p[0] * 0.4) * 110 + 5 * N3(p, 14, nz2)) * knee
      + 0.0022 * Math.sin((p[1] - Math.abs(p[0]) * 0.5) * 70 + 4 * N3(p, 9)) * smooth(0.35, 0.02, t) + 0.004 * N3(p, 8, nz2);
  };
  const f = (p) => {
    const sz = p[2] >= 0 ? 1 : -1, L = legs[sz > 0 ? 0 : 1];
    // the legs' tubes are drawn in over the hips to the waistband (a band round the waist, not a shelf standing out from it)
    const nip = 0.35 * Math.max(0, p[1] - (HIP_Y - 0.06));
    let d = Math.min(L.tube(p) + nip, F.leg[sz](p) - 0.009);
    const o = legs[sz > 0 ? 1 : 0];
    d = smin(d, o.tube(p) + nip, 0.012);
    d = smin(d, smax(F.trunk(p) - 0.014, p[1] - waistY, 0.004), 0.03);
    d += folds(p, sz);
    // seams: down the outside of each leg, and the hem's stitch line
    const side = band(p[0] - 0.002, 0.005) * (p[2] * sz > 0.1 ? 1 : 0);
    d += (jeans ? -0.0014 : 0.0008) * side;
    d -= 0.0012 * band(p[1] - hemY - 0.012, 0.011);
    for (const k of pockets) if (p[2] * k.z > 0) { d = smin(d, k.box(p) + 0.0012 * band(p[0], 0.004), 0.004); d = smin(d, k.flap(p), 0.003); d = Math.min(d, k.button(p)); }
    d = smax(d, -L.fist(p), 0.008); // a wrist or a fist against the hip dents the cloth
    d = smax(d, hemY - p[1], 0.004);
    return smax(d, p[1] - waistY, 0.004);
  };
  const sh = shade(f, 0.014, 0.5);
  const thread = jeans ? lin([0.5, 0.36, 0.16]) : scale(base, 0.72);
  const col = (p, n) => {
    const sz = p[2] >= 0 ? 1 : -1;
    let c = scale(base, sh(p, n) * (0.9 + 0.22 * (N3(p, 40) + 0.5)));
    if (jeans) {
      // wear: the thigh fronts and the knees a little lighter, the seams' edges rubbed
      const wear = 0.2 * smooth(0.0, 0.07, p[0]) * Math.exp(-(((p[1] - (HIP_Y - 0.3)) / 0.2) ** 2)) + 0.25 * Math.exp(-(((p[1] - (HIP_Y - LEG)) / 0.05) ** 2)) * smooth(0.02, 0.07, p[0]);
      c = mixc(c, lin([0.2, 0.36, 0.62]), wear * (0.6 + 0.8 * (N3(p, 55, nz2) + 0.5)));
      const s = Math.abs(p[0] - 0.002);
      if (p[2] * sz > 0.1 && s < 0.0065) c = s > 0.0038 && s < 0.0054 ? mixc(c, thread, 0.4) : mixc(c, lin([0.16, 0.3, 0.55]), 0.3);
      if (Math.abs(p[1] - hemY - 0.014) < 0.0013) c = mixc(c, thread, 0.45);
    } else {
      if (Math.abs(p[1] - hemY - 0.022) < 0.0015) c = scale(c, 0.8);
      for (const k of pockets) if (p[2] * k.z > 0) { if (k.button(p) < 0.0015) c = lin([0.2, 0.18, 0.14]); else if (Math.abs(k.box(p)) < 0.003 && Math.abs(Math.abs(p[0]) - 0.04) < 0.0015) c = scale(c, 0.82); }
    }
    return c;
  };
  return { name: 'bottoms', f, col, mat: 'bottoms', lo: [-0.2, hemY - 0.02, -0.27], hi: [0.22, waistY + 0.02, 0.27], h: 0.005, err: 0.0013, weigh: 'body' };
}

// ── socks ──
export function socksOf(S, F) {
  const topY = HIP_Y - LEG - LEG * 0.7, c0 = lin([0.9, 0.9, 0.87]);
  const f = (p) => {
    const sz = p[2] >= 0 ? 1 : -1, a = Math.atan2(p[2] - sz * 0.12, p[0]);
    const rib = 0.0007 * Math.cos(a * 34) * smooth(topY - 0.05, topY - 0.03, p[1]);
    let d = F.leg[sz](p) - 0.0045 - rib + 0.0012 * Math.sin(p[1] * 150 + 3 * N3(p, 20)) * smooth(topY - 0.04, topY - 0.09, p[1]);
    d += 0.6 * Math.max(0, ANKLE_Y + 0.012 - p[1]);
    d = smax(d, p[1] - topY, 0.003);
    return smax(d, ANKLE_Y - 0.03 - p[1], 0.003);
  };
  const sh = shade(f, 0.008, 0.6);
  return { name: 'socks', f, col: (p, n) => scale(c0, sh(p, n)), mat: 'gear', lo: [-0.1, ANKLE_Y - 0.05, -0.2], hi: [0.1, topY + 0.01, 0.2], h: 0.0035, err: 0.0009, weigh: 'body' };
}

// ── shoes: a low-top canvas sneaker in each foot's frame (heel at -x, toe at +x, the ankle hinge at the origin) ──
export function shoeOf(S, sz) {
  const kx = S.shoeScale?.[0] ?? 1, kz = S.shoeScale?.[1] ?? 1;
  const O = [0, ANKLE_Y, 0.12 * sz];
  const upperC = lin(S.shoeCol), wornC = lin(S.shoeWorn), soleC = lin([0.86, 0.85, 0.8]), treadC = lin([0.12, 0.11, 0.11]), laceC = lin([0.18, 0.18, 0.19]);
  const BOT = -0.094, MID = -0.066;
  // the outline from above: the heel, the ball, the toe (a little toward the big toe)
  const o2 = (x, z) => {
    const seg = (ax, az, ar, bx, bz, br) => { const vx = bx - ax, vz = bz - az, t = clamp(((x - ax) * vx + (z - az) * vz) / (vx * vx + vz * vz)); return Math.hypot(x - ax - vx * t, z - az - vz * t) - lerp(ar, br, t); };
    return Math.min(seg(-0.02, 0, 0.038, 0.118, 0.004, 0.048), seg(0.118, 0.004, 0.048, 0.176, -0.006, 0.037));
  };
  const topY = (x) => (x < 0.012 ? 0.002 - 0.016 * smooth(-0.02, -0.06, x) : lerp(0.002, -0.05, smooth(0.012, 0.2, x) ** 0.85));
  const local = (p) => [(p[0] - O[0]) / kx, p[1] - O[1], ((p[2] - O[2]) * sz) / kz]; // z toward the outside of the foot
  const throatY = (x) => topY(x) + 0.003;
  const lacePts = [0.034, 0.05, 0.066, 0.082, 0.098];
  const laces = (q) => {
    let d = 1e9;
    for (let i = 0; i < lacePts.length; i++) {
      const x = lacePts[i], w = 0.021 - 0.003 * (i / 4), y = throatY(x) + 0.0035;
      d = Math.min(d, capsule([x, y, -w], [x, y + 0.002, w], 0.0024)(q)); // a bar across
      if (i + 1 < lacePts.length) { const x1 = lacePts[i + 1], y1 = throatY(x1) + 0.0045; d = Math.min(d, capsule([x, y, -w], [x1, y1, w - 0.003], 0.0021)(q), capsule([x, y, w], [x1, y1, -w + 0.003], 0.0021)(q)); }
    }
    // the bow
    const bx = 0.03, by = throatY(0.03) + 0.007;
    for (const s of [1, -1]) {
      d = Math.min(d, capsule([bx, by, 0], [bx + 0.006, by + 0.004, s * 0.02], 0.0024)(q), capsule([bx + 0.006, by + 0.004, s * 0.02], [bx + 0.014, by - 0.002, s * 0.006], 0.0024)(q), capsule([bx + 0.002, by, 0], [bx + 0.03, by - 0.012, s * 0.03], 0.002)(q));
    }
    return Math.min(d, sphere([bx + 0.003, by, 0], 0.005)(q));
  };
  const tongue = (q) => {
    const t = clamp((q[0] - 0.006) / 0.1), yc = lerp(0.017, throatY(0.106) - 0.005, t) - 0.004 * Math.sin(t * PI);
    return smax(smax(Math.abs(q[1] - yc) - 0.0038, Math.abs(q[2]) - 0.0205, 0.003), Math.max(0.004 - q[0], q[0] - 0.108), 0.003);
  };
  const hole = (q) => smax(o2(q[0], q[2]) + 0.0105, q[0] - 0.03, 0.012);
  const upper = (q) => {
    const o = o2(q[0], q[2]) + 0.002 + 0.14 * Math.max(0, q[1] - MID) * smooth(0.02, 0.12, q[0]);
    let d = smax(o, q[1] - topY(q[0]), 0.016);
    d = smax(d, MID - 0.004 - q[1], 0.002);
    // the padded collar, the ankle's opening, the throat under the laces
    const col = Math.hypot(hole(q) + 0.004, q[1] - (topY(q[0]) - 0.003)) - 0.0062;
    d = smin(d, smax(col, q[0] - 0.034, 0.004), 0.004);
    d = smax(d, -smax(hole(q), -(q[1] + 0.05), 0.004), 0.004);
    // seams: the toe cap's, the eyestays' along the laces
    d += 0.0009 * band(q[0] - 0.128 + 0.55 * q[2] * q[2] * 30 * 0.02, 0.003);
    d -= 0.0012 * band(Math.abs(q[2]) - 0.0235, 0.006) * smooth(0.02, 0.035, q[0]) * smooth(0.115, 0.1, q[0]);
    // the heel tab
    return smin(d, roundBox([-0.058, -0.028, 0], [0.003, 0.024, 0.008], 0.0025)(q), 0.003);
  };
  const sole = (q) => {
    const o = o2(q[0], q[2]) - 0.0045 + 0.03 * Math.max(0, q[1] - (BOT + 0.012));
    let d = smax(o, Math.abs(q[1] - (BOT + MID + 0.004) / 2) - (MID + 0.004 - BOT) / 2, 0.004);
    d += 0.0007 * band(q[1] - (MID - 0.004), 0.0022); // the foxing line
    if (q[1] < BOT + 0.004) d += 0.0014 * (0.5 + 0.5 * Math.sin(q[0] * 260)) * (0.5 + 0.5 * Math.sin(q[2] * 260)); // the tread
    return d;
  };
  const f = (p) => { const q = local(p); return Math.min(Math.min(upper(q), sole(q)), Math.min(laces(q), tongue(q))) * Math.min(kx, kz); };
  const sh = shade(f, 0.006, 0.55);
  const col = (p, n) => {
    const q = local(p), k = sh(p, n);
    const du = upper(q), ds = sole(q), dl = laces(q), dt = tongue(q), m = Math.min(du, ds, dl, dt);
    if (m === dl) return scale(laceC, k * 1.1);
    if (m === ds) return scale(q[1] < BOT + 0.008 ? treadC : Math.abs(q[1] - (MID - 0.004)) < 0.0016 ? mixc(soleC, treadC, 0.6) : soleC, k);
    let c = upperC;
    if (m !== dt) c = mixc(c, wornC, smooth(0.118, 0.14, q[0] + 0.55 * q[2] * q[2] * 0.6) * 0.9 + 0.25 * (N3(p, 60) + 0.5) * smooth(-0.07, -0.085, q[1]));
    const ey = Math.abs(Math.abs(q[2]) - 0.0215);
    if (m === du) for (const x of lacePts) if (Math.hypot(q[0] - x, ey) < 0.0036 && q[1] > topY(q[0]) - 0.012) c = lin([0.55, 0.55, 0.56]); // the eyelets
    return scale(c, k * (0.92 + 0.16 * (N3(p, 90, nz2) + 0.5)));
  };
  return { name: 'shoe' + (sz > 0 ? 'L' : 'R'), f, col, mat: 'gear', lo: [O[0] - 0.075 * kx, O[1] + BOT - 0.004, O[2] - 0.064 * kz], hi: [O[0] + 0.225 * kx, O[1] + 0.03, O[2] + 0.064 * kz], h: 0.0022, err: 0.0011,
    weigh: sz > 0 ? 'footL' : 'footR' };
}

// ── the head's frame for hair and the cap: directions from the skull's middle ──
export function skullOf(marks) {
  const lo = marks.skull.lo, hi = marks.skull.hi;
  const C = [(lo[0] + hi[0]) / 2 + 0.002, hi[1] - 0.1, 0];
  return { C, top: hi[1], back: lo[0], front: hi[0], half: hi[2] };
}
/** the hairline: the height below which no hair grows, by the angle round the head (0 the face, PI the back) */
export function hairline(K, S) {
  const { C } = K, H = S.hairline ?? {};
  const brow = C[1] + (H.front ?? 0.052), temple = C[1] + (H.temple ?? 0.046), ear = C[1] + (H.ear ?? 0.012), nape = C[1] - (H.nape ?? 0.085);
  return (p) => {
    const a = Math.abs(Math.atan2(p[2], p[0] - C[0]));
    let y = lerp(brow, temple, smooth(0.25, 0.75, a));
    y = lerp(y, ear, smooth(0.95, 1.35, a));
    y = lerp(y, nape, smooth(1.75, 2.35, a));
    // the temples' corners go back a little; a sideburn comes down in front of the ear
    y += (H.recede ?? 0.012) * Math.exp(-(((a - 0.82) / 0.16) ** 2));
    y -= (H.burn ?? 0.03) * Math.exp(-(((a - 1.22) / 0.13) ** 2));
    return y;
  };
}

// ── the brows: short hair lying on the brow, soft arches a little raised, thinner for the young ──
export function browsOf(S, F, eyeY) {
  const base = lin([0.25, 0.19, 0.165]), k = S.face === 'man' ? 1 : S.face === 'teen' ? 0.86 : 0.76;
  const f = (p) => {
    const z = Math.abs(p[2]), t = clamp((z - 0.009) / 0.05);
    const raise = S.face === 'teen' ? 0.002 * Math.sign(p[2]) : S.face === 'boy' ? 0.0015 : 0;
    const yc = eyeY + 0.021 + raise + 0.005 * Math.sin(t * PI) + 0.0015 * t;
    const half = lerp(0.0048, 0.0012, t ** 1.5) * k;
    const d2 = Math.max(Math.abs(p[1] - yc) - half, 0.009 - z, z - 0.059);
    return smax(smax(F.head(p) - 0.0017 - 0.0004 * Math.sin(z * 900 + p[1] * 400), d2, 0.0012), 0.06 - p[0], 0.002);
  };
  return { name: 'browhair', f, col: () => base, mat: 'hair', lo: [0.06, eyeY + 0.012, -0.066], hi: [0.135, eyeY + 0.045, 0.066], h: 0.001, err: 0.00025, weigh: 'head' };
}

// ── the cap: six panels, a button, the bill over the nape, the strap and its opening over the forehead ──
export function capOf(S, F, K, hair) {
  const { C } = K, base = lin([0.055, 0.055, 0.06]), under = lin([0.03, 0.03, 0.035]);
  const E = ellipsoid(add(C, [-0.004, 0.018, 0]), [0.113, 0.103, 0.101]);
  // the rim: higher on the forehead, down over the back of the head
  const rimY = (p) => C[1] + 0.044 + 0.26 * (p[0] - C[0]);
  const outer = (p) => smin(E(p), F.head(p) - (0.0072 + 0.0053 * smooth(0.0, 0.035, p[1] - rimY(p))), 0.012);
  const T = 0.0065;
  const top = add(C, [-0.004, 0.121, 0]);
  const panel = (p) => { const a = Math.atan2(p[2], p[0] - top[0]); const s = Math.abs(((a / (PI / 3)) % 1 + 1.5) % 1 - 0.5) * (PI / 3) * Math.hypot(p[0] - top[0], p[2]); return s; }; // distance to the nearest seam
  const opening = (p) => { // the arch over the strap, on the forehead side
    const z = p[2] / 0.04, y = (p[1] - rimY(p) - 0.012) / 0.034;
    return p[0] > C[0] ? Math.hypot(z, Math.max(0, y)) - 1 + Math.max(0, -y) * 0 : 1;
  };
  const crown = (p) => {
    let o = outer(p);
    o += 0.0011 * band(panel(p), 0.0035) * smooth(0.012, 0.03, Math.hypot(p[0] - top[0], p[2]));
    let d = smax(o, -(o + T), 0.001);
    d = smax(d, rimY(p) - p[1], 0.002);
    const op = opening(p) * 0.03;
    d = smax(d, -smax(op, -(p[1] - rimY(p) - 0.013), 0.002), 0.002);
    return d;
  };
  // the strap across the opening's foot
  const strap = (p) => { const o = outer(p) + 0.0006; return smax(smax(smax(o, -(o + 0.0022), 0.0006), Math.abs(p[1] - rimY(p) - 0.0075) - 0.0075, 0.0015), Math.max(C[0] + 0.03 - p[0], Math.abs(p[2]) - 0.048), 0.002); };
  const button = (p) => ellipsoid(add(top, [0, -0.0005, 0]), [0.0095, 0.0055, 0.0095])(p);
  // the bill: a thin curved plate from the rim at the back, out over the nape
  const bill = (p) => {
    const x = C[0] - 0.088 - p[0], z = p[2];                    // x: out from the root
    const ys = rimY([C[0] - 0.1, 0, 0]) + 0.004 - 0.16 * x - 1.6 * z * z;
    const outline = Math.max(Math.hypot(Math.max(0, x - 0.045) / 0.075, z / (0.086 - 0.1 * Math.max(0, 0.02 - x))) - 1, -x - 0.012) * 0.07;
    return smax(Math.abs(p[1] - ys) - 0.0022, outline, 0.003);
  };
  const f = (p) => Math.min(smin(crown(p), bill(p), 0.003), Math.min(strap(p), button(p)));
  const solid = (p) => Math.min(smax(outer(p), rimY(p) - p[1], 0.002), bill(p), button(p));
  const sh = shade(solid, 0.01, 0.45);
  const col = (p, n) => {
    const k = sh(p, n) * (0.9 + 0.2 * (N3(p, 50) + 0.5));
    const inside = outer(p) < -T * 0.6 || (bill(p) < 0.002 && n[1] < -0.3);
    let c = inside ? under : base;
    if (panel(p) < 0.0022 && outer(p) > -0.002) c = scale(c, 0.6);
    // the bill's rows of stitching
    const x = C[0] - 0.088 - p[0];
    if (bill(p) < 0.001 && n[1] > 0.3 && Math.abs(((Math.hypot(Math.max(0, x - 0.045) / 0.075, p[2] / 0.086) * 5) % 1) - 0.5) < 0.06) c = scale(c, 0.7);
    return scale(c, k);
  };
  return { name: 'cap', f, col, mat: 'gear', lo: [K.back - 0.15, C[1] - 0.03, -0.14], hi: [K.front + 0.04, K.top + 0.05, 0.14], h: 0.003, err: 0.0011, weigh: 'cap', inner: (p) => outer(p) + T + 0.0012, rimY };
}
