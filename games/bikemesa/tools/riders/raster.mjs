// A CPU contact sheet of triangle soups (no GPU, no window): a z-buffered rasteriser with a key light, a fill and a rim.
// For looking at a rider while it is being made; the game's own look is checked in the game.
import { writeFileSync } from 'node:fs';
import { deflateSync } from 'node:zlib';
const norm = (a) => { const l = Math.hypot(...a) || 1; return a.map((x) => x / l); };
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
/** parts: [{pos, nrm, col (rgb linear per vertex), idx, rough}] ; views: [{dir, center, span, name}] ; writes a png */
export function sheet(parts, views, path, SIZE = 640, cols = Math.min(4, views.length)) {
  const rows = Math.ceil(views.length / cols), OW = SIZE * cols, OH = SIZE * rows, rgb = Buffer.alloc(OH * (OW * 3 + 1));
  views.forEach((v, vi) => {
    const d = norm(v.dir), up0 = Math.abs(d[1]) > 0.9 ? [0, 0, -1] : [0, 1, 0];
    const r = norm([up0[1] * d[2] - up0[2] * d[1], up0[2] * d[0] - up0[0] * d[2], up0[0] * d[1] - up0[1] * d[0]]);
    const u = [d[1] * r[2] - d[2] * r[1], d[2] * r[0] - d[0] * r[2], d[0] * r[1] - d[1] * r[0]];
    const W = SIZE, img = new Float32Array(W * W * 3), zb = new Float32Array(W * W).fill(-Infinity);
    for (let i = 0; i < W * W; i++) { const g = 0.2 + 0.12 * (1 - Math.floor(i / W) / W); img[i * 3] = g * 0.8; img[i * 3 + 1] = g * 0.85; img[i * 3 + 2] = g; }
    const sc = (W * 0.94) / v.span, fc = v.center;
    const key = norm([d[0] + 0.5 * r[0] + 0.6 * u[0], d[1] + 0.5 * r[1] + 0.6 * u[1], d[2] + 0.5 * r[2] + 0.6 * u[2]]), fill = norm([d[0] - r[0], d[1] - r[1] + 0.2, d[2] - r[2]]);
    for (const P of parts) {
      const { pos, nrm, col, idx } = P, rough = P.rough ?? 0.9;
      for (let k = 0; k < idx.length; k += 3) {
        const I = [idx[k], idx[k + 1], idx[k + 2]];
        const s = I.map((i) => { const q = [pos[i * 3] - fc[0], pos[i * 3 + 1] - fc[1], pos[i * 3 + 2] - fc[2]]; return [W / 2 + dot(q, r) * sc, W / 2 - dot(q, u) * sc, dot(q, d)]; });
        const ar = (s[1][0] - s[0][0]) * (s[2][1] - s[0][1]) - (s[2][0] - s[0][0]) * (s[1][1] - s[0][1]);
        if (ar >= 0 && !P.double) continue;
        if (ar === 0) continue;
        const x0 = Math.max(0, Math.floor(Math.min(s[0][0], s[1][0], s[2][0]))), x1 = Math.min(W - 1, Math.ceil(Math.max(s[0][0], s[1][0], s[2][0])));
        const y0 = Math.max(0, Math.floor(Math.min(s[0][1], s[1][1], s[2][1]))), y1 = Math.min(W - 1, Math.ceil(Math.max(s[0][1], s[1][1], s[2][1])));
        for (let y = y0; y <= y1; y++) for (let x = x0; x <= x1; x++) {
          const px = x + 0.5, py = y + 0.5;
          const w0 = ((s[1][0] - px) * (s[2][1] - py) - (s[2][0] - px) * (s[1][1] - py)) / ar;
          const w1 = ((s[2][0] - px) * (s[0][1] - py) - (s[0][0] - px) * (s[2][1] - py)) / ar, w2 = 1 - w0 - w1;
          if (w0 < 0 || w1 < 0 || w2 < 0) continue;
          const z = w0 * s[0][2] + w1 * s[1][2] + w2 * s[2][2];
          if (z <= zb[y * W + x]) continue;
          zb[y * W + x] = z;
          let n = norm([0, 1, 2].map((c) => w0 * nrm[I[0] * 3 + c] + w1 * nrm[I[1] * 3 + c] + w2 * nrm[I[2] * 3 + c]));
          if (dot(n, d) < 0 && P.double) n = n.map((q) => -q);
          const h = norm([key[0] + d[0], key[1] + d[1], key[2] + d[2]]);
          const spec = Math.pow(Math.max(0, dot(n, h)), 4 + (1 - rough) * 80) * (1 - rough) * 0.5;
          const lit = 0.22 + 0.78 * Math.max(0, dot(n, key)) + 0.2 * Math.max(0, dot(n, fill));
          for (let c = 0; c < 3; c++) img[(y * W + x) * 3 + c] = (w0 * col[I[0] * 3 + c] + w1 * col[I[1] * 3 + c] + w2 * col[I[2] * 3 + c]) * lit + spec;
        }
      }
    }
    const ox = (vi % cols) * SIZE, oy = Math.floor(vi / cols) * SIZE;
    for (let y = 0; y < SIZE; y++) for (let x = 0; x < SIZE; x++) for (let k = 0; k < 3; k++) {
      const l = Math.max(0, img[(y * SIZE + x) * 3 + k]), s = l <= 0.0031308 ? l * 12.92 : 1.055 * Math.pow(l, 1 / 2.4) - 0.055;
      rgb[(oy + y) * (OW * 3 + 1) + 1 + (ox + x) * 3 + k] = Math.min(255, Math.round(s * 255));
    }
  });
  const crc = (b) => { let c = ~0; for (const x of b) { c ^= x; for (let k = 0; k < 8; k++) c = (c >>> 1) ^ (0xedb88320 & -(c & 1)); } return ~c >>> 0; };
  const chunk = (type, data) => { const l = Buffer.alloc(4); l.writeUInt32BE(data.length); const td = Buffer.concat([Buffer.from(type), data]); const c = Buffer.alloc(4); c.writeUInt32BE(crc(td)); return Buffer.concat([l, td, c]); };
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(OW, 0); ihdr.writeUInt32BE(OH, 4); ihdr[8] = 8; ihdr[9] = 2;
  writeFileSync(path, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ihdr), chunk('IDAT', deflateSync(rgb)), chunk('IEND', Buffer.alloc(0))]));
}
