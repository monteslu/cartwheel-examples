// Real controller selection, landing ejection and independent Box3D lifecycle.
// node tests/bikemesa-bmx.mjs build/djbike-cart/carts/bikemesa.wasc webgpu
import { ROMDEV_URL } from './lib/romdev-url.mjs';
import assert from 'node:assert/strict';
import {resolve} from 'node:path';
import {mkdir,writeFile} from 'node:fs/promises';
import { sampleLoop } from './lib/romdev-samples.mjs';
const cart=resolve(process.argv[2]),backend=process.argv[3]||'webgpu';
const out=resolve('out/bmx',backend);await mkdir(out,{recursive:true});
async function call(tool,args){
 const r=await fetch(`${ROMDEV_URL}/tool/${tool}`,{method:'POST',headers:{'Content-Type':'application/json','x-romdev-session':`bikemesa-bmx-${backend}`},body:JSON.stringify(args)});
 const j=await r.json();assert(r.ok&&!j.error,JSON.stringify(j));return j;
}
const cmd=async text=>(await call('wasm',{op:'command',text})).reply;
const step=frames=>call('frame',{op:'step',frames});
const hold=buttons=>call('input',{op:'set',ports:[buttons]});
const fields=()=>cmd('fields');
// ranges: each [buttons, frames] held for its frames, the whole list one request
const seq=steps=>call('input',{op:'sequence',steps:steps.map(([b,frames])=>({input:{ports:[b]},frames}))});
const tap=button=>seq([[{[button]:true},2],[{},15]]);
const looks=async o=>(await sampleLoop(call,{dir:out,...o})).samples;
const shot=name=>call('frame',{op:'screenshot',path:resolve(out,name+'.png')});
const clean=f=>{for(const k of ['cw.gpu.errors','cw.three.missing','render.skipped'])assert.equal(f[k],0,k);};
const checks=[];
await call('loadMedia',{platform:'wasmcart',path:cart,deterministicStepMs:16,deterministicSeed:42});
await step(90);await tap('south');await tap('south');await tap('left');await tap('left');
let f=await fields();assert.equal(f['bike.model'],5);assert.equal(f['bike.color'],2);clean(f);await shot('selection');
checks.push('sixth selectable bike defaults to blue');
await cmd('track 1');await seq([[{south:true},280]]);
f=await fields();assert.equal(f.crashes,0);assert.equal(f['alien.gone'],0);assert(f['bike.pos'][0]>4);await shot('riding');
await seq([[{south:true,west:true},2]]);await hold({south:true});
// The original normal hop used to spill him: protect that regression. 20 looks 6 frames apart, one request.
for(const s of await looks({count:20,steps:[{frames:6}],stop:f=>f.crashes!==0||f['alien.gone']!==0||['cw.gpu.errors','cw.three.missing','render.skipped'].some(k=>f[k]!==0)})) {
 f=s;assert.equal(f.crashes,0);
 assert.equal(f['alien.gone'],0,'ordinary hop and landing keep passenger seated');clean(f);
}
assert(f.hops>0);checks.push('ordinary bunny hop retains the passenger');
await cmd('track 1');await seq([[{south:true},280],[{south:true,west:true,right:true},2]]);await hold({south:true,right:true});
let tossed=false;const samples=[];
// up to 60 looks 6 frames apart, one request; the checks run on each look in order as before
for(const s of await looks({count:60,steps:[{frames:6}],stop:f=>f.crashes!==0||!!f['alien.gone']||['cw.gpu.errors','cw.three.missing','render.skipped'].some(k=>f[k]!==0)})) {
 f=s;samples.push(f);
 assert.equal(f.crashes,0,'ejection does not require a rider crash');clean(f);
 if(f['alien.gone']){tossed=true;break;}
}
assert(tossed,'substantial airborne inversion ejects the passenger');
await hold({south:true,left:true});assert(f.hops>0);await shot('ejected');
const first=f['alien.parts'];assert.equal(first.length,56);assert(first.every(Number.isFinite));
await step(24);f=await fields();const second=f['alien.parts'];await shot('flailing');clean(f);
assert(Math.hypot(second[0]-first[0],second[1]-first[1],second[2]-first[2])>.3,'body moves independently');
const angleChange=Math.abs(second[17]-first[17])+Math.abs(second[18]-first[18])+Math.abs(second[19]-first[19]);
assert(angleChange>.05,'articulated arm rotates in Box3D');
await seq([[{south:true},30]]);f=await fields();clean(f);
checks.push('airborne inversion ejection, independent moving body and flailing arm');
// up to 20 rounds of: 20 frames, a tap of (A), a look; one request
if(f['game.state']!==3)for(const s of await looks({count:20,steps:[{frames:20},{ports:[{south:true}],frames:2},{ports:[{}],frames:15}],stop:f=>f['game.state']===3}))f=s;
assert.equal(f['game.state'],3,'rider recovers from the inversion');
await tap('select');f=await fields();assert.equal(f['alien.gone'],1,'checkpoint reset does not replace passenger');assert(f.resets>0);clean(f);await shot('checkpoint-empty');
checks.push('passenger stays behind through checkpoint respawn');
// Stop short of the passenger and let him settle before riding back over him.
const hitsBefore=f['alien.bike_hits'];
await seq([[{east:true},90],[{},60]]);
f=await fields();const settled=f['alien.parts'].slice(0,3);
let contacted=false;
// up to 100 looks 6 frames apart, one request: each look steers toward the alien's lane from the one before it
const steer=(f)=>{const target=Math.max(0,Math.min(3,Math.round(f['alien.parts'][2]/.9+1.5)));const lane=f['race.lanes'][0];return [{south:true,...(target>lane?{down:true}:target<lane?{up:true}:{})}];};
for(const s of await looks({count:100,steps:[{ports:'steer',frames:6}],first:f,steer,args:{hitsBefore},stop:(f,i,a)=>f['alien.bike_hits']>a.hitsBefore||['cw.gpu.errors','cw.three.missing','render.skipped'].some(k=>f[k]!==0)})) {
 f=s;clean(f);
 if(f['alien.bike_hits']>hitsBefore){contacted=true;break;}
}
assert(contacted,'returning bike physically contacts the fallen alien after checkpoint');
await step(12);f=await fields();clean(f);
assert(Math.hypot(...f['alien.parts'].slice(0,3).map((v,i)=>v-settled[i]))>.1,'wheel pushes the fallen alien');
await shot('return-collision');checks.push('returning bike knocks the fallen alien after checkpoint');

await hold({});await cmd('track 2');await step(220);f=await fields();assert.equal(f['alien.gone'],0,'next level restores passenger');assert.equal(f['bike.model'],5);clean(f);await shot('next-level');
checks.push('next level restores passenger in crate');
await cmd('track 1');await seq([[{south:true},280],[{south:true,west:true,right:true},2]]);await hold({south:true,right:true});
let crashed=false;
for(const s of await looks({count:60,steps:[{frames:12}],stop:f=>!!f.crashes})){f=s;if(f.crashes){crashed=true;break;}}
assert(crashed,'BMX can crash with the crate attached');assert.equal(f['alien.gone'],1);
await step(30);f=await fields();assert(f['alien.parts'].every(Number.isFinite));clean(f);await shot('crash');
await tap('select');f=await fields();assert.equal(f['alien.gone'],1);clean(f);
checks.push('3D bike/crate crash and empty-crate recovery');

await writeFile(resolve(out,'report.json'),JSON.stringify({cart,backend,checks,samples,final:f},null,2));
console.log(JSON.stringify({backend,checks}));
await call('host',{op:'shutdown'}); // free the session's host (a host left loaded holds VRAM until romdev evicts it)
