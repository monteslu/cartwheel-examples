// chromite's newcomer gate on the cart through romdev, GL and WebGPU: a newcomer who makes a person's mistakes beats
// level 1, its command craft included, on the default skill and rules.
//
// The newcomer plays by what the screen draws (the craft and the enemy rounds, read from the view.enemies and
// view.rounds fields the world draws them from, and its own ship) and errs as a person does (games/chromite/study.c
// has the same bot in C, with the same numbers):
//   it looks every 6 frames, seeing the rounds twice a frame apart (how they move), and acts on what it saw two
//   looks before: a reaction of 12 to 18 frames, a fifth to a third of a second, guessing most of the way where a
//   round has gone since; it aims at the lowest craft with an error of about 0.7 field units (a craft is 1.4 to 7
//   wide) that it corrects only now and then, a little at a time; it misses one round in ten it could have seen;
//   it holds fire, never self-destructs and never goes for a power-up. It weighs fifteen stick moves over the next
//   36 frames against the rounds it saw, a ram, the aim, and flying low.
// It plays inside romdev as one input({op:'policy'}) call a run: romdev reads the fields every look and runs the
// newcomer below in its sandbox, so a run of about 2,500 looks is about eight requests, not five thousand.
// It beats level 1 when it clears it taking at most one continue (the results card's "{fire} : continue"); a run
// that needs a second continue has hit a wall and stops there.
//
// Legs:
//   study    `study newcomer 20` in the cart: twenty games of level 1 without drawing, one seed each for the
//            newcomer's mistakes. At least 60% must beat it. Control: sw old_boss 1 (the original's first command
//            craft, whose beam fires every frame the ship is under it): at most 10% beat it.
//   pad      the same newcomer at the pad from power-on: it reads the title's prompt ({fire} : launch), launches and
//            plays, on --seeds seeds (default 3; the first with a second pad that pressed Start on the title and then
//            idled: chromite is one player and an idle seat holds nothing up). At least half must beat level 1.
//   control  the pad leg with sw old_boss 1 (the original command craft, the study's control): fewer than half beat it.
//   release  the pad leg on --control-cart: fewer than half beat it. The cart needs the fields the newcomer reads
//            (view.rounds_prev came in v0.21.0, so v0.20.1, the release before the change, cannot be played this way).
//   node tests/chromite-newcomer.mjs [--gl] [--webgpu] [--cart <path>] [--control-cart <path>] [--seeds n]
//                                    [--first-seed n] [--leg study|pad|control|release|all]
// (a run at the pad takes about as long as the play it makes on a slow host: --seeds and --first-seed split the legs)
import { ROMDEV_URL } from './lib/romdev-url.mjs';
import { mkdirSync } from 'node:fs';
import { resolve, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '..'), SESSION = process.env.CHROMITE_SESSION || 'chromite-newcomer';
const OUT = join(ROOT, 'out/chromite-newcomer');
const arg = (n, d) => { const i = process.argv.indexOf(n); return i > 0 ? process.argv[i + 1] : d; };
const CART = resolve(arg('--cart', join(ROOT, 'build/cart-wgpu/carts/chromite.wasc')));
const CONTROL_CART = arg('--control-cart', '') && resolve(arg('--control-cart'));
const BACKENDS = process.argv.includes('--gl') ? ['gl'] : process.argv.includes('--webgpu') ? ['webgpu'] : ['gl', 'webgpu'];
const SEEDS = +arg('--seeds', 3), FIRST = +arg('--first-seed', 1), LEG = arg('--leg', 'all');
const LIMIT = 60 * 60 * 9; /* frames of play a run may take */
const LOOK = 6; /* frames a look: the newcomer looks every 6 frames */
mkdirSync(OUT, { recursive: true });
let requests = 0; /* romdev requests, printed at the end */
const HEADERS = { 'Content-Type': 'application/json', 'x-romdev-session': SESSION, 'x-romdev-agent': process.env.ROMDEV_AGENT || 'chromite-newcomer' };
const bye = async (code) => {
  try { await fetch(ROMDEV_URL+'/tool/host', { method: 'POST', headers: HEADERS, body: '{"op":"shutdown"}', signal: AbortSignal.timeout(30000) }); } catch {}
  process.exit(code);
};
const tool = async (name, args, timeoutMs = 300000) => {
  requests++;
  const r = await fetch(`${ROMDEV_URL}/tool/${name}`, { method: 'POST', headers: HEADERS, body: JSON.stringify(args), signal: AbortSignal.timeout(timeoutMs) });
  const t = await r.text();
  let j; try { j = JSON.parse(t); } catch { j = t; }
  if (!r.ok || j?.error) { console.error(`romdev ${name}: ${t.slice(0, 400)}`); await bye(3); }
  return j;
};
const cmd = async (text) => {
  const j = await tool('wasm', { op: 'command', text });
  const v = j.reply ?? j.result ?? j.value ?? j;
  return typeof v === 'string' ? JSON.parse(v) : v;
};
const step = (frames) => tool('frame', { op: 'step', frames });
/* ranges, not loops: a press is one request, a look is never a request (the newcomer runs inside romdev) */
const seq = (fields, ...steps) => tool('input', { op: 'sequence', ...(fields ? { fields } : {}), steps: steps.map(([p0, frames, p1 = {}]) => ({ input: { ports: [p0, p1] }, frames })) });
const one = (v) => +[].concat(v)[0];
let fail = 0;
const check = (name, ok, detail) => { console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}: ${detail}`); if (!ok) fail++; };

// ── the newcomer: games/chromite/study.c's newcomer_* step for step ──
// newcomerPolicy is sent to romdev as source (input({op:'policy'}) runs it in a sandbox at every look), so it is
// self-contained: everything it uses is inside it. It returns the policy: the fields of a look in, the pad out.
function newcomerPolicy(seed, LIMIT, LOOK) {
const VIEW_N = 24, DELAY_LOOKS = 2, HIST = 4, LEAD = 0.7, AIM_SIGMA = 0.7, AIM_HOLD = 40, MISS = 0.1, HOME_Y = -4.5;
const K = 50 / 60, SPEED = 8 * 0.03 * K, HERO_X = 10, HERO_Y = 7.5;
const clamp = (v, a, b) => Math.min(b, Math.max(a, v));
class Newcomer {
  constructor(seed) {
    this.rng = (Math.imul(seed, 2654435761) + 0x9e3779b9) >>> 0 || 1;
    for (let i = 0; i < 4; i++) this.next();
    this.looks = 0, this.tx = 0, this.hx = 0, this.hy = 0;
    this.en = [], this.rn = [];
    this.aimErr = this.gauss() * AIM_SIGMA;
  }
  next() { let x = this.rng; x ^= x << 13; x >>>= 0; x ^= x >>> 17; x ^= x << 5; return (this.rng = x >>> 0); }
  unit() { return (this.next() >>> 8) / 16777216; }
  gauss() { return (this.unit() + this.unit() + this.unit() - 1.5) * 2; }
  /* gap: ticks between the two views (1 in the study; a host may run more than one tick a frame) */
  see(en, ra, rb, hx, hy, gap = 1) {
    const k = this.looks % HIST, r = [];
    for (let i = 0; i < VIEW_N; i++) {
      const o = [rb[i * 2], rb[i * 2 + 1], 0, -0.2 * K];
      if (o[0] <= 90) {
        let best = 1e9;
        for (let j = 0; j < VIEW_N; j++) {
          if (ra[j * 2] > 90) break;
          const dx = o[0] - ra[j * 2], dy = o[1] - ra[j * 2 + 1], d2 = dx * dx + dy * dy;
          if (d2 < 0.12 * 0.12 * gap * gap || d2 > 0.65 * 0.65 * gap * gap || d2 >= best) continue;
          best = d2, o[2] = dx / gap, o[3] = dy / gap;
        }
      }
      r.push(o);
    }
    this.en[k] = en.slice(), this.rn[k] = r, this.hx = hx, this.hy = hy;
    this.looks++;
  }
  decide() {
    if (this.looks <= DELAY_LOOKS) return [0, 0];
    const k = (this.looks - 1 - DELAY_LOOKS) % HIST, en = this.en[k], rn = this.rn[k], hx = this.hx, hy = this.hy;
    if (this.unit() < 1 / AIM_HOLD) this.aimErr = this.aimErr * 0.4 + this.gauss() * AIM_SIGMA;
    let bx = 99, by = 99;
    for (let i = 0; i < VIEW_N; i++) if (en[i * 2] < 90 && en[i * 2 + 1] > hy + 1 && en[i * 2 + 1] < by) bx = en[i * 2], by = en[i * 2 + 1];
    if (bx < 90) this.tx = bx + this.aimErr;
    const ahead = DELAY_LOOKS * LOOK * LEAD, R = [];
    for (const r of rn) {
      if (r[0] > 90) break;
      if (this.unit() < MISS) continue;
      R.push([r[0] + r[2] * ahead, r[1] + r[3] * ahead, r[2], r[3]]);
    }
    let best = 1e30, sx = 0, sy = 0;
    for (let cx = -2; cx <= 2; cx++)
      for (let cy = -1; cy <= 1; cy++) {
        let mx = cx * 0.5, my = cy;
        const l = Math.hypot(mx, my);
        if (l > 1) mx /= l, my /= l;
        let danger = 0;
        for (let t = 0; t <= 36; t += 3) {
          const x = clamp(hx + mx * SPEED * t, -HERO_X, HERO_X), y = clamp(hy + my * SPEED * t, -HERO_Y, HERO_Y);
          for (const [px, py, vx, vy] of R) {
            const d = Math.abs(px + vx * t - x) + Math.abs(py + vy * t - y);
            if (d < 1.3) danger += (1.3 - d) * (1 - t / 45);
          }
          for (let i = 0; i < VIEW_N; i++) {
            if (en[i * 2] > 90) continue;
            const d = Math.abs(en[i * 2] - x) + Math.abs(en[i * 2 + 1] - y);
            if (d < 2) danger += (2 - d) * 0.5;
          }
        }
        const fx = hx + mx * SPEED * 12, fy = hy + my * SPEED * 12;
        const cost = danger * 10 + Math.abs(fx - this.tx) * 0.3 + Math.abs(fy - HOME_Y) * 0.15;
        if (cost < best) best = cost, sx = mx, sy = my;
      }
    return [sx, sy];
  }
}

/* one look: the game's state and the screen's craft and rounds, the stick for the next look out */
const bot = new Newcomer(seed);
let tpf = 1, lastTick = -1, lastStep = 0; /* ticks a frame, measured: a host can run more than one tick a frame, so a look spans LOOK ticks */
let continues = 0, frames = 0, lastLog = 0, sx = 0, sy = 0, shots = 0, bossAt = -1;
const queue = []; /* the rest of a press in progress: its next holds, no look in between */
/* the stick as a thumb works it: the game's movement actions start past half a tilt (input.cfg's default dead zone, 0.5,
   rescaled to 0..1 above it), so a move of strength s is a tilt of 0.5 + 0.5 s; the study (study.c) hands s to the sim */
const tilt = (s) => (s === 0 ? 0 : Math.sign(s) * (0.5 + 0.5 * Math.abs(s)));
const stick = () => ({ south: true, axes: { lx: tilt(sx), ly: tilt(-sy) } });
const one = (v) => +[].concat(v)[0];
const end = (reached, wall) => ({ stop: true, result: { reached, wall, frames, continues, bossAt } });
return (b) => {
  if (queue.length) return queue.shift();
  if (frames >= LIMIT) return end(false, false);
  const tick = one(b.ticks);
  if (lastTick >= 0 && lastStep > 0 && tick > lastTick) tpf = tpf * 0.8 + ((tick - lastTick) / lastStep) * 0.2;
  lastTick = tick, lastStep = 0;
  const st = one(b['game.state']);
  if (st === 4) {
    /* the results card: under the modern rules it reads "{fire} : continue"; a second one is the wall */
    if (continues >= 1) return end(false, true);
    continues++;
    queue.push({ ports: [{ south: true }, {}], hold: 4 }, { ports: [{}, {}], hold: 20 });
    return { ports: [{}, {}], hold: 90 };
  }
  if (st === 2) { queue.push({ ports: [{}, {}], hold: 4 }); return { ports: [{ start: true }, {}], hold: 4 }; } /* never pauses on purpose */
  if (st !== 1) { frames += LOOK; return { hold: LOOK }; }
  if (one(b.level) >= 2) return end(true, false);
  if (bossAt < 0 && one(b['boss.plates']) >= 0) bossAt = frames;
  const hp = b['hero.pos'];
  /* the rounds a tick apart, as the game kept them (view.rounds_prev is the tick before view.rounds) */
  bot.see(b['view.enemies'], b['view.rounds_prev'], b['view.rounds'], hp[0], hp[1], 1);
  [sx, sy] = bot.decide();
  const n = Math.max(1, Math.round(LOOK / tpf));
  frames += n, lastStep = n;
  const out = { ports: [stick(), {}], hold: n };
  if (frames - lastLog >= 1200) { lastLog = frames; out.log = `f ${frames} ticks ${tick} lives ${one(b.lives)} kills ${one(b.kills)} escapes ${one(b.escapes)} continues ${continues} boss plates ${one(b['boss.plates'])}`; }
  if (++shots % 600 === 0) out.shot = true;
  return out;
};
}

async function load(cart, backend) {
  const l = await tool('loadMedia', { platform: 'wasmcart', path: cart, gpuPower: 'low-power', ...(backend === 'gl' ? { wgpu: false } : {}) });
  if (!l.loaded) { console.error(JSON.stringify(l).slice(0, 300)); await bye(3); }
  await step(150);
}

/* one newcomer from power-on to level 2, a second continue or the clock: about eight requests */
const FIELDS = ['game.state', 'level', 'hero.pos', 'view.enemies', 'view.rounds_prev', 'view.rounds', 'boss.plates', 'ticks', 'lives', 'kills', 'escapes'];
async function play(cart, backend, tag, seed, idle, oldBoss = false) {
  const before = requests;
  await load(cart, backend);
  await cmd('sw rules 0'); /* the default rules, whatever an earlier run saved */
  await cmd(`sw old_boss ${oldBoss ? 1 : 0}`); /* the control plays the original command craft; a switch an earlier run saved never leaks */
  const title = await seq(['game.state'], ...(idle ? [[{}, 4, { start: true }], [{}, 30]] : [[{}, 0]]));
  const titleState = one(title.fields['game.state']);
  await tool('frame', { op: 'stepAndShot', frames: 1, path: join(OUT, `${backend}-${tag}-title.png`) });
  const launch = await seq(['game.state'], [{ south: true }, 4], [{}, 20]); /* the prompt: {fire} : launch */
  const started = one(launch.fields['game.state']);
  /* the whole run in one request: the newcomer looks every LOOK frames inside romdev */
  const p = await tool('input', {
    op: 'policy', script: `(${newcomerPolicy.toString()})(${seed}, ${LIMIT}, ${LOOK})`, fields: FIELDS, every: LOOK, maxFrames: LIMIT * 2,
    shots: { dir: OUT, prefix: `${backend}-${tag}`, end: true },
  }, 3 * 60 * 60 * 1000);
  for (const l of p.logs ?? []) console.log(`  ${backend} ${tag} ${l.log}`);
  if (p.stopped?.reason !== 'script') { console.error(`  ${tag}: the policy ended without the newcomer's verdict: ${JSON.stringify(p.stopped)}`); await bye(3); }
  const r = { titleState, started, ...p.result, lives: one(p.fields.lives), kills: one(p.fields.kills), requests: requests - before, looks: p.looks };
  console.log(`  ${tag}: title ${r.titleState}, launched ${r.started}, level 1 beaten ${r.reached} at ${r.frames} frames (boss at ${r.bossAt}), continues ${r.continues}${r.wall ? ', stopped at a second continue' : ''}, lives ${r.lives}, kills ${r.kills}; ${r.looks} looks in ${r.requests} romdev requests`);
  return r;
}

const beat = (runs) => runs.filter((r) => r.clear >= 0 && r.continues <= 1).length;
for (const backend of BACKENDS) {
  console.log(`--- ${backend}`);
  if (LEG === 'all' || LEG === 'study') {
    await load(CART, backend);
    await cmd('sw old_boss 0');
    const s = (await cmd('study newcomer 20')).runs;
    const n = beat(s), one = s.filter((r) => r.clear >= 0 && r.continues === 0).length;
    const mean = (k) => (s.reduce((a, r) => a + r[k], 0) / s.length).toFixed(1);
    check('study: 20 newcomers beat level 1 taking at most one continue', n >= 12,
      `${n}/20 (${one} on one credit); deaths a run: ${mean('wave_deaths')} in the waves, ${mean('boss_deaths')} at the command craft`);
    await cmd('sw old_boss 1');
    const c = (await cmd('study newcomer 20')).runs, nc = beat(c);
    const meanc = (k) => (c.reduce((a, r) => a + r[k], 0) / c.length).toFixed(1);
    check('control (sw old_boss 1, the original command craft): the same newcomers hit the wall', nc <= 2,
      `${nc}/20 beat it; deaths a run: ${meanc('wave_deaths')} in the waves, ${meanc('boss_deaths')} at the command craft`);
    await cmd('sw old_boss 0');
  }
  if (LEG === 'all' || LEG === 'pad') {
    const runs = [];
    for (let seed = FIRST; seed < FIRST + SEEDS; seed++) runs.push(await play(CART, backend, `newcomer-${seed}`, seed, seed === 1));
    const n = runs.filter((r) => r.reached).length;
    check(`pad: newcomers from power-on (seed 1 beside an idle second pad) beat level 1`, runs.every((r) => r.started === 1) && n * 2 >= SEEDS,
      `${n}/${SEEDS} beat it; continues ${runs.map((r) => r.continues).join(', ')}`);
  }
  if (LEG === 'all' || LEG === 'control') {
    const runs = [];
    for (let seed = FIRST; seed < FIRST + SEEDS; seed++) runs.push(await play(CART, backend, `old-boss-${seed}`, seed, false, true));
    const n = runs.filter((r) => r.reached).length;
    check('control (sw old_boss 1 at the pad, the original command craft): the same newcomers hit the wall', runs.every((r) => r.started === 1) && n * 2 < SEEDS,
      `${n}/${SEEDS} beat it; continues ${runs.map((r) => r.continues).join(', ')}`);
  }
  if ((LEG === 'all' || LEG === 'release') && CONTROL_CART) {
    const runs = [];
    for (let seed = FIRST; seed < FIRST + SEEDS; seed++) runs.push(await play(CONTROL_CART, backend, `release-${seed}`, seed, false));
    const n = runs.filter((r) => r.reached).length;
    check(`control (${CONTROL_CART.split('/').pop()}): the same newcomers hit the wall`, n * 2 < SEEDS,
      `${n}/${SEEDS} beat it; continues ${runs.map((r) => r.continues).join(', ')}`);
  }
}
console.log(`romdev requests: ${requests}`);
console.log(fail ? `${fail} FAILED` : 'all ok');
await bye(fail ? 1 : 0);
