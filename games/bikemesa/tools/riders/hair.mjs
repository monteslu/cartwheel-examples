// The riders' hair, built the way game hair is: a solid inner shell (one smooth volume over the scalp, so no skin shows
// and the head reads as hair from any distance), and over it layers of clump cards, ribbons that follow the volume from
// their roots to the hair's edge and a little past it. Each card carries one clump of the strand texture (hair-tex.mjs),
// whose alpha is solid at the root and breaks into tapering strands toward the tip, so the fringe, the hair over the
// ears and the nape end in fine strands instead of a cut line. Cards are lit with the volume's own normal, so they
// shade as one head of hair and not as flat planes.
//
// S.hair: { style: 'crop' | 'mop', thick: {top, side, back} (m, the volume over the scalp), cut: {fringe, side, back}
// (the height of the volume's lower edge over the skull's middle, by where round the head), roots (cards grown from the
// scalp), edge (cards along the lower edge), wide (a card's width), over: [least, most] (how far tips run past the
// edge), sweep, fringeSweep, gravity }.
import { sub, add, mul, dot, norm, cross, len, clamp, smooth, lerp } from './body.mjs';
import { ellipsoid, smin, smax, noise3, trace, gradient } from './sdf.mjs';
import { hairline, lin } from './wear.mjs';

const PI = Math.PI;
const nz = noise3(41);
const rnd = (i, k) => { const x = Math.sin(i * 127.1 + k * 311.7) * 43758.5453; return x - Math.floor(x); };
const scale = (c, k) => [c[0] * k, c[1] * k, c[2] * k];
export const CLUMPS = 4;     // clumps across the strand texture
const ROOT_V = 0.3;          // the texture above this row is solid hair; below it the strands part and taper
const TIP_V = 0.965;         // a card's end: every strand has ended by here (and the texture's last rows are clear, so its repeat never shows)

/** An empty card mesh; ribbon() adds to it. play: the indices of the cards the play mesh keeps. */
export const cardMesh = () => ({ pos: [], nrm: [], col: [], uv: [], idx: [], play: [], roots: [] });
/**
 * One card along pts. o: normal(p) (the volume's outward direction there), width(u) (u 0 root .. 1 tip), col, clump (which
 * of the texture's clumps), flip, tip (metres of the card's end that the texture's parting strands cover), round (how far
 * the card's middle stands proud of its edges), flat (two columns of vertices, not three), keep (in the play mesh too).
 */
export function ribbon(out, pts, o) {
  const m = pts.length, v0 = out.pos.length / 3, i0 = out.idx.length;
  const run = [0]; for (let k = 1; k < m; k++) run.push(run[k - 1] + len(sub(pts[k], pts[k - 1])));
  const L = run[m - 1], tip = Math.min(o.tip ?? 0.07, L * 0.85), u0 = (o.clump % CLUMPS) / CLUMPS, du = 1 / CLUMPS;
  const cols = o.flat ? [-1, 1] : [-1, 0, 1], nc = cols.length;
  for (let k = 0; k < m; k++) {
    const t = norm(sub(pts[Math.min(m - 1, k + 1)], pts[Math.max(0, k - 1)])), n0 = o.normal(pts[k]);
    const side = norm(cross(t, n0)), n = norm(cross(side, t)), w = o.width(run[k] / L) * 0.5, s = L - run[k];
    // the texture's rows: its solid root stretched along the card's length, the parting strands over the last `tip` of it
    const v = s <= tip ? TIP_V - (TIP_V - ROOT_V) * (s / tip) : ROOT_V - (ROOT_V - 0.04) * Math.min(1, (s - tip) / Math.max(1e-6, L - tip));
    for (const c of cols) {
      out.pos.push(...add(add(pts[k], mul(side, c * w)), mul(n, (o.round ?? 0.0012) * (1 - c * c))));
      out.nrm.push(...norm(add(n, mul(side, c * 0.3))));
      out.col.push(...o.col);
      out.uv.push(u0 + du * (0.5 + 0.5 * (o.flip ? -c : c)), v);
    }
  }
  for (let k = 0; k + 1 < m; k++) for (let c = 0; c + 1 < nc; c++) { const a = v0 + k * nc + c, b = a + nc; out.idx.push(a, a + 1, b, a + 1, b + 1, b); }
  // wound so the front faces look the way the normals point (out of the hair): a card wound the other way would be lit
  // from inside by a double-sided material
  let s = 0;
  for (let i = i0; i < out.idx.length; i += 3) {
    const P = (j) => [out.pos[out.idx[j] * 3], out.pos[out.idx[j] * 3 + 1], out.pos[out.idx[j] * 3 + 2]], a = P(i), b = P(i + 1), c = P(i + 2);
    const N = [0, 1, 2].map((q) => out.nrm[out.idx[i] * 3 + q] + out.nrm[out.idx[i + 1] * 3 + q] + out.nrm[out.idx[i + 2] * 3 + q]);
    s += dot(cross(sub(b, a), sub(c, a)), N);
  }
  if (s < 0) for (let i = i0; i < out.idx.length; i += 3) { const x = out.idx[i + 1]; out.idx[i + 1] = out.idx[i + 2]; out.idx[i + 2] = x; }
  if (o.keep) for (let i = i0; i < out.idx.length; i++) out.play.push(out.idx[i]);
  out.roots.push(pts[0]);
}

export function hairOf(S, F, K) {
  const HS = S.hair, { C } = K, line = hairline(K, S), base = lin(S.hairCol), head = F.head;
  const crop = HS.style === 'crop', T = HS.thick, cut = HS.cut ?? {};
  const whorl = add(C, [-0.045, 0.09, 0.012]); // the crown, where the hair turns from
  const azOf = (p) => Math.atan2(p[2], p[0] - C[0]);
  // thinner over the ears, which stand out from the skull: the hair lies over them without a bump
  const ear = (p) => Math.exp(-(((p[0] - C[0] + 0.029) / 0.032) ** 2) - ((p[1] - C[1] + 0.017) / 0.038) ** 2) * smooth(0.05, 0.075, Math.abs(p[2]));
  const th = (p) => lerp(lerp(T.side, T.back, smooth(0.02, -0.06, p[0] - C[0])), T.top, smooth(0.0, 0.085, p[1] - C[1])) * (crop ? 1 : 1 - (HS.earIn ?? 0.6) * ear(p));
  // a mop hangs clear of the neck and stands off the head behind the ears: the scalp pushed out, joined to a round about the skull
  const E = crop ? null : ellipsoid(add(C, [-0.004, -0.02, 0]), [0.112 + T.back, 0.12 + T.top, 0.072 + T.side]);
  // (the round wide enough to take the ears in: their outer edge found along a line through them, the side's thickness over it)
  let EE = null;
  if (!crop && HS.earSmooth) { let zo = 0.06; for (const dx of [-0.02, 0, 0.02]) for (const dy of [-0.025, 0, 0.025]) for (let z = 0.06; z < 0.13; z += 0.001) if (head([C[0] - 0.029 + dx, C[1] - 0.017 + dy, z]) < 0 || head([C[0] - 0.029 + dx, C[1] - 0.017 + dy, -z]) < 0) zo = Math.max(zo, z); EE = ellipsoid(add(C, [-0.004, -0.02, 0]), [0.112 + T.back, 0.12 + T.top, zo + 0.5 * T.side]); }
  /** the hair's volume with no lower edge: the cards follow it past where the shell stops */
  const vol = (p) => {
    const hd = head(p);
    if (crop) return hd - T.top * smooth(0.0, 0.022, p[1] - line(p));
    const v = smin(hd - th(p), E(p) + 1.2 * Math.max(0, p[0] - (C[0] - 0.02)), 0.012);
    // (HS.earSmooth: over the ears the volume eases onto the round about the skull, so they make no bump in the hair from behind)
    return EE ? lerp(v, Math.min(v, EE(p)), HS.earSmooth * smooth(0.01, 0.3, ear(p))) : v;
  };
  /** the height of the volume's lower edge: over the brows, down past the temple to the ear, down again to the nape; in soft
   *  scallops a lock wide, so the outline is locks and not a bowl's rim */
  const edgeY = (p) => {
    if (crop) return line(p);
    const az = azOf(p), a = Math.abs(az);
    let y = lerp(C[1] + cut.fringe, C[1] + cut.side, smooth(0.72, 1.22, a));
    y = lerp(y, C[1] + cut.back, smooth(1.75, 2.55, a));
    return y + (HS.scallop ?? 0.0035) * (0.6 * Math.sin(az * 17 + 1.3) + 0.4 * Math.sin(az * 29 + 4.1)) + (cut.tilt ?? 0) * p[2] * smooth(1.0, 0.4, a);
  };
  const f = (p) => {
    const hd = head(p);
    if (hd > 0.1) return hd - 0.06;
    let d = crop ? smax(hd - T.top * smooth(0.0, 0.022, p[1] - line(p)), 0.0015 - (p[1] - line(p)), 0.004) : smax(vol(p), edgeY(p) - p[1], 0.007);
    d = smax(d, -(hd - 0.0006), 0.002); // never into the head
    if (HS.capIn) d = Math.max(d, HS.capIn(p));
    return d;
  };
  // the shell's texture coordinates: the strands run out from the crown, whole repeats round it so the seam matches
  const REP = 12;
  const uvOf = (p) => { const q = sub(p, whorl), r = Math.hypot(q[0], q[2], q[1] * 0.6); return [(Math.atan2(q[2], q[0]) / (2 * PI)) * REP, 0.05 + 0.22 * clamp(r / 0.24)]; };
  const col = (p, n) => {
    // darker under the edge and where the surface turns down (the inside of the mass), a slow shade from lock to lock
    const out = dot(n, norm(sub(p, add(C, [0, -0.03, 0]))));
    const k = lerp(0.7, 1, smooth(-0.6, 0.2, n[1])) * lerp(0.3, 1, smooth(-0.1, 0.35, out)) * (0.94 + 0.12 * nz(p[0] * 30, p[1] * 12, p[2] * 30));
    return scale(base, k);
  };

  // ── the cards ──
  const cards = cardMesh();
  const grad = (p) => gradient(vol, p, 0.004);
  const onto = (q, lvl) => { for (let k = 0; k < 3; k++) q = sub(q, mul(grad(q), vol(q) - lvl)); return q; };
  const browStop = C[1] + (cut.fringe ?? 0) - (HS.fringeOver ?? 0.006); // a fringe ends over the brows, clear of the eyes
  let made = 0;
  /** grow a card from a point of the volume along the comb: away from the crown, falling, the fringe swept aside */
  const growCard = (start, i, o) => {
    const lvl = crop ? 0.0005 + 0.0009 * rnd(i, 4) : 0.0014 + 0.0032 * rnd(i, 4) + (o.lift ?? 0);
    let p = onto(start, lvl - 0.0022), n = grad(p);
    const a0 = Math.abs(azOf(p)), front = a0 < 0.95;
    let flow = sub(p, whorl); flow = sub(flow, mul(n, dot(flow, n)));
    if (o.down) flow = add(mul(norm(flow), 0.35), sub([0, -1, 0], mul(n, -n[1])));
    if (len(flow) < 1e-4) flow = [1, 0, 0.3];
    flow = norm(flow);
    const sweep = front && !crop ? (HS.fringeSweep ?? 0.5) * (0.8 + 0.3 * rnd(i, 3)) : (HS.sweep ?? 0.15) * (rnd(i, 3) - 0.5) * 2;
    const over = o.over ?? lerp(HS.over[0], HS.over[1], rnd(i, 9)) * (front && !crop ? 0.6 : 1);
    const seg = o.seg ?? 0.011, maxLen = o.maxLen ?? 0.3, pts = [p];
    let L = 0;
    for (let k = 0; k < 40 && L < maxLen; k++) {
      const side = cross(n, flow);
      const d = norm(add(add(flow, mul(side, sweep * (1 - 0.6 * Math.min(1, L / 0.08)))), [0, -(HS.gravity ?? 0.5) * (0.25 + Math.min(1, L / 0.06)), 0]));
      let q = add(p, mul(d, seg));
      const past = edgeY(q) - q[1]; // past the shell's edge: the tips turn in a little, as hair does at its ends
      q = onto(q, Math.min(lvl, lvl - 0.0022 + 0.0022 * (k + 1) / 2) - (crop ? 0 : (HS.curl ?? 0.25) * Math.max(0, past)));
      if (head(q) < 0.0012) q = add(q, mul(gradient(head, q, 0.004), 0.0012 - head(q)));
      L += len(sub(q, p));
      n = grad(q); flow = sub(q, p); flow = norm(sub(flow, mul(n, dot(flow, n))));
      p = q; pts.push(p);
      if (past > over) break;
      if (!crop && p[0] > C[0] + 0.03 && Math.abs(p[2]) < 0.078 && p[1] < browStop + 0.004 * rnd(i, 12)) break;
    }
    if (pts.length < 3) return;
    const w0 = (o.wide ?? HS.wide) * (0.8 + 0.4 * rnd(i, 5)), shade = (o.shade ?? 1) * (0.9 + 0.2 * rnd(i, 6));
    ribbon(cards, pts, { normal: grad, width: (u) => w0 * (1 - 0.22 * u), col: scale(base, shade), clump: Math.floor(rnd(i, 7) * CLUMPS), flip: rnd(i, 8) > 0.5, tip: o.tip ?? HS.tip ?? 0.06, keep: !!o.keep, round: crop ? 0 : 0.0013, flat: crop });
    made++;
  };
  const up = norm(sub(whorl, C)), e1 = norm(cross(up, [0, 0, 1])), e2 = cross(up, e1);
  const outside = (dir) => trace(vol, add(C, mul(dir, 0.3)), mul(dir, -1), 0.4);
  // from roots spread over the scalp (a golden spiral from the crown): the top layers reach the edge, lower roots lie under them
  for (let i = 0; i < (HS.roots ?? 0); i++) {
    const t = (i + 0.5) / HS.roots, polar = Math.acos(1 - (HS.spread ?? 1.3) * t), az = i * 2.39996 + 0.4 * rnd(i, 1);
    const dir = norm(add(mul(up, Math.cos(polar)), add(mul(e1, Math.sin(polar) * Math.cos(az)), mul(e2, Math.sin(polar) * Math.sin(az)))));
    const p = outside(dir);
    if (p[1] < edgeY(p) + (crop ? 0.012 : 0.016)) continue;
    if (HS.capIn && HS.capIn(p) > -0.006 && p[1] > HS.capRim(p) + 0.012) continue; // under the cap: the shell is enough
    growCard(p, i, {});
  }
  // along the lower edge, in two rows: the outline is these cards' tips
  for (let j = 0; j < (HS.edge ?? 0); j++) {
    const i = 5000 + j, az = -PI + (2 * PI * (j + 0.5 * rnd(i, 1))) / HS.edge, row = j % 2;
    const probe = [C[0] + Math.cos(az) * 0.3, 0, Math.sin(az) * 0.3];
    const y = edgeY(probe) + (crop ? 0.006 + 0.004 * (j % 3) + 0.005 * rnd(i, 2) : 0.012 + 0.022 * row + 0.012 * rnd(i, 2));
    if (y > K.top - 0.02) continue;
    const from = [probe[0], y, probe[2]], dir = norm([C[0] - from[0], 0, -from[2]]);
    const p = trace(vol, from, dir, 0.4);
    if (Math.hypot(p[0] - C[0], p[2]) < 0.02) continue;
    if (crop && p[1] < line(p) + 0.003) continue;
    // a crop's front edge under the cap's band is a clean line, the strands' parting tips short (long ones read as spikes)
    const cropFront = crop && Math.abs(az) < 0.9;
    if (HS.capIn && HS.capIn(p) > -0.006 && p[1] > HS.capRim(p) + 0.012) continue;
    growCard(p, i, { down: true, keep: crop ? j % 5 === 0 : row === 1, shade: row ? 1 : 0.9, lift: row ? 0.0012 : 0, maxLen: crop ? (cropFront ? 0.011 : 0.014) + 0.008 * rnd(i, 2) : 0.12, tip: crop ? (cropFront ? 0.007 : 0.03) : undefined, over: crop ? (cropFront ? 0.001 + 0.0025 * rnd(i, 9) : 0.002 + 0.008 * rnd(i, 9)) : undefined, seg: crop ? 0.005 : 0.009 });
  }
  return { name: 'hair', f, col, mat: 'hair', lo: [K.back - 0.09, C[1] - 0.2, -0.18], hi: [K.front + 0.06, K.top + 0.08, 0.18], h: 0.003, err: 0.0006, weigh: 'head', lockAt: () => -1, uvOf, rep: REP, cards, vol, cardCount: made };
}

// ── the chin beard: a close layer of hair on the chin, and short cards of strands over it and off its edge ──
export function beardOf(S, F, marks) {
  // Centre both the shell and strand roots below the chin's front point, clear of the lower lip.
  const base = lin(S.beardCol), chin = add(marks.chin, [-0.003, -0.010, 0]);
  const mass = (p) => { const q = sub(p, chin); return Math.exp(-(((q[0] + 0.012) / 0.03) ** 2) - ((q[1] + 0.002) / 0.024) ** 2 - (q[2] / 0.031) ** 2); };
  const vol = (p) => F.head(p) - 0.0026 * smooth(0.2, 0.6, mass(p));
  const f = (p) => smax(vol(p), (0.3 - mass(p)) * 0.03, 0.004);
  const cards = cardMesh(), grad = (p) => gradient(vol, p, 0.003);
  const onto = (q, lvl) => { for (let k = 0; k < 3; k++) q = sub(q, mul(grad(q), vol(q) - lvl)); return q; };
  const O = add(chin, [-0.035, 0.012, 0]);
  for (let i = 0; i < 420; i++) {
    const el = lerp(-1.25, 0.5, rnd(i, 1)), az = (rnd(i, 2) - 0.5) * 2.3, dir = norm([Math.cos(el) * Math.cos(az), Math.sin(el), Math.cos(el) * Math.sin(az)]);
    const hit = trace(vol, add(O, mul(dir, 0.12)), mul(dir, -1), 0.2), m = mass(hit);
    if (m < 0.3 || rnd(i, 3) > smooth(0.28, 0.5, m) + 0.25) continue;
    const lvl = 0.0007 + 0.0012 * rnd(i, 4);
    let p = onto(hit, lvl - 0.0008), n = grad(p), flow = norm(sub([0.3, -1, (rnd(i, 5) - 0.5) * 0.7 + hit[2] * 6], mul(n, dot([0.3, -1, 0], n))));
    const pts = [p], L = 0.008 + 0.008 * rnd(i, 6);
    for (let k = 0; k < 2; k++) { const q = onto(add(p, mul(flow, L / 2)), lvl + 0.0007 * (k + 1)); n = grad(q); flow = sub(q, p); flow = norm(sub(flow, mul(n, dot(flow, n)))); p = q; pts.push(p); }
    const w0 = 0.0042 + 0.002 * rnd(i, 7);
    ribbon(cards, pts, { normal: grad, width: (u) => w0 * (1 - 0.2 * u), col: scale(base, 0.75 + 0.5 * rnd(i, 8)), clump: Math.floor(rnd(i, 9) * CLUMPS), flip: rnd(i, 10) > 0.5, tip: L, keep: i % 8 === 0, round: 0, flat: true });
  }
  const col = (p, n) => scale(base, lerp(0.6, 1, smooth(-0.7, 0.3, n[1] + n[0])) * (0.85 + 0.3 * nz(p[0] * 150, p[1] * 150, p[2] * 150)));
  return { name: 'beard', f, col, mat: 'hair', lo: add(chin, [-0.07, -0.06, -0.06]), hi: add(chin, [0.03, 0.05, 0.06]), h: 0.0022, err: 0.0004, weigh: 'head', cards, vol };
}
