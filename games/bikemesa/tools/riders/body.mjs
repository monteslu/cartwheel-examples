// The riders' bodies: the CC0 base figure (base.mjs) moved from its T pose into the game's rest pose (standing, the
// arms hanging, the hands closed round a bar that runs across), sized per rider, with its weights on the game's bones.
//
// The game's frame: x forward (the face looks along +x), y up, z across (the limbs the game calls left at +z). Its rest
// pose is the pick screen's standing figure (main.c person_preview_pose): the hips at HIP, the shoulders at SHOULDER, the
// arms and legs in the planes z = +-0.2 / 0.22 and +-0.1 / 0.12 that models.c and bike.c give them.
import { readBase } from './base.mjs';

export const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
export const add = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
export const mul = (a, s) => [a[0] * s, a[1] * s, a[2] * s];
export const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
export const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
export const len = (a) => Math.hypot(a[0], a[1], a[2]);
export const norm = (a) => { const l = len(a) || 1; return [a[0] / l, a[1] / l, a[2] / l]; };
export const clamp = (x, a = 0, b = 1) => (x < a ? a : x > b ? b : x);
export const smooth = (a, b, x) => { const t = clamp((x - a) / (b - a)); return t * t * (3 - 2 * t); };
export const lerp = (a, b, t) => a + (b - a) * t;

// ── the game's bones and their rest pose ──
export const BONES = ['torso', 'head', 'uarmL', 'farmL', 'uarmR', 'farmR', 'thighL', 'shinL', 'thighR', 'shinR', 'footL', 'footR', 'cap'];
export const BI = Object.fromEntries(BONES.map((n, i) => [n, i]));
export const LEG = 0.44, ARM = 0.3;
export const HIP_Y = 2 * LEG + 0.1, SHOULDER_Y = HIP_Y + 0.52, HEAD_Y = SHOULDER_Y + 0.22, ANKLE_Y = 0.1;
const UA = -1.65, FA = -1.4; // the hanging arms' angles (person_preview_pose)
/** each bone's rest: origin and the angle of its +x about z (the feet and the cap also sit at a z) */
export const REST = {
  torso: { p: [0, HIP_Y, 0], a: Math.PI / 2 }, head: { p: [0, HEAD_Y, 0], a: 0 },
  uarmL: { p: [0, SHOULDER_Y, 0], a: UA }, uarmR: { p: [0, SHOULDER_Y, 0], a: UA },
  farmL: { p: [-0.024, SHOULDER_Y - 0.299, 0], a: FA }, farmR: { p: [-0.024, SHOULDER_Y - 0.299, 0], a: FA },
  thighL: { p: [0, HIP_Y, 0], a: -Math.PI / 2 }, thighR: { p: [0, HIP_Y, 0], a: -Math.PI / 2 },
  shinL: { p: [0, HIP_Y - LEG, 0], a: -Math.PI / 2 }, shinR: { p: [0, HIP_Y - LEG, 0], a: -Math.PI / 2 },
  footL: { p: [0, ANKLE_Y, 0.12], a: 0 }, footR: { p: [0, ANKLE_Y, -0.12], a: 0 },
  cap: { p: [-0.005, HEAD_Y + 0.025, 0], a: 0 },
};
const dirOf = (a) => [Math.cos(a), Math.sin(a), 0];
// how much further out the shoulders sit for the rider being built (a broader build): the arms' plane only, the hands
// stay on the bar. The bones are the game's, in x and y; z is the mesh's own.
let ARM_OUT = 0;
/** set before building a rider: its spec's armOut (metres), 0 when it has none */
export const setBuild = (s) => { ARM_OUT = s.armOut || 0; };
/** the rest pose's joints for side sz (+1 the game's left) */
export function joints(sz) {
  const S = [0, SHOULDER_Y, (0.2 + ARM_OUT) * sz], E = add([REST.farmL.p[0], REST.farmL.p[1], 0], [0, 0, (0.21 + 0.6 * ARM_OUT) * sz]);
  const G = add(add(REST.farmL.p, mul(dirOf(FA), ARM)), [0, 0, 0.225 * sz]); // the bar's middle in the fist
  return { S, E, G, H: [0, HIP_Y, 0.1 * sz], K: [0, HIP_Y - LEG, 0.115 * sz], A: [0, ANKLE_Y, 0.12 * sz] };
}

// ── small affine maps: {m: 9 numbers row-major, t} ──
const I3 = [1, 0, 0, 0, 1, 0, 0, 0, 1];
const m3v = (m, v) => [m[0] * v[0] + m[1] * v[1] + m[2] * v[2], m[3] * v[0] + m[4] * v[1] + m[5] * v[2], m[6] * v[0] + m[7] * v[1] + m[8] * v[2]];
const m3m = (a, b) => { const o = new Array(9); for (let r = 0; r < 3; r++) for (let c = 0; c < 3; c++) o[r * 3 + c] = a[r * 3] * b[c] + a[r * 3 + 1] * b[3 + c] + a[r * 3 + 2] * b[6 + c]; return o; };
export const rotAxis = (ax, ang) => {
  const [x, y, z] = norm(ax), c = Math.cos(ang), s = Math.sin(ang), t = 1 - c;
  return [t * x * x + c, t * x * y - s * z, t * x * z + s * y, t * x * y + s * z, t * y * y + c, t * y * z - s * x, t * x * z - s * y, t * y * z + s * x, t * z * z + c];
};
/** the smallest turn taking unit a onto unit b */
export const rotTo = (a, b) => { const ax = cross(a, b), s = len(ax), c = dot(a, b); return s < 1e-9 ? I3 : rotAxis(ax, Math.atan2(s, c)); };
/** stretch along unit axis by k, across it by g */
const stretch = (ax, k, g) => { const o = new Array(9); for (let r = 0; r < 3; r++) for (let c = 0; c < 3; c++) o[r * 3 + c] = (r === c ? g : 0) + (k - g) * ax[r] * ax[c]; return o; };
const about = (m, pivot, to = pivot) => ({ m, t: sub(to, m3v(m, pivot)) });
const ap = (A, p) => add(m3v(A.m, p), A.t);
const comp = (A, B) => ({ m: m3m(A.m, B.m), t: add(m3v(A.m, B.t), A.t) });

/**
 * A rider's body in the rest pose. o: girth {arm, leg, torso, neck}, hand (size), headFn(p) (a deformation of the head
 * in the base's own place, before it is moved), gripR (the bar's radius).
 * Returns {pos, nrm, idx, w (per vertex [[bone, weight]...]), part (per vertex: the base mesh it came from), marks}
 */
export function buildBody(o = {}) {
  const base = readBase();
  const g = { arm: 1, leg: 1, torso: 1, neck: 1, hand: 1, ...o.girth };
  const X0 = 0.036; // the base's hips onto x = 0
  const G = (p) => [p[2] + X0, p[1], -p[0]];
  const J = Object.fromEntries(Object.entries(base.joints).map(([n, j]) => [n, G(j.pos)]));
  const SIDE = { r: 1, l: -1 }; // the base's right arm is at the game's +z
  const D = {}; // each base joint's map: point -> point
  // the trunk: lifted a little, the shoulders up to the game's
  const lift = { pelvis: HIP_Y - J.thigh_l[1], spine_01: 0.02, spine_02: 0.03, spine_03: SHOULDER_Y - J.upperarm_l[1] };
  // (a broader build is broader from the ribs up: the hips stay as an ordinary build's, beside the hanging hands)
  const trunk = (dy, dx = 0, up = 1) => (p) => { const gt = up ? g.torso : Math.min(1, g.torso); return [p[0] * gt + dx, p[1] + dy, p[2] * gt * ((0.2 + (up ? ARM_OUT : 0)) / Math.abs(J.upperarm_l[2]))]; };
  D.root = D.pelvis = trunk(lift.pelvis, 0, 0); D.spine_01 = trunk(lift.spine_01, 0, 0); D.spine_02 = trunk(lift.spine_02, 0.01); D.spine_03 = trunk(lift.spine_03, 0.02);
  // the head: its skull's middle onto the game's head
  const headMesh = base.meshes.find((m) => m.name.startsWith('Sphere'));
  let lo = [9, 9, 9], hi = [-9, -9, -9];
  for (let i = 0; i < headMesh.pos.length; i += 3) { const p = G([headMesh.pos[i], headMesh.pos[i + 1], headMesh.pos[i + 2]]); if (p[1] > J.Head[1] + 0.06) for (let k = 0; k < 3; k++) { lo[k] = Math.min(lo[k], p[k]); hi[k] = Math.max(hi[k], p[k]); } }
  const skullTop = hi[1], skullMid = [(lo[0] + hi[0]) / 2, 0, 0];
  const HEAD_TOP = HEAD_Y - 0.015 + 0.112; // the old head: a 0.11 ball at (0.01, -0.015) in the head's frame
  const headShift = [0.012 - skullMid[0], HEAD_TOP - skullTop, 0];
  const headFn = o.headFn || ((p) => p);
  D.Head = (p) => add(headFn(p), headShift);
  D.neck_01 = (p) => { const a = D.spine_03(p), b = add(p, headShift); const q = [lerp(a[0], b[0], 0.5), lerp(a[1], b[1], 0.5), lerp(a[2], b[2], 0.5)]; return [q[0], q[1], q[2] * g.neck]; };
  const marks = { headShift, skull: { lo: add(lo, headShift), hi: add(hi, headShift) }, eye: {}, J: {} };
  for (const [s, sz] of Object.entries(SIDE)) {
    const T = joints(sz), a = [0, 0, sz]; // the base arm's axis (T pose)
    const Js = J['upperarm_' + s], Je = J['lowerarm_' + s], Jw = J['hand_' + s];
    D['clavicle_' + s] = (p) => add(D.spine_03(p), sub(T.S, D.spine_03(Js)));
    // the upper arm: turned down about the shoulder, stretched to the game's length
    const du = norm(sub(T.E, T.S)), Ru = rotTo(a, du), Lu = len(sub(T.E, T.S)) / len(sub(Je, Js));
    const U = about(m3m(Ru, stretch(a, Lu, g.arm)), Js, T.S);
    D['upperarm_' + s] = (p) => ap(U, p);
    // the forearm: the game's bend at the elbow, and turned palm-back over its length (the palm then faces down on a bar)
    const E1 = ap(U, Je);
    const hk = ['index_01_', 'middle_01_', 'ring_01_', 'pinky_01_'].map((n) => J[n + s]);
    const knuckle = mul(hk.reduce(add), 0.25);
    // the bar in the fist: under the fingers' first joints, a finger's thickness toward the palm
    const gripR = o.gripR ?? 0.018; // models.c's grips
    const bar = add(knuckle, [0, -(0.0125 + gripR), 0.008 * sz]);
    const dfT = norm(sub(T.G, T.E));
    const Rb = rotTo(du, dfT), Rf0 = m3m(Rb, Ru);
    // which way round is palm-back: the palm's normal (down, in the T pose) must end facing -x
    const TW = [1, -1].map((sg) => sg * Math.PI / 2).sort((p, q) => m3v(m3m(Rf0, rotAxis(a, p)), [0, -1, 0])[0] - m3v(m3m(Rf0, rotAxis(a, q)), [0, -1, 0])[0])[0];
    const foreLen = len(sub(Jw, Je));
    // the wrist's place along the forearm and its bend, so the bar's middle lands on the game's hand point
    const handMap = (dw, bend) => {
      const Rw = m3m(Rf0, m3m(rotAxis(a, TW), rotAxis([1, 0, 0], bend * sz)));
      const W = add(E1, mul(dfT, dw));
      return { Rw, W, at: (p) => add(W, m3v(Rw, mul(sub(p, Jw), g.hand))) };
    };
    let best = null;
    for (let dw = 0.15; dw <= 0.27; dw += 0.0025) for (let bend = -0.6; bend <= 0.6; bend += 0.02) {
      const h = handMap(dw, bend), e = len(sub(h.at(bar), T.G));
      if (!best || e < best.e) best = { e, dw, bend, h };
    }
    const Hm = best.h, Lf = best.dw / foreLen;
    D['lowerarm_' + s] = (p) => {
      const q = sub(p, Je), t = clamp(dot(q, a) / foreLen), tw = rotAxis(a, TW * t * t * (3 - 2 * t));
      const r = m3v(stretch(a, Lf, g.arm * lerp(1, g.hand / g.arm, smooth(0.6, 1, t))), m3v(tw, q));
      return add(E1, m3v(Rf0, r));
    };
    D['hand_' + s] = (p) => Hm.at(p);
    // the fingers curl round the bar; the thumb closes under it from the other side
    const curl = (names, ax, angs, pre = null) => {
      let M = pre || { m: I3, t: [0, 0, 0] };
      names.forEach((n, i) => {
        if (!J[n]) return;
        M = comp(M, about(rotAxis(ax, angs[Math.min(i, angs.length - 1)]), J[n]));
        const Mi = M; D[n] = (p) => Hm.at(ap(Mi, p));
      });
    };
    const fx = [sz, 0, 0];
    const FC = o.fingers || { index: [0.72, 1.2, 0.55], middle: [0.76, 1.2, 0.55], ring: [0.8, 1.2, 0.55], pinky: [0.86, 1.18, 0.55] };
    for (const f of ['index', 'middle', 'ring', 'pinky']) curl([1, 2, 3, 4].map((i) => `${f}_0${i}${i === 4 ? '_leaf' : ''}_${s}`), fx, [...FC[f], 0]);
    // the thumb: swung down under the palm about the arm's axis, then closed
    const th = o.thumb || { swing: 1.45, curl: [0.12, 0.4, 0.35] };
    const pre = about(rotAxis([0, 0, 1], -th.swing), J["thumb_01_" + s]);
    curl([1, 2, 3, 4].map((i) => `thumb_0${i}${i === 4 ? '_leaf' : ''}_${s}`), [-sz, 0, 0], th.curl, pre);
    marks.J['grip' + s] = { G: T.G, W: Hm.W, err: best.e, bend: best.bend, dw: best.dw };
    // the legs
    const Jh = J['thigh_' + s], Jk = J['calf_' + s], Ja = J['foot_' + s];
    const dt = norm(sub(Jk, Jh)), Rt = rotTo(dt, norm(sub(T.K, T.H))), Lt = len(sub(T.K, T.H)) / len(sub(Jk, Jh));
    const TH = about(m3m(Rt, stretch(dt, Lt, g.leg)), Jh, T.H);
    D['thigh_' + s] = (p) => ap(TH, p);
    const ds = norm(sub(Ja, Jk)), Rs = rotTo(ds, norm(sub(T.A, T.K))), Ls = len(sub(T.A, T.K)) / len(sub(Ja, Jk));
    const SH = about(m3m(Rs, stretch(ds, Ls, g.leg)), Jk, T.K);
    D['calf_' + s] = (p) => ap(SH, p);
    const FT = about(I3, Ja, T.A);
    for (const n of ['foot_', 'ball_', 'ball_leaf_']) D[n + s] = (p) => ap(FT, p);
  }
  const GAME = (n) => {
    const m = n.match(/_(l|r)$/), S = m ? (SIDE[m[1]] > 0 ? 'L' : 'R') : '';
    if (/^(upperarm)/.test(n)) return [[BI['uarm' + S], 1]];
    if (/^(lowerarm|hand|index|middle|ring|pinky|thumb)/.test(n)) return [[BI['farm' + S], 1]];
    if (/^thigh/.test(n)) return [[BI['thigh' + S], 1]];
    if (/^calf/.test(n)) return [[BI['shin' + S], 1]];
    if (/^(foot|ball)/.test(n)) return [[BI['foot' + S], 1]];
    if (n === 'Head') return [[BI.head, 1]];
    if (n === 'neck_01') return [[BI.head, 0.5], [BI.torso, 0.5]];
    return [[BI.torso, 1]];
  };
  const out = { pos: [], nrm: [], idx: [], w: [], part: [], src: [], marks };
  base.meshes.forEach((m, mi) => {
    const v0 = out.pos.length / 3, n = m.pos.length / 3;
    for (let i = 0; i < n; i++) {
      const p = G([m.pos[i * 3], m.pos[i * 3 + 1], m.pos[i * 3 + 2]]);
      const acc = [0, 0, 0], gw = new Map();
      let sum = 0;
      for (let k = 0; k < 4; k++) sum += m.weights[i * 4 + k];
      for (let k = 0; k < 4; k++) {
        const w = m.weights[i * 4 + k] / sum; if (w <= 0) continue;
        const name = base.names[m.joints[i * 4 + k]], q = (D[name] || D.spine_03)(p);
        acc[0] += q[0] * w; acc[1] += q[1] * w; acc[2] += q[2] * w;
        for (const [b, x] of GAME(name)) gw.set(b, (gw.get(b) || 0) + x * w);
      }
      out.pos.push(...acc); out.w.push([...gw]); out.part.push(mi); out.src.push(p);
    }
    // the base's right-handed frame is kept (G is a turn), so the winding stays
    for (let i = 0; i < m.idx.length; i++) out.idx.push(v0 + m.idx[i]);
  });
  out.nrm = smoothNormals(out.pos, out.idx, out.src);
  out.names = base.meshes.map((m) => m.name);
  out.baseJ = J; out.D = D;
  return out;
}

/** smooth normals, vertices at one place (key: their place in `weldAt`) sharing one */
export function smoothNormals(pos, idx, weldAt = null) {
  const n = pos.length / 3, key = new Int32Array(n), map = new Map();
  for (let i = 0; i < n; i++) {
    const p = weldAt ? weldAt[i] : [pos[i * 3], pos[i * 3 + 1], pos[i * 3 + 2]], k = `${Math.round(p[0] * 2e4)},${Math.round(p[1] * 2e4)},${Math.round(p[2] * 2e4)}`;
    if (!map.has(k)) map.set(k, map.size); key[i] = map.get(k);
  }
  const acc = new Float64Array(map.size * 3);
  for (let t = 0; t < idx.length; t += 3) {
    const [a, b, c] = [idx[t], idx[t + 1], idx[t + 2]], P = (i) => [pos[i * 3], pos[i * 3 + 1], pos[i * 3 + 2]];
    const fn = cross(sub(P(b), P(a)), sub(P(c), P(a)));
    for (const v of [a, b, c]) { acc[key[v] * 3] += fn[0]; acc[key[v] * 3 + 1] += fn[1]; acc[key[v] * 3 + 2] += fn[2]; }
  }
  const out = new Array(n * 3);
  for (let i = 0; i < n; i++) { const v = norm([acc[key[i] * 3], acc[key[i] * 3 + 1], acc[key[i] * 3 + 2]]); out[i * 3] = v[0]; out[i * 3 + 1] = v[1]; out[i * 3 + 2] = v[2]; }
  return out;
}

// ── posing (the CPU's copy of the game's skinning, for previews and checks) ──
/** a bone's matrix from its 2D place: {p, a} (a turn about z) */
const boneM = (b) => about(rotAxis([0, 0, 1], b.a), [0, 0, 0], b.p);
const inv = (A) => { const m = [A.m[0], A.m[3], A.m[6], A.m[1], A.m[4], A.m[7], A.m[2], A.m[5], A.m[8]]; return { m, t: mul(m3v(m, A.t), -1) }; };
/** skin {pos, nrm, w} from REST to `pose` ({bone: {p, a}}; missing bones stay at rest) */
export function skin(mesh, pose) {
  const Ms = BONES.map((n) => comp(boneM(pose[n] || REST[n]), inv(boneM(REST[n]))));
  const pos = new Array(mesh.pos.length), nrm = new Array(mesh.pos.length);
  for (let i = 0; i < mesh.w.length; i++) {
    const p = [mesh.pos[i * 3], mesh.pos[i * 3 + 1], mesh.pos[i * 3 + 2]], n = [mesh.nrm[i * 3], mesh.nrm[i * 3 + 1], mesh.nrm[i * 3 + 2]];
    let q = [0, 0, 0], m = [0, 0, 0];
    for (const [b, w] of mesh.w[i]) { q = add(q, mul(ap(Ms[b], p), w)); m = add(m, mul(m3v(Ms[b].m, n), w)); }
    m = norm(m);
    for (let k = 0; k < 3; k++) { pos[i * 3 + k] = q[k]; nrm[i * 3 + k] = m[k]; }
  }
  return { ...mesh, pos, nrm };
}
/** the riding pose on the folding bike (bike.c bike_pose_get with no lean), the crank at angle c; frame at the origin */
export function ridePose(c = 0.6, fit = { hip: [-0.12, 0.84], shoulder: [0.2, 1.3], bars: [0.42, 1.0] }) {
  const two = (a, t, l1, l2, bend) => { const dx = t[0] - a[0], dy = t[1] - a[1], d = clamp(Math.hypot(dx, dy), 0.05, l1 + l2 - 0.001), ang = Math.atan2(dy, dx) + bend * Math.acos((l1 * l1 + d * d - l2 * l2) / (2 * l1 * d)); return [a[0] + l1 * Math.cos(ang), a[1] + l1 * Math.sin(ang)]; };
  const seg = (a, b) => ({ p: [a[0], a[1], 0], a: Math.atan2(b[1] - a[1], b[0] - a[0]) });
  const hip = fit.hip, sh = fit.shoulder, hand = fit.bars;
  const pl = [0.17 * Math.cos(c), 0.17 * Math.sin(c) + 0.105], pr = [-0.17 * Math.cos(c), -0.17 * Math.sin(c) + 0.105];
  const kl = two(hip, pl, LEG, LEG, 1), kr = two(hip, pr, LEG, LEG, 1), el = two(sh, hand, ARM, ARM, -1);
  const head = [sh[0] + 0.1, sh[1] + 0.17];
  return { torso: seg(hip, sh), head: { p: [head[0], head[1], 0], a: 0 }, cap: { p: [head[0] - 0.005, head[1] + 0.025, 0], a: 0 },
    uarmL: seg(sh, el), uarmR: seg(sh, el), farmL: seg(el, hand), farmR: seg(el, hand),
    thighL: seg(hip, kl), shinL: seg(kl, pl), thighR: seg(hip, kr), shinR: seg(kr, pr),
    footL: { p: [pl[0], pl[1], 0.12], a: 0 }, footR: { p: [pr[0], pr[1], -0.12], a: 0 } };
}

/**
 * The trunk's shape, per rider (s: the rider's spec; s.fit 'slim', 'regular' or 'sturdy': a solid adult build, broader and fuller through
 * the chest and the waist, still no barrel). The base figure is a comic hero's: its
 * ribcage as deep as it is wide (a barrel), its sides straight from the arm pit to the hip, its shoulders level from the
 * neck out to the arm. This makes an ordinary athletic trunk of it, on the vertices the torso moves (by their weight):
 *  - the chest and ribcage less deep, the front flattened more than the back;
 *  - each slice of the trunk narrowed to a width that tapers from the chest to the waist (the slice keeps its round:
 *    every point of it is drawn in by the same share, where the old way cut it flat at a limit);
 *  - the shoulders sloping from the neck down to the arm.
 * Heights, the bones and the limbs stay as they were.
 */
export function shapeTrunk(body, s) {
  const slim = s.fit === 'slim', sturdy = s.fit === 'sturdy', W = slim ? 0.885 : 1;
  // the half widths wanted from the waist up (a sturdy build tapers less: a fuller waist, a broader chest)
  const WIDE = sturdy ? [0.14, 0.146, 0.153, 0.157] : [0.124, 0.131, 0.142, 0.15];
  // how much shallower the chest is made, at the front and at the back
  const DEPTH = sturdy ? [0.15, 0.07] : [0.22, 0.1];
  const n = body.w.length, wOf = (i, b) => (body.w[i].find((x) => x[0] === b) || [0, 0])[1];
  // the trunk's half width at each height (1 cm slices of the skin's torso triangles)
  const y0 = HIP_Y - 0.05, NS = 64, half = new Float64Array(NS);
  for (let t = 0; t < body.idx.length; t += 3) {
    const I = [body.idx[t], body.idx[t + 1], body.idx[t + 2]];
    if (body.part[I[0]] !== 2 || (wOf(I[0], BI.torso) + wOf(I[1], BI.torso) + wOf(I[2], BI.torso)) / 3 < 0.5) continue;
    for (const i of I) { const k = Math.round((body.pos[i * 3 + 1] - y0) / 0.01); if (k >= 0 && k < NS) half[k] = Math.max(half[k], Math.abs(body.pos[i * 3 + 2])); }
  }
  for (let k = 1; k < NS; k++) if (!half[k]) half[k] = half[k - 1];
  // the half width wanted: the hips as they are, in to the waist, out over the ribs to the chest under the arm pits
  const want = (y) => {
    const h = y - HIP_Y;
    const pts = [[0.1, 9], [0.18, WIDE[0]], [0.3, WIDE[1]], [0.4, WIDE[2]], [0.46, WIDE[3]]];
    if (h <= pts[0][0] || h >= 0.5) return 9;
    for (let k = 1; k < pts.length; k++) if (h <= pts[k][0]) { const a = pts[k - 1], b = pts[k], t = (h - a[0]) / (b[0] - a[0]); return a[1] === 9 ? lerp(half[idxOf(y)], b[1] * W, smooth(0, 1, t)) : lerp(a[1], b[1], t) * W; }
    return lerp(WIDE[3] * W, half[idxOf(y)], smooth(0.46, 0.5, h));
  };
  const idxOf = (y) => Math.max(0, Math.min(NS - 1, Math.round((y - y0) / 0.01)));
  const ks = new Float64Array(NS);
  for (let k = 0; k < NS; k++) ks[k] = clamp(want(y0 + k * 0.01) / (half[k] || 1), 0.6, 1);
  // smoothed over a few centimetres, so no slice steps in from the next
  const ksm = ks.map((_, k) => { let a = 0, m = 0; for (let q = -3; q <= 3; q++) { const j = k + q; if (j < 0 || j >= NS) continue; a += ks[j]; m++; } return a / m; });
  const kz = (y) => { const f = (y - y0) / 0.01, k = Math.max(0, Math.min(NS - 2, Math.floor(f))), u = clamp(f - k); return lerp(ksm[k], ksm[k + 1], u); };
  for (let i = 0; i < n; i++) {
    const wt = wOf(i, BI.torso), wh = wOf(i, BI.head);
    let [x, y, z] = [body.pos[i * 3], body.pos[i * 3 + 1], body.pos[i * 3 + 2]];
    if (wt > 0) {
      // the depth: the ribcage and the chest, not the belly or the hips
      const chest = smooth(HIP_Y + 0.17, HIP_Y + 0.33, y) * smooth(SHOULDER_Y + 0.1, SHOULDER_Y - 0.02, y), xc = 0.03;
      const kx = x > xc ? 1 - DEPTH[0] * chest : 1 - DEPTH[1] * chest;
      x = lerp(x, xc + (x - xc) * kx, wt);
      z = lerp(z, z * kz(y), Math.min(1, wt * 1.6)); // (the flank's edge is part the arm's: drawn in all the same)
    }
    // Ease the sturdy rider's lower back into the saddle. Shape the base
    // before fitting both garments so the shirt stays over the waistband.
    if (sturdy && x < 0) {
      const seat = smooth(HIP_Y - 0.18, HIP_Y - 0.035, y) * smooth(HIP_Y + 0.19, HIP_Y + 0.035, y);
      const pelvis = wt + wOf(i, BI.thighL) + wOf(i, BI.thighR);
      x += 0.027 * seat * pelvis * smooth(0.025, 0.135, -x);
    }
    // the hero's deltoids made an ordinary shoulder's: drawn in toward the arm's line, most at the shoulder's point
    const wu = wOf(i, BI.uarmL) + wOf(i, BI.uarmR);
    if (wu > 0) {
      const sz = z > 0 ? 1 : -1, cap = wu * smooth(SHOULDER_Y - 0.17, SHOULDER_Y - 0.04, y), kd = 1 - (slim ? 0.14 : sturdy ? 0.15 : 0.18) * cap;
      x = lerp(x, -0.008 + (x + 0.008) * kd, 1); const za = sz * (0.2 + ARM_OUT); z = za + (z - za) * kd;
      if (y > SHOULDER_Y) y = SHOULDER_Y + (y - SHOULDER_Y) * (1 - 0.4 * cap);
    }
    // Soften the transition through the elbow and taper each forearm
    // from the muscle belly to the wrist, ending before the grip.
    const wf = wOf(i, BI.farmL) + wOf(i, BI.farmR);
    if (s.top !== 'long' && wf + wu > 0) {
      const sz = z > 0 ? 1 : -1, u = SHOULDER_Y - y;
      const arm = smooth(.1, .17, u) * smooth(.53, .47, u) * (wf + wu);
      const peak = (d, width) => Math.exp(-(((u - d) / width) ** 2));
      const k = 1 + arm * (.075 * peak(.205, .05) - .055 * peak(.29, .035) + .08 * peak(.37, .05));
      const mid = u < .30 ? -.08 * u : -.024 + .17 * (u - .30);
      x = mid + (x - mid) * k;
      const za = sz * (.21 + ARM_OUT * .6);
      z = za + (z - za) * k;
    }
    // The calf peaks high, just below the knee. Slim the Achilles region
    // and keep both the shoe opening and kneecap at the authored size.
    const ws = wOf(i, BI.shinL) + wOf(i, BI.shinR);
    if (s.bottom !== 'jeans' && ws > 0) {
      const t = (y - ANKLE_Y) / LEG, sz = z > 0 ? 1 : -1;
      const k = ws * smooth(.08,.22,t) * smooth(.98,.81,t);
      const muscle = Math.exp(-(((t - .68)/.18)**2));
      const tendon = Math.exp(-(((t - .29)/.2)**2));
      x *= 1 + k * ((x < 0 ? .17 : .025)*muscle - .11*tendon);
      z += k * (z - .118*sz) * (.085*muscle - .10*tendon);
    }
    // the shoulders slope: from the neck's side down to the arm's top, more the further out
    const az = Math.abs(z), fall = 0.032 * smooth(0.035, 0.24, az) * smooth(SHOULDER_Y - 0.07, SHOULDER_Y + 0.04, y) * (1 - wh);
    y -= fall;
    body.pos[i * 3] = x; body.pos[i * 3 + 1] = y; body.pos[i * 3 + 2] = z;
  }
  if (s.belly || s.age) settle(body, s);
}

/**
 * A grown man's middle years on the trunk (s.belly: metres the belly comes forward at most; s.age: 0 to 1):
 *  - a small, soft belly under the navel and over the waistband, round across the front and easing into the flanks (the
 *    sides fill out a little with it); the chest, the hips and the back as they were;
 *  - the upper back a little rounder between the shoulder blades, the chest a touch lower and less proud.
 * Only the torso's skin moves (by its weight), so the clothes made round the body follow it and the skinning is unchanged.
 */
function settle(body, s) {
  const B = s.belly || 0, A = s.age || 0, xc = 0.03;
  const wOf = (i, b) => (body.w[i].find((x) => x[0] === b) || [0, 0])[1];
  for (let i = 0; i < body.w.length; i++) {
    const wt = wOf(i, BI.torso);
    if (wt <= 0) continue;
    let [x, y, z] = [body.pos[i * 3], body.pos[i * 3 + 1], body.pos[i * 3 + 2]];
    const h = y - HIP_Y, az = Math.abs(z);
    if (B) {
      // fullest about the navel, gone by the ribs' bottom and half there at the waistband (it sits over the band)
      const up = smooth(-0.01, 0.12, h) * smooth(0.33, 0.17, h), front = smooth(xc - 0.03, xc + 0.05, x);
      const across = Math.exp(-((az / 0.1) ** 2.4));
      x += B * up * front * across * wt;
      // the flanks fill out a little with it, front of the middle more than behind
      const flank = up * smooth(0.06, 0.12, az) * smooth(-0.06, 0.04, x);
      z += Math.sign(z) * 0.22 * B * flank * wt;
    }
    if (A) {
      // the upper back rounder: the shoulder blades' height out behind, eased into the neck and the small of the back
      const back = smooth(xc - 0.02, xc - 0.09, x) * smooth(0.18, 0.34, h) * smooth(SHOULDER_Y + 0.06, SHOULDER_Y - 0.06, y) * smooth(0.16, 0.08, az);
      x -= 0.007 * A * back * wt;
      // the chest a touch lower and less proud
      const chest = smooth(xc, xc + 0.06, x) * smooth(0.26, 0.36, h) * smooth(SHOULDER_Y - 0.02, SHOULDER_Y - 0.1, y);
      x -= 0.004 * A * chest * wt; y -= 0.004 * A * chest * wt;
    }
    body.pos[i * 3] = x; body.pos[i * 3 + 1] = y; body.pos[i * 3 + 2] = z;
  }
}
