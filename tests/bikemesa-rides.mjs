// bikemesa's ride gates on the cart through romdev, GL and WebGPU, timed from the game's own state instead of
// absolute frame numbers. Each ride in tests/bikemesa-rides.json gets to the start line by the game's state (the
// menus pressed through as the screen comes up, or a start request such as "track 2"), then waits on the debug
// field ride.start (the tick the countdown's GO lands on, known as soon as the countdown begins) and plays its
// input from there: an entry's "at" is in ticks from GO, so the ride's presses land on the same stretch of track
// however long a host spent getting there. The run ends `ticks` after GO and its named state must equal `expect`.
// Every ride's control (its "control": another input, other start requests, or none) runs the same way and must
// miss `expect`, or the gate could not tell a different ride apart. The WebGPU leg must match the GL leg's named
// state exactly (state.hash, bike.pos and every expected field).
//
// Ranges, never a loop over frames: romdev plays each stretch inside the host as one input({op:'policy'}) call (the
// menus with the waits that look at the state every 10 frames, then the ride from GO), so a run is about ten
// requests (a touch tap adds three). The request count is printed for each ride.
//
//   node tests/bikemesa-rides.mjs [ride ...] [--gl | --webgpu | --gpu gl|webgpu]
import { ROMDEV_HOST, ROMDEV_PORT } from './lib/romdev-url.mjs';
import { mkdirSync, readFileSync } from 'node:fs';
import { request } from 'node:http';
import { join, resolve, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const OUT = join(ROOT, 'out', 'bikemesa-rides');
mkdirSync(OUT, { recursive: true });
const argv = process.argv.slice(2);
const only = argv.filter((a, i) => !a.startsWith('--') && argv[i - 1] !== '--gpu');
// --trace N: also print the ride every N ticks (diagnosis: where the bike is when)
// --no-control: the rides alone (tuning a ride's timing; never a gate run)
const NO_CONTROL = argv.includes('--no-control');
const TRACE = argv.includes("--trace") ? +argv[argv.indexOf("--trace") + 1] : 0;
const only2 = only.filter((a) => !/^\d+$/.test(a));
// --gpu gl|webgpu: one backend, as tests/gate.mjs tells a tool gate its axis (the same as --gl or --webgpu)
const GPU = argv.includes('--gpu') ? argv[argv.indexOf('--gpu') + 1] : null;
const BACKENDS = argv.includes('--gl') || GPU === 'gl' ? ['gl'] : argv.includes('--webgpu') || GPU === 'webgpu' ? ['webgpu'] : ['gl', 'webgpu'];
if (GPU && GPU !== 'gl' && GPU !== 'webgpu') { console.log(`FAIL --gpu takes gl or webgpu, not ${GPU}`); process.exit(2); }
const RIDES = JSON.parse(readFileSync(process.env.BIKEMESA_RIDES || join(ROOT, 'tests', 'bikemesa-rides.json'), 'utf8')).filter((r) => !only2.length || only2.includes(r.name));
// a ride by the cart's own touch controls (drawn only in native builds since the hosts draw the on-screen pad) plays
// its "hostPad" input here: the presses the host's pad sends for the same touches, from the same ticks
for (const r of RIDES)
  if (r.hostPad) {
    console.log(`note ${r.name}: on a cart host, as the host pad sends it: ${r.hostPad.note}`);
    Object.assign(r, { input: r.hostPad.input, expect: r.hostPad.expect, control: { ...r.control, input: r.hostPad.controlInput } });
  }
if (only2.length && RIDES.length !== only2.length) { console.log(`FAIL no ride named ${only2.filter((n) => !RIDES.some((r) => r.name === n)).join(', ')}`); process.exit(1); }
const GS = { TITLE: 0, SELECT: 1, COUNT: 2, RIDE: 3, FINISH: 5, CHARACTER: 7 };
const AGENT = process.env.CW_ROMDEV_AGENT || 'bikemesa-rides';

let calls = 0, session = '';
function post(tool, a) {
  calls++;
  const body = JSON.stringify(a);
  return new Promise((ok, fail) => {
    const req = request({ host: ROMDEV_HOST, port: ROMDEV_PORT, path: `/tool/${tool}`, method: 'POST', agent: false,
      headers: { 'Content-Type': 'application/json', 'Content-Length': Buffer.byteLength(body), 'x-romdev-session': session, 'x-romdev-agent': AGENT } }, (res) => {
      let t = '';
      res.setEncoding('utf8');
      res.on('data', (c) => (t += c));
      res.on('end', () => {
        let b;
        try { b = JSON.parse(t); } catch { b = t; }
        if (res.statusCode >= 300 || (b && (b.isError || b.error))) return fail(new Error(`romdev ${tool}: ${t.slice(0, 600)}`));
        if (b && Array.isArray(b.content)) {
          const x = b.content.find((c) => c.type === 'text');
          try { return ok(JSON.parse(x.text)); } catch { return ok(x ? x.text : b); }
        }
        ok(b);
      });
    });
    req.setTimeout(900000, () => req.destroy(new Error(`romdev ${tool}: no reply in 900 s`)));
    req.on('error', fail);
    req.end(body);
  });
}
const shutdown = () => post('host', { op: 'shutdown' }).catch(() => {});
async function state() {
  const st = await post('wasm', { op: 'debugState' });
  const o = {};
  for (const f of st.fields || []) o[f.name] = f.values ?? f.value;
  return o;
}
/** a pad entry ({buttons, axes, pad2..pad4}) as romdev's ports */
function ports(e, n) {
  const one = (s) => {
    const p = {};
    for (const b of (s && s.buttons) || []) p[b === 'back' ? 'select' : b] = true;
    if (s && s.axes) p.axes = s.axes;
    return p;
  };
  const out = [one(e)];
  for (const k of ['pad2', 'pad3', 'pad4'].slice(0, n - 1)) out.push(one(e && e[k]));
  return out;
}
const hold = (steps) => post('input', { op: 'sequence', steps: steps.filter((s) => s.frames > 0) });

/*
 * A run is a plan: ops romdev plays inside the host as one input({op:'policy'}) call, the policy looking at the
 * fields where the old client loop read the state, so the frames and the input are the same as before:
 *   {ports, frames}              hold the pad for that many frames
 *   {until, every, cap, ports}   step `every` frames at a time (the pad held) until the fields meet `until`
 *                                ({gt: {field: v}} or {eq: {field: v}}), looking before each step; past `cap` frames
 *                                the run fails with `err` (and game.state when `state` is set)
 *   {ticks, err}                 the fields' ticks must equal this (a frame that ran other than one tick fails)
 *   {log}                        hand the trace fields back at this look (--trace)
 * A touch ({pointers}) is an input romdev's policy cannot send: the plan is cut there into policy calls, with the
 * pointer requests between them.
 */
function runner(a) {
  const plan = a.plan;
  let i = 0, waited = 0;
  const same = (x, y) => JSON.stringify(x) === JSON.stringify(y);
  const met = (c, f) => c.gt ? Object.entries(c.gt).every(([k, v]) => f[k] > v) : Object.entries(c.eq).every(([k, v]) => same(f[k], v));
  return (f) => {
    let log;
    for (; i < plan.length; i++) {
      const op = plan[i];
      if (op.log !== undefined) { log = { at: op.log, f: a.trace.map((k) => f[k]) }; continue; }
      if (op.ticks !== undefined) {
        if (f.ticks !== op.ticks) return { stop: true, log, result: { error: op.err.replace('$ticks', f.ticks) } };
        continue;
      }
      if (op.until) {
        if (met(op.until, f)) { waited = 0; continue; }
        if (waited >= op.cap) return { stop: true, log, result: { error: op.err + (op.state ? ` (game.state ${f['game.state']})` : '') } };
        waited += op.every;
        return { ports: op.ports, hold: op.every, log };
      }
      i++;
      return { ports: op.ports, hold: op.frames, log };
    }
    return { stop: true, log, result: { done: true } };
  };
}
const TRACE_FIELDS = ['game.state', 'bike.pos', 'bike.velocity', 'bike.angle', 'air.max', 'landings', 'crashes', 'flips', 'race.lanes', 'race.x', 'race.crashes', 'hops', 'checkpoint'];
const traceLine = (tag, at, v) => {
  const x = Object.fromEntries(TRACE_FIELDS.map((k, i) => [k, v[i]]));
  return `  ${tag} +${at}: state ${x["game.state"]} pos ${(x["bike.pos"] || []).map((v) => v.toFixed(1))} vel ${(x["bike.velocity"] || []).map((v) => v.toFixed(1))} ang ${(+x["bike.angle"]).toFixed(2)} air ${x["air.max"]} land ${x.landings} crash ${x.crashes} flips ${x.flips} lanes ${x["race.lanes"]} rx ${(x["race.x"] || []).map((v) => v.toFixed(0))} rc ${x["race.crashes"]} hops ${x.hops} cp ${x.checkpoint}`;
};
/** play a plan: one policy call per stretch between touches; the fields at the end */
async function play(ops, tag) {
  let chunk = [], fields = null;
  const flush = async () => {
    const plan = chunk.filter((o) => !('frames' in o) || o.frames > 0);
    chunk = [];
    if (!plan.length) return;
    const budget = plan.reduce((s, o) => s + (o.frames || 0) + (o.cap || 0), 0) + 1;
    const p = await post('input', {
      op: 'policy', script: `(${runner.toString()})(${JSON.stringify({ plan, trace: TRACE_FIELDS })})`, every: 10, maxFrames: budget, release: false,
      fields: ['game.state', 'ticks', 'ride.start', ...(TRACE ? TRACE_FIELDS : [])],
    });
    for (const l of p.logs || []) if (l.log && l.log.f) console.log(traceLine(tag, l.log.at, l.log.f));
    if (!p.result || p.result.error || !p.result.done) throw new Error(p.result && p.result.error ? p.result.error : `the plan stopped early: ${JSON.stringify(p.stopped)}`);
    fields = p.fields;
  };
  for (const o of ops) {
    if (!o.pointers) { chunk.push(o); continue; }
    await flush();
    for (const q of o.pointers) await post('input', { op: 'pointer', ...q });
  }
  await flush();
  return fields;
}
/** wait (nothing held) until pred holds, looking every 10 frames, at most `cap` frames */
const wait = (until, what, cap, n) => ({ until, every: 10, cap, ports: ports(null, n), state: true, err: `gave up waiting for ${what} after ${cap} frames` });
const pressOps = (p, frames = 3, after = 14) => [{ ports: p, frames }, { ports: p.map(() => ({})), frames: after }];

let view = null; // cw.view: [logical w, h, picture w, h, x, y]: touch positions are the game's logical pixels
const fb = (t) => ({ x: Math.round((view ? view[4] : 0) + t.x * (view ? view[2] / view[0] : 1)), y: Math.round((view ? view[5] : 0) + t.y * (view ? view[3] / view[1] : 1)) });
const tapOps = (t) => {
  const p = fb(t);
  return [{ pointers: [{ id: 1, ...p, left: true, active: true }] }, { ports: ports(null, 1), frames: 3 },
    { pointers: [{ id: 1, ...p, left: false, active: false }] }, { ports: ports(null, 1), frames: 14 }];
};

/** the menus as the screen shows them: the title, each seat's rider, bike, paint and READY, then track 1 */
function menus(m) {
  const n = m.players;
  const all = (on) => Array.from({ length: n }, (_, i) => (on(i) ? { south: true } : {}));
  const ops = [{ ports: ports(null, n), frames: 24 }]; // the title takes a press after 20 ticks
  ops.push(...(m.touch ? tapOps({ x: 480, y: 300 }) : pressOps(all((i) => i === 0))));
  ops.push(wait({ eq: { 'game.state': GS.CHARACTER } }, 'the rider pick', 300, n));
  if (n > 1) ops.push(...pressOps(all((i) => i > 0))); // pads 2.. join
  for (let k = 0; k < 3; k++) ops.push(...pressOps(all(() => true))); // rider, bike, paint: READY
  ops.push(wait({ eq: { 'game.state': GS.SELECT } }, 'the track select', 300, n));
  ops.push({ ports: ports(null, n), frames: 12 }); // the select takes a press after 10 ticks
  ops.push(...(m.touch ? tapOps({ x: 162, y: 156 }) : pressOps(all((i) => i === 0)))); // track 1's tile
  return ops;
}

/**
 * one run: to the start line, then the input from GO for `ticks` ticks; the state at the end. A run with no menus
 * and no start requests (a control that never starts a ride) stays where it is for as long.
 */
async function ride(app, gpu, tag, r) {
  session = `bikemesa-rides-${process.pid}`;
  const n = r.menus ? r.menus.players : (r.startCmds || []).some((c) => /^players 2/.test(c)) ? 2 : Math.max(1, ...(r.input || []).map((e) => (e.pad4 ? 4 : e.pad3 ? 3 : e.pad2 ? 2 : 1)));
  const cart = join(ROOT, 'build', 'cart-wgpu', 'carts', `${app}.wasc`);
  const loaded = await post('loadMedia', { platform: 'wasmcart', path: cart, deterministicSeed: 1, deterministicStepMs: 1000 / 60, gpuPower: 'low-power', wgpu: gpu === 'webgpu' });
  if (loaded.gpu !== gpu) throw new Error(`the cart runs on ${loaded.gpu}, not ${gpu}`);
  try {
    await post('wasm', { op: 'command', text: 'test_run' });
    for (const c of r.startCmds || []) await post('wasm', { op: 'command', text: c });
    const v = (await state())['cw.view'];
    view = Array.isArray(v) && v[0] > 0 ? v : null;
    const starts = !!r.menus || (r.startCmds || []).some((c) => /^track /.test(c));
    let s;
    if (!starts) {
      await hold([{ input: { ports: ports(null, n) }, frames: r.idleFrames }]);
      s = await state();
    } else {
      // the menus and the wait for the countdown, one request (more around a touch)
      const at = await play([...(r.menus ? menus(r.menus) : []), wait({ gt: { 'ride.start': 0 } }, 'the countdown (ride.start)', 1200, n)], tag);
      const go = at['ride.start'], t0 = at.ticks;
      // the input from GO on: entry i held from tick go + at until the next entry (the last to the end)
      const input = (r.input || []).map((e) => ({ ...e, tick: go + e.at }));
      const late = input.filter((e, i) => e.tick < t0 && !(input[i + 1] && input[i + 1].tick <= t0));
      if (late.length && late[0].tick < t0 - 1) throw new Error(`reached the countdown at tick ${t0}, after the input's first entry (tick ${late[0].tick})`);
      const end = go + r.ticks;
      let held = null, touches = new Map();
      const segs = []; // [{entry, from, to}]
      for (let i = 0; i < input.length; i++) {
        const from = Math.max(input[i].tick, t0), to = i + 1 < input.length ? Math.max(input[i + 1].tick, t0) : end;
        if (to > from) segs.push({ e: input[i], from, to });
      }
      if (!segs.length || segs[0].from > t0) segs.unshift({ e: null, from: t0, to: segs.length ? segs[0].from : end });
      // the ride, one request: a touch change sends its pointers first (they reset the held pad)
      const ops = [];
      for (const g of segs) {
        const now = new Map(((g.e && g.e.touches) || []).map((t) => [t.id, t]));
        const changed = [...new Set([...touches.keys(), ...now.keys()])].filter((id) => JSON.stringify(touches.get(id)) !== JSON.stringify(now.get(id)));
        if (changed.length) ops.push({ pointers: changed.map((id) => { const t = now.get(id) || touches.get(id); return { id, ...fb(t), left: now.has(id), active: now.has(id) }; }) });
        touches = now;
        held = g.e;
        if (!TRACE) ops.push({ ports: ports(held, n), frames: g.to - g.from });
        else for (let f = g.from; f < g.to;) {
          const k = Math.min(g.to, (Math.floor((f - go) / TRACE) + 1) * TRACE + go) - f;
          ops.push({ ports: ports(held, n), frames: k });
          f += k;
          if ((f - go) % TRACE === 0) ops.push({ log: f - go });
        }
      }
      if (touches.size) ops.push({ pointers: [...touches.keys()].map((id) => ({ id, ...fb(touches.get(id)), left: false, active: false })) });
      ops.push({ ticks: end, err: `ended on tick $ticks, not GO + ${r.ticks} = ${end}: a frame ran other than one tick` });
      // "until": the ride goes on (the last entry held) until the named state holds, looking every 60 frames, at most "cap"
      // frames more: an end that is a game state (the results) rather than a tick
      if (r.until) ops.push({ until: { eq: r.until }, every: 60, cap: r.cap || 1200, ports: ports(held, n), err: `gave up waiting for ${JSON.stringify(r.until)} ${r.cap || 1200} frames after GO + ${r.ticks}` });
      await play(ops, tag);
      s = await state();
    }
    await post('frame', { op: 'screenshot', path: join(OUT, `${tag}.${gpu}.png`) });
    return s;
  } finally { await shutdown(); }
}

const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);
const misses = (s, expect) => Object.entries(expect).filter(([k, v]) => !same(s[k], v)).map(([k, v]) => `${k} = ${JSON.stringify(s[k])}, expected ${JSON.stringify(v)}`);
let failed = 0, total = 0;
for (const r of RIDES) {
  const problems = [], notes = [];
  const before = calls;
  const legs = {};
  for (const gpu of BACKENDS) {
    try {
      const s = await ride(r.app, gpu, r.name, r);
      legs[gpu] = s;
      for (const m of misses(s, r.expect)) problems.push(`${gpu}: ${m}`);
      if (NO_CONTROL) { notes.push(`${gpu}: ${JSON.stringify(Object.fromEntries(Object.keys(r.expect).map((k) => [k, s[k]])))}`); continue; }
      const c = r.control;
      const cs = await ride(c.app || r.app, gpu, `${r.name}.control`, { ...r, ...c, menus: 'menus' in c ? c.menus : r.menus, startCmds: c.startCmds ?? r.startCmds, input: c.input ?? r.input });
      const cm = misses(cs, r.expect);
      if (!cm.length) problems.push(`CONTROL PASSED (${gpu}): the control meets every expected value`);
      else notes.push(`${gpu} control misses: ${cm.slice(0, 2).join('; ')}`);
    } catch (e) { problems.push(`${gpu}: ${e.message}`); }
  }
  if (legs.gl && legs.webgpu) {
    const keys = ['state.hash', 'bike.pos', 'ride.ticks', ...Object.keys(r.expect)];
    const d = keys.filter((k) => !same(legs.gl[k], legs.webgpu[k]));
    if (d.length) problems.push(`WebGPU vs GL: ${d.map((k) => `${k} ${JSON.stringify(legs.webgpu[k])} vs ${JSON.stringify(legs.gl[k])}`).join('; ')}`);
  }
  total++;
  const n = calls - before;
  if (NO_CONTROL && !problems.length) problems.push('--no-control: no control ran, not a gate result');
  if (problems.length) { failed++; console.log(`FAIL ${r.name} [romdev ${BACKENDS.join('+')}, ${n} requests]\n  ${problems.join('\n  ')}`); }
  else console.log(`ok   ${r.name} [romdev ${BACKENDS.join('+')}, ${n} requests]: ${notes.join('; ')}`);
}
console.log(`${total - failed} of ${total} rides ok, ${calls} romdev requests`);
process.exit(failed ? 1 : 0);
