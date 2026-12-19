'use strict';
const $=sel=>document.querySelector(sel);
const all=sel=>Array.from(document.querySelectorAll(sel));
const pad=n=>String(n).padStart(2,'0');
const colors=['#62e7c6','#83bafd','#b8a1ff','#f3b578','#f1f6fc','#9cafc3'];
const frames=['assets/frame.png','assets/lab.png'].map(path=>{const im=new Image();im.src=path;return im});
const order=()=>[0,1,2,8,3,9,4,5,6,7].filter(i=>path()[i]);
const labs=[makePaths(true),makePaths(false)];
let tank=true,chap=0,step=0,id=MEASURE.parcel,sample=-1,playing=!matchMedia('(prefers-reduced-motion: reduce)').matches,rate=1,elapsed=0,time=0;
const path=()=>labs[tank?0:1],current=()=>path()[chap],item=()=>current().items[step];
function ink(i){
 if(chap===8)return colors[i<4?0:i<6?1:i<9?2:3];
 if(chap===9)return colors[0];
 if(chap===0)return colors[[0,1,2,3,3,2,0][i]];
 if(chap===4)return colors[current().items[i].tex?0:2];
 if(chap===5)return colors[{'Per step':2,'On draw':0,'On demand':3}[current().items[i].phase]];
 if(chap===7)return colors[i<14?2:3];
 return colors[[0,0,1,2,3,2,0,2][chap]];
}
function address(){
 const x=tank?id:id%512,y=tank?0:Math.floor(id/512);
 const w=tank?128:16,local=x%w+(y%8)*w;
 return {x,y,group:tank?num(Math.floor(id/128)):Math.floor(x/16)+', '+Math.floor(y/8),local,warp:Math.floor(local/32),lane:local%32,offset:id*32};
}
function micros(i){
 const data=MEASURE.samples.map(r=>Number(r[timeNames[i]]));
 return sample<0?data.sort((a,b)=>a-b)[Math.floor(data.length/2)]:data[sample];
}
function button(label,fn,parent){
 const b=document.createElement('button');b.textContent=label;b.onclick=fn;parent.append(b);return b;
}
function selectChapter(i,n=0){
 chap=i;step=n;elapsed=0;
 $('.stage').classList.toggle('overview',i===0);
 const c=current();
 $('#tabs').replaceChildren();
 order().forEach(k=>{
   const ch=path()[k];
   const b=button(ch.name,()=>{selectChapter(k);if($('#tabs').scrollWidth>$('#tabs').clientWidth) $('#tabs .active').scrollIntoView({block:'nearest',inline:'center'})},$('#tabs'));
   if(k===i){b.className='active';b.setAttribute('aria-current','page')}
 });
 $('#title').textContent=c.title;$('#intro').textContent=c.subtitle;
 $('#count').textContent=c.items.length+' steps';
 $('#steps').replaceChildren();$('#ticks').replaceChildren();
 c.items.forEach((it,k)=>{
   const go=()=>focusStep(k);
   const s=button(it.head,go,$('#steps'));
   const badge=document.createElement('span');badge.textContent=(i===5||i===7)?it.label:pad(k+1);s.prepend(badge);
   const tick=button('',go,$('#ticks'));tick.title=it.head;tick.setAttribute('aria-label',it.head);
 });
 const opt=$('#options');opt.replaceChildren();
 if(i===3){
   opt.innerHTML='<label>'+(tank?'Parcel':'Cell')+' ID <input id="parcel" type="number" min="0" max="'+(tank?368639:147455)+'" value="'+id+'"></label>';
   const change=v=>{id=Math.max(0,Math.min(tank?368639:147455,Math.floor(Number(v)||0)));$('#parcel').value=id;focusStep(2)};
   $('#parcel').onchange=e=>change(e.target.value);
   $('#parcel').onkeydown=e=>{if(e.key==='Enter')e.target.blur()};
   button(tank?'Captured ID':'Centre',()=>change(tank?MEASURE.parcel:73984),opt);
   button('Another ID',()=>change(Math.floor(Math.random()*(tank?368640:147456))),opt);
 }else if(i===9){
   const label=document.createElement('span');label.textContent='Velocity axis';opt.append(label);
   for(let j=0;j<3;j++){
     const b=button('XYZ'[j],()=>{axis=j;focusStep(step);all('#options button').forEach((k,n)=>k.setAttribute('aria-pressed',n===axis))},opt);
     b.setAttribute('aria-pressed',j===axis);
   }
 }else if(i===7){
   opt.innerHTML='<select aria-label="Timing sample" id="sample"><option value="-1">Median of 21</option>'+MEASURE.samples.map((s,k)=>'<option value="'+k+'">Step '+s.step+'</option>').join('')+'</select><a download href="assets/times.csv">CSV ↓</a>';
   $('#sample').value=sample;$('#sample').onchange=e=>{sample=Number(e.target.value);focusStep(step)};
 }else if(i===6){
   opt.innerHTML='<a target="_blank" href="'+frames[tank?0:1].src+'">Open native frame ↗</a>';
 }else if(i===4){
   button('See allocation code ↗',()=>openSource(tank?'Tank.h':'Solver.h',tank?90:154),opt);
 }else if(i===5){
   button('See pass order ↗',()=>openSource(tank?'Tank.h':'Solver.h',tank?280:207),opt);
 }else if(i===0){
   opt.innerHTML=['CPU','Driver','GPU','Memory'].map((n,k)=>'<span class="legend"><i style="--ink:'+colors[k]+'"></i>'+n+'</span>').join('');
 }else opt.textContent=i===1?'C++17   /   OpenGL   /   GLSL 4.30':'Ryzen 9 9950X3D   /   RTX 5090';
 $('#hint').textContent=['Select a part of the map to see its code.','Pick a build or startup step to see its source.','Follow the arrows down to the GPU and back.','The workgroup layout is calculated. The hardware path is an illustration.','Sizes cover this solver’s buffers and textures only.','Choose a pass to see what it reads and writes.','The picture is a native frame. The pixel path is an illustration.','GPU and CPU intervals overlap. Each chart uses its own scale.','The chip layout and the arrows illustrate possible routes. Cache hits were not measured.','Choose a corner or table row. Values are calculated from the saved parcel.'][i];
 $('#canvas').parentElement.scrollLeft=0;
 update();
}
function focusStep(i){setPlay(false);step=i;elapsed=0;update()}
function move(by,manual=true){
 const n=current().items.length;
 if(manual)setPlay(false);step=(step+by+n)%n;elapsed=0;update();
}
function setPlay(v){
 playing=v;
 const b=$('#toggle');b.setAttribute('aria-label',v?'Pause':'Play');b.title=(v?'Pause':'Play')+' (Space)';
 b.innerHTML='<svg viewBox="0 0 20 20" fill="currentColor">'+(v?'<path d="M5 3H9V17H5ZM12 3H16V17H12Z"/>':'<path d="M5 2L18 10L5 18Z"/>')+'</svg>';
}
function update(){
 const c=current(),it=item(),len=c.items.length;
 document.documentElement.style.setProperty('--accent',ink(step));
 $('#tag').textContent=it.label;$('#counter').textContent=pad(step+1)+' / '+pad(len);
 $('#head').textContent=it.head;$('#explain').textContent=it.body;$('#note').textContent=it.note;
 $('#captions span').textContent=pad(step+1)+' / '+pad(len);
 $('#captions span+span').textContent=it.label;
 $('#filename').textContent=it.file+' : '+it.line;
 const src=SOURCES[it.file];$('#code').replaceChildren();
 for(let n=Math.max(it.line-1,1);n<=Math.min(src.length,it.line+1);n++)$('#code').append(codeRow(n,src[n-1].trim(),n===it.line));
 let read=chap===9?transfer().details[step]:'';
 if(chap===3 && tank && id===MEASURE.parcel) read='Saved at '+MEASURE.clock.toFixed(3)+' s   ·   '+MEASURE.p[3]+' °C\nPosition  '+MEASURE.p.slice(0,3).map(x=>x.toFixed(2)).join(' / ')+' cells\nVelocity  '+MEASURE.v.slice(0,3).map(x=>x.toFixed(2)).join(' / ')+' m/s';
 if(chap===5)read=num(it.count)+' invocations  ·  '+it.phase.toLowerCase()+(it.label==='P6'&&tank?'  × 38':'');
 if(chap===7)read=micros(step).toFixed(2)+' µs  /  '+(sample<0?'Median':('Step '+MEASURE.samples[sample].step))+'  /  '+(step<14?'GPU':'CPU');
 $('#reading').textContent=read;
 all('#steps button').forEach((e,k)=>{e.classList.toggle('active',step===k);e.setAttribute('aria-pressed',k===step)});
 all('#ticks button').forEach((e,k)=>e.className=step===k?'active':k<step?'past':'');
 $('#ticks').style.setProperty('--progress','100%');
 const dest=chap===0?[2,2,3,4,2,6,6][step]:order()[(order().indexOf(chap)+1)%order().length];
 const nextIndex=chap===0?[1,tank?5:3,0,0,tank?7:6,0,9][step]:0;
 const go=$('#deeper');
 go.textContent=dest===9?'Trace captured parcel '+num(MEASURE.parcel)+'  →':'Explore '+path()[dest].name+'  →';
 go.onclick=()=>{selectChapter(dest,nextIndex);window.scrollTo({top:0})};
 if(chap===5&&tank){go.textContent='See GPU time  →';go.onclick=()=>{selectChapter(7,Math.min(step,11));window.scrollTo({top:0})};
 if(step>11){go.textContent='See reset and controls ↗';go.onclick=()=>openSource('Tank.h',step===12?148:162)}}
 if(chap===7){go.textContent='How this was measured  ↗';go.onclick=()=>$('#guide').showModal()}
}
function animate(dt){
 if(!playing||$('dialog[open]')||document.hidden)return;
 elapsed+=dt*rate;time+=dt*rate;
 if(elapsed>=10)move(1,false);
 $('#ticks').style.setProperty('--progress',Math.max(5,elapsed*10)+'%');
}
function codeRow(n,s,marked=false){
 const div=document.createElement('span');div.className='row'+(marked?' marked':'');
 const line=document.createElement('em');line.textContent=n;
 const t=document.createElement('span');
 // Always add source as text, including C++ templates and angle brackets.
 for(const word of s.split(/(\/\/.*|\b(?:int|float|vec[234]|ivec[234]|void|auto|return|double|if|else|for|bool|uniform|layout|struct|const|while|buffer)\b|\b\d+(?:\.\d+)?\b|[A-Za-z_]\w*(?=\())/g)){
   const tag=/^\/\//.test(word)?'span':/^\d/.test(word)?'i':/^(?:int|float|vec[234]|ivec[234]|void|auto|return|double|if|else|for|bool|uniform|layout|struct|const|while|buffer)$/.test(word)?'b':/^\w+$/.test(word)?'u':null;
   if(tag){const tok=document.createElement(tag);tok.textContent=word;t.append(tok)}else t.append(word);
 }
 div.append(line,t);return div;
}
function highlight(n){
 const full=$('#full');
 n=Math.max(1,Math.min(full.children.length,Math.floor(n)||1));
 $('#line').value=n;const old=full.querySelector('.marked');if(old)old.classList.remove('marked');
 const row=full.children[n-1];row.classList.add('marked');
 full.scrollTop=row.offsetTop-full.offsetTop-full.clientHeight*.4;full.scrollLeft=0;
}
function openSource(file=item().file,n=item().line){
 const d=$('#source');
 $('#file').value=file;$('#search').value='';$('#matches').textContent='';
 const lines=SOURCES[file];$('#line').max=lines.length;
 $('#full').replaceChildren(...lines.map((s,k)=>{const r=codeRow(k+1,s);r.onclick=()=>highlight(k+1);return r}));
 $('#links').replaceChildren();
 path().forEach((c,j)=>c.items.forEach((it,k)=>{
   if(it.file!==file)return;
   const b=button((j===7?'Timed ':'')+it.label+' · '+it.line,()=>{d.close();setPlay(false);selectChapter(j,k);window.scrollTo({top:0})},$('#links'));
   b.title=c.name+' / '+it.head;if(it.line===n)b.classList.add('active');
 }));
 if(!d.open)d.showModal();highlight(n);
}
function find(next=false){
 const q=$('#search').value.toLowerCase();
 if(!q){$('#matches').textContent='';return}
 const lines=SOURCES[$('#file').value];
 const found=lines.map((s,k)=>s.toLowerCase().includes(q)?k+1:0).filter(Boolean);
 const n=(next&&found.find(k=>k>Number($('#line').value)))||found[0];
 if(n)highlight(n);
 $('#matches').textContent=n?(found.indexOf(n)+1)+' / '+found.length:'No match';
}
function expand(){
 const large=$('.stage').classList.toggle('large');
 document.body.classList.toggle('locked',large);
 $('#expand').title=large?'Exit large view (Esc)':'Enlarge diagram';
 $('#expand').setAttribute('aria-label',$('#expand').title);
}
Object.keys(SOURCES).forEach(s=>$('#file').add(new Option(s,s)));
$('#file').onchange=e=>openSource(e.target.value,1);$('#line').onchange=e=>highlight(e.target.value);
$('#line').onkeydown=e=>{if(e.key==='Enter')highlight(e.target.value)};
$('#search').oninput=()=>find();$('#search').onkeydown=e=>{
 if(e.key==='Enter')find(true);
 if(e.key==='Escape'){e.preventDefault();$('#source').close()}
};
$('#findNext').onclick=()=>find(true);
$('#browse').onclick=$('#snippet').onclick=()=>openSource();
$('#machine').textContent='Recorded on an AMD Ryzen 9 9950X3D and '+MEASURE.gpu+' with OpenGL '+MEASURE.gl+'.';
$('#methods').onclick=$('#about').onclick=()=>$('#guide').showModal();
all('.close').forEach(b=>b.onclick=()=>b.closest('dialog').close());
all('#mode button').forEach(b=>b.onclick=()=>{
 const to=b.dataset.mode==='3';if(tank===to)return;tank=to;id=tank?MEASURE.parcel:73984;
 all('#mode button').forEach(k=>k.setAttribute('aria-pressed',b===k));selectChapter(path()[chap]?chap:0);
});
$('#toggle').onclick=()=>setPlay(!playing);
$('#next').onclick=()=>move(1);$('#prev').onclick=()=>move(-1);
$('#speed').onchange=e=>rate=+e.target.value;$('#expand').onclick=expand;
document.addEventListener('keydown',e=>{
 if($('dialog[open]')||/INPUT|SELECT/.test(e.target.tagName)||e.ctrlKey||e.altKey||e.metaKey)return;
 if(e.key==='ArrowLeft')move(-1);else if(e.key==='ArrowRight')move(1);
 else if(e.key==='Escape'&&$('.large'))expand();
 else if(e.code==='Space'&&!(e.target.matches('button:focus-visible')&&e.target.id!=='toggle'))setPlay(!playing);
 else return;e.preventDefault();
});
for(const [label,url] of [
 ['AMD · Ryzen 9 9950X3D','https://www.amd.com/en/products/processors/desktops/ryzen/9000-series/amd-ryzen-9-9950x3d.html'],
 ['NVIDIA · GeForce RTX 5090','https://www.nvidia.com/en-us/geforce/graphics-cards/50-series/rtx-5090/'],
 ['NVIDIA · Blackwell architecture','https://docs.nvidia.com/cuda/archive/13.1.0/blackwell-tuning-guide/index.html'],
 ['NVIDIA · Thread groups, warps and memory','https://docs.nvidia.com/cuda/cuda-c-programming-guide/index.html'],
 ...['Compute Shader','Memory Model','GLAPI/glMemoryBarrier','Rendering Pipeline Overview','Timer Query'].map(s=>['Khronos · '+s,'https://wikis.khronos.org/opengl/'+s.replaceAll(' ','_')]),
 ['Microsoft · SwapBuffers','https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-swapbuffers'],
 ['p5.js · Animation library','https://p5js.org/download/']
]){
 const a=document.createElement('a');a.href=url;a.target='_blank';a.rel='noopener';a.textContent=label;$('#references').append(a);
}
function openBookmark(){
 const params=new URLSearchParams(location.hash.slice(1));
 if(!params.has('chapter')&&!params.has('source'))return;
 const index=path().findIndex(c=>c&&c.name===params.get('chapter'));
 if(index>=0){selectChapter(index);setPlay(false)}
 const file=params.get('source');
 if(Object.hasOwn(SOURCES,file))openSource(file,Number(params.get('line'))||1);
}
selectChapter(0);setPlay(playing);
openBookmark();window.addEventListener('hashchange',openBookmark);
