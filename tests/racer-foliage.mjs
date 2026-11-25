// racer's grass, jungle plants and palms sway in the engine's foliage wind, and grass and plants lean away from a kart
// driving through them (each kart is a foliage mover). On the built cart through romdev, GL and WebGPU:
//   1. sway: a race on Overgrowth Temple (plants and palms) and on the fair (grass), at the grid, the game paused
//      (tree_pause 1: the karts and the camera hold still while the wind's clock runs on): over 20 frames at least
//      0.15% of the pixels of each region where foliage stands change (by more than 12 of 255 in a channel);
//      CONTROL: sw foliage 0 (no wind on any layer) must leave each under 0.15%.
//   2. movers: on Overgrowth Temple, P1's pad holding gas from the green light, every kart of the 8 is one of the
//      engine's foliage movers (debug field foliage.movers, cw_foliage_mover_count; the engine's foliage-bend test
//      measures the bend itself). The tracks are walled, so a kart reaches the grass and plants only off a jump or a
//      spin; CONTROL: sw kart_movers 0 must leave 0 movers.
// Frames and native-scale crops for a look are kept in out/racer-foliage.
//   node tests/racer-foliage.mjs [--gl] [--webgpu]
import { ROMDEV_URL } from './lib/romdev-url.mjs';
import { mkdirSync } from 'node:fs';
import { resolve, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { request } from 'node:http';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '..'), SESSION = 'racer-foliage', OUT = join(ROOT, 'out/racer-foliage');
const { readImage, writePng } = await import(join(ROOT, 'deps/cartwheel-engine/tools/lib/png.mjs'));
const arg = (n, d) => { const i = process.argv.indexOf(n); return i > 0 ? process.argv[i + 1] : d; };
const BACKENDS = process.argv.includes('--gl') ? ['gl'] : process.argv.includes('--webgpu') ? ['webgpu'] : ['gl', 'webgpu'];
const MAPS = arg('--maps', '6,2').split(',').map(Number); // Overgrowth Temple, the fair
const DRIVE = +arg('--drive', 150); // frames of gas from the green light
// the regions of each map's grid view where its foliage stands (temple: the jungle floor beyond both walls and the
// palms' crowns; the fair: the grass tufts left and right of the start straight)
const SWAY = { 6: [[0, 340, 1800, 480], [600, 170, 1800, 300]], 2: [[0, 400, 360, 540], [1500, 400, 1920, 520]] };
mkdirSync(OUT, { recursive: true });

let requests = 0;
const post = (name, body) => new Promise((ok, no) => {
  requests++;
  const q = request(`${ROMDEV_URL}/tool/${name}`, { method: 'POST', headers: { 'Content-Type': 'application/json', 'x-romdev-session': SESSION, 'x-romdev-agent': SESSION } }, (res) => {
    let t = '';
    res.setEncoding('utf8');
    res.on('data', (c) => (t += c));
    res.on('end', () => ok({ status: res.statusCode, text: t }));
  });
  q.on('error', no);
  q.end(body);
});
const bye = async (code) => {
  try { await post('host', '{"op":"shutdown"}'); } catch {}
  console.log(`romdev requests: ${requests}`);
  process.exit(code);
};
const tool = async (name, args) => {
  let r;
  try { r = await post(name, JSON.stringify(args)); }
  catch (e) { console.error(`romdev ${name}: ${e.message} (the server is down)`); await bye(3); }
  const sm = /session: ([\w-]+)/.exec(r.text);
  if (sm && sm[1] !== SESSION) { console.error(`romdev ${name}: a reply for session ${sm[1]}, not ${SESSION}: discarded`); await bye(3); }
  let j; try { j = JSON.parse(r.text); } catch { j = r.text; }
  if (r.status !== 200 || j?.error || j?.isError) { console.error(`romdev ${name}: ${r.text.slice(0, 400)}`); await bye(3); }
  return j;
};
const cmd = async (text, maxFrames = 8) => (await tool('wasm', { op: 'command', text, maxFrames })).reply;
const step = (frames) => tool('frame', { op: 'step', frames });
const hold = (frames, p0) => tool('input', { op: 'sequence', steps: [{ input: { ports: [p0, {}] }, frames }] });
const shot = async (name) => { const p = join(OUT, name); await tool('frame', { op: 'screenshot', path: p }); return readImage(p); };
const crop = (img, [x0, y0, x1, y1], name) => {
  const w = x1 - x0, h = y1 - y0, px = new Uint8Array(w * h * 4);
  for (let y = 0; y < h; y++) px.set(img.rgba.subarray(4 * ((y0 + y) * img.w + x0), 4 * ((y0 + y) * img.w + x1)), 4 * y * w);
  writePng(join(OUT, name), w, h, px);
};
function changed(a, b, [x0, y0, x1, y1]) {
  let n = 0, c = 0;
  for (let y = y0; y < y1; y++)
    for (let x = x0; x < x1; x++) {
      const i = 4 * (y * a.w + x);
      n++;
      if (Math.max(Math.abs(a.rgba[i] - b.rgba[i]), Math.abs(a.rgba[i + 1] - b.rgba[i + 1]), Math.abs(a.rgba[i + 2] - b.rgba[i + 2])) > 12) c++;
    }
  return c / n;
}

// a race on that map with one person, at the grid, paused: two frames 20 apart
async function run(backend, map, sw, tag) {
  await tool('loadMedia', { platform: 'wasmcart', path: join(ROOT, 'build/cart-wgpu/carts/racer.wasc'), gpuPower: 'low-power', ...(backend === 'gl' ? { wgpu: false } : {}) });
  await step(300);
  for (const s of sw) await cmd(`sw ${s}`);
  await cmd(`race ${map} 1 3`, 600);
  await step(120);
  await cmd('tree_pause 1', 4);
  await step(90);
  const a = await shot(`m${map}-${backend}-${tag}-a.png`);
  await step(20);
  const b = await shot(`m${map}-${backend}-${tag}-b.png`);
  return { a, b };
}

let fails = 0;
const say = (ok, line) => { if (!ok) fails++; console.log(`${ok ? 'ok  ' : 'FAIL'} ${line}`); };
const pc = (v) => (100 * v).toFixed(2) + '%';
for (const backend of BACKENDS) {
  for (const map of MAPS) {
    const t = `map ${map} ${backend}`;
    const wind = await run(backend, map, [], 'wind'), still = await run(backend, map, ['foliage 0'], 'still');
    crop(wind.a, [0, 540, 960, 1080], `m${map}-${backend}-sway-a.png`), crop(wind.b, [0, 540, 960, 1080], `m${map}-${backend}-sway-b.png`);
    SWAY[map].forEach((r, k) => {
      const w = changed(wind.a, wind.b, r), s = changed(still.a, still.b, r);
      say(w >= 0.0015, `${t}: foliage region ${k} sways (${pc(w)} of its pixels change over 20 paused frames, at least 0.15%)`);
      say(s < 0.0015, `${t}: control (sw foliage 0): region ${k} ${pc(s)} change, under 0.15%, so the sway check can fail`);
    });
  }
  // movers: each kart on the track is one of the engine's foliage movers, following it every tick
  for (const off of [false, true]) {
    await tool('loadMedia', { platform: 'wasmcart', path: join(ROOT, 'build/cart-wgpu/carts/racer.wasc'), gpuPower: 'low-power', ...(backend === 'gl' ? { wgpu: false } : {}) });
    await step(300);
    if (off) await cmd('sw kart_movers 0');
    await cmd('race 6 1 3', 600);
    await step(240);
    await hold(DRIVE, { south: true });
    const n = (await tool('wasm', { op: 'read', name: 'foliage.movers' })).value;
    if (off) say(n === 0, `${backend}: control (sw kart_movers 0): ${n} foliage movers, none, so the movers check can fail`);
    else say(n === 8, `${backend}: a race of 8 karts keeps 8 foliage movers (${n}) while they drive`);
  }
}
await bye(fails ? 1 : 0);
