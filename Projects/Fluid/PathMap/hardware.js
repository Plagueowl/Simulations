'use strict';
function hardware(tank) {
 const launch=tank?'Tank.h:125':'Solver.h:179',read=tank?'Tank.h:282':'Solver.h:231';
 return chapter('Hardware','From a CPU core to graphics memory','An illustrated route through the hardware on the capture machine.',`
CPU core|Fluid.cpp:141|Fetch and execute instructions|The compiler translated the clock, arithmetic and calls into machine instructions. A CPU core fetches, decodes and executes them. It can predict branches and work on several independent operations at once.|The Ryzen 9 9950X3D has 16 cores and 32 hardware threads. A single loop does not automatically use them all. The OS can move its thread.
Registers|${tank?'Tank.h:109':'Solver.h:119'}|Work with short-lived values|The compiler can hold a number in a CPU register while it calculates with it. Here double precision host values become floats for the GPU. A register is small storage right next to the execution units.|Optimizations can inline a function, remove a variable or leave values in memory. Exact machine instructions were not recorded.
CPU caches|${tank?'Tank.h:108':'Solver.h:122'}|Look for nearby bytes|A core can often fetch data from its L1 data cache. A miss can go to L2 and then to L3. A separate L1 instruction cache supplies code. Reusing nearby bytes can save trips to RAM.|AMD lists 1,280 KB of L1, 16 MB of L2 and 128 MB of L3 in total across this processor. These are capacities, not measured use by Fluid.
Host RAM|${tank?'Tank.h:106':'Solver.h:231'}|Give data a CPU address|The OS maps virtual addresses to physical pages. C++ containers, stack data and driver state belong to the process. Some bytes may already be cached when the CPU needs them.|A host pointer is different from an OpenGL buffer name. Binding a buffer does not give the shader an ordinary C++ pointer.
PCIe|${tank?'Tank.h:112':'Solver.h:126'}|Cross the hardware boundary|The graphics driver records commands and arranges transfers. On a discrete PC graphics card, PCI Express links the CPU side to the device. Staging buffers and copy engines can help move data.|This arrow represents a logical transfer. One GL call need not cause one PCIe transaction. Bus width, transfer count and throughput were not measured.
Front end|${launch}|Issue the compute work|The GPU handles the command stream and distributes workgroups among available streaming multiprocessors. A launch describes the work. It does not choose a physical core for each element.|A workgroup needs room for its registers and any shared storage. Multiple groups can reside on the same SM when resources allow.
SM|${tank?'Tank.comp:107':'Flow.comp:226'}|Keep ready warps busy|The SM holds registers for active threads. While a warp is waiting on data, a scheduler can issue ready work from another warp. Integer, floating point and load or store instructions use different hardware resources.|A warp is a set of 32 threads on this NVIDIA model. One GLSL invocation is not a permanently assigned CUDA core.
L1 / TEX|${tank?'Tank.frag:77':'View.frag:68'}|Sample data close to the SM|A texture lookup can use texture hardware to address and filter samples. Nearby fragments often request nearby texels. Local caching can avoid repeated requests to lower levels.|Buffers and textures have different access rules. Some memory operations can bypass a cache. Fluid declares no shared scratch array in these compute shaders.
L2|${tank?'Tank.comp:110':'Flow.comp:229'}|Share a device cache|Memory traffic from multiple SMs can meet in the GPU’s shared L2 cache. Cache lines can serve later requests without going to the external memory chips again.|Caches alone do not synchronize shader writes. Fluid issues explicit barriers between dependent passes.
VRAM|${tank?'Tank.h:99':'Solver.h:167'}|Reach the memory chips|On this card, memory controllers connect the GPU to GDDR7 graphics memory. Large resident buffers and textures can use it when the working set exceeds cache capacity.|NVIDIA lists 32 GB and a 512-bit memory interface for the RTX 5090. The driver controls placement, padding and residency. Open Memory for logical sizes.
Return|${read}|Read results back|A read call asks OpenGL for data in host memory. When it returns, the requested bytes are available to the CPU. They can then feed the next iteration or the user interface.|Only ${tank?'the statistics buffer returns every step. Per-parcel data stays on the device':'three textures are copied on refresh. The pressure grids stay on the device'}.`);
}
function parcelTrace(){
 return chapter('Parcel trace','Follow one parcel into eight cells','Replay the arithmetic of Pass 2 with the position saved after step 119.',`
Load|Tank.comp:98|Start with recorded water|The last frame captured one high parcel after the timed run. The next transfer pass would read its saved position, velocity and remaining liquid. Pick X, Y or Z to follow one velocity component.|The recorded values are real. This view calculates the next contributions in JavaScript, without running another GPU step.
Offset|Tank.comp:102|Shift onto the face grid|Grid velocities live on the faces of cells. Subtract half a cell on every axis, then another half on the axis you selected. This aligns the parcel position with the centres of those faces.|Changing the axis changes which eight faces receive the deposit.
Split|Tank.comp:103|Separate cell and fraction|Floor each shifted coordinate to find the lower corner. The fractional part tells how far the parcel lies between the lower and higher faces.|The dot shows the fractional position inside one neighbourhood. Coordinates use cells, each 6 mm across.
Corners|Tank.comp:105|Visit eight neighbours|The three bits of j choose the lower or higher coordinate on each axis. Add the resulting vector to the lower corner. The shader skips coordinates outside the tank.|Choose a row in the diagram. The number is j. The first bit controls X, the second Y and the third Z.
Weight|Tank.comp:29|Give closer faces more weight|For the high side of an axis use its fraction. For the low side use one minus that fraction. Multiply all three factors. The eight unrounded weights sum to one.|The thread repeats this calculation for three velocity components. Each component uses its own shifted grid.
Round|Tank.comp:107|Convert the share to an integer|Multiply the weight by the fraction of liquid left and 4096. Round to get the mass contribution m. Zero entries are skipped.|Individual rounding can make the integer sum slightly different from 4096. The shader uses integer atomics.
Index|Tank.comp:25|Flatten the 3D address|The grid stores X fastest. One step in Y skips 64 entries. A step in Z skips 64 × 56. Multiply the resulting index n by the 32-byte deposit stride.|Binding 1 starts with a momentum vector at offset 0 and a weight vector at offset 16. Each component takes 4 bytes.
Weight add|Tank.comp:110|Add the weight|The selected face receives m in its weight component. An atomic add makes a single integer update indivisible even when several parcels target it at once.|The byte address is relative to buffer 1. Other parcels change the total, so the table shows this parcel’s contribution only.
Momentum|Tank.comp:111|Add signed momentum|Multiply the selected velocity by m and 512, round the result and add it to the matching momentum integer. Pass 3 later divides the accumulated momentum by the accumulated weight and 512.|Temperature and mass also go to the containing cell in lines 114 to 117. Those two adds are separate from the eight face deposits.`);
}
let axis=0,corner=0;
function transfer(){
 const {p,v}=MEASURE,f32=Math.fround;
 const q=p.slice(0,3).map((x,i)=>f32(f32(x)-(i===axis?1:.5)));
 const base=q.map(Math.floor),f=q.map((x,i)=>f32(x-base[i]));
 const rows=Array.from({length:8},(_,j)=>{
    const bits=[j&1,(j>>1)&1,j>>2],xyz=bits.map((n,i)=>n+base[i]);
    const factors=bits.map((n,i)=>n?f[i]:f32(1-f[i]));
    const weight=factors.reduce((a,b)=>f32(a*b),1);
    const m=Math.round(f32(f32(4096*v[3])*weight));
    const momentum=Math.round(f32(f32(v[axis]*m)*512));
    const index=xyz[0]+64*xyz[1]+3584*xyz[2],addr=index*32+4*axis;
    return {bits,xyz,factors,weight,m,momentum,index,addr};
 });
 const row=rows[corner],fmt=xs=>xs.map(n=>n.toFixed(4)).join('  ');
 const details=[
    'ID '+num(MEASURE.parcel)+'  ·  '+MEASURE.clock.toFixed(3)+' s\np   '+fmt(p.slice(0,3))+' cells\nv   '+fmt(v.slice(0,3))+' m/s',
    'Shifted   '+fmt(q),
    'Base   '+base.join(' / ')+'\nFraction   '+fmt(f),
    'j = '+corner+'   →   ('+row.bits.join(', ')+')\nFace   '+row.xyz.join(' / '),
    row.factors.map(n=>n.toFixed(4)).join(' × ')+'\nWeight   '+row.weight.toFixed(6),
    'm = round(4096 × '+v[3]+' × '+row.weight.toFixed(6)+')\nResult   '+row.m,
    row.xyz[0]+' + 64 × '+row.xyz[1]+' + 3584 × '+row.xyz[2]+'\nIndex   '+num(row.index),
    'Buffer 1   +'+num(row.addr+16)+' bytes\nWeight   +'+row.m,
    'Buffer 1   +'+num(row.addr)+' bytes\nMomentum   '+(row.momentum>=0?'+':'')+num(row.momentum)
 ];
 return {q,f,base,rows,row,details};
}
