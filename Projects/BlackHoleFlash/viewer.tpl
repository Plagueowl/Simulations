<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Kerr flash observatory</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#0c151c;color:#edf3f1;font:16px/1.45 system-ui}main{max-width:1160px;margin:auto;padding:24px}h1,h2,p{margin:0 0 8px}h1{font:normal clamp(32px,5vw,52px) Georgia}h2{font-size:19px}.grid{display:grid;grid-template-columns:1fr 1fr;gap:18px}.panel{padding:15px;background:#14212b;border:1px solid #2b3c46;border-radius:8px}img{width:100%;display:block;background:black}.screen{position:relative}#box{position:absolute;border:1px solid #70e3d1;pointer-events:none}.controls{display:flex;align-items:center;flex-wrap:wrap;gap:12px;margin:14px 0}button,select{font:inherit;color:inherit;background:#213542;border:1px solid #58717a;border-radius:4px;padding:6px 10px}input{accent-color:#72daca}#time{flex:1;min-width:160px}.muted{color:#b4c8ca;font-size:14px}canvas{width:100%;display:block;background:#101c24}#diagram{margin-top:18px}output{font-variant-numeric:tabular-nums}button:focus-visible,select:focus-visible,input:focus-visible{outline:2px solid #eebc76}@media(min-width:850px){.screen{max-width:390px;margin:8px auto}}@media(max-width:650px){main{padding:12px}.grid{gap:6px}.panel{padding:8px}.muted{font-size:13px}}
</style><main><h1>Echoes of one flash</h1><p>Different paths carry light from the same flash to the camera at different times.</p>
<div class="controls"><label>Inspect <select id="which"></select></label><button id="peak">Jump to its arrival</button><span id="settings" class="muted"></span></div>
<div class="grid"><section class="panel"><h2>Camera image</h2><div class="screen"><img id="mainImage" alt="Time-resolved full camera image"><div id="box"></div></div><p class="muted">The outline marks the detail field.</p></section>
<section class="panel"><h2>Detail camera</h2><div class="screen"><img id="inset" alt="Independently traced close-up of the selected field"></div><p id="detailText" class="muted"></p></section></div>
<div class="controls"><button id="play">Play arrivals</button><input id="time" type="range" min="0" max="99" aria-label="Camera arrival frame"><output id="clock"></output></div>
<section class="panel" id="diagram"><h2>Photon paths from one flash</h2><p id="rayInfo"></p><div class="controls"><label>Projection <select id="proj"><option value="orbit">Closest-approach plane</option><option value="xy">Above the disk</option><option value="xz">From the side</option></select></label><label>Scale <select id="scale"><option value="near">Near the black hole</option><option value="full">Entire path to camera</option></select></label><button id="follow">Play photons</button><input id="progress" type="range" min="0" max="1000" value="0" aria-label="Photon travel progress"><output id="elapsed"></output></div><canvas id="plot" width="1000" height="460" aria-label="Projected geodesics from the emitting patch to the camera"></canvas>
<p class="muted">Each dot follows its own computed ray. Teal marks first crossings, orange second, and violet third. All leave the flash patch at the same time. The near view stops tracking each photon as it leaves the 12 M sphere. The camera images above show where light arrives.</p></section></main>
<script>
const data=FLASH_DATA;
const el=id=>document.getElementById(id);
const which=el('which'),time=el('time'),progress=el('progress'),plot=el('plot'),ctx=plot.getContext('2d');
let playing=false,following=false;
const nameOf=p=>['First crossing','Second crossing','Third crossing'][p.order];
for(const p of data.paths)which.add(new Option(nameOf(p),which.length));
el('settings').textContent='Spin '+data.spin+' · inclination '+data.inc+'°';
const path=()=>data.paths[which.selectedIndex];
function setPlaying(on){playing=on;el('play').textContent=on?'Pause arrivals':'Play arrivals'}
function show(){
 const k=+time.value,p=path();el('mainImage').src=data.frames[k];
 el('clock').textContent='Arrival '+(90+k)+'–'+(91+k)+' GM/c³';
 if(!p)return;
 el('inset').src=p.detail[k];
 const box=el('box'),span=data.span;
 box.style.width=box.style.height=(100*p.half/span)+'%';
 box.style.left=(50*(1+(p.cx-p.half)/span))+'%';
 box.style.top=(50*(1-(p.cy+p.half)/span))+'%';
 el('detailText').textContent=(span/p.half).toFixed(0)+'× narrower field · 145 × 145 independently traced rays, sorted into the same arrival-time bins.';
}
const colors=['#75e5cc','#ffb976','#a5acff'];
const norm=v=>Math.hypot(v[0],v[1],v[2]);
const unit=v=>v.map(x=>x/norm(v));
const dot3=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const rays=data.paths.flatMap(p=>[p.points,...p.bundle].map((pts,j)=>({pts,order:p.order,main:j===0,total:pts.at(-1)[3]})));
function nearExit(ray){
 const pts=ray.pts;
 for(let j=pts.length-1;j>0;j--){
  const a=pts[j],b=pts[j-1],ra=norm(a),rb=norm(b);
  if(ra<=12 && rb>=12)return ray.total-(a[3]+(b[3]-a[3])*(12-ra)/(rb-ra));
 }
 return ray.total;
}
for(const r of rays)r.exit=nearExit(r);
function position(ray,t){
 const pts=ray.pts,left=Math.max(0,ray.total-t);
 let lo=0,hi=pts.length-1;
 while(hi-lo>1){const m=(lo+hi)>>1;if(pts[m][3]<left)lo=m;else hi=m}
 const a=pts[lo],b=pts[hi],u=Math.max(0,Math.min(1,(left-a[3])/(b[3]-a[3])));
 return a.slice(0,3).map((v,j)=>v+u*(b[j]-v));
}
function diagram(){
 const p=path();if(!p)return;
 const full=el('scale').value==='full',mode=el('proj').value;
 let ex=[1,0,0],ey=mode==='xz'?[0,0,1]:[0,1,0];
 if(mode==='orbit'){
  // Use the local osculating plane at closest approach of the selected ray.
  const pts=p.points;let j=0;for(let i=1;i<pts.length;i++)if(norm(pts[i])<norm(pts[j]))j=i;
  ex=unit(pts[j].slice(0,3));const a=pts[Math.max(0,j-1)],b=pts[Math.min(j+1,pts.length-1)];
  const normal=cross(ex,b.slice(0,3).map((v,k)=>v-a[k]));
  ey=norm(normal)>1e-8?unit(cross(unit(normal),ex)):[0,0,1];
 }
 const W=plot.width,H=plot.height;
 let xmin=-13,xmax=13,ymin=-13,ymax=13;
 if(full)for(const r of rays)for(const v of r.pts){const x=dot3(v,ex),y=dot3(v,ey);xmin=Math.min(xmin,x);xmax=Math.max(xmax,x);ymin=Math.min(ymin,y);ymax=Math.max(ymax,y)}
 const scale=Math.min((W-84)/(xmax-xmin),(H-54)/(ymax-ymin));
 const screen=v=>[W/2+(dot3(v,ex)-(xmin+xmax)/2)*scale,H/2-(dot3(v,ey)-(ymin+ymax)/2)*scale];
 ctx.fillStyle='#101c24';ctx.fillRect(0,0,W,H);
 function circle(v,rad,color,outline=false){const [x,y]=screen(v);ctx.beginPath();ctx.arc(x,y,rad,0,2*Math.PI);if(outline){ctx.strokeStyle=color;ctx.lineWidth=1;ctx.stroke()}else{ctx.fillStyle=color;ctx.fill()}}
 const zero=[0,0,0];circle(zero,scale*(1+Math.sqrt(1-data.spin**2)),'#020609');circle(zero,scale*(1+Math.sqrt(1-data.spin**2)),'#758698',true);
 if(!full)circle(zero,12*scale,'#354955',true);
 const endTime=Math.max(...rays.map(r=>full?r.total:r.exit)),t=+progress.value/1000*endTime;
 let visible=0;
 for(const r of rays){
  const c=colors[r.order],lim=full?r.total:r.exit;
  ctx.strokeStyle=c;ctx.globalAlpha=r.main?.65:.23;ctx.lineWidth=r.main?1.8:1;ctx.beginPath();
  let pen=false;for(let j=r.pts.length-1;j>=0;j--){const v=r.pts[j];if(!full&&norm(v)>12){pen=false;continue}const [x,y]=screen(v);if(pen)ctx.lineTo(x,y);else ctx.moveTo(x,y);pen=true}ctx.stroke();
  ctx.globalAlpha=1;
  if(t>lim+.001)continue;visible++;
  const start=Math.max(0,t-4),head=position(r,t);ctx.beginPath();
  for(let j=0;j<=20;j++){const [x,y]=screen(position(r,start+(t-start)*j/20));if(j)ctx.lineTo(x,y);else ctx.moveTo(x,y)}
  ctx.strokeStyle=c;ctx.lineWidth=r.main?3.8:2;ctx.stroke();circle(head,r.main?5.2:3.5,c);
 }
 const src=p.points.at(-1),cam=p.points[0];circle(src,6,'#fff2bc',true);
 ctx.font='16px system-ui';ctx.fillStyle='#fff2bc';let xy=screen(src);ctx.fillText('Flash patch',xy[0]+9,xy[1]-9);
 if(full){circle(cam,5,'#ede7ff');xy=screen(cam);ctx.fillStyle='#ede7ff';ctx.fillText('Camera',Math.min(W-62,xy[0]+8),xy[1]+18)}
 el('elapsed').textContent=t.toFixed(1)+' GM/c³ since flash · '+visible+' / '+rays.length+(full?' in flight':' inside 12 M');
}

function select(){const p=path();if(!p)return;setPlaying(false);following=false;el('follow').textContent='Play photons';progress.value=0;time.value=p.k;
 const delta=p.arrival-data.paths[0].arrival;
 el('rayInfo').textContent=nameOf(p)+' · arrival '+p.arrival.toFixed(2)+' GM/c³'+(p!==data.paths[0]?' · '+delta.toFixed(2)+' GM/c³ after the first selected ray':'')+'. This ray reaches the brightest contributing pixel for this crossing order in its peak frame.';
 show();diagram()}
which.onchange=el('peak').onclick=select;el('proj').onchange=diagram;el('scale').onchange=()=>{progress.value=0;diagram()};
time.oninput=()=>{setPlaying(false);show()};el('play').onclick=()=>setPlaying(!playing);
el('follow').onclick=()=>{if(+progress.value===1000)progress.value=0;following=!following;el('follow').textContent=following?'Pause photons':'Play photons'};
progress.oninput=()=>{following=false;el('follow').textContent='Play photons';diagram()};
setInterval(()=>{if(playing){time.value=(+time.value+1)%100;show()}},150);
setInterval(()=>{if(following){progress.value=Math.min(1000,+progress.value+2);diagram();if(+progress.value===1000){following=false;el('follow').textContent='Play photons'}}},25);
if(data.paths.length){which.selectedIndex=Math.max(0,data.paths.findIndex(p=>p.order===1));select();following=true;el('follow').textContent='Pause photons'}else{time.value=0;show();el('diagram').hidden=true;el('detailText').textContent='No emitting crossing found in this field.'}
</script></html>
