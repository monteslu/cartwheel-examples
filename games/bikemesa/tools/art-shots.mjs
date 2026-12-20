// BikeMesa's launcher art and the README's screenshot, rendered by the built carts through romdev.
//
//   node games/bikemesa/tools/art-shots.mjs [--out out/bikemesa-art] [--only shots,arch,ridges,readme,title,background,cover,icon]
//                                           [--gl] [--art]
//
// shots       1920x1080 play shots with the HUD, one per scene named in art/art.json's labels (the self-playing
//             build rides each: BIKEMESA_START_TRACK, BIKEMESA_AUTORIDE); --art writes art/shot-1..6.jpg
// arch        only the Red Rock Run arch (shot 1)
// ridges      Red Rock Run, Powder Line and Dune Sea (shots 1 to 3)
// survey      all tracks in motion. --tracks 1,2,5 selects a subset.
//             --wide sets the wide camera. --frames 411,435,459 sets the sample frames.
// crossings   only the Candy Comet and Leaf Fall fords (shots 5 and 6)
// readme      the loop on Red Rock Run with the normal gameplay camera; --art writes docs/screenshots/bikemesa.jpg
// title       1920x1080, the title screen as the game draws it; --art writes art/title.jpg
// background  3840x2160, the canyon from far back with no HUD (BIKEMESA_CAM_WIDE); --art writes art/background.jpg
// cover       1200x1800 key art cut from a 4K frame of the rider upside down at the top of Red Rock Run's loop, the whole
//             loop, the track and the canyon in view (BIKEMESA_ART_CAM), the logo
//             laid over its top (ImageMagick); --art writes art/cover.jpg
// icon        512x512: the rider and the bike on Leaf Fall, cut from a 1080p frame; --art writes art/icon.png
//
// Everything goes through romdev in ranges: one call steps a stretch of frames; the host is torn down at exit.
// The server comes from ROMDEV_URL, else 127.0.0.1:7331. --gl renders with GL instead of WebGPU.
import { mkdirSync } from 'node:fs';
import { spawnSync } from 'node:child_process';
import { resolve, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '../../..');
const ART = join(ROOT, 'games/bikemesa/art');
const URL = (process.env.ROMDEV_URL || `http://127.0.0.1:${process.env.ROMDEV_PORT || 7331}`).replace(/\/+$/, '');
const SESSION = `bikemesa-art-${process.pid}`;
const arg = (n, d) => { const i = process.argv.indexOf(n); return i > 0 ? process.argv[i + 1] : d; };
const OUT = resolve(ROOT, arg('--out', 'out/bikemesa-art'));
const ONLY = arg('--only', 'shots,readme,title,background,cover,icon').split(',');
const GL = process.argv.includes('--gl'), WRITE_ART = process.argv.includes('--art');
const CARTS = resolve(ROOT, arg('--carts', 'build/cart-wgpu/carts'));
mkdirSync(OUT, { recursive: true });

const tool = async (name, args) => {
  const r = await fetch(`${URL}/tool/${name}`, { method: 'POST', headers: { 'Content-Type': 'application/json', 'x-romdev-session': SESSION }, body: JSON.stringify(args) });
  const t = await r.text();
  let j; try { j = JSON.parse(t); } catch { j = t; }
  if (!r.ok || j?.error) throw new Error(`romdev ${name}: ${t.slice(0, 500)}`);
  return j;
};
const bye = async () => { try { await tool('host', { op: 'shutdown' }); } catch {} };
const load = async (cart, env, size) => {
  const pairs = Object.entries(env);
  const l = await tool('loadMedia', {
    platform: 'wasmcart', path: join(CARTS, cart), ...(GL ? { wgpu: false } : {}),
    // a fixed step and seed for the 1080p frames (the same frame every run); romdev runs those at 1080p only, so a 4K frame is taken without
    ...(size && size[1] > 1080 ? {} : { deterministicStepMs: 16, deterministicSeed: 42 }),
    ...(pairs.length ? { firstCommand: 'env ' + pairs.map(([k, v]) => `${k}=${v}`).join(' ') } : {}),
    ...(size ? { preferredSize: { width: size[0], height: size[1] } } : {}),
  });
  if (!l.loaded) throw new Error('load: ' + JSON.stringify(l).slice(0, 300));
};
const shot = async (frames, path) => { await tool('frame', { op: 'stepAndShot', frames, path }); console.log('wrote', path); };
const magick = (...a) => { const r = spawnSync('magick', a, { encoding: 'utf8' }); if (r.status) throw new Error('magick: ' + r.stderr); };
const jpg = (from, to, q = 90) => magick(from, '-quality', String(q), to);

// each play shot: its track (art.json's labels, in order) and the frame of the ride it is taken at
const SHOTS = [
  { track: 1, frame: +arg('--f1', 411) },    // Red Rock Run, the sandstone window
  { track: 2, frame: +arg('--f2', 435) },   // Powder Line, the leaning ice
  { track: 5, frame: +arg('--f3', 570) },   // Dune Sea
  { track: 14, frame: +arg('--f4', 640) },  // Big Top Tumble, the circus tents
  { track: 15, frame: +arg('--f5', 1008) }, // Candy Comet
  { track: 6, frame: +arg('--f6', 910) }, // Leaf Fall ford
];
const RIDE = (track) => ({ BIKEMESA_START_TRACK: track, BIKEMESA_AUTORIDE: 1 });

async function survey() {
  const tracks = arg('--tracks', Array.from({length:19}, (_,i) => i+1).join(',')).split(',').map(Number);
  const frames = arg('--frames','411,435,459').split(',').map(Number);
  const wide = process.argv.includes('--wide');
  const read = async name => {
    const v = await tool('wasm', {op:'read', name});
    return Number(v.values ?? v.value);
  };
  let failures = 0;
  for (const track of tracks) {
    await load('bikemesa_auto.wasc', {...RIDE(track), ...(wide ? {BIKEMESA_CAM_WIDE:1} : {})}, [1920,1080]);
    let prev = 0;
    for (const frame of frames) {
      if (!Number.isInteger(frame) || frame <= prev) throw new Error('Expected increasing positive frame numbers');
      await shot(frame-prev, join(OUT, String(track).padStart(2,'0')+'-'+frame+'.png'));
      prev = frame;
    }
    const actual = await read('game.track'), missing = await read('cw.three.missing');
    console.log({track, actual, missing});
    if (missing) console.log(await tool('wasm',{op:'read',name:'cw.three.missing_states'}));
    if (actual !== track || missing !== 0) failures++;
    await bye();
  }
  if (failures) throw new Error(failures+' tracks did not load or had missing shaders');
}
async function run() {
  if (ONLY.includes('survey')) return survey();
  for (let i = 0; i < SHOTS.length; i++) {
    if (!ONLY.includes('shots') && !(i === 0 && ONLY.includes('arch')) && !(i < 3 && ONLY.includes('ridges')) && !(i >= 4 && ONLY.includes('crossings'))) continue;
    await load('bikemesa_auto.wasc', RIDE(SHOTS[i].track), [1920, 1080]);
    await shot(SHOTS[i].frame, join(OUT, `shot-${i + 1}.png`));
    if (WRITE_ART && i !== 3) magick(join(OUT, `shot-${i + 1}.png`), '-sampling-factor', '4:4:4', '-quality', '94', join(ART, `shot-${i + 1}.jpg`));
    else if (WRITE_ART) jpg(join(OUT, `shot-${i + 1}.png`), join(ART, `shot-${i + 1}.jpg`));
  }
  if (ONLY.includes('readme')) {
    await load('bikemesa_auto.wasc', RIDE(1), [1920, 1080]);
    await shot(+arg('--fr', 850), join(OUT, 'readme.png'));
    if (WRITE_ART) jpg(join(OUT, 'readme.png'), join(ROOT, 'docs/screenshots/bikemesa.jpg'), 88);
  }
  if (ONLY.includes('title')) {
    await load('bikemesa.wasc', {}, [1920, 1080]);
    await shot(+arg('--ft', 200), join(OUT, 'title.png'));
    if (WRITE_ART) jpg(join(OUT, 'title.png'), join(ART, 'title.jpg'));
  }
  if (ONLY.includes('background')) {
    await load('bikemesa_auto.wasc', { ...RIDE(1), BIKEMESA_NO_HUD: 1, BIKEMESA_CAM_WIDE: 1 }, [3840, 2160]);
    await shot(+arg('--fb', 900), join(OUT, 'background.png'));
    if (WRITE_ART) jpg(join(OUT, 'background.png'), join(ART, 'background.jpg'), 88);
  }
  if (ONLY.includes('cover')) {
    // the rider upside down at the top of the loop: level with the course and a little below it, so the whole loop,
    // the track under it and the canyon and sky above it are in the frame
    await load('bikemesa_auto.wasc', { ...RIDE(1), BIKEMESA_NO_HUD: 1, BIKEMESA_ART_CAM: `"${arg('--cover-cam', '-2 -1 15 -0.5')}"` }, [3840, 2160]);
    await shot(+arg('--fc', 860), join(OUT, 'cover-4k.png'));
    magick(join(OUT, 'cover-4k.png'), '-crop', `1440x2160+${arg('--cover-x', 860)}+0`, '+repage', '-resize', '1200x1800', join(OUT, 'cover-plain.png')); // two thirds as wide as it is tall, round the loop (--cover-x: its left edge in the 4K frame)
    magick(join(OUT, 'cover-plain.png'), '(', join(ART, 'logo.png'), '-trim', '+repage', '-resize', '1040x', ')', '-gravity', 'north', '-geometry', '+0+90', '-composite', join(OUT, 'cover.png'));
    if (WRITE_ART) jpg(join(OUT, 'cover.png'), join(ART, 'cover.jpg'));
  }
  if (ONLY.includes('icon')) {
    await load('bikemesa_auto.wasc', { ...RIDE(6), BIKEMESA_NO_HUD: 1, BIKEMESA_ART_CAM: `"${arg('--icon-cam', '0.9 0.5 4.4 0.75')}"` }, [1920, 1080]);
    await shot(+arg('--fi', 700), join(OUT, 'icon-1080.png'));
    magick(join(OUT, 'icon-1080.png'), '-gravity', 'center', '-crop', '53.33%x94.8%+0+0', '+repage', '-resize', '512x512!', join(OUT, 'icon.png')); // a square from the frame's middle
    if (WRITE_ART) magick(join(OUT, 'icon.png'), join(ART, 'icon.png'));
  }
}
try { await run(); } finally { await bye(); }
