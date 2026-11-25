// games/racer/tools/driver-shots.mjs: the six drivers on the racer CART through romdev, for a look at their dress and
// their motion. Frames into <out>/<tag>-*.png:
//   pick-<v>       the ride pick, each ride on its turntable (d-pad right between them), pick-ready: P1 readies (the cheer)
//   race-<v>       the chase camera behind ride v, a lap under way on Salt Flats Run (`race 0 1 1 0 0 <v>`)
//   near-<v>-<n>   a close orbit of ride v (`kcam`) while a person drives it: gas held, the stick swung left and right
//   split-<a>      four seats in split screen, the bot driving them (`bot 1`), rides a..a+3
//   studio-<v>-<n> ride v on the grid before the lights, close round its driver from four sides (`kcam`)
// The pad drives like a person: the gas held, the stick eased over and back (ranges, never a request a frame).
//   node games/racer/tools/driver-shots.mjs --tag after [--cart <path>] [--out <dir>] [--gl]
import { ROMDEV_URL } from '../../../tests/lib/romdev-url.mjs';
import { mkdirSync } from 'node:fs';
import { resolve, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '../../..');
const arg = (n, d) => { const i = process.argv.indexOf(n); return i > 0 ? process.argv[i + 1] : d; };
const TAG = arg('--tag', 'shot'), OUT = resolve(arg('--out', join(ROOT, 'out/driver-shots'))), SESSION = 'racer-drivers-' + TAG;
const CART = resolve(arg('--cart', join(ROOT, 'build/cart-wgpu/carts/racer.wasc')));
const GL = process.argv.includes('--gl');
const ONLY = arg('--only', 'pick,studio,race,near,split').split(',');
mkdirSync(OUT, { recursive: true });
const bye = async (code) => {
  try { await fetch(ROMDEV_URL + '/tool/host', { method: 'POST', headers: { 'Content-Type': 'application/json', 'x-romdev-session': SESSION }, body: '{"op":"shutdown"}', signal: AbortSignal.timeout(30000) }); } catch {}
  process.exit(code);
};
const tool = async (name, args) => {
  const r = await fetch(`${ROMDEV_URL}/tool/${name}`, { method: 'POST', headers: { 'Content-Type': 'application/json', 'x-romdev-session': SESSION }, body: JSON.stringify(args) });
  const t = await r.text();
  let j; try { j = JSON.parse(t); } catch { j = t; }
  if (!r.ok || j?.error) { console.error(`romdev ${name}: ${t.slice(0, 400)}`); await bye(3); }
  return j;
};
const rd = async (n) => { const v = await tool('wasm', { op: 'read', name: n }); return v.values ?? v.value; };
const cmd = (text) => tool('wasm', { op: 'command', text });
const step = (frames) => tool('frame', { op: 'step', frames });
const hold = (frames, p0, p1 = {}) => tool('input', { op: 'sequence', steps: [{ input: { ports: [p0, p1] }, frames }] });
const press = async (b) => { await hold(4, { [b]: true }); await hold(26, {}); };
const shot = (name) => tool('frame', { op: 'stepAndShot', frames: 1, path: join(OUT, `${TAG}-${name}.png`) });
/* a person's steering: the stick eased over to a side and back, the gas held all along */
const drive = (lx, frames) => tool('input', { op: 'sequence', steps: [
  { input: { ports: [{ south: true, axes: { lx: lx * 0.4 } }] }, frames: Math.round(frames * 0.25) },
  { input: { ports: [{ south: true, axes: { lx } }] }, frames: Math.round(frames * 0.75) },
] });
/* each ride's driver: the height of the chest in kart space (its seat, models_veh.c, and half a metre) */
const CHEST = [0.65, 0.82, 0.57, 0.5, 0.75, 0.82];
const raceUntilGo = async () => {
  for (let f = 0; f < 900; f += 30) { await hold(30, {}); if (+(await rd('race.phase')) === 2) return true; }
  return false;
};

const l = await tool('loadMedia', { platform: 'wasmcart', path: CART, gpuPower: 'low-power', ...(GL ? { wgpu: false } : {}) });
if (!l.loaded) { console.error(JSON.stringify(l).slice(0, 300)); await bye(3); }
await step(180);
if (ONLY.includes('pick')) {
  await shot('title');
  /* "PRESS (A)", then RACE: pressed until the ride pick is up (the title can take a press to wake) */
  for (let i = 0; i < 6 && +(await rd('ui.mode')) !== 2; i++) { await press('south'); await step(20); }
  await step(40);
  console.log('ride pick: ui.mode', await rd('ui.mode'));
  for (let v = 0; v < 6; v++) {
    if (v) { await press('right'); await step(40); }
    await shot(`pick-${v}`);
  }
  await press('right');                       /* back round to the first */
  await press('south');                       /* "(A) READY": the driver cheers */
  await step(20);
  await shot('pick-ready');
}
if (ONLY.includes('studio')) {
  for (let v = 0; v < 6; v++) {
    await cmd('bot 0');
    await cmd(`race 0 1 1 0 0 ${v}`);
    for (let f = 0; f < 900 && +(await rd('race.loaded')) !== 1; f += 30) await hold(30, {});
    await hold(60, {});
    const c = CHEST[v], views = [[205, 1.45, c + 0.3], [135, 1.45, c + 0.25], [270, 1.4, c + 0.15], [25, 1.5, c + 0.45]];
    for (let n = 0; n < views.length; n++) {
      await cmd(`kcam ${views[n].join(' ')} ${c}`);
      await shot(`studio-${v}-${n}`);
    }
    await cmd('kcam');
  }
}
if (ONLY.includes('race') || ONLY.includes('near')) {
  for (let v = 0; v < 6; v++) {
    await cmd('bot 0');
    await cmd(`race 0 1 1 0 0 ${v}`);
    if (!(await raceUntilGo())) { console.error(`ride ${v}: the race never started`); await bye(1); }
    await drive(0.25, 200); await drive(-0.2, 120);
    if (ONLY.includes('race')) await shot(`race-${v}`);
    if (ONLY.includes('near')) {
      const c = CHEST[v], views = [[25, 2.0, c + 0.5], [160, 2.0, c + 0.3], [90, 1.9, c + 0.25], [300, 2.0, c + 0.55]];
      for (let n = 0; n < views.length; n++) {
        await cmd(`kcam ${views[n].join(' ')} ${c - 0.1}`);
        await drive(n & 1 ? -0.9 : 0.9, 50); /* a hard turn: the arms crossed over at the wheel */
        await shot(`near-${v}-${n}`);
      }
      await cmd('kcam');
    }
  }
}
if (ONLY.includes('split')) {
  for (const a of [0, 2]) {
    await cmd('bot 1');
    await cmd(`race 0 4 1 0 0 ${a}`);
    if (!(await raceUntilGo())) { console.error('split: the race never started'); await bye(1); }
    await step(420);
    await shot(`split-${a}`);
  }
}
console.log('frames in', OUT);
await bye(0);
