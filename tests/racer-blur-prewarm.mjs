// racer: the boost's motion blur builds nothing on the frame it first opens. The game gives the engine its blur
// settings in init (cw_post_prewarm), so the warm-up and each race's loading phase build the blur's passes under the
// loading screen: on the built cart through romdev, GL and WebGPU, a solo race with the CPU driving the player's kart,
// the engine's count of pass builds (cw.pass_builds) from the race's start to just after the shutter has opened
// (cam.blur >= 250) rises no more than over the same frames with the blur switched off (sw blur 0: the race builds a
// pass of its own there either way). CONTROL: the engine's CW_TEST_NO_PREWARM=1 (set before the first frame) must
// leave the blur to build on the boost: the count rises more than the baseline, so the check above can fail.
//   node tests/racer-blur-prewarm.mjs [--gl] [--webgpu]
import { ROMDEV_URL } from './lib/romdev-url.mjs';
import { mkdirSync } from 'node:fs';
import { resolve, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { request } from 'node:http';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '..'), SESSION = 'racer-blur-prewarm', OUT = join(ROOT, 'out/racer-blur-prewarm');
const arg = (n, d) => { const i = process.argv.indexOf(n); return i > 0 ? process.argv[i + 1] : d; };
const BACKENDS = process.argv.includes('--gl') ? ['gl'] : process.argv.includes('--webgpu') ? ['webgpu'] : ['gl', 'webgpu'];
const OPEN = 250;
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
  let j; try { j = JSON.parse(r.text); } catch { j = r.text; }
  if (r.status !== 200 || j?.error) { console.error(`romdev ${name}: ${r.text.slice(0, 400)}`); await bye(3); }
  return j;
};
const cmd = async (text, maxFrames = 8) => (await tool('wasm', { op: 'command', text, maxFrames })).reply;
const load = (game, backend, env) => tool('loadMedia', { platform: 'wasmcart', path: join(ROOT, `build/cart-wgpu/carts/${game}.wasc`), gpuPower: 'low-power', ...(backend === 'gl' ? { wgpu: false } : {}) , ...(env ? { firstCommand: `env ${env}` } : {}) });
// step until cam.blur meets the condition, at most `frames`; the frame it stopped at, or false
const until = async (cond, frames, input) => {
  const r = input
    ? await tool('input', { op: 'sequence', steps: [{ input, frames }], stopWhen: { field: 'cam.blur', ...cond }, fields: ['cam.blur'] })
    : await tool('frame', { op: 'step', frames, stopWhen: { field: 'cam.blur', ...cond }, fields: ['cam.blur'] });
  return r.stopped ? r.stopped.frameCount ?? r.stopped.step ?? true : false;
};
const shot = (name) => tool('frame', { op: 'screenshot', path: join(OUT, name) });

const read = async (name) => (await tool('wasm', { op: 'read', name })).value;
async function leg(backend, env, noBlur, frames) {
  await load('racer', backend, env);
  await tool('frame', { op: 'step', frames: 400 });
  await cmd('race 0 1', 600);
  await cmd('bot 1');
  if (noBlur) await cmd('sw blur 0');
  await tool('frame', { op: 'step', frames: 240 });
  const before = await read('cw.pass_builds');
  let opened = false;
  if (frames) await tool('frame', { op: 'step', frames });
  else {
    const r = await tool('frame', { op: 'step', frames: 3600, stopWhen: { field: 'cam.blur', atLeast: OPEN }, fields: ['cam.blur'] });
    opened = r.stopped ? r.framesRun : false;
  }
  await tool('frame', { op: 'step', frames: 30 });
  const after = await read('cw.pass_builds');
  return { opened, before, after, d: after - before };
}
let fails = 0;
const say = (ok, line) => { if (!ok) fails++; console.log(`${ok ? 'ok  ' : 'FAIL'} ${line}`); };
for (const backend of BACKENDS) {
  const r = await leg(backend);
  const b = await leg(backend, null, true, r.opened || 600);
  say(r.opened && r.d <= b.d, `racer ${backend}: the first boost's blur (${r.opened || 'never'} frames in) builds nothing of its own (pass builds +${r.d}, the race without blur +${b.d})`);
  const c = await leg(backend, 'CW_TEST_NO_PREWARM=1');
  say(c.opened && c.d > b.d, `racer ${backend}: control (CW_TEST_NO_PREWARM=1) builds on the boost (+${c.d} against +${b.d}), so the check above can fail`);
}
await bye(fails ? 1 : 0);
