// games/racer/tools/driver-float.mjs: nothing on a driver floats. On the racer CART through romdev, a race of all six
// rides (`race 0 0 1`: eight CPU karts), the debug command `kfloat` checks each kart at rest: every part round the driver
// must touch something joined to the kart's body (within 1.5 mm, or passing through it). A part listed in --allow
// (a JSON file of {veh, at} from a run of the code before the change) was already there. The control, `kfloat lift 20`
// (every spike and stud built 20 mm off its surface), must report floating parts on every ride.
//   node games/racer/tools/driver-float.mjs [--cart <path>] [--gl] [--save <json>] [--allow <json>] [--no-control]
import { ROMDEV_URL } from '../../../tests/lib/romdev-url.mjs';
import { readFileSync, writeFileSync } from 'node:fs';
import { resolve, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '../../..');
const arg = (n, d) => { const i = process.argv.indexOf(n); return i > 0 ? process.argv[i + 1] : d; };
const CART = resolve(arg('--cart', join(ROOT, 'build/cart-wgpu/carts/racer.wasc'))), GL = process.argv.includes('--gl'), SESSION = 'racer-driver-float';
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
const race = async () => {
  await cmd('race 0 0 1');
  for (let f = 0; f < 1200; f += 30) { await tool('frame', { op: 'step', frames: 30 }); if (+(await rd('race.loaded')) === 1) return; }
  console.error('the race never loaded'); await bye(1);
};
/* each ride once (eight karts carry the six rides), its floating parts */
const rides = (rep) => { const by = new Map(); for (const k of rep.karts) if (!by.has(k.veh)) by.set(k.veh, k); return [...by.values()].sort((a, b) => a.veh - b.veh); };
const same = (a, b) => a.every((v, i) => Math.abs(v - b[i]) < 0.004);

const l = await tool('loadMedia', { platform: 'wasmcart', path: CART, gpuPower: 'low-power', ...(GL ? { wgpu: false } : {}) });
if (!l.loaded) { console.error(JSON.stringify(l).slice(0, 300)); await bye(3); }
await tool('frame', { op: 'step', frames: 120 });
await race();
const rep = rides(await cmd('kfloat'));
let fail = 0;
const saved = [];
for (const k of rep) {
  const old = ALLOW ? ALLOW.filter((a) => a.veh === k.veh) : [];
  const fresh = k.floating.filter((f) => !old.some((o) => same(o.at, f.at)));
  for (const f of k.floating) saved.push({ veh: k.veh, ...f });
  console.log(`${fresh.length ? 'FAIL' : 'ok  '} ride ${k.veh}: ${k.parts} parts, ${k.n} floating round the driver${ALLOW ? `, ${k.n - fresh.length} of them there before the change` : ''}` +
    (fresh.length ? ': ' + fresh.map((f) => `slot ${f.slot} ${f.tris} tris at [${f.at.join(', ')}]`).join('; ') : ''));
  if (fresh.length) fail++;
}
if (SAVE) writeFileSync(SAVE, JSON.stringify(saved, null, 1));
if (!process.argv.includes('--no-control')) {
  await cmd('kfloat lift 20');
  await race();
  const ctl = rides(await cmd('kfloat'));
  for (const k of ctl) {
    const base = rep.find((b) => b.veh === k.veh);
    const ok = k.n > (base ? base.n : 0);
    console.log(`${ok ? 'ok  ' : 'FAIL'} control, ride ${k.veh}: spikes and studs lifted 20 mm, ${k.n} floating round the driver (${base ? base.n : 0} without)`);
    if (!ok) fail++;
  }
  await cmd('kfloat lift 0');
}
console.log(fail ? `driver-float: ${fail} FAILED` : 'driver-float: ok');
await bye(fail ? 1 : 0);
