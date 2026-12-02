// racer on the cart through romdev, GL and WebGPU: a newcomer who is slow still finishes the first race. From the title
// by the screen's own prompts (PRESS (A), RACE, READY, START RACE), then the first race driven the way a first-timer
// drives it: two and a half minutes at the lights before finding the gas, then the gas held, no steering of their own (the steering
// assist keeps the kart on the road). The computer field is home long before, more than 40 s ahead of the player; the
// race must still wait for the player and end with the player over the line. Time is the race's own clock (race.ticks):
// a cart's simulation follows the host's clock, so frames stepped are not race time. Control: sw dnf_any 1 (the race ends 40 s after the first kart
// home, a computer one too, as the game once did) must end the race with the player short of the line.
//   node tests/racer-slow-finish.mjs [--gl] [--webgpu] [--legs slow,control] [--cart <path>]
import { ROMDEV_URL } from './lib/romdev-url.mjs';
import { mkdirSync } from 'node:fs';
import { resolve, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { request } from 'node:http';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '..'), SESSION = process.env.RACER_SESSION || 'racer-slow-finish', OUT = join(ROOT, 'out/racer-slow-finish');
const arg = (n, d) => { const i = process.argv.indexOf(n); return i > 0 ? process.argv[i + 1] : d; };
const CART = resolve(arg('--cart', join(ROOT, 'build/cart-wgpu/carts/racer.wasc')));
const BACKENDS = process.argv.includes('--gl') ? ['gl'] : process.argv.includes('--webgpu') ? ['webgpu'] : ['gl', 'webgpu'];
const LEGS = arg('--legs', 'slow,control').split(',');
mkdirSync(OUT, { recursive: true });
// every exit tears this session's romdev host down, a failed run too: a host left loaded holds the server's memory
const bye = async (code) => {
  try { await fetch(ROMDEV_URL+'/tool/host', { method: 'POST', headers: { 'Content-Type': 'application/json', 'x-romdev-session': SESSION }, body: '{"op":"shutdown"}', signal: AbortSignal.timeout(30000) }); } catch {}
  process.exit(code);
};
// (node:http, not fetch: fetch gives up on a reply that takes five minutes, and the race's policy request runs the whole race)
const post = (name, body) => new Promise((ok, no) => {
  const q = request(`${ROMDEV_URL}/tool/${name}`, { method: 'POST', headers: { 'Content-Type': 'application/json', 'x-romdev-session': SESSION } }, (res) => {
    let t = '';
    res.setEncoding('utf8');
    res.on('data', (c) => (t += c));
    res.on('end', () => ok({ status: res.statusCode, text: t }));
  });
  q.on('error', no);
  q.end(body);
});
const tool = async (name, args) => {
  let r;
  try { r = await post(name, JSON.stringify(args)); }
  catch (e) { console.error(`romdev ${name}: ${e.message} (the server is down)`); await bye(3); }
  const t = r.text;
  let j; try { j = JSON.parse(t); } catch { j = t; }
  if (r.status !== 200 || j?.error) { console.error(`romdev ${name}: ${t.slice(0, 400)}`); await bye(3); }
  return j;
};
const step = (frames) => tool('frame', { op: 'step', frames });
/* ranges, not loops: a press (4 frames down, 26 up) is one request, and it reads the fields named after it */
const press = async (b, fields) => (await tool('input', { op: 'sequence', steps: [{ input: { ports: [{ [b]: true }, {}] }, frames: 4 }, { input: { ports: [{}, {}] }, frames: 26 }], ...(fields ? { fields } : {}) })).fields;
/** a bot that reacts to what the cart shows, run inside romdev in one request (input({op:'policy'})): the script sees the
 * named fields every look, after the frames the last look held */
const policy = async (args) => {
  const r = await tool('input', { op: 'policy', seed: 1, ...args });
  if (r.stopped?.reason !== 'script') { console.error(`romdev policy: ran out (${JSON.stringify(r.stopped)} after ${r.framesRun} frames)`); await bye(3); }
  return r;
};
const M = { MAP: 3, RACE: 6 }, PH_RACE = 2, PH_DONE = 3, TICK_HZ = 60;
let fail = 0;
const check = (name, ok, detail) => { console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}: ${detail}`); if (!ok) fail++; };

async function run(backend, tag, pre) {
  const l = await tool('loadMedia', { platform: 'wasmcart', path: CART, gpuPower: 'low-power', ...(backend === 'gl' ? { wgpu: false } : {}) });
  if (!l.loaded) { console.error(JSON.stringify(l).slice(0, 300)); await bye(3); }
  await step(180);
  if (pre) await tool('wasm', { op: 'command', text: pre });
  await press('south');                                        /* "PRESS (A)" */
  await press('south');                                        /* RACE */
  await press('south');                                        /* "(A) READY" */
  let ui = (await tool('frame', { op: 'step', frames: 30, fields: ['ui.mode', 'ui.map'] })).fields;
  /* the first map, as on a fresh save (romdev keeps the cart's save, which remembers the last map raced) */
  for (let i = 0; i < 12 && ui['ui.mode'] === M.MAP && ui['ui.map'] !== 0; i++) ui = await press('left', ['ui.mode', 'ui.map']);
  if (ui['ui.mode'] === M.MAP) await press('south');           /* "START RACE" */
  /* the new race's own GO: ui.mode turns RACE on the press, while race.phase still holds the demo race's (it runs behind the
   * menus) until the new race has loaded, so its grid or countdown has to be seen first (the old wait sometimes took the
   * demo race's phase and the press of the gas went into the loading and the countdown). A look every 30 frames, for
   * 1500 frames at most, in one request */
  const go = await policy({
    fields: ['ui.mode', 'race.phase'], every: 30, maxFrames: 1530,
    script: `(() => { let fresh = false; return (f, h, t) => {
      if (t.frame === 0) return {};
      const mode = f['ui.mode'], phase = f['race.phase'];
      if (mode === ${M.RACE} && phase < ${PH_RACE}) fresh = true;
      if (mode !== ${M.RACE}) fresh = false;
      if ((fresh && phase === ${PH_RACE}) || t.frame >= 1500) return { stop: true, result: { mode, phase } };
      return {};
    }; })()`,
  });
  let { mode, phase } = go.result;
  if (mode !== M.RACE || phase !== PH_RACE) { console.error(`no race started (mode ${mode}, phase ${phase})`); await bye(3); }
  /* two and a half minutes at the lights (a look at race.ticks every 60 frames), then the gas held until the race is over
   * (a look every 120 frames; 12 minutes of race at most), the pad let go at the end: one request */
  const race = await policy({
    fields: ['race.ticks', 'race.phase', 'karts.finished', 'karts.finish_tick', 'karts.lap'], every: 60, maxFrames: 400 * 60 * TICK_HZ,
    script: `(() => { let gas = false; return (f) => {
      if (!gas) {
        if (f['race.ticks'] < ${150 * TICK_HZ}) return { ports: [{}, {}], hold: 60 };
        gas = true;
        return { ports: [{ south: true }, {}], hold: 120 };
      }
      if (f['race.ticks'] >= ${12 * 60 * TICK_HZ} || f['race.phase'] === ${PH_DONE}) return { stop: true };
      return { hold: 120 };
    }; })()`,
  });
  phase = race.fields['race.phase'];
  const t = race.fields['race.ticks'], fin = race.fields['karts.finished'], ft = race.fields['karts.finish_tick'], lap = race.fields['karts.lap'];
  const cpu = ft.slice(1).filter((v, i) => fin[i + 1]);
  await tool('frame', { op: 'stepAndShot', frames: 1, path: join(OUT, `${backend}-${tag}.png`) });
  return { phase, done: !!fin[0], lap: lap[0], mine: ft[0], firstCpu: cpu.length ? Math.min(...cpu) : 0, secs: t / TICK_HZ };
}

for (const backend of BACKENDS) {
  console.log(`--- ${backend}`);
  if (LEGS.includes('slow')) {
    const r = await run(backend, 'slow');
    check('a slow newcomer finishes the first race', r.phase === PH_DONE && r.done, `race phase ${r.phase} after ${r.secs.toFixed(0)} s, player finished ${r.done} on lap ${r.lap}`);
    check('the computer field was home more than 40 s before the player', r.done && r.firstCpu > 0 && r.mine - r.firstCpu > 40 * TICK_HZ,
      `first computer kart home at ${(r.firstCpu / TICK_HZ).toFixed(1)} s, the player at ${(r.mine / TICK_HZ).toFixed(1)} s`);
  }
  if (LEGS.includes('control')) {
    const c = await run(backend, 'control', 'sw dnf_any 1');
    check('control: sw dnf_any 1, the race ends with the player short of the line', c.phase === PH_DONE && !c.done,
      `race phase ${c.phase} after ${c.secs.toFixed(0)} s, player finished ${c.done} on lap ${c.lap}, first computer kart home at ${(c.firstCpu / TICK_HZ).toFixed(1)} s`);
  }
}
console.log(fail ? `${fail} FAILED` : 'all ok');
await bye(fail ? 1 : 0);
