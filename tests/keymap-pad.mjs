// The games bind no keys: every wasmcart host maps the keyboard to pad 1 with its own keymap, and the game reads the pad.
// racer and bikemesa on the cart through romdev: once riding, the keys the games used to bind themselves (racer W and
// Up for gas, bikemesa Z to pedal), sent as raw keys, must move nothing and must leave P1's prompts on the pad (the
// engine's prompt.devices[0] stays 1); then pad south, as a host's keymap delivers the keyboard's A key, drives off.
// Control: --cart-racer / --cart-bikemesa with a cart from before (v0.36.0) must fail: its raw keys drive and turn the
// prompts to the keyboard.
//   node tests/keymap-pad.mjs [--gl|--webgpu] [--cart-racer <path>] [--cart-bikemesa <path>] [--only racer|bikemesa]
import { ROMDEV_URL } from './lib/romdev-url.mjs';
import { mkdirSync } from 'node:fs';
import { resolve, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '..'), SESSION = process.env.KEYMAP_SESSION || 'keymap-pad', OUT = join(ROOT, 'out/keymap-pad');
const arg = (n, d) => { const i = process.argv.indexOf(n); return i > 0 ? process.argv[i + 1] : d; };
const CARTS = {
  racer: resolve(arg('--cart-racer', join(ROOT, 'build/cart-wgpu/carts/racer.wasc'))),
  bikemesa: resolve(arg('--cart-bikemesa', join(ROOT, 'build/cart-wgpu/carts/bikemesa.wasc'))),
};
const BACKEND = process.argv.includes('--webgpu') ? 'webgpu' : 'gl';
const ONLY = arg('--only', null);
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
const step = (frames) => tool('frame', { op: 'step', frames });
/* ranges, not loops: input held for a stretch of frames, in one request */
const hold = (frames, p0, keys = []) => tool('input', { op: 'sequence', steps: [{ input: { ports: [p0, {}], keys }, frames }] });
const press = async (b, gap = 24) => { await hold(4, { [b]: true }); await hold(gap, {}); };
const shot = (name) => tool('frame', { op: 'stepAndShot', frames: 1, path: join(OUT, `${BACKEND}-${name}.png`) });
let fail = 0;
const check = (name, ok, detail) => { console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}: ${detail}`); if (!ok) fail++; };
const load = async (game) => {
  const l = await tool('loadMedia', { platform: 'wasmcart', path: CARTS[game], gpuPower: 'low-power', ...(BACKEND === 'gl' ? { wgpu: false } : {}) });
  if (!l.loaded) { console.error(JSON.stringify(l).slice(0, 300)); await bye(3); }
};

/* the keys, then the pad: how far each moved P1, and P1's prompt device after the keys */
async function keysThenPad(game, keys, progress) {
  const p0 = await progress();
  await hold(180, {}, keys);
  await hold(2, {});
  const p1 = await progress();
  const dev = +(await rd('prompt.devices'))[0];
  await shot(`${game}-after-keys`);
  await hold(180, { south: true });
  const p2 = await progress();
  await shot(`${game}-after-pad`);
  await hold(2, {});
  return { keys: p1 - p0, pad: p2 - p1, dev };
}

async function racer() {
  await load('racer');
  await step(180);
  await press('south', 26); /* title */
  await press('south', 26); /* RACE */
  await press('south', 26); /* READY */
  await step(30);
  if (+(await rd('ui.mode')) === 2) await press('south', 26); /* START NOW */
  await step(30);
  if (+(await rd('ui.mode')) === 3) await press('south', 26); /* the map: START RACE */
  /* a race seen from its start: every 30 frames for at most 1500 the race screen (ui.mode 6) before the flag, then the
     flag. Ranges, not loops: the looks run inside romdev, one input({op:'policy'}) call (the pad left as it is) */
  const w = await tool('input', { op: 'policy', every: 30, maxFrames: 1500 + 30, fields: ['ui.mode', 'race.phase'], release: false,
    script: `(() => { let phase = 0, fresh = false; return (k, h, t) => {
      if (t.look > 0) { const mode = +k['ui.mode']; phase = +k['race.phase']; if (mode === 6 && phase < 2) fresh = true; if (mode !== 6) fresh = false; }
      const r = { phase, fresh };
      return (fresh && phase === 2) || t.frame >= 1500 ? { stop: true, result: r } : { result: r };
    }; })()` });
  const { phase, fresh } = w.result;
  check('racer: the race is on', fresh && phase === 2, `phase ${phase}`);
  const r = await keysThenPad('racer', ['w', 'up'], async () => (await rd('karts.prog'))[0]);
  check('racer: raw W / Up (its old gas keys) move nothing', r.keys < 5, `progress ${r.keys.toFixed(1)}`);
  check('racer: P1\'s prompts stay on the pad after a raw key', r.dev === 1, `prompt.devices[0] ${r.dev}`);
  check('racer: pad south (the keymap\'s A key) drives off', r.pad > 150, `progress ${r.pad.toFixed(1)}`);
}

async function bikemesa() {
  await load('bikemesa');
  await step(60);
  await press('south'); /* title */
  for (let i = 0; i < 3; i++) await press('south'); /* rider, bike, paint: READY */
  await step(40);
  if (+(await rd('game.state')) === 7) await press('south');
  await step(60);
  if (+(await rd('game.state')) === 1) await press('south'); /* track 1 */
  /* riding, looked for every 30 frames for at most 600, in one step romdev stops at it */
  const state = +(await tool('frame', { op: 'step', frames: 600, stopWhen: { field: 'game.state', equals: 3, every: 30 }, fields: ['game.state'] })).fields['game.state'];
  await step(240); /* the 3-2-1 */
  check('bikemesa: riding', state === 3, `game.state ${state}`);
  const r = await keysThenPad('bikemesa', ['z'], async () => (await rd('bike.pos'))[0]);
  check('bikemesa: raw Z (its old pedal key) moves nothing', Math.abs(r.keys) < 0.5, `moved ${r.keys.toFixed(2)} m`);
  check('bikemesa: P1\'s prompts stay on the pad after a raw key', r.dev === 1, `prompt.devices[0] ${r.dev}`);
  check('bikemesa: pad south (the keymap\'s A key) pedals', r.pad > 5, `moved ${r.pad.toFixed(2)} m`);
}

if (!ONLY || ONLY === 'racer') await racer();
if (!ONLY || ONLY === 'bikemesa') await bikemesa();
console.log(fail ? `keymap-pad: ${fail} failed` : 'keymap-pad: ok');
await bye(fail ? 1 : 0);
