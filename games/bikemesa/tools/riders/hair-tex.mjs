#!/usr/bin/env node
// The riders' hair texture (assets/riders/hair.png, hair_n.png): four clumps of strands side by side (u), each running
// down the picture (v: root at the top, tip at the bottom). A hair card (hair.mjs) carries one clump. Above v = 0.3 a
// clump is solid hair; below it its strands part, thin and end one by one, the middle ones longest, so a card cut by the
// alpha is a tapering lock of fine strands. The colour is each strand's own shade (over the mesh's colour) and tiles
// across, for the solid shell under the cards; the normal map is the strands' round backs.
//
//   node games/bikemesa/tools/riders/hair-tex.mjs
import { deflateSync } from 'node:zlib';
import { writeFileSync, mkdirSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const OUT = process.env.RIDERS_OUT || join(dirname(fileURLToPath(import.meta.url)), '..', '..', 'assets', 'riders');
const W = 512, H = 512, CLUMPS = 4, NS = 9; // strands a clump
const rnd = (i, k) => { const x = Math.sin(i * 127.1 + k * 311.7) * 43758.5453; return x - Math.floor(x); };
const lerp = (a, b, t) => a + (b - a) * t;
const clamp = (x, a = 0, b = 1) => (x < a ? a : x > b ? b : x), smooth = (a, b, x) => { const t = clamp((x - a) / (b - a)); return t * t * (3 - 2 * t); };
// each clump's strands: where across the clump (-1 .. 1), how wide, how far down it ends, its shade, a slow wave
const S = Array.from({ length: CLUMPS }, (_, c) => Array.from({ length: NS }, (_, i) => {
  const k = c * 100 + i, x = ((i + 0.5 + 0.7 * (rnd(k, 1) - 0.5)) / NS) * 2 - 1;
  return { x, w: (1.15 / NS) * (0.8 + 0.5 * rnd(k, 2)), end: clamp(0.93 - 0.4 * Math.abs(x) ** 1.5 - 0.2 * rnd(k, 3), 0.42, 0.93), shade: 0.42 + 0.5 * rnd(k, 4) + 0.08 * rnd(c, 5), cool: rnd(k, 6), wave: 0.02 + 0.03 * rnd(k, 7), ph: rnd(k, 8) * 6.28, fine: 40 + 50 * rnd(k, 9) };
}));
const rgba = new Uint8Array(W * H * 4), height = new Float32Array(W * H);
for (let y = 0; y < H; y++) for (let px = 0; px < W; px++) {
  const u = (px + 0.5) / W, v = (y + 0.5) / H, c = Math.min(CLUMPS - 1, Math.floor(u * CLUMPS)), x = (u * CLUMPS - c) * 2 - 1;
  let best = null, bh = -1e9, near = null, nd = 1e9;
  for (const s of S[c]) {
    // the strands draw together toward the clump's tip, and each narrows to its own end
    const sx = s.x * (1 - 0.3 * smooth(0.3, 1, v)) + s.wave * Math.sin(v * 5 + s.ph) * smooth(0.1, 0.6, v);
    const w = s.w * lerp(1.6, 0.45, smooth(0.22, s.end, v)) * smooth(s.end, s.end - 0.025, v);
    const h = w > 1e-5 ? 1 - ((x - sx) / w) ** 2 : -1e9;
    if (h > bh) { bh = h; best = s; }
    if (Math.abs(x - sx) < nd) { nd = Math.abs(x - sx); near = s; }
  }
  if (bh <= 0) best = near; // between strands and past their ends: the nearest one's colour, so the cut edge has no fringe of another shade
  const o = (y * W + px) * 4, hh = Math.max(0, bh);
  // solid at the root, across the clump's whole width but for its very edge, where a few strands' sides show
  // a clump's sides are loose strands all the way up, so cards lying over each other meet in strands and not in straight edges
  const sideStrand = 0.5 + 0.5 * Math.sin(x * 61 + 4 * Math.sin(v * 3 + c)), a = clamp(hh * 2.2) * smooth(1.0, 0.78 + 0.12 * sideStrand, Math.abs(x));
  // a strand's shade, fine hairs running along it
  const fine = 0.9 + 0.1 * Math.sin((x + best.wave * Math.sin(v * 5 + best.ph)) * best.fine * 3 + best.ph);
  const shade = clamp(best.shade * (0.74 + 0.26 * Math.sqrt(clamp(hh))) * fine * (0.86 + 0.14 * smooth(0, 0.15, v)) * (1 + 0.08 * smooth(0.5, 1, v)));
  const enc = (l) => Math.round(255 * Math.pow(clamp(l), 1 / 2.2));
  rgba[o] = enc(shade * (0.97 + 0.03 * best.cool)); rgba[o + 1] = enc(shade * 0.99); rgba[o + 2] = enc(shade * (1.06 - 0.05 * best.cool)); rgba[o + 3] = Math.round(255 * a);
  height[y * W + px] = Math.sqrt(clamp(hh)) * (0.6 + 0.4 * best.shade) * fine;
}
const nrm = new Uint8Array(W * H * 3), Hh = (x, y) => height[Math.min(H - 1, Math.max(0, y)) * W + ((x + W) % W)];
for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
  const dx = (Hh(x + 1, y) - Hh(x - 1, y)) * 1.6, dy = (Hh(x, y + 1) - Hh(x, y - 1)) * 0.4;
  let n = [-dx, dy, 1]; const l = Math.hypot(...n); n = n.map((q) => q / l);
  const o = (y * W + x) * 3; nrm[o] = Math.round((n[0] * 0.5 + 0.5) * 255); nrm[o + 1] = Math.round((n[1] * 0.5 + 0.5) * 255); nrm[o + 2] = Math.round((n[2] * 0.5 + 0.5) * 255);
}
const crcT = new Uint32Array(256).map((_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; return c >>> 0; });
const crc = (b) => { let c = 0xffffffff; for (let i = 0; i < b.length; i++) c = crcT[(c ^ b[i]) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
const chunk = (type, data) => { const o = Buffer.alloc(12 + data.length); o.writeUInt32BE(data.length, 0); o.write(type, 4, 'latin1'); Buffer.from(data).copy(o, 8); o.writeUInt32BE(crc(o.subarray(4, 8 + data.length)), 8 + data.length); return o; };
function png(path, ch, bytes) {
  const stride = W * ch, raw = Buffer.alloc((stride + 1) * H);
  for (let y = 0; y < H; y++) Buffer.from(bytes.buffer, bytes.byteOffset + y * stride, stride).copy(raw, y * (stride + 1) + 1);
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(W, 0); ihdr.writeUInt32BE(H, 4); ihdr[8] = 8; ihdr[9] = ch === 4 ? 6 : 2;
  mkdirSync(dirname(path), { recursive: true });
  writeFileSync(path, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ihdr), chunk('IDAT', deflateSync(raw, { level: 9 })), chunk('IEND', Buffer.alloc(0))]));
  console.log('wrote', path);
}
png(join(OUT, 'hair.png'), 4, rgba);
png(join(OUT, 'hair_n.png'), 3, nrm);
