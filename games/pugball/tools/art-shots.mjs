// Pugball's look sheets and launcher art, rendered by the built carts through romdev (GL and WebGPU).
//
//   node games/pugball/tools/art-shots.mjs [--out out/pugball-art/<set>] [--only pug,cat,play,cover,icon,title,shots]
//                                          [--gl-too]
//   node games/pugball/tools/art-shots.mjs --post --out <set> [--art]
//                                          (no romdev: the cover and icon cut from their frames and, with --art,
//                                          the frames written into games/pugball/art; ImageMagick)
//
// pug    the turntable of a pug on parade (front three-quarter, side, face, back, head, profile): PUG_TT on the title
// cat    the cat at kickoff from close by, in front (CPUs only, no HUD: PUG_ART_CAT)
// play   the chase camera in play, HUD on (pugball_auto with PUG_ART_AIPLAY: the first pug plays itself)
// cover  1200x1800 key art: a pug on parade from low in front, the cat behind it (PUG_TT cover), cut from a 4K frame;
//        with --art, games/pugball/art/cover.jpg with the logo laid over its top (ImageMagick)
// icon   512x512: a pug's head (PUG_TT icon), cut from a 1080p frame; --art writes art/icon.png
// title  1920x1080 title screen as the game draws it and its 3840x2160 backdrop with no HUD; --art writes
//        art/title.jpg and art/background.jpg
// shots  1920x1080 play shots, one per stadium named in art.json's labels, each at its frame (--shot-frames:
//        the cat in view); --art writes art/shot-1..4.jpg
//
// Everything goes through romdev in ranges: one call steps a stretch of frames; the host is torn down at exit.
// The server comes from ROMDEV_URL (a GPU pool job sets it), else 127.0.0.1:7331.
import { mkdirSync, existsSync } from 'node:fs';
import { spawnSync } from 'node:child_process';
import { resolve, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '../../..');
const ART = join(ROOT, 'games/pugball/art');
const URL = (process.env.ROMDEV_URL || `http://127.0.0.1:${process.env.ROMDEV_PORT || 7331}`).replace(/\/+$/, '');
const SESSION = process.env.PUG_ART_SESSION || `pugball-art-${process.pid}`;
const arg = (n, d) => { const i = process.argv.indexOf(n); return i > 0 ? process.argv[i + 1] : d; };
const OUT = resolve(ROOT, arg('--out', 'out/pugball-art/now'));
const ONLY = arg('--only', 'pug,cat,play,cover').split(',');
const GL_TOO = process.argv.includes('--gl-too');
const WRITE_ART = process.argv.includes('--art');
const SHOT_FRAMES = arg('--shot-frames', '820,820,680,680').split(',').map(Number); // each shot's frame: the cat in view
const CARTS = resolve(ROOT, arg('--carts', 'build/cart-wgpu/carts'));
mkdirSync(OUT, { recursive: true });

let calls = 0;
const tool = async (name, args) => {
  calls++;
  const r = await fetch(`${URL}/tool/${name}`, { method: 'POST', headers: { 'Content-Type': 'application/json', 'x-romdev-session': SESSION }, body: JSON.stringify(args) });
  const t = await r.text();
  let j; try { j = JSON.parse(t); } catch { j = t; }
  if (!r.ok || j?.error) throw new Error(`romdev ${name}: ${t.slice(0, 500)}`);
  return j;
};
const bye = async () => { try { await tool('host', { op: 'shutdown' }); } catch {} };
const load = async (cart, backend, env, size) => {
  const pairs = Object.entries(env);
  const l = await tool('loadMedia', {
    platform: 'wasmcart', path: join(CARTS, cart), ...(backend === 'gl' ? { wgpu: false } : {}),
    ...(pairs.length ? { firstCommand: 'env ' + pairs.map(([k, v]) => `${k}=${v}`).join(' ') } : {}),
    ...(size ? { preferredSize: { width: size[0], height: size[1] } } : {}),
  });
  if (!l.loaded) throw new Error('load: ' + JSON.stringify(l).slice(0, 300));
};
const shot = async (frames, path) => { await tool('frame', { op: 'stepAndShot', frames, path }); console.log('wrote', path); };
const magick = (...a) => { const r = spawnSync('magick', a, { encoding: 'utf8' }); if (r.status) throw new Error('magick: ' + r.stderr); };

async function run() {
  for (const be of GL_TOO ? ['webgpu', 'gl'] : ['webgpu']) {
    if (ONLY.includes('pug'))
      for (const view of ['front34', 'side', 'face', 'back', 'head', 'profile']) {
        await load('pugball.wasc', be, { PUG_TT: view, PUG_TT_PUG: 2 }, [1280, 720]);
        await shot(150, join(OUT, `${be}-pug-${view}.png`));
      }
    if (ONLY.includes('cat')) {
      await load('pugball_auto.wasc', be, { PUG_STADIUM: 1, PUG_CPU_ONLY: 1, PUG_NO_HUD: 1, PUG_ART_CAT: '"4.4 0.5 1.5 0.2"' }, [1280, 720]);
      await shot(150, join(OUT, `${be}-cat.png`));
    }
    if (ONLY.includes('play')) {
      await load('pugball_auto.wasc', be, { PUG_STADIUM: 1, PUG_ART_AIPLAY: 1 }, [1920, 1080]);
      await shot(420, join(OUT, `${be}-play-a.png`));
      await shot(300, join(OUT, `${be}-play-b.png`));
    }
    if (ONLY.includes('cover')) {
      await load('pugball.wasc', be, { PUG_TT: 'cover', PUG_TT_PUG: 2 }, [3840, 2160]);
      await shot(150, join(OUT, `${be}-cover-4k.png`));
    }
    if (ONLY.includes('icon')) {
      await load('pugball.wasc', be, { PUG_TT: 'icon', PUG_TT_PUG: 2 }, [1920, 1080]);
      await shot(150, join(OUT, `${be}-icon-wide.png`));
    }
    if (ONLY.includes('title')) {
      await load('pugball.wasc', be, {}, [1920, 1080]);
      await shot(240, join(OUT, `${be}-title.png`));
      await load('pugball_auto.wasc', be, { PUG_ART_HOLD: 1, PUG_NO_HUD: 1 }, [3840, 2160]); // the title held, no HUD
      await shot(240, join(OUT, `${be}-background.png`));
    }
    if (ONLY.includes('shots'))
      // art.json's labels: Sunset Sands, Neon Kennel Bowl, Frosty Backyard, Royal Rose Garden
      for (const [k, st, fr] of [[1, 3, SHOT_FRAMES[0]], [2, 2, SHOT_FRAMES[1]], [3, 4, SHOT_FRAMES[2]], [4, 5, SHOT_FRAMES[3]]]) {
        await load('pugball_auto.wasc', be, { PUG_STADIUM: st, PUG_ART_AIPLAY: 1 }, [1920, 1080]);
        await shot(fr, join(OUT, `${be}-shot-${k}.png`));
      }
  }
}
// (--post, no romdev) the cover cut from its 4K frame, the icon from its wide one; with --art, WebGPU's frames
// written into the launcher art
function post() {
  const f = (n) => join(OUT, `webgpu-${n}.png`);
  if (existsSync(f('cover-4k'))) {
    magick(f('cover-4k'), '-gravity', 'center', '-crop', '1440x2160+0+0', '+repage', '-resize', '1200x1800', f('cover-raw'));
    if (WRITE_ART) magick(f('cover-raw'), '(', join(ART, 'logo.png'), '-resize', '1120x', ')', '-gravity', 'north', '-geometry', '+0+70', '-composite', '-quality', '90', join(ART, 'cover.jpg'));
  }
  if (existsSync(f('icon-wide'))) magick(f('icon-wide'), '-gravity', 'center', '-crop', '1080x1080+0+0', '+repage', '-resize', '512x512', f('icon'));
  if (!WRITE_ART) return;
  if (existsSync(f('icon'))) magick(f('icon'), join(ART, 'icon.png'));
  if (existsSync(f('title'))) magick(f('title'), '-quality', '90', join(ART, 'title.jpg'));
  if (existsSync(f('background'))) magick(f('background'), '-quality', '88', join(ART, 'background.jpg'));
  for (let k = 1; k <= 4; k++) if (existsSync(f(`shot-${k}`))) magick(f(`shot-${k}`), '-quality', '88', join(ART, `shot-${k}.jpg`));
  console.log('art written to', ART);
}
if (process.argv.includes('--post')) post();
else {
  try { await run(); } catch (e) { console.error(e.message); await bye(); process.exit(3); }
  await bye();
  console.log(`romdev calls: ${calls}`);
}
