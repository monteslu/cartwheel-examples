// Run with a simulation-capable engine source build. --matrix exercises
// eight tracks at three speeds twice and a second pair with another ride.
import assert from 'node:assert/strict';
import { execFile } from 'node:child_process';
import { promisify } from 'node:util';
import { mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
import { resolve } from 'node:path';

const engine = resolve(process.env.CARTWHEEL_ENGINE || 'deps/cartwheel-engine');
const exe = resolve(process.env.RACER_EXE || 'build/native/project/games/racer/racer');
const matrix = process.argv.includes('--matrix');
const jobs = Number(process.env.RACER_JOBS || 2);
assert.ok(Number.isInteger(jobs) && jobs >= 1 && jobs <= 8);
mkdirSync('out', { recursive: true });
const out = mkdtempSync(resolve('out/racer-simulation-'));
const cases = [];
for (let map = 0; map < (matrix ? 8 : 1); map++)
  for (let speed = 0; speed < (matrix ? 3 : 1); speed++) cases.push([map, speed, 0]);
if (matrix) cases.push([0, 1, 3]);

async function race([map, speed, ride], trial) {
  const file = resolve(out, [map, speed, ride, trial].join('-') + '.json');
  const command = 'race ' + [map, 0, 1, speed, 0, ride].join(' ');
  const env = { ...process.env, CW_WORKERS: '0' };
  delete env.RACER_NOCLEAN;
  await promisify(execFile)(process.execPath, [resolve(engine, 'tools/run-cart.mjs'), '--app', 'racer',
    '--exe', exe, '--host', 'native', '--simulate', '--start-cmds', command,
    '--frames', '10800', '--state', file], { env, timeout: 120000 });
  const s = JSON.parse(readFileSync(file));
  const finish = s['karts.finish_tick'];
  const result = { command, trial, phase: s['race.phase'], ticks: s['race.ticks'], finish,
    hash: s['sim.hash'], falls: s['karts.falls'] };
  console.log(JSON.stringify(result));
  assert.equal(s['cw.simulation'], 1);
  assert.equal(result.phase, 3, 'race did not finish: ' + file);
  assert.ok(result.ticks > 0 && finish.length === 8 && finish.every(t => t > 0), 'unfinished kart: ' + file);
  return result;
}

let next = 0;
const results = [], failures = [];
console.log('Race evidence in ' + out);
async function worker() {
  while (next < cases.length) {
    const config = cases[next++];
    try {
      const a = await race(config, 1);
      results.push(a);
      if (matrix) {
        const b = await race(config, 2);
        results.push(b);
        assert.deepEqual(b, { ...a, trial: 2 });
      }
    } catch (e) {
      failures.push({ config, error: e.message });
    }
  }
}
await Promise.all(Array.from({ length: Math.min(jobs, cases.length) }, worker));
writeFileSync(resolve(out, 'summary.json'), JSON.stringify({ results, failures }, null, 2));
assert.deepEqual(failures, []);
console.log(results.length + ' headless races passed');
