#!/usr/bin/env node
// BikeMesa's three riders, written as skinned meshes into assets/riders/<n>.rider for models.c to load.
//
//   node games/bikemesa/tools/riders/make-riders.mjs [0 1 2] [--sheet <dir>] [--check]
//
// --sheet draws contact sheets of each rider (standing, the trunk and the hem close, the head, details, riding) on the CPU
// (RIDERS_SLOT=n: the shirt in seat n's colour). --check measures that
// nothing floats: the fists closed round the bars' line, the soles at the pedals' height, the cap on the hair with no
// hair through it, the hair's shell on the scalp and every hair card rooted on the shell, no skin through the clothes standing
// or riding, and exits 1 when a rider fails. RIDERS_CONTROL=grip (the fists 5 cm off the bar), sole (the shoes 3 cm up), cap (the
// cap 2 cm up), hair (a piece of hair and a card's root off the head) or skin (the skin under the clothes' borders 12 mm out)
// must each fail. RIDERS_DEBUG=1 lists each point of skin found through the clothes.
//
// Each rider is the CC0 base figure (cc0/, Quaternius' Universal Base Characters, CC0 1.0) stood in the game's rest
// pose with its hands closed round the bars (body.mjs), sized and given a face of its own, then dressed in pieces
// sculpted as signed distance functions round that body (wear.mjs): shirt, shorts or jeans, socks, shoes, and for the
// first rider a cap. The hair and the chin beard are a solid shell with layered cards of strands over it (hair.mjs). Everything is skinned to the bones models.c already drives (the torso, the
// head, two bones an arm, two a leg, the feet, the cap), so riding, the lean and a crash move it as before. Colours are
// vertex colours over each material's own colour (the shirt's is the player's, set in models.c).
//
// File: "BMR1", u32 mesh count, then per mesh: u32 material (write.mjs MATS), u32 lod (0 close, 2 play, 1 far), u32 vertices, u32 indices,
// float32 positions (3), float32 normals (3), float32 uvs (2), u8 colours (4: sRGB r g b, material), u8 joints (4),
// u8 weights (4, summing to 255), u32 indices. The far mesh is the whole rider in one (its colours' fourth byte names
// each vertex's material, for models.c to tint). An optional HND1 trailer stores sparse open-hand overrides for the
// standing figure. Its count and each vertex index are u32, followed per vertex by float32 xyz offsets and a new normal.
import { mkdirSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { buildBody, setBuild, shapeTrunk, skin, ridePose, smoothNormals, BONES, BI, REST, joints, sub, add, mul, dot, norm, cross, len, clamp, smooth, lerp, HIP_Y, LEG, SHOULDER_Y, HEAD_Y, ANKLE_Y } from './body.mjs';
import { meshField } from './field.mjs';
import { mesh as surfaceNets, simplify } from './sdf.mjs';
import { shirtOf, bottomsOf, socksOf, shoeOf, browsOf, capOf, skullOf, hairline, lin } from './wear.mjs';
import { hairOf, beardOf } from './hair.mjs';
import { sheet } from './raster.mjs';

const HERE = dirname(fileURLToPath(import.meta.url));
const OUT = process.env.RIDERS_OUT || join(HERE, '..', '..', 'assets', 'riders');
import { writeRider, MATS } from './write.mjs';
const SKIN = [0.62, 0.416, 0.27]; // models.c's skin (sRGB), the same for all three
// the hair: black, a touch cool; this is the mesh's colour under the strand texture's shades (hair-tex.mjs), which vary it
const HAIR = [0.072, 0.072, 0.082];

// ── the riders: what tells them apart is models.c's old header, kept item by item ──
const LIP_Y = HEAD_Y - 0.0815;
export const RIDERS = [
  { // a grown man: black T-shirt, khaki cargo shorts, white crew socks, black canvas shoes, a black cap worn backwards over
    // short black hair, a short dark-brown chin beard
    // a little older than his build alone says (age: the face, the hairline and the upper back), a small belly (belly, m)
    name: 'r0', fit: 'sturdy', age: 1, belly: 0.029, armOut: 0.016, girth: { arm: 0.89, leg: 0.94, torso: 1.03, hand: 0.9, neck: 0.94 },
    top: 'tee', bottom: 'shorts', bottomCol: [0.66, 0.58, 0.4], socks: true, shoeCol: [0.05, 0.05, 0.055], shoeWorn: [0.13, 0.13, 0.135],
    hairCol: HAIR, hair: { style: 'crop', thick: { top: 0.0055, side: 0.0055, back: 0.0055 }, roots: 0, edge: 690, wide: 0.0058, over: [0.002, 0.007], sweep: 0.25, gravity: 0.2 },
    hairline: { front: 0.05, temple: 0.044, ear: 0.014, nape: 0.082, burn: 0.026, recede: 0.0095 },
    cap: true, beardCol: [0.2, 0.135, 0.095], face: 'man', shirtTint: [0.07, 0.07, 0.075] },
  { // the slim one: the player's T-shirt (red in the first seat), darker khaki cargo shorts, white socks, brown shoes,
    // black medium-length hair
    name: 'r1', fit: 'slim', girth: { arm: 0.74, leg: 0.8, torso: 0.83, hand: 0.84, neck: 0.74 }, neckR: 0.053,
    top: 'tee', bottom: 'shorts', bottomCol: [0.52, 0.45, 0.31], socks: true, shoeCol: [0.32, 0.17, 0.085], shoeWorn: [0.44, 0.26, 0.14], shoeScale: [0.93, 0.9],
    hairCol: HAIR, hair: { style: 'mop', thick: { top: 0.014, side: 0.012, back: 0.014 }, cut: { fringe: 0.03, side: -0.02, back: -0.066, tilt: 0.05 }, roots: 150, edge: 84, wide: 0.024, over: [0.006, 0.018], sweep: 0.12, fringeSweep: 0.5, gravity: 0.6, tip: 0.055, earSmooth: 1 },
    hairline: { front: 0.056, temple: 0.05, ear: 0.014, nape: 0.088, burn: 0.03 },
    face: 'boy', shirtTint: [0.85, 0.11, 0.095] },
  { // the one in jeans: a near-black long-sleeved shirt, blue jeans, black shoes, fuller and longer black hair
    name: 'r2', fit: 'regular', girth: { arm: 0.8, leg: 0.88, torso: 0.93, hand: 0.88, neck: 0.8 }, neckR: 0.056,
    top: 'long', bottom: 'jeans', bottomCol: [0.035, 0.105, 0.37], socks: false, shoeCol: [0.05, 0.05, 0.055], shoeWorn: [0.13, 0.13, 0.135],
    hairCol: HAIR, hair: { style: 'mop', thick: { top: 0.024, side: 0.021, back: 0.024 }, cut: { fringe: 0.029, side: -0.05, back: -0.096, tilt: -0.06 }, roots: 170, edge: 92, wide: 0.028, over: [0.008, 0.024], sweep: 0.14, fringeSweep: 0.65, gravity: 0.6, tip: 0.065 },
    hairline: { front: 0.056, temple: 0.05, ear: 0.014, nape: 0.092, burn: 0.03 },
    face: 'teen', shirtTint: [0.035, 0.035, 0.04] },
];

// ── the faces: the base's head, eased from its hero's scowl into three people of one family ──
const G3 = (p, c, w) => Math.exp(-(((p[0] - c[0]) / w[0]) ** 2) - ((p[1] - c[1]) / w[1]) ** 2 - ((p[2] - c[2]) / w[2]) ** 2);
function faceFn(kind, K, age = 0) {
  // landmarks on the base's head in the rest pose
  const eyeY = HEAD_Y - 0.015, mouth = [0.105, HEAD_Y - 0.082, 0], chin = [0.095, HEAD_Y - 0.125, 0], nose = [0.123, HEAD_Y - 0.055, 0];
  const young = kind === 'boy' ? 1 : kind === 'teen' ? 0.55 : 0;
  return (p0) => {
    let p = p0.slice();
    // a relaxed mouth with its corners a little up, for all three
    // a friendly face, for all three: a slight smile (the mouth's corners up and back, the cheeks lifted over them), the
    // eyes a little more open with the lower lids raised by the smile
    for (const s of [1, -1]) {
      const g = G3(p, [mouth[0] - 0.008, mouth[1], s * 0.028], [0.024, 0.016, 0.017]); // Distinct expressions. The youngest grins, the teen smiles more on one side.
      const lift = kind === 'boy' ? 0.008 : kind === 'teen' ? 0.005 + s * 0.0025 : 0.0042;
      p[1] += lift * g; p[0] -= (0.0016 + 0.001 * young) * g; p[2] += s * 0.0018 * g;
      const ch = G3(p, [0.092, eyeY - 0.042, s * 0.046], [0.026, 0.022, 0.026]); p[1] += (0.0032 - 0.001 * young) * ch; p[0] += (0.0026 + 0.0014 * young) * ch;
      const ul = G3(p, [0.097, eyeY + 0.0085, s * 0.034], [0.012, 0.0045, 0.016]); p[1] += 0.0023 * (1 - 0.45 * age) * ul;
      const ll = G3(p, [0.095, eyeY - 0.009, s * 0.034], [0.012, 0.005, 0.016]); p[1] += 0.0005 * ll;
    }
    { const g = G3(p, [mouth[0], mouth[1] - 0.004, 0], [0.02, 0.008, 0.012]); p[1] -= 0.0012 * g; } // the lower lip's middle stays: the line curves
    // Soften the sharp tip and bridge in profile. Keep the brow and mouth landmarks.
    const bridge = G3(p, [0.116, eyeY - 0.021, 0], [0.019, 0.019, 0.012]);
    const tip = G3(p, nose, [0.017, 0.014, 0.012]);
    p[0] -= 0.0025 * bridge + (0.003 + 0.002 * young) * tip;
    p[1] += (0.0014 + 0.0025 * young) * tip;
    p[2] *= 1 + 0.1 * tip;
    if (age) {
      // a few years more: the cheeks settled a little lower (the line from the nose to the mouth's corner deeper), soft
      // fullness under the eyes, the jaw's corners and under the chin a little heavier; the features themselves as they were
      for (const s of [1, -1]) {
        const ch = G3(p, [0.088, eyeY - 0.05, s * 0.048], [0.022, 0.024, 0.024]); p[1] -= 0.003 * age * ch; p[0] += 0.0008 * age * ch;
        const bag = G3(p, [0.093, eyeY - 0.017, s * 0.034], [0.01, 0.005, 0.014]); p[0] += 0.0011 * age * bag; p[1] -= 0.0006 * age * bag;
        const jw = G3(p, [0.05, eyeY - 0.1, s * 0.058], [0.03, 0.018, 0.022]); p[1] -= 0.003 * age * jw; p[2] += s * 0.002 * age * jw;
      }
      const dw = G3(p, [0.06, HEAD_Y - 0.135, 0], [0.032, 0.014, 0.04]); p[1] -= 0.0035 * age * dw; p[0] += 0.002 * age * dw;
    }
    if (young) {
      // a younger face: a lighter jaw and chin, a shorter lower face, a smaller nose, fuller cheeks, no heavy brow
      const low = smooth(eyeY - 0.02, eyeY - 0.1, p[1]) * smooth(-0.04, 0.03, p[0]);
      p[2] *= 1 - 0.1 * young * low;
      p[1] += 0.012 * young * smooth(eyeY - 0.045, eyeY - 0.13, p[1]) * smooth(-0.02, 0.05, p[0]);
      const gn = G3(p, nose, [0.022, 0.03, 0.024]);
      p[0] -= 0.006 * young * gn; p[2] *= 1 - 0.12 * young * gn;
      for (const s of [1, -1]) { const g = G3(p, [0.085, eyeY - 0.05, s * 0.045], [0.03, 0.03, 0.03]); p[0] += 0.004 * young * g; p[2] += s * 0.002 * young * g; }
      const gb = G3(p, [0.105, eyeY + 0.022, 0], [0.02, 0.014, 0.06]);
      p[0] -= 0.004 * young * gb;
      const gc = G3(p, chin, [0.03, 0.025, 0.035]);
      p[0] -= 0.005 * young * gc;
      // slimmer through the neck's sides and the jaw's corners
      for (const s of [1, -1]) { const g = G3(p, [0.02, eyeY - 0.1, s * 0.07], [0.05, 0.04, 0.03]); p[2] -= s * 0.006 * young * g; }
    }
    return p;
  };
}
/** the brows and lashes (the base's 'Face' mesh): the scowl taken out, lighter for the young */
function browFn(kind) {
  const young = kind === 'boy' ? 1 : kind === 'teen' ? 0.6 : 0, eyeY = HEAD_Y - 0.015;
  return (p0) => {
    const p = p0.slice(), isBrow = p[1] > eyeY + 0.012;
    if (!isBrow) return p;
    const az = Math.abs(p[2]), t = clamp((az - 0.01) / 0.05); // 0 at the nose, 1 at the temple
    p[1] += 0.0075 * (1 - t) + 0.0045 * Math.sin(t * Math.PI) + 0.0005 * t; // soft and a little raised: the inner ends up, an arch, no scowl
    const mid = eyeY + 0.0235 + 0.003 * Math.sin(t * Math.PI);
    p[1] = mid + 0.0035 + (p[1] - mid) * (0.42 - 0.1 * young) * (1 - 0.45 * t * t);  // lighter, tapering to the temple
    return p;
  };
}

// ── eyes: a ball each, the iris and pupil as rings of their own ──
function fitSphere(pts) {
  // least squares: |p|^2 = 2 c.p + (r^2 - |c|^2)
  const A = Array.from({ length: 4 }, () => new Float64Array(5));
  for (const p of pts) { const row = [2 * p[0], 2 * p[1], 2 * p[2], 1], b = dot(p, p); for (let i = 0; i < 4; i++) { for (let j = 0; j < 4; j++) A[i][j] += row[i] * row[j]; A[i][4] += row[i] * b; } }
  for (let i = 0; i < 4; i++) { let m = i; for (let r = i + 1; r < 4; r++) if (Math.abs(A[r][i]) > Math.abs(A[m][i])) m = r; [A[i], A[m]] = [A[m], A[i]]; for (let r = 0; r < 4; r++) if (r !== i) { const k = A[r][i] / A[i][i]; for (let c = i; c < 5; c++) A[r][c] -= k * A[i][c]; } }
  const c = [A[0][4] / A[0][0], A[1][4] / A[1][1], A[2][4] / A[2][2]];
  return { c, r: Math.sqrt(A[3][4] / A[3][3] + dot(c, c)) };
}
function eyeOf(c, r, sz, S) {
  const iris = lin([0.42, 0.24, 0.11]), irisOut = lin([0.15, 0.08, 0.04]), white = lin([0.95, 0.93, 0.9]), pupil = [0.004, 0.003, 0.003];
  const rings = [[0, pupil], [0.165, pupil], [0.175, iris], [0.3, mulc(iris, 1.25)], [0.4, irisOut], [0.43, mulc(irisOut, 0.5)], [0.445, white], [0.8, white], [1.25, mulc(white, 0.72)]];
  const gaze = norm([1, -0.066, -0.018 * sz]), e1 = norm(cross(gaze, [0, 1, 0])), e2 = cross(e1, gaze), N = 20;
  const pos = [], nrm = [], col = [], idx = [];
  rings.forEach(([a, cc], k) => { for (let i = 0; i < N; i++) { const t = (i / N) * 2 * Math.PI, d = norm(add(mul(gaze, Math.cos(a)), add(mul(e1, Math.sin(a) * Math.cos(t)), mul(e2, Math.sin(a) * Math.sin(t))))); pos.push(...add(c, mul(d, r))); nrm.push(...d); col.push(...cc); } void k; });
  for (let k = 0; k + 1 < rings.length; k++) for (let i = 0; i < N; i++) { const a = k * N + i, b = k * N + (i + 1) % N, c2 = a + N, d = b + N; idx.push(a, c2, b, b, c2, d); }
  // a catch light, up and to the same side in both eyes
  const h0 = pos.length / 3, hd = norm(add(gaze, add(mul(e2, 0.2), [0, 0, 0.16]))), hc = add(c, mul(hd, r * 1.004));
  const u = norm(cross(hd, [0, 1, 0])), v = cross(u, hd);
  pos.push(...hc); nrm.push(...hd); col.push(1, 1, 1);
  for (let i = 0; i < 8; i++) { const t = (i / 8) * 2 * Math.PI; pos.push(...add(hc, add(mul(u, 0.003 * Math.cos(t)), mul(v, 0.003 * Math.sin(t))))); nrm.push(...hd); col.push(1, 1, 1); }
  for (let i = 0; i < 8; i++) idx.push(h0, h0 + 1 + i, h0 + 1 + (i + 1) % 8);
  // wind outward
  for (let t = 0; t < idx.length; t += 3) { const P = (i) => [pos[idx[i] * 3], pos[idx[i] * 3 + 1], pos[idx[i] * 3 + 2]]; if (dot(cross(sub(P(t + 1), P(t)), sub(P(t + 2), P(t))), sub(P(t), c)) < 0) { const x = idx[t + 1]; idx[t + 1] = idx[t + 2]; idx[t + 2] = x; } }
  void S;
  return { pos, nrm, col, idx };
}
const mulc = (c, k) => c.map((x) => Math.min(1, x * k));

// ── weights for a dressed piece: from the body's own vertices nearest it ──
function bodyWeigher(body, classOf) {
  const G = 0.04, cells = new Map(), key = (x, y, z) => (x + 512) + 1024 * ((y + 512) + 1024 * (z + 512));
  const dom = body.w.map((w) => w.reduce((m, x) => (x[1] > m[1] ? x : m), [0, 0])[0]);
  for (let i = 0; i < body.w.length; i++) {
    if (body.part[i] !== 2) continue;
    const k = key(Math.floor(body.pos[i * 3] / G), Math.floor(body.pos[i * 3 + 1] / G), Math.floor(body.pos[i * 3 + 2] / G));
    if (!cells.has(k)) cells.set(k, []); cells.get(k).push(i);
  }
  void classOf;
  /** allow(bone index, p) -> may this body vertex's weights reach p */
  return (p, allow) => {
    const cx = Math.floor(p[0] / G), cy = Math.floor(p[1] / G), cz = Math.floor(p[2] / G);
    let best = [];
    for (let R = 1; R <= 4 && best.length < 5; R++) {
      best = [];
      for (let x = cx - R; x <= cx + R; x++) for (let y = cy - R; y <= cy + R; y++) for (let z = cz - R; z <= cz + R; z++) {
        const l = cells.get(key(x, y, z)); if (!l) continue;
        for (const i of l) { if (!allow(dom[i], i)) continue; const d = Math.hypot(body.pos[i * 3] - p[0], body.pos[i * 3 + 1] - p[1], body.pos[i * 3 + 2] - p[2]); if (d < R * G) best.push([d, i]); }
      }
    }
    best.sort((a, b) => a[0] - b[0]);
    best = best.slice(0, 6);
    if (!best.length) return null;
    const acc = new Map(), d0 = best[0][0];
    for (const [d, i] of best) { const k = Math.exp(-(((d - d0) / 0.012) ** 2)); for (const [b, w] of body.w[i]) acc.set(b, (acc.get(b) || 0) + w * k); }
    return [...acc];
  };
}
const top4 = (w) => { const t = w.filter((x) => x[1] > 0.004).sort((a, b) => b[1] - a[1]).slice(0, 4), s = t.reduce((q, x) => q + x[1], 0) || 1; return t.map(([b, x]) => [b, x / s]); };

/** the hair shell's texture coordinates (P.uvOf: the strands run out from the crown), its vertices split along the one
 *  seam where the turn round the crown closes */
function lockUV(m, w, P) {
  const out = { pos: [], nrm: [], col: [], uv: [], w: [], idx: [] }, map = new Map();
  for (let t = 0; t < m.idx.length; t += 3) {
    const I = [m.idx[t], m.idx[t + 1], m.idx[t + 2]], Q = I.map((i) => [m.pos[i * 3], m.pos[i * 3 + 1], m.pos[i * 3 + 2]]);
    const li = P.lockAt([(Q[0][0] + Q[1][0] + Q[2][0]) / 3, (Q[0][1] + Q[1][1] + Q[2][1]) / 3, (Q[0][2] + Q[1][2] + Q[2][2]) / 3]);
    const uv = Q.map((q) => P.uvOf(q, li));
    // the combed layer's coordinates go round the crown: a triangle over the seam takes the far side's turn
    const wrap = li < 0 && Math.max(uv[0][0], uv[1][0], uv[2][0]) - Math.min(uv[0][0], uv[1][0], uv[2][0]) > P.rep / 2;
    for (let k = 0; k < 3; k++) {
      const up = wrap && uv[k][0] < 0, key = I[k] + ':' + li + (up ? '+' : '');
      if (!map.has(key)) {
        map.set(key, out.pos.length / 3);
        out.pos.push(...Q[k]); out.nrm.push(m.nrm[I[k] * 3], m.nrm[I[k] * 3 + 1], m.nrm[I[k] * 3 + 2]); out.col.push(m.col[I[k] * 3], m.col[I[k] * 3 + 1], m.col[I[k] * 3 + 2]);
        out.uv.push(uv[k][0] + (up ? P.rep : 0), uv[k][1]); out.w.push(w[I[k]]);
      }
      out.idx.push(map.get(key));
    }
  }
  return out;
}

/** texture coordinates for a mesh with none: each triangle laid flat along the axis its face looks down, `tile` metres a
 *  repeat; vertices are split where the triangles round them disagree. Returns the mesh with its vertices re-made. */
function boxUV(m, tile = 0.25) {
  const out = { pos: [], nrm: [], col: [], uv: [], w: [], idx: [] }, map = new Map();
  for (let t = 0; t < m.idx.length; t += 3) {
    const I = [m.idx[t], m.idx[t + 1], m.idx[t + 2]], P = I.map((i) => [m.pos[i * 3], m.pos[i * 3 + 1], m.pos[i * 3 + 2]]);
    const fn = cross(sub(P[1], P[0]), sub(P[2], P[0])), ax = Math.abs(fn[1]) > Math.abs(fn[0]) && Math.abs(fn[1]) > Math.abs(fn[2]) ? 1 : Math.abs(fn[0]) > Math.abs(fn[2]) ? 0 : 2;
    for (let k = 0; k < 3; k++) {
      const key = I[k] * 3 + ax;
      if (!map.has(key)) {
        map.set(key, out.pos.length / 3);
        const p = P[k];
        out.pos.push(...p); out.nrm.push(m.nrm[I[k] * 3], m.nrm[I[k] * 3 + 1], m.nrm[I[k] * 3 + 2]); out.col.push(m.col[I[k] * 3], m.col[I[k] * 3 + 1], m.col[I[k] * 3 + 2]);
        out.uv.push((ax === 0 ? p[2] : p[0]) / tile, (ax === 1 ? p[2] : p[1]) / tile); out.w.push(m.w[I[k]]);
      }
      out.idx.push(map.get(key));
    }
  }
  return out;
}

async function build(ri, sheetDir) {
  const S = RIDERS[ri], t0 = Date.now();
  setBuild(S);
  const body = buildBody({ girth: S.girth });
  // the face and the brows, on the head's own vertices
  const K0 = skullOf(body.marks), ff = faceFn(S.face, K0, S.age || 0), bf = browFn(S.face);
  for (let i = 0; i < body.w.length; i++) {
    const wh = (body.w[i].find((x) => x[0] === BI.head) || [0, 0])[1];
    if (wh <= 0) continue;
    const p = [body.pos[i * 3], body.pos[i * 3 + 1], body.pos[i * 3 + 2]];
    let q = ff(p);
    if (body.part[i] === 0) q = bf(q);
    for (let k = 0; k < 3; k++) body.pos[i * 3 + k] = p[k] + (q[k] - p[k]) * wh;
  }
  // the fingers lie on the grip, not in it: any of a hand's skin inside the grip's round is moved out to its surface
  for (const sz of [1, -1]) {
    const G = joints(sz).G, farm = BI[sz > 0 ? 'farmL' : 'farmR'], R = 0.0185;
    for (let i = 0; i < body.w.length; i++) {
      if (!body.w[i].some((x) => x[0] === farm && x[1] > 0.5) || Math.abs(body.pos[i * 3 + 2] - G[2]) > 0.06) continue;
      const dx = body.pos[i * 3] - G[0], dy = body.pos[i * 3 + 1] - G[1], r = Math.hypot(dx, dy);
      if (r < R && r > 1e-6) { body.pos[i * 3] = G[0] + (dx / r) * R; body.pos[i * 3 + 1] = G[1] + (dy / r) * R; }
    }
  }
  // an athletic trunk of the base's hero (body.mjs shapeTrunk): a shallower ribcage, a waist, sloping shoulders
  shapeTrunk(body, S);
  body.nrm = smoothNormals(body.pos, body.idx, body.src);
  // landmarks
  let chin = [-9, 0, 0];
  for (let i = 0; i < body.w.length; i++) { const p = [body.pos[i * 3], body.pos[i * 3 + 1], body.pos[i * 3 + 2]]; if (body.part[i] === 2 && Math.abs(p[2]) < 0.01 && p[1] > HEAD_Y - 0.135 && p[1] < HEAD_Y - 0.1 && p[0] > chin[0]) chin = p; }
  body.marks.chin = chin;
  // the body's field, whole and by part
  const triClass = (t) => {
    const acc = new Float64Array(BONES.length);
    for (let k = 0; k < 3; k++) for (const [b, w] of body.w[body.idx[t * 3 + k]]) acc[b] += w;
    let m = 0; for (let b = 1; b < acc.length; b++) if (acc[b] > acc[m]) m = b;
    return m === BI.torso ? 0 : m === BI.head ? 1 : m === BI.uarmL || m === BI.farmL ? 2 : m === BI.uarmR || m === BI.farmR ? 3 : m === BI.thighL || m === BI.shinL || m === BI.footL ? 4 : 5;
  };
  const isSkin = (t) => body.part[body.idx[t * 3]] === 2;
  const fld = meshField(body.pos, body.idx, 0.006, 0.05, isSkin, triClass, 6, [0]); // (the trunk solid where the hanging arms press into it)
  const trunkAndHead = (p) => Math.min(fld.parts[0](p), fld.parts[1](p));
  const core = (p) => Math.min(fld.parts[0](p), fld.parts[4](p), fld.parts[5](p));
  const F = { full: fld.f, trunk: fld.parts[0], core, head: trunkAndHead, arm: { 1: fld.parts[2], [-1]: fld.parts[3] }, leg: { 1: fld.parts[4], [-1]: fld.parts[5] } };
  const K = skullOf(body.marks);
  // the pieces
  const bottoms = bottomsOf(S, F);
  const shirt = shirtOf(S, F, bottoms);
  const pieces = [shirt, ...shirt.extra, bottoms];
  if (S.socks) pieces.push(socksOf(S, F));
  pieces.push(shoeOf(S, 1), shoeOf(S, -1));
  const cap = S.cap ? capOf(S, F, K) : null;
  if (cap) { S.hair.capIn = (p) => (p[1] > cap.rimY(p) - 0.004 ? cap.inner(p) : -1); S.hair.capRim = cap.rimY; }
  const hair = hairOf(S, F, K);
  pieces.push(hair);
  if (S.beardCol) pieces.push(beardOf(S, F, body.marks));
  pieces.push(browsOf(S, F, HEAD_Y - 0.015));
  if (cap) pieces.push(cap);
  const only = process.env.RIDERS_ONLY ? process.env.RIDERS_ONLY.split(',') : null;
  const weigher = bodyWeigher(body);
  const side = (b) => (/L$/.test(BONES[b]) ? 1 : /R$/.test(BONES[b]) ? -1 : 0);
  const made = []; // {name, mat, pos, nrm, col, w, idx}
  for (const P of pieces) {
    if (only && !only.includes(P.name)) continue;
    const t1 = Date.now();
    const raw = surfaceNets(P.f, P.lo, P.hi, P.h, P.col);
    const m = await simplify(raw, P.err);
    let w;
    if (P.weigh === 'body') {
      w = [];
      for (let i = 0; i < m.pos.length; i += 3) {
        const p = [m.pos[i], m.pos[i + 1], m.pos[i + 2]], sz = p[2] >= 0 ? 1 : -1;
        let allow;
        if (P.name === 'shirt') {
          const arm = F.arm[sz](p) < F.trunk(p) + 0.004;
          // a sleeve past the arm pit rides the arm alone: the hanging wrist is beside the hip, whose weights would web it to the body
          const J = joints(sz), down = dot(sub(p, J.S), norm(sub(J.E, J.S))), sleeveOnly = down > 0.1 && P.onSleeve(p);
          allow = (b) => (!sleeveOnly && (b === BI.torso || b === BI.head)) || ((sleeveOnly || (arm && down < 0.1)) && side(b) === sz && (BONES[b].startsWith('uarm') || (S.top === 'long' && BONES[b].startsWith('farm'))));
        } else if (P.name === 'sleeves') allow = (b) => side(b) === sz && /^(uarm|farm)/.test(BONES[b]);
        else if (P.name === 'bottoms') allow = (b) => b === BI.torso || (side(b) === sz && /^(thigh|shin)/.test(BONES[b]));
        else allow = (b) => side(b) === sz && /^(shin|foot)/.test(BONES[b]);
        let x = weigher(p, allow) || [[P.name === 'sleeves' ? BI[sz > 0 ? 'uarmL' : 'uarmR'] : BI.torso, 1]];
        // weights of bones the piece does not ride on (a forearm's in a T-shirt sleeve, a foot's in a sock) go to their parents
        x = x.map(([b, v]) => [P.name === 'shirt' && S.top !== 'long' && BONES[b].startsWith('farm') ? BI['uarm' + BONES[b].slice(-1)] : P.name === 'bottoms' && BONES[b].startsWith('foot') ? BI['shin' + BONES[b].slice(-1)] : b === BI.head && P.name === 'shirt' && p[1] < SHOULDER_Y + 0.02 ? BI.torso : b, v]);
        // (the collar keeps the neck's share of the head: riding, the head stays up while the trunk leans, and a collar on the
        // trunk alone left the back of the neck standing out of it)
        if (P.name === 'shirt' && p[1] < HIP_Y + 0.07 && !P.onSleeve(p)) {
          // over the shorts the shirt goes exactly as they do (the same weights as a point of the shorts there): any other
          // way and the hip came through the hem when the rider sat, a ragged join. Above them it eases back to the trunk's.
          const norm1 = (l) => { const s = l.reduce((q, y) => q + y[1], 0) || 1; return l.map(([b, v]) => [b, v / s]); };
          const lower = weigher(p, (b) => b === BI.torso || (side(b) === sz && /^thigh/.test(BONES[b]))), t = smooth(HIP_Y + 0.07, HIP_Y + 0.01, p[1]);
          if (lower) x = [...norm1(x).map(([b, v]) => [b, v * (1 - t)]), ...norm1(lower).map(([b, v]) => [b, v * t])];
        }
        const acc = new Map(); for (const [b, v] of x) acc.set(b, (acc.get(b) || 0) + v);
        w.push(top4([...acc]));
      }
    } else w = Array.from({ length: m.pos.length / 3 }, () => [[BI[P.weigh], 1]]);
    if (P.name === 'hair' || P.name === 'beard') rooted(m, F.head);
    let piece = { name: P.name, mat: P.mat, ...m, w, f: P.f };
    if (P.name === 'hair') {
      piece = { ...piece, ...lockUV(m, w, P), whole: { ...m, w }, playUV: (c) => lockUV(c, c.w, P) };
    }
    if (P.cards && P.cards.idx.length) made.push({ name: P.name + 'cards', mat: 'haircard', ...P.cards, w: Array.from({ length: P.cards.pos.length / 3 }, () => [[BI.head, 1]]) });
    if (P.name === 'browhair') piece.uv = Array.from({ length: (m.pos.length / 3) * 2 }, (_, i) => (i % 2 ? 0.12 + 0.3 * clamp((m.pos[(i >> 1) * 3 + 1] + 0.6 * m.pos[(i >> 1) * 3] - (HEAD_Y + 0.05)) / 0.06) : m.pos[(i >> 1) * 3 + 2] / 0.03));
    if (P.name === 'beard') piece.uv = Array.from({ length: (m.pos.length / 3) * 2 }, (_, i) => (i % 2 ? 0.1 + 0.45 * clamp((body.marks.chin[1] + 0.03 - m.pos[(i >> 1) * 3 + 1] + 0.7 * (body.marks.chin[0] - m.pos[(i >> 1) * 3])) / 0.09) : m.pos[(i >> 1) * 3 + 2] / 0.035));
    made.push(piece);
    console.log(`  ${S.name} ${P.name}: ${raw.idx.length / 3} -> ${m.idx.length / 3} triangles (${((Date.now() - t1) / 1000).toFixed(1)} s)`);
  }
  // the skin that shows: the body less every triangle wholly inside a piece
  const solid = made.filter((x) => x.name !== 'cap' && x.f);
  const inside = new Uint8Array(body.w.length);
  for (let i = 0; i < body.w.length; i++) { const p = [body.pos[i * 3], body.pos[i * 3 + 1], body.pos[i * 3 + 2]]; if (p[1] < ANKLE_Y + 0.016) inside[i] = 1; else for (const x of solid) if (x.name !== 'hair' && x.name !== 'beard' && x.name !== 'browhair' && x.f(p) < -0.0025) { inside[i] = 1; break; } }
  // and every triangle touching the arm's skin under the shirt's body (the arm pit and the flank beside it, not under a
  // sleeve): with the arms on the bars that skin swings out from under the flank, through the cloth
  const deep = new Uint8Array(body.w.length);
  if (!only || only.includes('shirt')) for (let i = 0; i < body.w.length; i++) {
    if (body.part[i] !== 2 || !inside[i] || body.w[i].reduce((q, [b, x]) => q + (/^uarm/.test(BONES[b]) ? x : 0), 0) < 0.5) continue;
    const p = [body.pos[i * 3], body.pos[i * 3 + 1], body.pos[i * 3 + 2]];
    if (shirt.f(p) < -0.004 && !shirt.onSleeve(p)) deep[i] = 1;
    // (a broader build's arm pit folds, front and back, lie well inside the sleeve where it meets the body: riding, they
    // swing out past the shirt's flank all the same)
    else if (S.fit === 'sturdy' && shirt.f(p) < -0.008 && Math.abs(p[2]) < 0.19 && p[1] < SHOULDER_Y - 0.1) deep[i] = 1;
  }
  // (the same behind the knee: the thigh's skin a centimetre up inside the shorts' hem folds out under it when the knee bends)
  if (!only || only.includes('bottoms')) for (let i = 0; i < body.w.length; i++) {
    if (body.part[i] !== 2 || !inside[i] || body.pos[i * 3] > -0.03 || body.w[i].reduce((q, [b, x]) => q + (/^shin/.test(BONES[b]) ? x : 0), 0) < 0.2) continue;
    const p = [body.pos[i * 3], body.pos[i * 3 + 1], body.pos[i * 3 + 2]];
    if (bottoms.f(p) < -0.008) deep[i] = 1;
  }
  const skinCov = [], skinM = { pos: [], nrm: [], col: [], w: [], idx: [] }, hairM = { pos: [], nrm: [], col: [], w: [], idx: [] };
  const remap = new Int32Array(body.w.length).fill(-1);
  const line = hairline(K, S), base = lin(SKIN);
  const lip = [0.106, LIP_Y, 0];
  const skinCol = (p, n, wh) => {
    let c = [1, 1, 1];
    if (wh > 0.5) {
      // lips, a little colour in the cheeks, the shade of the eye sockets and under the nose, the shadow of the hair's roots
      const lz = Math.abs(p[2]), lm = smooth(0.031, 0.02, lz) * smooth(0.014 - 0.006 * (lz / 0.03), 0.006 - 0.004 * (lz / 0.03), Math.abs(p[1] - lip[1] + 0.001)) * smooth(0.07, 0.09, p[0]);
      c = c.map((x, k) => lerp(x, [0.92, 0.49, 0.45][k], 0.85 * lm));
      for (const s of [1, -1]) { const g = G3(p, [0.09, HEAD_Y - 0.05, s * 0.05], [0.03, 0.022, 0.026]); c = c.map((x, k) => lerp(x, [1, 0.77, 0.74][k], 0.72 * g)); }
      for (const s of [1, -1]) { const g = G3(p, [0.092, HEAD_Y - 0.012, s * 0.033], [0.014, 0.012, 0.02]); c = c.map((x) => x * (1 - 0.1 * g)); }
      // Colour the thinner skin at the ears and the bridge. Contact shadows stay in the creases.
      const ear = G3(p, [0.005, HEAD_Y - 0.043, Math.sign(p[2]) * 0.086], [0.027, 0.037, 0.019]);
      const flush = 0.6 * ear * smooth(0.067, 0.088, lz) + 0.5 * G3(p, [0.121, HEAD_Y - 0.055, 0], [0.015, 0.018, 0.018]);
      c[1] *= 1 - 0.33 * flush;
      c[2] *= 1 - 0.24 * flush;
      const gn = G3(p, [0.11, HEAD_Y - 0.068, 0], [0.012, 0.006, 0.014]); c = c.map((x) => x * (1 - 0.25 * gn));
      const hl = p[1] - line(p); if (hl > -0.02) c = c.map((x) => x * lerp(1, 0.4, smooth(-0.02, 0.008, hl) ** 1.5));
      if (S.age) {
        // the age in the skin: a faint shade under the eyes and along the fold from the nose to the mouth's corners
        for (const s of [1, -1]) {
          const u = G3(p, [0.094, HEAD_Y - 0.035, s * 0.033], [0.008, 0.0045, 0.013]); c = c.map((x) => x * (1 - 0.2 * S.age * u));
          const t = clamp((HEAD_Y - 0.052 - p[1]) / 0.03), fold = Math.exp(-(((s * p[2] - lerp(0.025, 0.036, t)) / 0.0045) ** 2)) * smooth(0, 0.15, t) * smooth(1, 0.8, t) * smooth(0.075, 0.09, p[0]);
          c = c.map((x) => x * (1 - 0.22 * S.age * fold));
        }
      }
      if (S.face === 'man') { const jaw = smooth(HEAD_Y - 0.075, HEAD_Y - 0.1, p[1]) * smooth(0.0, 0.05, p[0]) + 0.6 * G3(p, [0.11, HEAD_Y - 0.075, 0], [0.02, 0.008, 0.03]); c = c.map((x, k) => x * (1 - [0.2, 0.17, 0.12][k] * clamp(jaw))); }
    }
    const ao = clamp(F.full([p[0] + n[0] * 0.012, p[1] + n[1] * 0.012, p[2] + n[2] * 0.012]) / 0.012);
    return c.map((x) => x * lerp(0.62, 1, ao));
  };
  const eyePts = { 1: [], [-1]: [] };
  for (let i = 0; i < body.w.length; i++) if (body.part[i] === 1) eyePts[body.pos[i * 3 + 2] > 0 ? 1 : -1].push([body.pos[i * 3], body.pos[i * 3 + 1], body.pos[i * 3 + 2]]);
  const browC = lin([0.2, 0.15, 0.13]); // the lashes: a soft dark line, not ink
  for (let t = 0; t < body.idx.length; t += 3) {
    const I = [body.idx[t], body.idx[t + 1], body.idx[t + 2]], part = body.part[I[0]];
    if (part === 1) continue;                                 // the base's eyes: replaced below
    if (part === 0 && I.some((i) => body.pos[i * 3 + 1] > HEAD_Y - 0.007)) continue; // and its brows (browsOf)
    if (part === 2 && ((inside[I[0]] && inside[I[1]] && inside[I[2]]) || deep[I[0]] || deep[I[1]] || deep[I[2]])) continue;
    const dst = part === 0 ? hairM : skinM;
    for (const i of I) {
      if (remap[i] < 0) {
        remap[i] = dst.pos.length / 3;
        const p = [body.pos[i * 3], body.pos[i * 3 + 1], body.pos[i * 3 + 2]], n = [body.nrm[i * 3], body.nrm[i * 3 + 1], body.nrm[i * 3 + 2]];
        const wh = (body.w[i].find((x) => x[0] === BI.head) || [0, 0])[1];
        dst.pos.push(...p); dst.nrm.push(...n); dst.w.push(top4(body.w[i]));
        if (dst === skinM) skinCov.push(inside[i] && p[1] >= ANKLE_Y + 0.016 ? 1 : 0); // under cloth at rest (the checks)
        dst.col.push(...(part === 0 ? browC : skinCol(p, n, wh)));
      }
      dst.idx.push(remap[i]);
    }
  }
  const eyeM = { pos: [], nrm: [], col: [], w: [], idx: [] };
  for (const sz of [1, -1]) {
    const sp = fitSphere(eyePts[sz]), e = eyeOf(sp.c, sp.r, sz, S), v0 = eyeM.pos.length / 3;
    // the eyes are a mesh of their own, in their own colours (white is brighter than any tint of the skin's material can be)
    eyeM.pos.push(...e.pos); eyeM.nrm.push(...e.nrm); eyeM.col.push(...e.col);
    for (let i = 0; i < e.pos.length / 3; i++) eyeM.w.push([[BI.head, 1]]);
    eyeM.idx.push(...e.idx.map((i) => i + v0));
    body.marks.eye[sz] = sp;
  }
  made.push({ name: 'eyes', mat: 'eye', ...eyeM, uv: new Array((eyeM.pos.length / 3) * 2).fill(0) });
  made.push({ name: 'skin', mat: 'skin', ...skinM }, { name: 'brows', mat: 'hair', ...hairM, uv: Array.from({ length: (hairM.pos.length / 3) * 2 }, (_, i) => (i % 2 ? 0.2 : hairM.pos[(i >> 1) * 3 + 1] / 0.02)) });
  // A second bend of the same finger bones, with each fingertip hanging
  // a little closer to the palm than its neighbour. Reuse the topology.
  const open = buildBody({ girth: S.girth,
    fingers: { index: [.13,.23,.15], middle: [.17,.30,.18], ring: [.22,.35,.21], pinky: [.29,.41,.24] },
    thumb: { swing: .48, curl: [.08,.16,.13] } });
  shapeTrunk(open, S);
  open.nrm = smoothNormals(open.pos, open.idx, open.src);
  const hands = [];
  for (let i = 0; i < body.w.length; i++) {
    if (body.part[i] !== 2 || remap[i] < 0 ||
        !body.w[i].some(([b, w]) => (b === BI.farmL || b === BI.farmR) && w > .95)) continue;
    const offset = sub(open.pos.slice(i*3, i*3+3), body.pos.slice(i*3, i*3+3));
    if (len(offset) > .00001)
      hands.push({ index: remap[i], offset, normal: open.nrm.slice(i*3, i*3+3) });
  }
  const tris = made.reduce((s, m) => s + m.idx.length / 3, 0);
  console.log(`${S.name}: ${tris} triangles (${((Date.now() - t0) / 1000).toFixed(1)} s)`);
  return { S, made, body, K, F, cap, skinBase: base, skinCov, hands };
}

/** drops the connected pieces of a mesh that do not touch the surface f (a crumb of hair the mesher left in the air) */
function rooted(m, f) {
  const n = m.pos.length / 3, parent = Int32Array.from({ length: n }, (_, i) => i);
  const find = (i) => { while (parent[i] !== i) i = parent[i] = parent[parent[i]]; return i; };
  for (let t = 0; t < m.idx.length; t += 3) { const a = find(m.idx[t]); parent[find(m.idx[t + 1])] = a; parent[find(m.idx[t + 2])] = a; }
  const near = new Map();
  for (let i = 0; i < n; i++) { const r = find(i), d = f([m.pos[i * 3], m.pos[i * 3 + 1], m.pos[i * 3 + 2]]); if (!near.has(r) || d < near.get(r)) near.set(r, d); }
  m.idx = m.idx.filter((v, k) => near.get(find(m.idx[k - (k % 3)])) < 0.002);
}

// ── checks: nothing floats ──
function check(R) {
  const fails = [], S = R.S, C = process.env.RIDERS_CONTROL;
  const say = (ok, what) => { console.log(`  ${ok ? 'ok  ' : 'FAIL'} ${S.name} ${what}`); if (!ok) fails.push(what); };
  const skinM = R.made.find((m) => m.name === 'skin');
  for (const side of [1, -1]) {
    const hand = R.hands.filter(h => skinM.pos[h.index*3+2] * side > 0);
    const reach = Math.max(...hand.map(h => -h.offset[1]));
    say(hand.length > 50 && reach > .025 && reach < .15 &&
        hand.every(h => Math.abs(len(h.normal)-1) < .01 && len(h.offset) < .16),
        `open hand ${side}: ${hand.length} changed vertices, ${Math.round(reach*1000)} mm longer`);
  }
  for (const sz of [1, -1]) {
    // the grip through the fist (models.c: 18 mm round): skin within a finger's thickness of it on every side, none inside it
    const G = joints(sz).G.slice(); if (C === 'grip') G[1] -= 0.05;
    let inside = 0; const seen = [0, 0, 0, 0];
    for (let i = 0; i < skinM.pos.length; i += 3) {
      const d = [skinM.pos[i] - G[0], skinM.pos[i + 1] - G[1]], z = skinM.pos[i + 2] - G[2];
      if (Math.abs(z) > 0.035) continue;
      const r = Math.hypot(d[0], d[1]);
      if (r < 0.0175) inside++;
      if (r < 0.04) seen[(d[0] > 0 ? 1 : 0) + (d[1] > 0 ? 2 : 0)]++;
    }
    say(inside === 0 && seen.every((n) => n > 0), `${sz > 0 ? 'left' : 'right'} fist round the bar (skin round it by quarter ${seen.join(' ')}, inside it ${inside})`);
    // the sole: 0.094 under the ankle hinge, where the pedal's top is (bike.c lifts the ankle 0.105 over the spindle)
    const shoe = R.made.find((m) => m.name === (sz > 0 ? 'shoeL' : 'shoeR'));
    let lo = 9; for (let i = 1; i < shoe.pos.length; i += 3) lo = Math.min(lo, shoe.pos[i]);
    if (C === 'sole') lo += 0.03;
    say(Math.abs(lo - (ANKLE_Y - 0.094)) < 0.003, `${sz > 0 ? 'left' : 'right'} sole ${((lo - ANKLE_Y) * 1000).toFixed(1)} mm from the ankle (the pedal is at -94)`);
  }
  // hair: every connected piece of it reaches the scalp
  const hair = R.made.find((m) => m.name === 'hair').whole, n = hair.pos.length / 3, parent = Int32Array.from({ length: n }, (_, i) => i);
  const find = (i) => { while (parent[i] !== i) i = parent[i] = parent[parent[i]]; return i; };
  for (let t = 0; t < hair.idx.length; t += 3) { const a = find(hair.idx[t]); parent[find(hair.idx[t + 1])] = a; parent[find(hair.idx[t + 2])] = a; }
  const near = new Map(), used = new Uint8Array(n);
  for (const v of hair.idx) used[v] = 1;
  for (let i = 0; i < n; i++) { if (!used[i]) continue; const p = [hair.pos[i * 3], hair.pos[i * 3 + 1], hair.pos[i * 3 + 2]], r = find(i), d = R.F.head(p); if (!near.has(r) || d < near.get(r)) near.set(r, d); }
  if (C === 'hair') near.set(-1, R.F.head([R.K.C[0], R.K.top + 0.06, 0])); // the control: a crumb 6 cm over the crown
  const worst = Math.max(...near.values());
  say(worst < 0.004, `hair: ${near.size} piece(s), the furthest ${(worst * 1000).toFixed(1)} mm from the scalp at its nearest`);
  // the cards: each one's root on the hair's shell (the beard's on the beard), none grown from the air
  for (const nm of ['hair', 'beard']) {
    const cards = R.made.find((m) => m.name === nm + 'cards'), shell = R.made.find((m) => m.name === nm);
    if (!cards) continue;
    if (nm === 'beard') {
      let top = -Infinity;
      for (const mesh of [shell, cards]) for (const v of mesh.idx) top = Math.max(top, mesh.pos[3 * v + 1]);
      const gap = LIP_Y - top;
      say(gap > 0.017, `beard starts ${(gap * 1000).toFixed(1)} mm below the mouth`);
    }
    let far = 0;
    for (const r of cards.roots) far = Math.max(far, Math.abs(shell.f(C === 'hair' && nm === 'hair' && r === cards.roots[0] ? [r[0], r[1] + 0.03, r[2]] : r)));
    say(far < 0.005, `${nm} cards: ${cards.roots.length}, the furthest root ${(far * 1000).toFixed(1)} mm from the ${nm}`);
  }
  const cap = R.made.find((m) => m.name === 'cap'), hairF = R.made.find((m) => m.name === 'hair').f;
  if (cap) {
    // the cap: its inside within a centimetre of the hair all round, and no hair outside it above its rim
    const lift = C === 'cap' ? 0.02 : 0;
    let gap = 9, poke = 0;
    for (let i = 0; i < cap.pos.length; i += 3) if (cap.pos[i + 1] > R.K.top - 0.01) gap = Math.min(gap, hairF([cap.pos[i], cap.pos[i + 1] + lift, cap.pos[i + 2]])); // the crown's top over the hair's
    for (let i = 0; i < n; i++) { const p = [hair.pos[i * 3], hair.pos[i * 3 + 1], hair.pos[i * 3 + 2]]; if (p[1] > R.cap.rimY(p) + 0.004 && R.cap.inner(p) > 0.0085) poke++; }
    const hc = R.made.find((m) => m.name === 'haircards');
    if (hc) for (let i = 0; i < hc.pos.length; i += 3) { const p = [hc.pos[i], hc.pos[i + 1], hc.pos[i + 2]]; if (p[1] > R.cap.rimY(p) + 0.004 && R.cap.inner(p) > 0.0085) poke++; }
    say(gap < 0.01 && gap > -0.003 && poke === 0, `cap: its crown ${(gap * 1000).toFixed(1)} mm over the hair, ${poke} hair vertices through it`);
  }
  // no skin through the clothes: the edge of the skin that is drawn under each piece's border (a vertex of it inside the cloth at
  // rest) stays behind the cloth standing and riding, the crank round in quarters. Behind: on the inner side of the nearest
  // cloth vertex's surface (the cloth posed with the same bones)
  {
    const cloth = R.made.filter((m) => ['shirt', 'sleeves', 'bottoms', 'socks', 'shoeL', 'shoeR'].includes(m.name));
    let worst = 0, out = 0, n = 0;
    for (const pose of [null, ...[0, 1.57, 3.14, 4.71].map((c) => ridePose(c))]) {
      const sk = pose ? skin(skinM, pose) : skinM, G = 0.02, cells = new Map(), key = (x, y, z) => x + 4096 * (y + 4096 * z);
      const posed = cloth.map((m) => (pose ? skin(m, pose) : m));
      posed.forEach((m, mi) => { for (let i = 0; i < m.pos.length; i += 3) { const k = key(Math.floor(m.pos[i] / G) + 2048, Math.floor(m.pos[i + 1] / G) + 2048, Math.floor(m.pos[i + 2] / G) + 2048); if (!cells.has(k)) cells.set(k, []); cells.get(k).push(mi, i); } });
      for (let v = 0; v < R.skinCov.length; v++) {
        if (!R.skinCov[v]) continue;
        const p = [sk.pos[v * 3], sk.pos[v * 3 + 1], sk.pos[v * 3 + 2]];
        if (C === 'skin') { p[0] += 0.012 * sk.nrm[v * 3]; p[1] += 0.012 * sk.nrm[v * 3 + 1]; p[2] += 0.012 * sk.nrm[v * 3 + 2]; }
        const cx = Math.floor(p[0] / G) + 2048, cy = Math.floor(p[1] / G) + 2048, cz = Math.floor(p[2] / G) + 2048;
        let best = 9, bm = -1, bi = -1;
        for (let x = cx - 1; x <= cx + 1; x++) for (let y = cy - 1; y <= cy + 1; y++) for (let z = cz - 1; z <= cz + 1; z++) {
          const l = cells.get(key(x, y, z)); if (!l) continue;
          for (let k = 0; k < l.length; k += 2) { const m = posed[l[k]], i = l[k + 1], d = Math.hypot(m.pos[i] - p[0], m.pos[i + 1] - p[1], m.pos[i + 2] - p[2]); if (d < best) { best = d; bm = l[k]; bi = i; } }
        }
        n++;
        if (bm < 0) continue;
        const m = posed[bm], s2 = (p[0] - m.pos[bi]) * m.nrm[bi] + (p[1] - m.pos[bi + 1]) * m.nrm[bi + 1] + (p[2] - m.pos[bi + 2]) * m.nrm[bi + 2];
        if (s2 > 0.005) { out++; if (process.env.RIDERS_DEBUG) console.log(`    out: pose ${pose ? "ride" : "rest"} ${cloth[bm].name} rest at ${[skinM.pos[v * 3], skinM.pos[v * 3 + 1], skinM.pos[v * 3 + 2]].map((x) => x.toFixed(3))} by ${(s2 * 1000).toFixed(1)} mm, nearest ${(best * 1000).toFixed(1)} mm, bones ${skinM.w[v].map(([b, x]) => BONES[b] + ":" + x.toFixed(2))}`); }
        worst = Math.max(worst, s2);
      }
    }
    say(out === 0, `no skin through the clothes: ${n} looks at skin under a border, ${out} out in front of the cloth (the furthest ${(worst * 1000).toFixed(1)} mm)`);
  }
  return fails;
}

// ── previews ──
const TINT = (S, slot = 0) => ({ haircard: [1, 1, 1], eye: [1, 1, 1], skin: lin(SKIN), shirt: lin(S.name === 'r2' ? S.shirtTint : S.name === 'r1' && slot === 0 ? S.shirtTint : [[0.07, 0.07, 0.075], [0.85, 0.85, 0.82], [0.75, 0.42, 0.1], [0.12, 0.3, 0.5]][slot]), bottoms: [1, 1, 1], gear: [1, 1, 1], hair: [1, 1, 1] });
function parts(R, pose = null, slot = 0) {
  const tint = TINT(R.S, slot);
  return R.made.map((m) => {
    const q = pose ? skin(m, pose) : m, t = tint[m.mat];
    return { pos: q.pos, nrm: q.nrm, idx: m.idx, col: Float32Array.from(m.col, (x, i) => x * t[i % 3]), rough: m.mat === 'skin' ? 0.6 : 0.92, double: m.name === 'brows' || m.mat === 'haircard' };
  });
}
const gripBar = (sz) => { const G = joints(sz).G, pos = [], nrm = [], idx = [], col = []; for (let i = 0; i <= 16; i++) for (const z of [-0.055, 0.055]) { const a = (i / 16) * 2 * Math.PI; pos.push(G[0] + 0.018 * Math.cos(a), G[1] + 0.018 * Math.sin(a), G[2] + z); nrm.push(Math.cos(a), Math.sin(a), 0); col.push(0.02, 0.02, 0.02); } for (let i = 0; i < 16; i++) idx.push(i * 2, i * 2 + 1, i * 2 + 2, i * 2 + 1, i * 2 + 3, i * 2 + 2); return { pos, nrm, idx, col, double: true }; };
function sheets(R, dir) {
  mkdirSync(dir, { recursive: true });
  { const G = joints(1).G, c = [G[0], G[1] + 0.02, G[2]]; sheet([...parts(R), gripBar(1)], [[0, 0, 1], [0, 0, -1], [1, 0, 0], [-1, 0, 0], [0.01, -1, 0], [0.5, -0.5, 0.7]].map((d) => ({ dir: d, center: c, span: 0.2 })), join(dir, R.S.name + '-grip.png'), 520, 3); }
  const P = parts(R, null, +(process.env.RIDERS_SLOT || 0)), c = [0.02, 0.92, 0], hc = [0.02, HEAD_Y - 0.01, 0];
  sheet(P, [[1, 0, 0], [0.7, 0.15, 0.7], [0, 0, 1], [-0.7, 0.15, 0.7], [-1, 0, 0], [0, 0, -1]].map((d) => ({ dir: d, center: c, span: 1.95 })), join(dir, R.S.name + '-stand.png'), 640, 3);
  // the trunk close: the front, three quarters, the side, three quarters from behind, the back (the shape of the shirt)
  sheet(P, [[1, 0, 0], [0.7, 0.05, 0.7], [0, 0, 1], [-0.7, 0.05, 0.7], [-1, 0, 0]].map((d) => ({ dir: d, center: [0.02, 1.3, 0], span: 0.95 })), join(dir, R.S.name + '-trunk.png'), 560, 5);
  sheet(P, [[1, 0, 0], [0.7, 0.05, 0.7], [0, 0, 1], [-1, 0, 0]].map((d) => ({ dir: d, center: [0.02, HIP_Y, 0], span: 0.45 })), join(dir, R.S.name + '-hem.png'), 560, 4);
  sheet(P, [[1, 0, 0], [0.7, 0.1, 0.7], [0, 0, 1], [-0.7, 0.2, 0.7], [-1, 0, 0], [0.3, 1, 0.01]].map((d) => ({ dir: d, center: hc, span: 0.36 })), join(dir, R.S.name + '-head.png'), 640, 3);
  sheet(P, [{ dir: [0.7, 0.2, 0.7], center: [0, 1.3, 0], span: 0.75 }, { dir: [-0.7, 0.2, 0.7], center: [0, 1.3, 0], span: 0.75 }, { dir: [0.7, 0.1, 0.7], center: [0, 0.72, 0], span: 0.75 }, { dir: [-0.5, 0.1, 0.85], center: [0, 0.72, 0], span: 0.75 },
    { dir: [0.5, 0.35, 0.8], center: [0.06, 0.07, 0.12], span: 0.36 }, { dir: [0, 0, 1], center: [0.06, 0.07, 0.12], span: 0.36 }, { dir: [0.1, 1, 0.01], center: [0.06, 0.07, 0.12], span: 0.36 }, { dir: [0.3, 0.2, 1], center: [0.03, 0.92, 0.2], span: 0.3 }], join(dir, R.S.name + '-detail.png'), 600, 4);
  const views = [[0, 0, 1], [0.6, 0.25, 0.75], [1, 0.15, 0], [-0.6, 0.25, 0.75]].map((d) => ({ dir: d, center: [0.1, 0.85, 0], span: 1.75 }));
  sheet([0.4, 2.0].flatMap((cr, i) => parts(R, ridePose(cr)).map((p) => (i ? { ...p, pos: p.pos.map((x, k) => (k % 3 === 2 ? x : x)) } : p)).filter(() => i === 0)), views, join(dir, R.S.name + '-ride.png'), 600, 4);
}

const argv = process.argv.slice(2), si = argv.indexOf('--sheet'), sheetDir = si >= 0 ? argv[si + 1] : null;
let failed = 0;
const which = argv.filter((a, i) => /^[0-2]$/.test(a) && (si < 0 || i !== si + 1)).map(Number);
for (const ri of which.length ? which : [0, 1, 2]) {
  const R = await build(ri, sheetDir);
  if (sheetDir) sheets(R, sheetDir);
  if (argv.includes('--check')) failed += check(R).length;
  if (!process.env.RIDERS_NO_WRITE) { mkdirSync(OUT, { recursive: true }); await writeRider(R, join(OUT, R.S.name + '.rider'), boxUV); }
}
void [writeFileSync, REST, LEG, SHOULDER_Y];
if (failed) { console.error(`make-riders: ${failed} check(s) failed`); process.exit(1); }
