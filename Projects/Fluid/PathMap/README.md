# Fluid frame explorer

I was interested in how my fluid simulator works all the way from memory mapping to the specific register in GPU so I fed the whole project into GPT astra and generated this whole sub-project in p5js. 

Open [index.html](index.html) in a browser. You can also double-click [Run.cmd](Run.cmd) on Windows. If you have a ZIP, extract the whole folder first. You can move it anywhere. Everything the page needs is inside this folder.

This is an animated guide to the C++ and OpenGL Fluid app. p5.js draws the diagrams. The page uses saved source files and a recorded run, so you can explore it without installing a compiler or running the solver.

## Start here

1. Open **Frame map**. Follow the dots from the CPU to the screen. The dotted orange path carries readings back to the CPU.
2. Click **GPU compute**. The panel shows the line that adds a parcel’s weight to the grid. Open the snippet to see the rest of the file. Search for a name, enter a line number or use a marked step to return to the map.
3. In **GPU cores**, try ID `197689`. Change it to `127`, then `128`. Watch which group and lane change.
4. Open [Parcel trace](index.html#chapter=Parcel+trace). Pick X, Y or Z and click a corner of the cube. The table shows the eight neighbours for that velocity component. The two addresses at the bottom are offsets in the grid buffer.
5. Compare **Memory**, **Physics** and **Rendering**. Change to **2D lab** to see what changes when Fluid uses cells instead of moving parcels.
6. In [Timings](index.html#chapter=Timings), choose an individual step or the median. Click a bar to find its code. The timing data covers the 3D drop only.

Space plays or pauses. The left and right arrow keys step through the current chapter. Picking a step pauses playback. Play loops that chapter. The speed control changes how quickly the guide advances. The dots show direction. Their speed has no relation to how fast the computer actually ran. The expand button enlarges the map. Escape closes it. On a narrow screen you can swipe across the wider diagrams.

## What happens in one 3D step?

| Where to look | What happens |
| :--- | :--- |
| [Fluid.cpp](index.html#source=Fluid.cpp&line=158) lines 139 to 163 | Windows messages and elapsed time determine how many 2 ms steps to run. |
| [Tank.h](index.html#source=Tank.h&line=199) lines 179 to 239 | The CPU updates objects from gravity, buoyancy, drag and previous water readings. |
| Tank.h lines 104 to 126 | The CPU uploads body records, sets uniforms, dispatches workgroups and asks for memory barriers. |
| Tank.h lines 278 to 292 | Each step runs passes 1 through 8 and then 13. Pressure pass 6 runs 38 times. That makes 46 dispatches. |
| [Tank.comp](index.html#source=Tank.comp&line=110) lines 96 to 117 | Each water parcel spreads momentum to the grid with atomic integer additions. |
| Tank.comp lines 118 to 185 | Grid calculations apply forces and heat, balance pressure and correct the face velocities. |
| Tank.comp lines 186 to 249 | Parcels gather the grid change. The shader also handles the splash sheet, heater, boiling, movement and collisions. |
| Tank.comp lines 280 to 297 | Each floor column contributes four readings. The CPU reads 41,216 bytes including the totals. |
| Tank.h lines 128 to 132 | A changed view runs passes 9, 10 and 11 once. They build a volume for rendering. |
| [Aquarium.h](index.html#source=Aquarium.h&line=54) lines 35 to 55 | The CPU sets the viewport and camera and submits a rectangle. |
| [Tank.frag](index.html#source=Tank.frag&line=155) lines 121 to 247 | A fragment tests solids and samples water density along a ray. Light, reflection, refraction and absorption determine the final colour. |
| Fluid.cpp line 161 | Fluid finishes its overlays and asks Windows to present the frame. |

The file links open the built-in source viewer at a line in the saved copy of Fluid.

## Work through one number

The recording saved parcel **197,689** at **0.238 s**. It was the highest parcel after step 119. Its temperature was 22 °C. The page uses those saved values to work through the next transfer in [Tank.comp](index.html#source=Tank.comp&line=110). The transfer is a calculation in JavaScript. It was outside the timed run.

- The dispatch uses groups of 128. Dividing 197,689 by 128 gives group 1,544 and local ID 57.
- In the illustrated NVIDIA layout, 57 is in warp 1, lane 25. Counting starts at zero.
- The parcel is two four-float vectors. The position starts at byte 6,326,048 in buffer 0. The velocity starts 16 bytes later.
- For X, corner 0 lands at cell (17, 34, 22). Its flat index is `17 + 64 × 34 + 3584 × 22 = 81041`.
- In buffer 1 each deposit has four momentum integers followed by four weight integers. Momentum X is at byte 2,593,312. Weight X is at byte 2,593,328.
- This parcel adds 868 to that weight and −228,250 to that momentum in the example. Other parcels can add to the same addresses. Open pass 3 to see how the solver divides the combined momentum by the combined weight.

The app uses OpenGL and GLSL. The GPU diagram uses NVIDIA terminology to explain a possible hardware layout. Warp membership, physical core placement, cache hits, instruction counts and bus packets are illustrations. The addresses above are offsets in buffers, not physical addresses. The replay uses 32-bit float rounding for the main operations. An exact tie or a different compiler optimization could change a rounded integer.

## Memory and readback

| Lab | Buffer and texture bytes requested | What comes back to the CPU |
| :--- | ---: | :--- |
| 3D | 56,075,072 | 41,216 bytes every step |
| 2D | 27,325,440 | 7,077,888 bytes per observation |

The app can keep both labs allocated. The table counts the solver resources separately. Window buffers, fonts, driver overhead, padding, temporary storage and CPU copies are extra. The 3D buffer reserves space for up to 532,480 parcels. The default drop uses 368,640. In 2D the five pressure levels share an array. The three display textures carry different readings for the same 512 × 288 cells.

## Where the measurements came from

[The native frame](assets/frame.png) and [the CSV](assets/times.csv) came from a temporary build of Fluid. The recorder ran the default steel ball drop with a Ryzen 9 9950X3D and an RTX 5090. It warmed up for 98 steps and one draw. Steps 99 through 119 each ran one physics step and one draw in a hidden window. The saved 2D picture is a separate example from Fluid.png.

- All timing columns are in microseconds. Each GPU column is the difference between two OpenGL timestamps. It can include waiting for the next command. P6 includes all 38 pressure launches. The gap around readback has its own CPU measurement.
- `water` covers the interval from the end of pass 11 to the water rectangle marker. `overlay` runs from there to the end of drawing.
- `cpuRead` brackets the statistics read. It can include waiting for previously submitted GPU work. `cpuSubmit` covers the entire host step and draw submission including that read. The two CPU times overlap and can also overlap GPU work.
- Presentation, the desktop compositor and the monitor were outside the capture. The interactive app can run multiple steps per draw. Adding these bars or converting a sample into a live frame rate would give a misleading result.
- After timing, the recorder made one extra read to get a parcel for the worked example. Normal playback leaves that buffer on the GPU.

## Optional tools

The page needs none of these commands to run. These are for updating the guide after changing Fluid.

- `node tools/Verify.cjs` checks the saved code lines, pass numbers, byte counts, measurements and parcel calculations. It also compares the snapshot with the native files when they are present.
- `.\tools\Snapshot.ps1` copies source text from the parent Fluid folder into [assets/source.js](assets/source.js) and refreshes the 2D image. Review the line numbers in paths.js, stages.js and hardware.js after an edit.
- `.\tools\Record.ps1` needs the parent Fluid project, its normal Windows build tools and a working OpenGL driver. It builds a fresh copy in a unique temporary folder, adds timing markers there, then updates measurement.js, times.csv and frame.png. It prints the scratch path and leaves the temporary build there for inspection. It leaves the native source and build alone. A new run can change the recorded ID, values and timings. Update the worked example if you record again.

## Sources and library

The [Khronos compute guide](https://wikis.khronos.org/opengl/Compute_Shader), [memory barrier reference](https://wikis.khronos.org/opengl/GLAPI/glMemoryBarrier), [rendering pipeline](https://wikis.khronos.org/opengl/Rendering_Pipeline_Overview) and [timer queries](https://wikis.khronos.org/opengl/Timer_Query) explain the OpenGL calls. Microsoft documents [SwapBuffers](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-swapbuffers).

The hardware view uses [AMD’s processor specifications](https://www.amd.com/en/products/processors/desktops/ryzen/9000-series/amd-ryzen-9-9950x3d.html), [NVIDIA’s card specifications](https://www.nvidia.com/en-us/geforce/graphics-cards/50-series/rtx-5090/), the [NVIDIA programming guide](https://docs.nvidia.com/cuda/cuda-c-programming-guide/index.html) and the [Blackwell tuning guide](https://docs.nvidia.com/cuda/archive/13.1.0/blackwell-tuning-guide/index.html).

The page includes an unmodified local copy of [p5.js](https://p5js.org/download/) 1.11.11. See the [license](vendor/license.txt), [release package](https://registry.npmjs.org/p5/-/p5-1.11.11.tgz) and [source](https://github.com/processing/p5.js/tree/v1.11.11).
