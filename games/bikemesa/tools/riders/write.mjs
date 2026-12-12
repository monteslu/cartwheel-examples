// Writes a built rider (make-riders.mjs) as a .rider file: the close meshes, one a material (the pick screen's and the art
// captures'), the same in fewer triangles for play (the rider is a hundred or so pixels tall there; its eyes ride in the
// skin's mesh), and the far mesh, the whole rider in one.
import { writeFileSync } from 'node:fs';
import { simplify } from './sdf.mjs';
import { HIP_Y, smooth } from './body.mjs';
export const MATS = ['skin', 'shirt', 'bottoms', 'gear', 'hair', 'haircard', 'eye'];

const srgb8 = (x) => { const c = Math.min(1, Math.max(0, x)); return Math.round((c <= 0.0031308 ? c * 12.92 : 1.055 * Math.pow(c, 1 / 2.4) - 0.055) * 255); };
// in play a rider is a hundred or so pixels tall: each piece in as few triangles as keep its outline and its folds at that size
// (pieces not named are kept whole: the brows; the cards are the ones along the hair's edge)
const PLAY_ERR = { shirt: 0.0019, sleeves: 0.0023, bottoms: 0.0035, socks: 0.006, shoeL: 0.005, shoeR: 0.005, cap: 0.0028, skin: 0.00145, hair: 0.0021, beard: 0.0016, browhair: 0.0015 };
const PLAY_W = [0.03, 0.03, 0.03, 0.12, 0.12, 0.12]; // the shading in the colours counts for less there than the shape
const FAR_ERR = { shirt: 0.007, sleeves: 0.007, bottoms: 0.007, socks: 0.006, shoeL: 0.004, shoeR: 0.004, hair: 0.006, beard: 0.004, browhair: 0.001, cap: 0.005, skin: 0.004, brows: 0.002 };
/** the same surface in fewer triangles, each kept vertex with the weights it had */
async function coarser(m, err, attrW) {
  const key = (p, i) => `${p[i]},${p[i + 1]},${p[i + 2]}`, at = new Map();
  for (let i = 0; i < m.pos.length; i += 3) at.set(key(m.pos, i), i / 3);
  const s = await simplify({ pos: m.pos, nrm: m.nrm, col: m.col, idx: m.idx }, err, attrW);
  const w = []; for (let i = 0; i < s.pos.length; i += 3) w.push(m.w[at.get(key(s.pos, i))]);
  return { ...s, w };
}
function pack(mat, lod, m, flipV = false) {
  const nv = m.pos.length / 3, ni = m.idx.length;
  const b = Buffer.alloc(16 + nv * (12 + 12 + 8 + 4 + 4 + 4) + ni * 4);
  let o = 0;
  b.writeUInt32LE(mat, o); b.writeUInt32LE(lod, o + 4); b.writeUInt32LE(nv, o + 8); b.writeUInt32LE(ni, o + 12); o += 16;
  for (let i = 0; i < nv * 3; i++, o += 4) b.writeFloatLE(m.pos[i], o);
  for (let i = 0; i < nv * 3; i++, o += 4) b.writeFloatLE(m.nrm[i], o);
  for (let i = 0; i < nv * 2; i++, o += 4) b.writeFloatLE(m.uv ? (flipV && i % 2 ? 1 - m.uv[i] : m.uv[i]) : 0, o);
  for (let i = 0; i < nv; i++, o += 4) { b[o] = srgb8(m.col[i * 3]); b[o + 1] = srgb8(m.col[i * 3 + 1]); b[o + 2] = srgb8(m.col[i * 3 + 2]); b[o + 3] = m.vmat ? m.vmat[i] : mat; }
  const wq = [];
  for (let i = 0; i < nv; i++, o += 4) {
    const w = m.w[i].slice(0, 4), q = w.map((x) => Math.round(x[1] * 255));
    let d = 255 - q.reduce((a, x) => a + x, 0); q[0] += d;
    for (let k = 0; k < 4; k++) b[o + k] = w[k] ? w[k][0] : 0;
    wq.push(q);
  }
  for (let i = 0; i < nv; i++, o += 4) for (let k = 0; k < 4; k++) b[o + k] = wq[i][k] || 0;
  for (let i = 0; i < ni; i++, o += 4) b.writeUInt32LE(m.idx[i], o);
  return b;
}
/** texture coordinates a vertex, with none split: laid flat along the axis the vertex's normal looks down most (the weave of a
 *  cloth a hundred pixels tall needs no better, and a split vertex is one more to skin every frame) */
function flatUV(m, tile = 0.25) {
  const uv = [];
  for (let i = 0; i < m.pos.length; i += 3) { const ax = Math.abs(m.nrm[i + 1]) > Math.abs(m.nrm[i]) && Math.abs(m.nrm[i + 1]) > Math.abs(m.nrm[i + 2]) ? 1 : Math.abs(m.nrm[i]) > Math.abs(m.nrm[i + 2]) ? 0 : 2; uv.push((ax === 0 ? m.pos[i + 2] : m.pos[i]) / tile, (ax === 1 ? m.pos[i + 2] : m.pos[i + 1]) / tile); }
  return uv;
}
/** a mesh with only the vertices its triangles use */
function compact(m) {
  const map = new Map(), out = { ...m, pos: [], nrm: [], col: [], uv: [], w: [], idx: [] };
  for (const v of m.idx) {
    if (!map.has(v)) { map.set(v, out.pos.length / 3); for (let k = 0; k < 3; k++) { out.pos.push(m.pos[v * 3 + k]); out.nrm.push(m.nrm[v * 3 + k]); out.col.push(m.col[v * 3 + k]); } out.uv.push(m.uv[v * 2], m.uv[v * 2 + 1]); out.w.push(m.w[v]); }
    out.idx.push(map.get(v));
  }
  return out;
}
const join = (list) => {
  const out = { pos: [], nrm: [], col: [], uv: [], w: [], idx: [], vmat: [] };
  for (const m of list) {
    const v0 = out.pos.length / 3;
    for (const x of m.pos) out.pos.push(x); for (const x of m.nrm) out.nrm.push(x); for (const x of m.col) out.col.push(x);
    if (m.uv) for (const x of m.uv) out.uv.push(x); else for (let i = 0; i < (m.pos.length / 3) * 2; i++) out.uv.push(0);
    for (const x of m.w) out.w.push(x); for (const x of m.idx) out.idx.push(v0 + x);
    for (let i = 0; i < m.pos.length / 3; i++) out.vmat.push(MATS.indexOf(m.mat));
  }
  return out;
};
export async function writeRider(R, path, boxUV) {
  const bufs = [];
  let count = 0, near = 0;
  for (let mi = 0; mi < MATS.length; mi++) {
    const list = R.made.filter((m) => m.mat === MATS[mi]).map((m) => (m.uv || m.name === 'skin' ? m : { ...boxUV(m), mat: m.mat }));
    if (!list.length) continue;
    const j = join(list); bufs.push(pack(mi, 0, j, MATS[mi].startsWith('hair'))); count++; near += j.idx.length / 3;
  }
  let play = 0;
  for (let mi = 0; mi < MATS.length; mi++) {
    const list = [];
    // in play the eyes are a pixel or two: they ride in the skin's mesh (their colours over the skin's), not a draw of their own
    const mine = MATS[mi] === 'eye' ? [] : R.made.filter((x) => x.mat === MATS[mi] || (MATS[mi] === 'skin' && x.mat === 'eye'));
    for (const m of mine) {
      if (m.mat === 'eye') { list.push({ ...m, col: m.col.map((c, i) => c / R.skinBase[i % 3]), mat: 'skin' }); continue; }
      if (m.mat === 'haircard') { if (m.play.length) list.push(compact({ ...m, idx: m.play })); continue; } // the cards along the hair's edge
      if (m.name === 'hair') { const c = await coarser(m.whole, PLAY_ERR.hair, PLAY_W); list.push({ ...m.playUV(c), mat: m.mat }); continue; }
      if (PLAY_ERR[m.name] === undefined) { list.push(m); continue; }
      const c = { ...(await coarser(m, PLAY_ERR[m.name], PLAY_W)), mat: m.mat };
      // with fewer triangles each, the shirt's hem and the shorts under it no longer nest: the hem stands off a little more
      if (m.name === 'shirt') for (let i = 0; i < c.pos.length; i += 3) { const k = 0.003 * smooth(HIP_Y + 0.12, HIP_Y + 0.04, c.pos[i + 1]); for (let q = 0; q < 3; q++) c.pos[i + q] += c.nrm[i + q] * k; }
      list.push(m.name === 'skin' ? c : { ...c, uv: flatUV(c), mat: m.mat });
    }
    if (!list.length) continue;
    const j = join(list); bufs.push(pack(mi, 2, j, MATS[mi].startsWith('hair'))); count++; play += j.idx.length / 3;
  }
  const far = [];
  for (const m of R.made) { if (m.mat === 'haircard') continue; const c = await coarser(m.whole ? { ...m.whole } : m, FAR_ERR[m.name] ?? 0.005); far.push({ ...c, mat: m.mat }); }
  const fj = join(far); bufs.push(pack(255, 1, fj)); count++;
  const head = Buffer.alloc(8); head.write('BMR1', 0, 'latin1'); head.writeUInt32LE(count, 4);
  const hands = Buffer.alloc(8 + R.hands.length * 28);
  hands.write('HND1'); hands.writeUInt32LE(R.hands.length, 4);
  let at = 8;
  for (const {index, offset, normal} of R.hands) {
    hands.writeUInt32LE(index, at); at += 4;
    for (const x of [...offset, ...normal]) { hands.writeFloatLE(x, at); at += 4; }
  }
  writeFileSync(path, Buffer.concat([head, ...bufs, hands]));
  console.log(`${R.S.name}: ${path} close ${near} triangles, play ${play}, far ${fj.idx.length / 3}, ${count} meshes`);
}
