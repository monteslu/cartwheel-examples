#!/usr/bin/env node
// The riders' hair texture (assets/riders/hair.png, hair_n.png): strands running down the picture (v: root at the top,
// tip at the bottom), tiling across (u). The colour is each strand's own shade over the mesh's colour, the alpha thins
// the strands out toward their tips (the hair's cards are cut by it), the normal map is the strands' round backs.
//
//   node games/bikemesa/tools/riders/hair-tex.mjs
import { deflateSync } from 'node:zlib';
import { writeFileSync, mkdirSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const OUT = process.env.RIDERS_OUT || join(dirname(fileURLToPath(import.meta.url)), '..', '..', 'assets', 'riders');
const W = 256, H = 512, N = 46; // strands across
const rnd = (i, k) => { const x = Math.sin(i * 127.1 + k * 311.7) * 43758.5453; return x - Math.floor(x); };
const clamp = (x, a = 0, b = 1) => (x < a ? a : x > b ? b : x), smooth = (a, b, x) => { const t = clamp((x - a) / (b - a)); return t * t * (3 - 2 * t); };
// strands in clumps: neighbours share a shade and an end, a few stray
const S = Array.from({ length: N }, (_, i) => { const c = Math.floor(i / 4); return { at: (i + 0.5 + 0.5 * (rnd(i, 1) - 0.5)) / N, w: (0.75 + 0.5 * rnd(i, 2)) / N, shade: 0.62 + 0.2 * rnd(c, 3) + 0.18 * rnd(i, 4), warm: rnd(c, 5), end: 0.62 + 0.22 * rnd(c, 6) + 0.1 * rnd(i, 7), wave: 0.004 + 0.006 * rnd(c, 8), ph: rnd(c, 9) * 6.28 }; });
const rgba = new Uint8Array(W * H * 4), height = new Float32Array(W * H);
for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
  const u = (x + 0.5) / W, v = (y + 0.5) / H;
  let best = null, bh = 0, cover = 0;
  for (const s of S) {
    let d = u + s.wave * Math.sin(v * 7 + s.ph) - s.at; d -= Math.round(d);
    // a strand narrows to its end
    const w = s.w * (1 - 0.55 * smooth(0.42, 0.7, v)) * (1 - 0.8 * smooth(s.end - 0.2, s.end, v)), h = Math.max(0, 1 - (d / w) ** 2);
    if (v < s.end && h > bh) { bh = h; best = s; }
    if (v < s.end) cover = Math.max(cover, h);
  }
  const o = (y * W + x) * 4;
  // solid near the roots (the strands lie on each other), open between them toward the tips
  const solid = smooth(0.5, 0.34, v), a = best ? Math.max(solid, smooth(0.25, 0.5, bh)) : solid;
  const shade = best ? best.shade * (0.72 + 0.28 * Math.sqrt(bh)) : 0.45;
  const tip = 1 + 0.1 * smooth(0.5, 1, v), root = 0.8 + 0.2 * smooth(0, 0.12, v), warm = best ? best.warm : 0.5;
  const c = clamp(shade * tip * root);
  const enc = (l) => Math.round(255 * Math.pow(clamp(l), 1 / 2.2));
  rgba[o] = enc(c * (1 + 0.1 * warm)); rgba[o + 1] = enc(c * (0.93 + 0.03 * warm)); rgba[o + 2] = enc(c * (0.86 - 0.04 * warm)); rgba[o + 3] = Math.round(255 * clamp(a));
  height[y * W + x] = Math.sqrt(bh) * (best ? 0.6 + 0.4 * best.shade : 0);
}
const nrm = new Uint8Array(W * H * 3), Hh = (x, y) => height[Math.min(H - 1, Math.max(0, y)) * W + ((x + W) % W)];
for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
  const dx = (Hh(x + 1, y) - Hh(x - 1, y)) * 2.2, dy = (Hh(x, y + 1) - Hh(x, y - 1)) * 0.6;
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
