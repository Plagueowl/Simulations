'use strict';
// The p5 sketch owns animation, scaling and pointer input. Coordinates are in
// an 860 by 486 drawing plane. Use the canvas context for text and glow.
new p5(p=>{
 let W=860,H=486;
 const [mint,blue,violet,amber,white,muted]=colors;
 const edge='#2b4054',bg='#101d2b',dark='#0a141f';
 let g,hits=[],hover=-1,previous=-1,paint=true,scale=1;
 const host=$('#canvas');
 const mod=(x,d)=>((x%d)+d)%d;
 const wave=(x,t)=>Math.sin(x*.62+t*2.1)*5+Math.cos(.27*x-t*1.4)*3;
 function resize(){
   const portrait=host.clientWidth<host.clientHeight;
   W=portrait?540:860;H=portrait?704:486;
   const ratio=Math.max(1.65,Math.min(2.6,host.clientWidth/W*devicePixelRatio));
   p.resizeCanvas(Math.round(W*ratio),Math.round(H*ratio),true);
   scale=p.width/W;paint=true;
 }
 function hit(x,y,w,h,i){
   hits.push({x,y,w,h,i});
 }
 function pointer(e){
   const r=host.getBoundingClientRect(),x=(e.clientX-r.left)/r.width*W,y=(e.clientY-r.top)/r.height*H;
   const a=hits.findLast(a=>x>=a.x&&y>=a.y&&x<=a.x+a.w&&y<=a.y+a.h);
   return a?a.i:-1;
 }
 p.setup=()=>{
   p.pixelDensity(1);p.createCanvas(W,H);p.frameRate(36);
   p.describe('Follow Fluid from CPU code through compute shaders and memory to a rendered frame. The numbered buttons below provide the same navigation.');
   g=p.drawingContext;resize();new ResizeObserver(resize).observe(host);
   host.addEventListener('pointermove',e=>{hover=pointer(e);host.style.cursor=hover<0?'default':'pointer';paint=true});
   host.addEventListener('pointerleave',()=>{hover=-1;paint=true});
   host.addEventListener('click',e=>{
     if(previous!==stateKey())p.redraw();
     const i=pointer(e);
     if(i>=100){corner=i-100;focusStep(step<3?3:step)}
     else if(i>=0)focusStep(i);
   });
   frames.forEach(im=>im.addEventListener('load',()=>paint=true));
 };
 function box(x,y,w,h,r,fill,stroke,l=1){
   g.beginPath();g.roundRect(x,y,w,h,r);
   if(fill){g.fillStyle=fill;g.fill()}
   if(stroke){g.lineWidth=l;g.strokeStyle=stroke;g.stroke()}
 }
 function dot(x,y,r,c,glow=0){
   g.beginPath();g.arc(x,y,r,0,Math.PI*2);g.fillStyle=c;g.shadowColor=c;g.shadowBlur=glow;g.fill();g.shadowBlur=0;
 }
 function line(pts,c,l=1){
   g.beginPath();g.moveTo(...pts[0]);for(const a of pts.slice(1))g.lineTo(...a);
   g.lineWidth=l;g.strokeStyle=c;g.stroke();
 }
 function text(t,x,y,s=15,c=white,align='center',weight=500,mono=false){
   g.fillStyle=c;g.textAlign=align;g.textBaseline='middle';
   g.font=weight+' '+s+'px '+(mono?'Consolas, monospace':'"Segoe UI", Arial, sans-serif');
   g.fillText(t,x,y);
 }
 const code=(s,x,y,c=muted,size=13,a='center')=>text(s,x,y,size,c,a,500,true);
 function route(pts,c,phase=0,dashed=false,pulse=true){
   g.setLineDash(dashed?[5,5]:[]);line(pts,c+'76',1.55);g.setLineDash([]);
   const [x,y]=pts.at(-1),[u,v]=pts.at(-2);
   const a=Math.atan2(y-v,x-u);
   line([[x-7*Math.cos(a-.55),y-7*Math.sin(a-.55)],[x,y],[x-7*Math.cos(a+.55),y-7*Math.sin(a+.55)]],c,1.8);
   if(!pulse)return;
   const lens=pts.slice(1).map(([x,y],i)=>Math.hypot(x-pts[i][0],y-pts[i][1]));
   let d=mod(time*.54+phase,1)*lens.reduce((a,b)=>a+b,0);
   for(let k=0;k<lens.length;k++){
    if(d>lens[k]){d-=lens[k];continue}
    const t=d/lens[k],q=pts[k],r=pts[k+1];
    dot(q[0]+(r[0]-q[0])*t,q[1]+(r[1]-q[1])*t,3.3,c,10);break;
   }
 }
 function panel(i,x,y,w,h,c=ink(i),r=12){
   const on=step===i;
   box(x,y,w,h,r,on?'#142431':hover===i?'#192b3d':bg,on?c:hover===i?c+'a9':edge,on?1.6:1);
   if(on)box(x+1,y+1,w-2,h-2,r,c+'09');
   hit(x,y,w,h,i);
 }
 function image(x,y,w,h){
   const im=frames[tank?0:1];
   if(im.naturalWidth)g.drawImage(im,x,y,w,h);
 }
 function chip(x,y,gpu){
   const c=gpu?violet:mint;
   for(let j=0;j<11;j++){
    const a=(j-5)*7;
    for(let s of [-1,1]){
     line([[x+a,y+s*39],[x+a,y+s*45]],c+'95',2.5);
     line([[x+s*45,y+a],[x+s*51,y+a]],c+'95',2.5);
    }
   }
   box(x-45,y-39,90,78,7,'#0a1723',c+'aa',1.5);
   if(gpu){
    for(let j=0;j<6;j++)for(let i=0;i<8;i++){
      const on=(i+j+Math.floor(4*time))%7<2;
      box(x-37+i*9.5,y-30+j*10.5,7.4,8,1.3,on?c:'#504476',c+'6c',.6);
    }
    box(x-38,y-1,76,3,1,'#aaa1ef');
   }else{
    box(x-38,y-32,76,64,4,'#143c40',c+'6a');
    for(let i=0;i<8;i++)box(x-32+i*8.3,y-26,6,52,1,i===Math.floor(time*4)%8?'#26605c':'#1c4c4a');
    box(x-24,y-13,48,26,4,'#0d262e',c+'8a');text('CPU',x,y,16,c,'center',700,true);
    dot(x-40,y+34,1.9,c);
   }
 }
 function queue(x,y){
   for(let k=2;k>=0;k--){
     const dx=x-57+k*7,dy=y-34+k*21;
     box(dx,dy,101,29,5,'#102239',blue+'9a');
     dot(dx+11,dy+14,3,blue);
     [21,45,64].forEach((a,i)=>box(dx+a,dy+11,[19,14,26][i],6,1.5,i===mod(Math.floor(3*time)-k,3)?blue:'#395b83'));
   }
 }
 function ram(x,y){
   for(let j=2;j>=0;j--){
    const u=x-57+j*6,v=y-37+j*20;
    box(u,v,106,37,5,'#302931',amber+'aa');
    for(let k=0;k<6;k++)box(u+7+16*k,v+6,12,19,2,(k+j)%6===Math.floor(time*4)%6?amber:'#8c6547');
    for(let k=0;k<15;k++)box(u+7+6.3*k,v+30,3.3,5,0,amber+'a3');
   }
 }
 function mesh(x,y){
   function point(i,j){return [x+(i-j)*5.4,y+(i+j-12)*2.5+wave(i+j*.7,time)+Math.sin(i*.33-j*.34-time)*7]}
   for(let j=0;j<=12;j++){
    line(Array.from({length:13},(_,i)=>point(i,j)),mint+'ac',1.2);
    line(Array.from({length:13},(_,i)=>point(j,i)),blue+'ab',1.1);
   }
   route([[x-51,y-43],point(6,6),[x+34,y-42]],violet,.4);
 }
 function overview(){
   const nodes=[
    [0,128,119,'Host CPU',tank?'2 ms per step':'3.125 ms per step'],
    [1,430,119,'OpenGL driver','Command queue'],
    [2,732,119,'GPU compute',tank?'46 dispatches':'16 × 8 tiles'],
    [3,732,367,'GPU memory',tank?'7 buffers · 1 image':'6 buffers · 3 images'],
    [5,430,367,'Render pipeline',tank?'Ray marching':'Field shading'],
    [6,128,367,'Display','SwapBuffers()']
   ];
   if(W===540){
     const layout=[[130,112],[410,112],[410,348],[130,348],[130,586],[410,586]];
     nodes.forEach((n,i)=>{n[1]=layout[i][0];n[2]=layout[i][1]});
     route([[226,112],[313,112]],mint,0);code('GL calls',269,95,mint);
     route([[410,202],[410,258]],blue,.3);code('Dispatch',455,230,blue);
     route([[314,348],[227,348]],violet,.8);code('Store',269,330,violet);
     route([[130,438],[130,496]],amber,.2);code('Sample',176,466,amber);
     route([[226,586],[313,586]],mint,.65);code('Pixels',269,567,mint);
     route([[130,259],[130,202]],amber,.28,true);
     panel(4,29,211,293,38,amber,19);
     code('05',50,230,amber,14);
     text(tank?'Readback  ·  41,216 bytes':'Readback  ·  6.75 MiB',185,230,15,amber,'center',600);
   }else{
   route([[224,119],[333,119]],mint,0);
   route([[526,119],[635,119]],blue,.28);
   route([[732,209],[732,277]],violet,.61);
   route([[636,367],[527,367]],amber,.12);
   route([[334,367],[225,367]],mint,.63);
   code('GL calls',279,100,mint);code('Dispatch',581,100,blue);
   code('Store',748,243,violet,13,'left');code('Sample',581,347,amber);code('Pixels',279,347,mint);
   route([[669,277],[669,243],[573,243]],amber,.4,true);
   route([[287,243],[128,243],[128,209]],amber,.62,true);
   panel(4,287,224,286,38,amber,19);
   text('05',309,243,13,amber,'center',700,true);
   text(tank?'Readback  ·  41,216 bytes':'Readback  ·  6.75 MiB',434,243,15,amber,'center',600);
   }
   nodes.forEach(([i,x,y,label,sub])=>{
    const c=ink(i);panel(i,x-96,y-89,192,178,c,15);
    code(pad(i+1),x-73,y-69,c,13);if(step===i)dot(x+76,y-69,3.5,c,8);
    const cy=y-23;
    if(i===0||i===2)chip(x,cy,i===2);
    if(i===1)queue(x,cy);
    if(i===3)ram(x,cy);
    if(i===5)mesh(x,cy+4);
    if(i===6){
      box(x-62,cy-37,124,78,6,'#070f16',mint+'b7');
      image(x-58,cy-34,116,72);
      line([[x,cy+41],[x,cy+47]],mint+'a8',4);line([[x-19,cy+48],[x+19,cy+48]],mint+'ac',3);
    }
    text(label,x,y+42,18,white,'center',640);code(sub,x,y+66,muted,14);
   });
 }
 function rows(){
   const c=current(),start=chap===1,items=c.items;
   const layout=start?[4,4]:tank?[3,3,3]:[3,3,2];
   const bands=start?['01    ON DISK   /   WINDOWS + CPU','02    AT LAUNCH   /   OPENGL DRIVER']:['01    INPUT   /   HOST MEMORY','02    COMMANDS   /   OPENGL','03    RESULTS   /   GPU → CPU'];
   const subs=start?['Run.cmd','cl.exe','WGL','glProc',tank?'14 × PASS':'15 × PASS','GLSL → GPU','glBufferData',tank?'368,640':'147,456']:tank?['Mouse → XZ','Δt / 0.002','F = m × a','48 B / body','glUniform','2,880 groups','0x2000','41,216 B','Next step']:['XY → field','1 / 320 s','glUniform','32 × 36','0x2000','imageStore','6.75 MiB','Probe + plots'];
   const base=start?118:92,space=start?221:153;
   let k=0,prev;
   layout.forEach((count,j)=>{
    const y=base+space*j,w=start?172:213;
    code(bands[j],j===2?233:34,y-(start?82:62),muted,14,'left');
    for(let l=0;l<count;l++,k++){
      const x=start?122+(j%2?3-l:l)*205:143+(j%2?2-l:l)*287;
      const col=[mint,blue,amber][j],h=start?123:94;
      if(prev){
       const dir=j%2?-1:1;
       if(l)route([[prev[0]+dir*w*.5,y],[x-dir*w*.5,y]],col,k*.24);
       else route([[x,prev[1]+h/2],[x,y-h/2]],col,k*.24);
      }
      panel(k,x-w/2,y-h/2,w,h,col);
      code(pad(k+1),x-w/2+20,y-h/2+18,col,13);
      for(let z=0;z<6;z++)box(x-22+z*8,y-h/2+14,5,8,1,z===(k+Math.floor(time*4))%6?col:col+'42');
      text(items[k].label,x,y+1,19,white,'center',620);
      code(subs[k],x,y+26,col,15);prev=[x,y];
    }
   });
   if(start)text('Ready for the first step',430,443,16,mint);
   else if(!tank)text('↺  Next frame',715,397,18,muted);
 }
 function gpu(){
   const a=address();
   panel(0,30,23,231,102,blue);
   code('01   DISPATCH',47,45,blue,13,'left');
   text(tank?'2,880 groups':'32 × 36 groups',46,75,20,white,'left',600);
   code(tank?'128 × 1 × 1 threads':'16 × 8 × 1 threads',47,103,muted,14,'left');
   route([[261,74],[312,74]],blue,.25);
   panel(1,313,23,219,102,violet);
   code('02   GROUP  /  SM',329,45,violet,13,'left');
   text('Group '+a.group,329,75,20,white,'left',600);
   code('Local ID '+a.local,329,103,muted,14,'left');
   route([[532,74],[583,74]],violet,.5);
   panel(3,584,23,246,102,amber);
   code('04   BUFFER 0',601,45,amber,13,'left');
   text('+'+num(a.offset)+' bytes',601,75,20,white,'left',600);
   code(tank?'a['+id+'].p  /  .v':'a['+id+'].f  /  .ink',601,103,muted,14,'left');
   route([[422,125],[422,151]],violet,.65);
   panel(2,30,152,800,176,violet);
   code('03   WARP SCHEDULER',49,175,violet,13,'left');
   text('Warp '+a.warp+'   /   Lane '+a.lane,811,175,16,mint,'right',600);
   for(let w=0;w<4;w++){
    const y=201+w*26;
    code('Warp '+w,51,y+9,w===a.warp?white:muted,14,'left');
    for(let i=0;i<32;i++){
     const selected=w===a.warp&&i===a.lane;
     const x=136+i*21;
     box(x,y,17,18,3,selected?mint:w===a.warp?'#6a52a7':'#2c3855',selected?white:undefined);
     if(selected||i%4===0)code(i,x+8.5,y+9,selected?dark:'#d6d3ec',11);
     if(i===Math.floor(time*13)%32)box(x,y+19,17,1,0,violet);
    }
   }
   route([[145,328],[145,357]],blue,.4);
   [[4,145,'Load','L1  ↔  L2  ↔  VRAM',blue],[5,430,'Registers + ALU',tank?'Weight × mass':'Correct + clamp',violet],[6,715,'Write',tank?'atomicAdd → grid':'Cell → transport',amber]].forEach(([i,x,name,sub,c],k)=>{
    if(k)route([[x-170,407],[x-115,407]],c,k*.38);
    panel(i,x-115,358,230,98,c);code(pad(i+1),x-94,378,c,13);
    text(name,x,400,18,white,'center',600);code(sub,x,429,c,15);
   });
 }
 function memory(){
   const a=current().items,total=a.reduce((n,it)=>n+it.bytes,0);
   text('Storage requested',33,42,19,white,'left',600);
   text(mem(total),827,42,22,mint,'right',600,true);
   let x=34;
   a.forEach((it,i)=>{
    const w=792*it.bytes/total;
    box(x,68,w,18,0,ink(i)+(i===step?'ff':(i%2?'88':'55')));x+=w;
   });
   code('BINDING',47,114,muted,13,'left');code('DATA',176,114,muted,13,'left');code('ENTRIES    ×    BYTES',346,114,muted,13,'left');code('SIZE',811,114,muted,13,'right');
   const h=329/a.length,max=Math.max(...a.map(it=>it.bytes));
   a.forEach((it,i)=>{
     const y=137+h*i,c=ink(i),cy=y+h*.43;
     panel(i,32,y-2,796,h-3,c,6);
     code(it.slot,48,cy,c,14,'left');text(it.label,176,cy,16,white,'left',560);
     code(num(it.entries).padStart(9)+'  ×  '+it.stride.toString().padStart(2),347,cy,muted,15,'left');
     box(543,cy-4,144,8,4,edge);const len=Math.max(2,144*it.bytes/max);
     box(543,cy-4,len,8,4,c+'c2');
     if(i===step)dot(543+mod(time*.5,1)*len,cy,3,white,6);
     code(mem(it.bytes),811,cy,white,15,'right');
   });
 }
 function physics(){
   const items=current().items,it=item(),pass=Number(it.label.slice(1)),c=ink(step);
   code('SHADER PASSES',31,31,muted,14,'left');
   code('PER STEP',487,31,violet,13);code('ON DRAW',620,31,mint,13);code('ON DEMAND',764,31,amber,13);
   const dx=804/items.length;
   items.forEach((it,i)=>{
    const x=29+dx*i;panel(i,x,56,dx-5,49,ink(i),8);
    text(it.label,x+(dx-5)/2,81,16,step===i?white:ink(i),'center',650,true);
   });
   text(it.head,430,155,22,white,'center',600);
   const check=tank?pass===6:pass===7;
   const scatter=tank&&[2,10].includes(pass),gather=tank&&pass===8;
   const gridN=check?9:7,unit=check?19:24;
   const cy=278;
   [[136,'READS',it.input],[724,'WRITES',it.output]].forEach(([x,label,data],k)=>{
     box(x-103,cy-61,206,122,14,bg,edge);code(label,x,cy-37,muted,13);
     text(data,x,cy-3,18,white,'center',600);
     for(let n=0;n<10;n++)box(x-74+n*15,cy+21,12,15,2,(Math.floor(time*7)-n-k*6)%10===0?white:c+'72');
   });
   route([[240,cy],[324,cy]],c,0);route([[536,cy],[620,cy]],c,.58);
   const pos=(i,j)=>[430+(i-(gridN-1)*.5)*unit,cy+(j-(gridN-1)*.5)*unit];
   for(let j=0;j<gridN;j++)for(let i=0;i<gridN;i++){
     const [x,y]=pos(i,j),near=Math.abs(i-3)+Math.abs(j-3),bright=check?(i+j+Math.floor(time*2))%2===0:scatter||gather?near===2:i===Math.floor(time*3)%7;
     box(x-unit*.44,y-unit*.44,unit*.88,unit*.88,3,bright?c+'ab':'#1e3247',bright?c:'#354b61',.7);
     if((scatter||gather)&&near===2){
      const t=gather?1-mod(time*.85,1):mod(time*.85,1);
      line([[430,cy],[x,y]],mint+'86');dot(430+(x-430)*t,cy+(y-cy)*t,3.2,mint,6);
     }
   }
   if(scatter||gather)dot(430,cy,6,white,10);
   const mult=check?(tank?'19 pairs  /  38 launches':'31 pairs over 5 levels'):tank&&pass===13?'56 cells per column':tank&&pass===11?'3 × 3 × 3 filter':it.phase;
   code(mult,430,386,c,15);
   code(num(it.count)+(!tank&&[7,8,9].includes(pass)?' invocations at this level':' invocations per launch'),430,421,white,16);
   code((tank?num(Math.ceil(it.count/128))+' groups of 128':'Groups of 16 × 8')+'    /    '+it.file+' : '+it.line,430,449,muted,14);
 }
 function render(){
   const labels=['Image barrier','Viewport','Vertices','Rasterizer',tank?'Camera ray':'Coordinates',tank?'Density search':'Texture fetch',tank?'Light & colour':'Colour map','Back buffer','Overlay','Presentation'];
   labels.forEach((s,i)=>{
     const y=22+44.5*i;
     if(i)route([[52,y-10],[52,y-1]],i<7?violet:mint,i*.18,false,false);
     panel(i,28,y,219,35,i<7?violet:mint,7);
     code(pad(i+1),51,y+18,i<7?violet:mint,13);
     text(s,77,y+17.5,16,white,'left',step===i?640:480);
   });
   const x=278,y=27,w=550,h=344;
   box(x-5,y-5,w+10,h+10,10,'#09121a',edge);image(x,y,w,h);
   const tx=x+w*(tank ? .369 : .4),ty=y+h*(tank ? .47 : .46);
   if(step<=7){
     if(step>0&&step<=3){
       const a=x+8,b=y+45,pw=397,ph=247;
       if(tank){
        box(a,b,pw,ph,0,null,violet,2);
        if(step===2)for(let i=0;i<4;i++)dot(a+pw*(i%2),b+ph*(i>>1),5,mint);
        if(step===3){for(let i=1;i<16;i++)line([[a+i*pw/16,b],[a+i*pw/16,b+ph]],blue+'55');for(let i=1;i<10;i++)line([[a,b+i*ph/10],[a+pw,b+i*ph/10]],blue+'55')}
       }
     }
     if(step>=4){
      line([[tx-23,ty],[tx+23,ty]],white);line([[tx,ty-23],[tx,ty+23]],white);
      box(tx-8,ty-8,16,16,2,null,mint,2);route([[tx,ty+23],[tx,385]],mint,.6,true);
     }
   }
   box(275,389,557,73,11,bg,edge);
   if(tank&&step>=4&&step<=6){
     code('Eye',306,411,muted,13);code('Water',596,410,mint,13);code('Ray samples',441,445,muted,13);
     box(597,395,220,60,5,'#124251');
     for(let i=0;i<14;i++)dot(332+i*19,426,2.4,i===Math.floor(time*9)%14?white:violet);
     route([[309,426],[597,426]],violet,.2);
     route([[597,426],[789,449]],mint,.61);dot(597,426,5,white,6);
   }else{
    const names=step>=7?['Colour','UI blend','Swap','Display']:['Texture','Vertices','Raster','Shade'];
    names.forEach((s,i)=>{const x=337+i*143;text(s,x,426,16,white,'center',600);if(i<3)route([[x+44,426],[x+97,426]],mint,i*.2)});
   }
 }
 function timings(){
   const names=['Clear grid','Transfer to grid','Grid velocity','Forces & heat','Divergence','Pressure × 38','Projection','Move parcels','Read columns','Clear volume','Fill volume','Filter volume','Water draw','Overlay','Read statistics','Full host call'];
   const values=timeNames.map((_,i)=>micros(i));
   [[0,14,27,'GPU   /   GL TIMESTAMPS',violet],[14,16,386,'CPU   /   HOST CLOCK',amber]].forEach(([first,last,top,name,c])=>{
    const max=Math.max(...values.slice(first,last));
    code(name,35,top,c,14,'left');code('0',286,top,muted,13);
    code(max.toFixed(1)+' µs',719,top,muted,13,'right');
    for(let i=first;i<last;i++){
      const y=top+29+(i-first)*23.4,w=433*values[i]/max;
      if(i===step||hover===i)box(23,y-11.5,814,23,5,c+(step===i?'22':'11'),step===i?c+'8a':undefined);
      hit(23,y-11.5,814,23,i);
      code(i<12?timeNames[i]:i<14?'GL':'CPU',36,y,c,14,'left');
      text(names[i],92,y,15,white,'left',i===step?640:480);
      box(286,y-5,433,10,2,edge);box(286,y-5,w,10,2,c+(i===step?'ff':'b5'));
      if(i===step)dot(286+w*mod(time*.58,1),y,3,white,7);
      code(values[i].toFixed(2)+' µs',824,y,white,14,'right');
    }
   });
 }
 function machine(){
   const labels=['CPU core','Registers','CPU caches','Host RAM','PCI Express','Command processor','SM','L1 / TEX','GPU L2','VRAM','Readback'];
   const sub=['Fetch + decode','Math + branches','L1  /  L2  /  L3','System memory','Host → device','Distribute groups','Warp scheduler','Loads + samples','Shared cache','32 GB GDDR7',tank?'41,216 B':'6.75 MiB'];
   function node(i,x,y,w=176,h=78){
    const c=ink(i);
    panel(i,x-w/2,y-h/2,w,h,c,10);
    code(pad(i+1),x-w/2+17,y-h/2+14,c,12);
    text(labels[i],x,y-6,17,white,'center',600);
    code(sub[i],x,y+18,c,14);
   }
   box(18,18,824,159,14,'#102326',mint+'50');
   code('HOST    /    AMD RYZEN 9 9950X3D',38,44,mint,14,'left');
   code('16 CORES',820,44,muted,14,'right');
   for(let i=0;i<4;i++){
    const x=125+i*203;node(i,x,109);
    if(i<3)route([[x+88,109],[x+115,109]],mint,.29*i);
   }
   route([[125,148],[125,241],[214,241]],blue,.4);
   node(4,312,241,196,76);route([[410,241],[457,241]],blue,.75);
   node(5,580,241,246,76);
   route([[703,241],[735,241],[735,353]],violet,.1);
   box(18,304,824,164,14,'#191c31',violet+'50');
   code('DEVICE    /    GEFORCE RTX 5090',151,329,violet,14,'left');
   for(let i=0;i<4;i++){
    const x=735-i*203;node(i+6,x,396);
    if(i<3)route([[x-88,396],[x-115,396]],i===2?amber:violet,.29*i);
   }
   route([[126,357],[126,343],[61,343],[61,189],[735,189],[735,148]],amber,.12,true);
   panel(10,316,171,228,36,amber,18);
   code('11  Readback · '+sub[10],430,189,amber,14);
 }
 function scatter(){
   const t=transfer(),s=t.row;
   code('BINDING 0  /  PARCEL '+num(MEASURE.parcel),33,35,mint,14,'left');
   code('BINDING 1  /  GRID DEPOSITS',396,35,amber,14,'left');
   const pos=([a,b,c])=>[199+146*(a-.5)-112*(c-.5),210+52*(a-.5)-164*(b-.5)+68*(c-.5)];
   const source=pos(t.f);
   t.rows.forEach((r,j)=>{
     for(const n of [1,2,4])if(!(j&n))line([pos(r.bits),pos(t.rows[j+n].bits)],'#486375',1.5);
   });
   t.rows.forEach((r,j)=>{
     const v=pos(r.bits),on=j===corner;
     line([source,v],on?mint:'#446c73',on?2:1);
     if(r.m>0){
       const u=mod(time*.77,1);
       dot(source[0]+(v[0]-source[0])*u,source[1]+(v[1]-source[1])*u,1.8+Math.sqrt(r.weight)*5,on?mint:blue,6);
     }
   });
   dot(source[0],source[1],7,white,12);
   [395,445,562,665,805].forEach((x,i)=>code(['j','Cell x,y,z','Weight','m','Momentum'][i],x,74,muted,14,i>=3?'right':'left'));
   t.rows.forEach((r,j)=>{
     const [x,y]=pos(r.bits),on=j===corner,hi=hover===100+j,cy=105+j*34;
     dot(x,y,13,on?mint:hi?blue:'#2b4558',on?9:0);
     code(j,x,y,on||hi?dark:white,15);hit(x-15,y-15,30,30,100+j);
     box(379,cy-15,444,30,5,on?'#1d393b':hi?'#223247':bg,on?mint:edge);
     hit(379,cy-15,444,30,100+j);
     const c=on?mint:white;
     code(j,397,cy,c,15);code(r.xyz.join(','),444,cy,c,15,'left');
     code(r.weight.toFixed(4),563,cy,c,15,'left');code(r.m,665,cy,c,15,'right');
     code(r.momentum,805,cy,c,15,'right');
   });
   text('Velocity '+('XYZ'[axis])+'   '+MEASURE.v[axis].toFixed(5)+' m/s',195,385,17,mint,'center',600);
   code('Sum of m   '+num(t.rows.reduce((a,r)=>a+r.m,0)),814,378,muted,14,'right');
   box(30,411,800,51,9,bg,edge);
   code('grid['+s.index+']',52,437,white,16,'left');
   code('weight.'+'xyz'[axis]+'   +'+num(s.addr+16)+' B',286,437,amber,15,'left');
   code('mom.'+'xyz'[axis]+'   +'+num(s.addr)+' B',579,437,blue,15,'left');
 }
 const diagrams=[overview,rows,rows,gpu,memory,physics,render,timings,machine,scatter];
 const stateKey=()=>[tank,chap,step,id,sample,playing,axis,corner].join('/');
 p.draw=()=>{
   animate(Math.min(.1,p.deltaTime/1000));
   const key=stateKey(),changed=previous!==key;
   if(!playing&&!paint&&previous===key)return;
   previous=key;paint=false;hits=[];
   p.clear();g.save();g.scale(scale,scale);g.lineCap='round';g.lineJoin='round';diagrams[chap]();g.restore();
   if(changed&&host.clientWidth>host.parentElement.clientWidth){
     const a=hits.find(b=>b.i===step);
     if(a&&a.w<470)host.parentElement.scrollLeft=(a.x+a.w/2)*host.clientWidth/W-host.parentElement.clientWidth/2;
   }
 };
},'canvas');
