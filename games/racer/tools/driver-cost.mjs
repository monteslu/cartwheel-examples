// games/racer/tools/driver-cost.mjs: what racer's karts cost on the CART through romdev: each ride's draws and triangles,
// near and far (the debug command `kcost`), then the frame time of a race behind one kart and of a four-way split
// (romdev frame({op:'timing'}): wall, CPU and GPU time, p50 and p95). Carts are measured in turn, round after round
// (A, B, A, B), on GL and on WebGPU, so a slow spell of the GPU lands on both. Run it as a timing job, alone on one GPU:
//   node games/racer/tools/driver-cost.mjs --carts <a.wasc>,<b.wasc> [--rounds 2] [--frames 900] [--gl-only|--webgpu-only]
import { ROMDEV_URL } from '../../../tests/lib/romdev-url.mjs';
import { resolve, dirname, join, basename } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '../../..');
const arg = (n, d) => { const i = process.argv.indexOf(n); return i > 0 ? process.argv[i + 1] : d; };
const CARTS = arg('--carts', join(ROOT, 'build/cart-wgpu/carts/racer.wasc')).split(',').map((c) => resolve(c));
const FRAMES = +arg('--frames', 900), ROUNDS = +arg('--rounds', 2), SESSION = 'racer-driver-cost';
const BACKENDS = process.argv.includes('--gl-only') ? ['gl'] : process.argv.includes('--webgpu-only') ? ['webgpu'] : ['webgpu', 'gl'];
const bye = async (code) => {
  try { await fetch(ROMDEV_URL + '/tool/host', { method: 'POST', headers: { 'Content-Type': 'application/json', 'x-romdev-session': SESSION }, body: '{"op":"shutdown"}', signal: AbortSignal.timeout(30000) }); } catch {}
  process.exit(code);
};
const tool = async (name, args) => {
  const r = await fetch(`${ROMDEV_URL}/tool/${name}`, { method: 'POST', headers: { 'Content-Type': 'application/json', 'x-romdev-session': SESSION }, body: JSON.stringify(args) });
  const t = await r.text();
  let j; try { j = JSON.parse(t); } catch { j = t; }
  if (!r.ok || j?.error) { console.error(`romdev ${name}: ${t.slice(0, 600)}`); await bye(3); }
  return j;
};
const rd = async (n) => { const v = await tool('wasm', { op: 'read', name: n }); return v.values ?? v.value; };
const cmd = async (text) => { const r = await tool('wasm', { op: 'command', text }); return r.reply ?? r; };
const go = async () => { for (let f = 0; f < 1200; f += 30) { await tool('frame', { op: 'step', frames: 30 }); if (+(await rd('race.phase')) === 2) return; } console.error('the race never started'); await bye(1); };
const stat = (x) => (x && typeof x === 'object' ? { p50: x.p50, p95: x.p95, mean: x.mean } : x);

const results = [];
for (let round = 0; round < ROUNDS; round++)
  for (const backend of BACKENDS)
    for (const cart of CARTS) {
      const l = await tool('loadMedia', { platform: 'wasmcart', path: cart, gpuPower: 'low-power', gpuTiming: true, ...(backend === 'gl' ? { wgpu: false } : {}) });
      if (!l.loaded) { console.error(JSON.stringify(l).slice(0, 300)); await bye(3); }
      await tool('frame', { op: 'step', frames: 180 });
      if (round === 0) {
        await cmd('race 0 0 1');
        await go();
        const k = await cmd('kcost');
        const by = new Map();
        for (const e of k.karts || []) if (!by.has(e.veh)) by.set(e.veh, e);
        console.log(`kcost ${basename(cart)} ${backend}: ` + [...by.values()].sort((a, b) => a.veh - b.veh).map((e) => `ride ${e.veh} near ${e.near_draws} draws ${e.near_tris} tris, far ${e.far_draws} draws ${e.far_tris} tris`).join('; '));
      }
      for (const [scene, setup] of [['one', ['bot 1', 'race 0 1 1 0 0 0']], ['split4', ['bot 1', 'race 0 4 1 0 0 0']]]) {
        for (const c of setup) await cmd(c);
        await go();
        const t = await tool('frame', { op: 'timing', frames: FRAMES, warmup: 120 });
        const r = t.result ?? t;
        const row = { round, backend, cart: basename(cart), scene, wall: stat(r.wallMs), cpu: stat(r.cpuMs), gpu: stat(r.gpuMs), noisy: r.contention?.noisy, why: r.contention?.reasons };
        results.push(row);
        console.log('timing', JSON.stringify(row));
      }
    }
/* the medians of each cart, scene and backend over the rounds */
for (const backend of BACKENDS)
  for (const scene of ['one', 'split4'])
    for (const cart of CARTS) {
      const rows = results.filter((r) => r.backend === backend && r.scene === scene && r.cart === basename(cart));
      const med = (k, q) => { const v = rows.map((r) => r[k]?.[q]).filter((x) => typeof x === 'number').sort((a, b) => a - b); return v.length ? v[Math.floor(v.length / 2)].toFixed(2) : '-'; };
      console.log(`summary ${backend} ${scene} ${basename(cart)}: wall p50 ${med('wall', 'p50')} p95 ${med('wall', 'p95')}, gpu p50 ${med('gpu', 'p50')} p95 ${med('gpu', 'p95')}, cpu p50 ${med('cpu', 'p50')} ms`);
    }
await bye(0);
