// Optional offline checks. Run with Node from any folder.
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const assert = require('node:assert/strict');
const root=path.resolve(__dirname,'..');
const read=f=>fs.readFileSync(path.join(root,f),'utf8');
const context=vm.createContext({});
context.window=context;
for(const file of ['assets/source.js','assets/measurement.js','paths.js','stages.js','hardware.js']){
 vm.runInContext(read(file),context,{filename:file});
}
const {SOURCES,MEASURE}=context;
const csv=read('assets/times.csv').trim().split(/\r?\n/);
const keys=csv.shift().split(',');
assert.equal(MEASURE.samples.length,21);
assert.equal(csv.length,21);
for(let i=0;i<csv.length;i++){
 const s=MEASURE.samples[i];
 assert.equal(Number(s.step),i+99);
 csv[i].split(',').forEach((value,j)=>{
  assert.equal(Number(value),Number(s[keys[j]]));
  assert(Number(value)>=0);
 });
}
for(const tank of [true,false]){
 const chapters=context.makePaths(tank);
 const file=tank?'Tank.comp':'Flow.comp';
 const passes=chapters[5].items;
 assert.equal(new Set(passes.map(p=>p.label)).size,tank?14:15);
 for(const it of passes){
  const matches=SOURCES[file].slice(0,it.line).join('\n').matchAll(/PASS\s*==\s*(\d+)/g);
  assert.equal(it.label,'P'+Array.from(matches).at(-1)[1]);
 }
 chapters.forEach(ch=>ch.items.forEach(it=>{
  assert(it.body&&it.note&&it.head);
  assert(SOURCES[it.file][it.line-1]?.trim(),it.file+' line '+it.line);
 }));
 const bytes=chapters[4].items.reduce((total,r)=>total+r.bytes,0);
 assert.equal(bytes,tank?56075072:27325440);
 if(tank){
  assert.equal(chapters[4].items[5].bytes,MEASURE.statsBytes);
  assert.equal(chapters[5].items[1].count,MEASURE.parcels);
  assert.equal(chapters[7].items.length,keys.length-1);
 }
 console.log(tank?'3D':'2D',chapters.reduce((n,c)=>n+c.items.length,0),'steps,',bytes,'bytes');
}
for(let axis=0;axis<3;axis++){
 const t=vm.runInContext('axis='+axis+';transfer()',context);
 assert(Math.abs(t.rows.reduce((sum,r)=>sum+r.weight,0)-1)<1e-6);
 assert.equal(new Set(t.rows.map(r=>r.index)).size,8);
 for(const r of t.rows){
  assert(r.index>=0&&r.index<143360);
  assert.equal(r.addr,32*r.index+4*axis);
 }
}
for(const [file,lines] of Object.entries(SOURCES)){
 const source=path.join(root,file.startsWith('tools/')?'':'..',file);
 if(fs.existsSync(source))assert.equal(fs.readFileSync(source,'utf8').replace(/^\uFEFF/,'').replace(/\r\n/g,'\n').replace(/\n$/,''),lines.join('\n'),'Source changed in '+file);
}
console.log('Passed source, pass, memory, capture and parcel checks.');
