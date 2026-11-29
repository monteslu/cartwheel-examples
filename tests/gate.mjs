// The games' gates (tests/gates.json), run by cartwheel-engine's gate runner
// (deps/cartwheel-engine/tests/gate.mjs) against this repository's builds.
// Arguments pass through:
//
//   node tests/gate.mjs [gate-name ...] [--hosts native,romdev,chromium,wcnative] [--gpu gl|webgpu]
//
// Each gate runs its app on every host it names with the same frame count and
// input script and compares each run with the native one: frames within a
// pixel bound, named debug state exactly. A control run (one frame short, or
// another input) must fail, or the gate could not tell runs apart.
//
// One native run may take 10 minutes here (CW_RUN_TIMEOUT_MS, else the engine's
// runner allows 2): a 3000-frame race on a slower GPU shared with another job
// ran at 22 frames a second and was stopped at frame 2631 of 3000 while it
// still played. CI sets its own limit (an hour, .github/workflows/ci.yml).
import { spawn } from 'node:child_process';
import { join, resolve, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const runner = join(ROOT, 'deps/cartwheel-engine/tests/gate.mjs');
const p = spawn('node', [runner, ...process.argv.slice(2)], { stdio: 'inherit', env: { CW_RUN_TIMEOUT_MS: '600000', ...process.env, CW_PROJECT_ROOT: ROOT } });
p.on('close', (code) => process.exit(code ?? 1));
