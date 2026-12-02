// A sampling loop as one romdev request. Scripts that step a stretch, ask the cart for its debug fields with the
// `fields` debug command, check them and go round again made two or more requests a look; sampleLoop plays the same
// loop inside romdev with input({op:'policy'}), every look in one call.
//
// The frames stay the same as the client loop's. The `fields` command is answered at the start of the cart's next
// frame and that frame then runs (romdev steps until the reply comes), so a client sample is the state `steps` frames
// after the last sample's frame, and one more frame runs after it with the pad as held. sampleLoop reads the fields
// at that same point (a policy look: the cart's own typed values, not the command's printed JSON) and then runs that
// one frame too.
//
//   const { samples, shots } = await sampleLoop(call, {
//     count: 150,                                  // at most this many samples (the old loop's bound)
//     steps: [{ frames: 12 }],                     // per sample: {ports?, frames}; no ports = keep what is held,
//                                                  // ports 'steer' = steer(last sample, args) (see below)
//     stop: (f, i, args, mem) => f.crashes || f.finished,   // end after this sample (the old loop's break)
//     shot: (f, i, args, mem) => (i === 30 ? 'neighborhood' : null),  // screenshot(s) after the sample's frame:
//                                                  // a name or a list of names, saved as <dir>/<name>.png
//     steer: (last, args) => [{ south: true }],    // ports for a 'steer' step from the last sample (or `first`)
//     first: f, args: { goal: 212 },               // the sample before the loop (for steer); constants for all three
//     lib: [moonGeom],                             // more functions the three may call by name
//     keep: ['bike.pos', 'crashes'],               // the fields a sample keeps; default: every debug field, as the
//                                                  // `fields` command answers
//     dir: '/abs/out',
//   });
// stop, shot, steer and lib run in romdev's sandbox: pure functions of their arguments (no closures over the calling
// file); `mem` is an object they share for the whole loop. The caller then runs its checks over `samples` in order,
// as the old loop did on each sample, so a failure names the same sample with the same message.
import { copyFileSync, renameSync } from 'node:fs';
import { join } from 'node:path';

function sampler(a, stop, shot, steer) {
  let n = 0, last = a.first, k = 0, pending = null, ended = false;
  const samples = [], mem = {};
  const step = (s) => (s.ports === 'steer' ? { ports: steer(last, a.args), hold: s.frames } : s.ports ? { ports: s.ports, hold: s.frames } : { hold: s.frames });
  return (f, h, t) => {
    if (k === -1) { // after the sample's own frame: its shots, then the next sample or the end
      k = 0;
      const o = pending ? { shot: true, log: { shot: pending } } : {};
      pending = null;
      if (ended || n >= a.count) return { ...o, stop: true, result: { samples, done: true } };
      return { ...o, ...step(a.steps[k++]) };
    }
    if (t.look === 0) {
      if (a.count < 1) return { stop: true, result: { samples, done: true } };
      return step(a.steps[k++]);
    }
    if (k < a.steps.length) return step(a.steps[k++]);
    // the sample: what the fields command answered at the start of this frame
    const s = {};
    for (const name of a.keep) s[name] = f[name];
    samples.push(s);
    last = s;
    const names = shot ? shot(s, n, a.args, mem) : null;
    pending = names ? [].concat(names) : null;
    ended = !!(stop && stop(s, n, a.args, mem));
    n++;
    k = -1;
    return { hold: 1 }; // the frame the fields command ran
  };
}

const allNames = new WeakMap();

/**
 * @param {(tool: string, args: object) => Promise<any>} call  the script's romdev call (returns the tool's JSON)
 * @param {{count: number, steps: {ports?: any, frames: number}[], keep?: string[], stop?: Function, shot?: Function,
 *   steer?: Function, first?: object, args?: object, lib?: Function[], dir?: string}} o
 * @returns {Promise<{samples: object[], last: object|undefined, shots: {name: string, path: string}[], framesRun: number}>}
 */
export async function sampleLoop(call, o) {
  let keep = o.keep;
  if (!keep) {
    if (!allNames.has(call)) allNames.set(call, (await call('wasm', { op: 'debugState' })).fields.map((f) => f.name));
    keep = allNames.get(call);
  }
  const per = o.steps.reduce((s, x) => s + x.frames, 0) + 1;
  const fn = (f) => (f ? f.toString() : 'null');
  const a = { count: o.count, steps: o.steps, keep, first: o.first ?? null, args: o.args ?? {} };
  const p = await call('input', {
    op: 'policy', release: false, maxFrames: o.count * per + 1, fields: keep,
    script: `(() => {\n${(o.lib || []).map(fn).join('\n')}\nreturn (${sampler.toString()})(${JSON.stringify(a)}, ${fn(o.stop)}, ${fn(o.shot)}, ${fn(o.steer)});\n})()`,
    ...(o.dir ? { shots: { dir: o.dir, prefix: 'sample' } } : {}),
  });
  if (!p.result || !p.result.done) throw new Error(`sampleLoop: the policy ended early: ${JSON.stringify(p.stopped)}`);
  // the shots in order, named as the script asked (the policy names them by frame)
  const names = (p.logs || []).filter((l) => l.log && l.log.shot).map((l) => l.log.shot);
  const shots = [];
  (p.shots || []).filter((s) => s.why === 'script').forEach((s, i) => {
    const [first, ...more] = names[i];
    const path = join(o.dir, `${first}.png`);
    renameSync(s.path, path);
    shots.push({ name: first, path });
    for (const m of more) { copyFileSync(path, join(o.dir, `${m}.png`)); shots.push({ name: m, path: join(o.dir, `${m}.png`) }); }
  });
  const samples = p.result.samples;
  return { samples, last: samples[samples.length - 1], shots, framesRun: p.framesRun };
}
