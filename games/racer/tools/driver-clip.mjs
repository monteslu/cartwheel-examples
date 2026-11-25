// games/racer/tools/driver-clip.mjs: the drivers move without clipping through their karts. On the racer CART through
// romdev, each ride in turn is raced on Salt Flats Run and driven like a person would (the gas held, the stick swung
// over and back, hard turns both ways, a drift, a look back over the shoulder, a brake); the debug command `kclip`
// tests the driver's torso and head, posed as drawn, against the kart's paint, metal and steering wheel every third
// frame. A clipping part listed in --allow (a JSON file from a run of the code before the change) was already there.
// The control, `kfloat lift 300` (every spike and stud built 30 cm off its surface, into the cage), must clip on Rhino.
//   node games/racer/tools/driver-clip.mjs [--cart <path>] [--gl] [--save <json>] [--allow <json>] [--no-control]
import { ROMDEV_URL } from '../../../tests/lib/romdev-url.mjs';
import { readFileSync, writeFileSync } from 'node:fs';
import { resolve, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '../../..');
const arg = (n, d) => { const i = process.argv.indexOf(n); return i > 0 ? process.argv[i + 1] : d; };
const CART = resolve(arg('--cart', join(ROOT, 'build/cart-wgpu/carts/racer.wasc'))), GL = process.argv.includes('--gl'), SESSION = 'racer-driver-clip';
const SAVE = arg('--save'), ALLOW = arg('--allow') ? JSON.parse(readFileSync(arg('--allow'), 'utf8')) : null;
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
const go = async () => {
  for (let f = 0; f < 1200; f += 30) { await tool('input', { op: 'sequence', steps: [{ input: { ports: [{}] }, frames: 30 }] }); if (+(await rd('race.phase')) === 2) return; }
  console.error('the race never started'); await bye(1);
};
/* a person at the wheel: ranges of frames, each with the pad as held (one request) */
const G = { south: true };
const DRIVE = [
  [{ ...G, axes: { lx: 0.3 } }, 40], [{ ...G, axes: { lx: 0.7 } }, 70], [{ ...G, axes: { lx: 0.1 } }, 30], [{ ...G, axes: { lx: -0.6 } }, 60],
  [{ ...G, axes: { lx: -1 } }, 90], [G, 40], [{ ...G, r: true, axes: { lx: 0.8 } }, 110], [G, 30], [{ ...G, r3: true }, 70],
  [{ ...G, r3: true, axes: { lx: -0.5 } }, 50], [G, 40], [{ ...G, axes: { lx: 1 } }, 100], [{ ...G, l: true, axes: { lx: -0.9 } }, 110],
  [{ east: true }, 45], [G, 60], [{ ...G, axes: { lx: -0.4 } }, 50], [{ ...G, axes: { lx: 0.5 } }, 50], [G, 80],
];
const drive = () => tool('input', { op: 'sequence', steps: DRIVE.map(([p, frames]) => ({ input: { ports: [p] }, frames })) });
const same = (a, b) => a.every((v, i) => Math.abs(v - b[i]) < 0.004);

const l = await tool('loadMedia', { platform: 'wasmcart', path: CART, gpuPower: 'low-power', ...(GL ? { wgpu: false } : {}) });
if (!l.loaded) { console.error(JSON.stringify(l).slice(0, 300)); await bye(3); }
await tool('frame', { op: 'step', frames: 120 });
await cmd('bot 0');
let fail = 0;
const saved = [];
const run = async (v) => {
  await cmd(`race 0 1 1 0 0 ${v}`);
  await go();
  await cmd('kclip start 0 3');
  await drive();
  const rep = await cmd('kclip');
  await cmd('kclip off');
  return rep;
};
for (let v = 0; v < 6; v++) {
  const rep = await run(v);
  const old = ALLOW ? ALLOW.filter((a) => a.veh === v) : [];
  const fresh = rep.clipping.filter((c) => !old.some((o) => o.obj === c.obj && same(o.at, c.at)));
  for (const c of rep.clipping) saved.push({ veh: v, ...c });
  console.log(`${fresh.length ? 'FAIL' : 'ok  '} ride ${v}: ${rep.samples} frames tested, ${rep.parts} driver parts against ${rep.kit_tris} kart triangles and the wheel, ${rep.n} clipping` +
    (ALLOW ? ` (${rep.n - fresh.length} as before the change)` : '') + (fresh.length ? ': ' + fresh.map((c) => `${c.obj} part of ${c.tris} tris at [${c.at.join(', ')}] into slot ${c.slot} on ${c.samples} frames`).join('; ') : ''));
  if (rep.samples < 200) { console.log(`FAIL ride ${v}: only ${rep.samples} frames tested`); fail++; }
  if (fresh.length) fail++;
}
if (SAVE) writeFileSync(SAVE, JSON.stringify(saved, null, 1));
if (!process.argv.includes('--no-control')) {
  await cmd('kfloat lift 300');
  const rep = await run(1);
  await cmd('kfloat lift 0');
  const ok = rep.n > 0;
  console.log(`${ok ? 'ok  ' : 'FAIL'} control, ride 1 with its spikes and studs 30 cm out: ${rep.n} clipping parts`);
  if (!ok) fail++;
}
console.log(fail ? `driver-clip: ${fail} FAILED` : 'driver-clip: ok');
await bye(fail ? 1 : 0);
