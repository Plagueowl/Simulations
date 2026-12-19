'use strict';
function memoryChapter(tank){
 const sizes=tank?[
 ['Parcels',532480,32,'Two vec4 values hold position and temperature, then velocity and remaining liquid. The default 18 layers use 368,640 entries. The allocation leaves room for 26 layers.'],
 ['Deposits',143360,32,'Two integer vectors collect momentum and weights. Their fourth components collect temperature times mass and mass. Fixed scales preserve fractions during integer adds.'],
 ['Velocity',143360,32,'The two vectors keep the grid velocity before and after forces and pressure. Their difference transfers a velocity change back to parcels.'],
 ['Pressure',143360,16,'Four floats keep the pressure estimate, divergence target, open neighbour count and one unused channel. Pressure can carry across steps as the next starting guess.'],
 ['Bodies',12,48,'The CPU uploads centre and radius, velocity and shape, then density, material and immersion. Only used entries are copied. The compute and fragment shaders share the list.'],
 ['Readings',10304,4,'64 integers store totals and evaporation bins. Each of 2,560 columns gets another four integers for heights and flow. The CPU reads this entire block every tick.'],
 ['Splats',1146880,16,'One four-integer vector per fine voxel accumulates contributions for density, heat and speed. The surface filter reads a neighbourhood of 27 voxels.'],
 ['Surface',1146880,8,'Each voxel has four 16-bit floats. Image unit 3 writes filtered density, temperature, a speed channel and raw density. Sampler unit 0 reads the same texture with linear filtering.']
 ]:[
 ['State',147456,32,'Each cell has a vector for flow and temperature and another for dye. This is the main field at the end of a step.'],
 ['Predicted',147456,32,'The first trace writes a tentative field here. The viscosity solver reuses this space for alternating iterations.'],
 ['Transport',147456,32,'The correction reads the original and predicted states and stores a bounded result. The next pass can read neighbours without overwriting these values.'],
 ['Material',147456,16,'Four floating point slots per cell store material data for the stress solve.'],
 ['Walls',147456,4,'One integer marks whether a cell is solid. The brush and the pressure solver both use the mask.'],
 ['Pressure',196416,16,'Five grids from 512 × 288 down to 32 × 18 share a single array. A node holds pressure, the right hand side and two face weights.'],
 ['Velocity',147456,16,'The first image holds centred velocity, temperature and the wall mask. A probe can read the same data back in RAM.'],
 ['Dye',147456,16,'The second image packs dye RGB with the remaining velocity divergence. The CPU can check compression without a fourth image.'],
 ['Extra',147456,16,'The third image contains viscosity, spin, shear rate and scaled pressure. Each component uses a 32-bit float.']
 ];
 const items=sizes.map(([label,entries,stride,body],i)=>{
  const tex=i>=(tank?7:6),bytes=entries*stride;
  const slot=tex?'Image '+(tank?3:i-6):'SSBO '+i;
  return {label,entries,stride,bytes,slot,tex,file:tank?'Tank.comp':'Flow.comp',line:i+11,head:label+' · '+mem(bytes),body,note:slot+'   /   '+num(entries)+' × '+stride+' B = '+num(bytes)+' bytes. '+(tex?'A texture has its own binding space.':'std430 defines the layout of this shader storage buffer.')};
 });
 return {name:'Memory',title:'Where the data lives',subtitle:'Select an allocation to see its layout and the code that binds it.',items};
}
function physicsChapter(tank){
 const passes=tank?`
1|93|Clear the working grid|Each cell zeros its two deposit vectors. The first 64 threads clear the shared totals. Pressure is reset on the first step only.|The next pass adds into these slots. Old values would double count water.|Old grid|Zeroed grid|143360
2|110|Spread parcel momentum|For each velocity component, the thread finds the surrounding eight faces. It multiplies each weight by 4096 and rounds. Atomic adds protect the totals when parcels share a face.|There are up to 24 face contributions per parcel. Temperature and liquid weight go to the containing cell.|Parcels|Deposits|368640
3|123|Recover the grid velocity|Cells with weight at least 1,950 count as water unless inside a body. Momentum divided by weight and the scale factor 512 gives speed on each face.|Material codes are −1 for solid, 0 for air and 1 for water.|Deposits|Old velocity|143360
4|140|Add forces and heat|Six neighbours supply velocity and temperature differences. The code scales viscosity with temperature, caps its update, adds forces and matches solid face speeds to moving bodies.|Heat diffuses with a coefficient of 1.43 × 10⁻⁷ m²/s. The grid spacing is 6 mm.|Old velocity|Forced flow|143360
5|166|Measure compression|Net outgoing flow through the six faces gives a divergence term. A bounded density correction steers sparse and crowded cells toward their target mass.|The pressure record keeps the old guess, divergence minus 0.027 times compression, and the number of open links.|Forced flow|Pressure input|143360
6|177|Balance the pressure|A checkerboard separates adjacent cells. One launch updates one colour using its neighbours. The next launch sees those writes and updates the other colour. The code repeats this pair 19 times.|Each update mixes toward (neighbour sum − target) / links with factor 1.67 and clamps the result to ±6. Dry cells skip the work.|Pressure input|Pressure|143360
7|183|Correct the face speeds|Each open face receives the pressure difference between the cell and its neighbour. This reduces the net flow left over in each cell.|This projection is approximate. A fixed number of iterations does not guarantee zero divergence.|Pressure|New velocity|143360
8|205|Carry motion back to water|Each parcel blends the smoothed grid speed (PIC) with its old velocity plus the grid change (FLIP). Isolated spray leans toward free fall. Contact with the entering body redirects some water into a sheet.|Below this line the shader heats, boils, moves and collides parcels, then adds to the readings. Inspect lines 226 to 249 for those operations.|New velocity|Moved parcels|368640
13|293|Find the wave height|One invocation per floor column scans up 56 cells. It distinguishes the connected surface from high water and spray, then writes two heights and horizontal flow.|This scan uses the deposited grid. The CPU reads the statistics now, before the surface for drawing is built.|Grid columns|CPU readings|2560
9|252|Clear the fine volume|If the view changed, each invocation clears one voxel in a grid with twice as many samples along each axis. This is the first of three rendering passes.|128 × 112 × 80 is eight times the simulation cell count. Several physics steps can share one rebuild.|Old volume|Empty volume|1146880
10|262|Build the splash volume|Each live parcel spreads density, temperature and speed to eight nearby fine voxels. These integer adds use a scale of 4096 for density.|The same particle state that drives motion also defines the visible surface. There is no triangle mesh for each drop.|Moved parcels|Fine deposits|368640
11|276|Filter into a texture|A 3 × 3 × 3 filter gives the middle sample twice the weight per axis. The sum of weights is 64. The shader normalizes the results and writes the 3D texture.|A barrier in Tank.h prepares this image for texture reads by the fragment shader.|Fine deposits|3D texture|1146880
0|90|Seed the water|At reset each invocation places a parcel on a half-cell lattice with zero initial velocity, the chosen temperature and a full liquid fraction.|This runs when a scene resets. Eight parcels fill each occupied grid cell.|Scene settings|Parcels|368640
12|279|Set the temperature|A temperature edit writes the requested value directly into the fourth position component of every parcel. The heater in pass 8 adds energy gradually instead.|A control event runs this pass. It is outside the normal step.|Temperature|Parcels|368640`:`
2|216|Trace the fluid backward|A cell traces back along its velocity and samples the field at the departure point. Closed faces remove motion into walls.|Advection means carrying quantities along with the moving fluid.|State|Prediction|147456
3|226|Correct the first guess|A reverse trace estimates what the original field would look like. Half its error corrects the prediction. A clamp keeps the output near the old local range.|This limited MacCormack correction helps small patterns survive transport.|Prediction|Transport|147456
4|240|Mix heat and dye|Four neighbour differences diffuse heat and dye. Shear adds heat. The scene can add jets and colours. Temperature changes add vertical motion through buoyancy.|The shader clamps the temperature to 5 through 95 °C before applying buoyancy.|Transport|State|147456
5|290|Diffuse velocity|The solver alternates between state and predicted buffers. More viscous settings request more iterations. An even count returns the result to the main buffer.|The CPU picks 4, 8, 16 or 36 launches from the material viscosity. See Solver.h line 210.|State|Viscous flow|147456
6|295|Measure net outflow|Outgoing minus incoming face velocities become the pressure target. Face flags remove links through solid boundaries.|A field with near zero net outflow resists artificial compression.|Viscous flow|Pressure input|147456
7|301|Relax the pressure|The shader updates one checkerboard colour using weighted neighbour pressures. Repeated launches alternate colours on each grid level.|16 launches on the way down, 30 on the coarsest level, then 16 back up. Smaller grids have fewer threads.|Pressure input|Pressure|147456
8|312|Shrink the pressure grid|For each 2 × 2 square the shader collects the error still left after relaxation. It writes that error and coarser links to the next level.|This repeats four times, down to 32 × 18. The count shown is the first smaller level.|Fine error|Coarse grid|36864
9|319|Expand the correction|Neighbouring coarse results are blended at the fine cell. The shader adds 96 percent of that correction to the finer pressure estimate.|This repeats four times with more relaxation at each level. The count shown is the last fine level.|Coarse grid|Fine grid|147456
10|323|Remove divergence|The pressure difference across each open face corrects velocity. Blocked face speeds are set to zero.|Passes 6 to 10 account for 72 launches across five levels.|Pressure|State|147456
11|330|Write the view|The shader computes spin, shear, viscosity and divergence and packs three images. The view and the CPU probe use the same results.|This snapshot runs on demand when a field has changed.|State|Textures|147456
0|189|Reset the field|The scene supplies temperature, dye, flow and obstacles for the initial field.|Reset only.|Scene|State|147456
1|204|Apply the brush|The brush changes the cells near a stroke. Its tool and radius arrive as uniforms from the CPU.|Pointer event.|Brush|State|147456
12|334|Clear the dye|Each thread zeroes only the ink channels. Temperature and velocity can keep changing.|Control event.|Dye|Clear dye|147456
13|337|Seal the new walls|The shader resets pressure and closes faces at a newly drawn boundary.|Wall edit.|Wall mask|State|147456
14|339|Set the temperature|A uniform supplies the new temperature for every cell.|Control event.|Temperature|State|147456`;
 const items=passes.trim().split('\n').map(row=>{
   const [id,line,head,body,note,input,output,count]=row.split('|');
   const phase=tank?([0,12].includes(+id)?'On demand':id>=9&&id<=11?'On draw':'Per step'):(id==11?'On draw':id>=2&&id<=10?'Per step':'On demand');
   return {label:'P'+id,line:+line,file:tank?'Tank.comp':'Flow.comp',head,body,note,input,output,count:+count,phase};
 });
 return {name:'Physics',title:'Inside the solver',subtitle:tank?'46 launches per step, then 3 more for a changed view.':'A transport step, a viscosity solve and a five-level pressure cycle.',items};
}
function renderChapter(tank){
 return chapter('Rendering','How a pixel gets its colour','Follow one fragment from the viewport to the window.',`
Image|${tank?'Tank.h:131':'Solver.h:219'}|Make the image readable|After the last image store, a barrier covers shader images, texture sampling and texture updates. The renderer can now read what the compute passes wrote.|The compute stage writes ${tank?'a 3D texture of the water':'three 2D textures'}. No CPU conversion to a bitmap is needed.
Camera|${tank?'Aquarium.h:45':'Field.h:76'}|Choose the viewport|${tank?'The CPU sets the viewport, binds the volume and sends camera vectors, zoom and lighting to the program.':'The CPU binds three texture slots and sends the bounds, colour scale and display choices.'} Depth testing and blending are off for the main rectangle.|The viewport is just the simulation region. The app reserves space for controls and plots.
Vertices|Solver.h:100|Cover the viewport|The draw call submits a rectangle from −1 to 1. A tiny compatibility vertex shader passes its corners straight through in clip coordinates.|OpenGL assembles and clips the primitive. The viewport maps the result to a rectangle of window coordinates.
Raster|${tank?'Aquarium.h:54':'Field.h:81'}|Create fragments|Rasterization finds covered samples. A fragment shader runs for the covered region. It uses gl_FragCoord for its window position.|A fragment is a candidate contribution to a pixel. Hardware can also run helper lanes. Viewport area is not an exact instruction count.
Coordinates|${tank?'Tank.frag:123':'View.frag:66'}|${tank?'Start a camera ray':'Locate the sample'}|${tank?'The shader subtracts the viewport centre and divides by zoom. The camera right and up vectors move the ray origin. All rays point along the same view direction.':'Subtract the viewport origin and divide by its dimensions. That maps window coordinates into the unit square used to sample the field.'}|${tank?'This is an orthographic camera. The shader tests the tank bounds and solid objects before searching the volume.':'One grid cell can cover several screen pixels. The view size can change without changing the fluid grid.'}
Sampling|${tank?'Tank.frag:155':'View.frag:68'}|${tank?'Find the water surface':'Fetch the field'}|${tank?'Along a ray inside the box, the shader samples density every 0.287 grid units. It stops at the first value above 0.367, an earlier object or the exit. Five bisections refine a hit.':'Linear filtering blends nearby texels. Velocity and extra channels feed the chosen view. The dye view also samples nearby dye values.'}|${tank?'The loop caps at 305 search steps. This is shader math and texture sampling. Fluid does not request a hardware ray tracing pipeline.':'An early return draws the legend with the same program.'}
Shading|${tank?'Tank.frag:171':'View.frag:93'}|${tank?'Bend and reflect light':'Choose a colour'}|${tank?'Density changes give the surface normal. The code reflects the view ray, bends a second ray into the water, tests objects and absorbs colour over the distance travelled.':'A palette maps the chosen quantity to colour. Optional streaks follow flow. The grid and a softened wall mask add detail.'}|${tank?'The refraction ratio is 0.7502. The shader mixes directions and tint for appearance. This is an approximation of optics.':'Streaks are a display option. Switching them off leaves the solver unchanged.'}
Colour|${tank?'Tank.frag:247':'View.frag:107'}|Write the back buffer|The shader outputs red, green, blue and full opacity. The output stage writes covered colours to the window’s drawing buffer.|The window asks for 32 colour bits. Internal format, compression and padding can vary.
Overlay|Draw.h:169|Layer the controls|The app returns to a flat view. It draws ${tank?'spray and steam sprites, then ':''}plots, labels and controls. For text, GDI supplies a glyph atlas. Textured quads place the letters.|Blending mixes transparent edges with the colour already in the back buffer.
Present|${tank?'Fluid.cpp:161':'Fluid.cpp:177'}|Hand off to Windows|SwapBuffers presents the completed drawing surface. Windows may compose it with other windows. The display engine scans out a presented image as the monitor refreshes.|The map shows a saved native view. The timestamp run does not time the desktop compositor, display refresh or panel latency.`);
}
function timeChapter(physics){
 const other=chapter('','','',`
water|Aquarium.h:54|Draw the water|The first interval after volume filtering ends just after the rectangle draw. It includes the scene program, view setup and possible queue gaps.|This is the GL interval around the water draw, including any waits between the two marks.
overlay|Aquarium.h:252|Finish drawing|From just after the water rectangle to the end of render3, Fluid paints sprites, panels, text and plots.|SwapBuffers is outside the recording. The window was hidden.
cpuRead|tools/Record.h:15|Time the CPU read|The host clock brackets only the statistics read. The CPU may spend much of this time waiting for previously submitted GPU work before it can use the 41,216 bytes.|This overlaps work on the GPU and sits inside the host total.
cpuSubmit|tools/Measure.h:16|Time the host call|A host clock measures from before pool.step through the return of render3 and the final marker. The last commands can still be running on the GPU.|This includes the CPU read. Do not add the CPU and GPU bars or convert this run into live FPS.`).items;
 const items=[...physics.items.slice(0,12).map(it=>({...it,note:it.label==='P6'?'This interval includes all 38 launches and their barriers.':'GPU timestamps bracket the pass and its barrier. The interval may also include a wait for commands.'})),...other];
 return {name:'Timings',title:'A measured steel-ball drop',subtitle:'RTX 5090  /  21 samples  /  one step and one draw per sample',items};
}
