# Black hole POV

Place a camera near the black hole and see what it looks like from there.

Run **Build.cmd** in this folder. Then open **build/BlackHolePOV.exe**. See the [main readme](../../README.md) for the tools you need.

Open the gear and choose Placement. Pick the camera, ship or astronaut. Click the grid to set its position. Hold the mouse and drag up or down to set its height before you let go. Right click a point to aim at it. Press Enter to see the view.

Open the gear to change the window size, change how finely the light rays are traced or save a picture. P takes you back to the planner.

## Change the spin and disk edge

Press Enter to open the POV. Use [ and ] to change spin, or open the gear and pick Kerr spin. Press Space to pause the scene while you compare settings. Shift-drag to orbit the hole. Scroll to move closer or farther away.

To set the innermost stable circular orbit (ISCO), open the gear and pick **Set ISCO radius**. This changes the spin. The title shows the radius you got. With the disk rotating in the same direction, the ISCO moves from 8.86 M at spin −0.95 to 6 M at zero and 1.94 M at +0.95.

To move just the visible disk edge, press **.** to move it out or **,** to move it in. Each press moves it by 0.25 M. The edge can sit between the ISCO and 12 M. Pick **Emitting disk inner edge → Follow ISCO** to make it follow spin again.

The GPU traces Kerr light paths from the camera through the scene. The approaching side of the disk gets brighter as light from the orbiting gas shifts in frequency. The disk uses a thin-disk brightness profile with a zero-torque inner edge. Color and turbulence are approximate. [Disk emission model](https://doi.org/10.1103/PhysRevD.103.104038)

## Follow a flash

Press K to fire a flash at a radius of 7 M. On the left, the dots follow light from the flash toward the camera. On the right, you see what has reached the camera so far. Teal, orange and violet mark the first three disk-plane crossing orders.

Press Space to pause. Use the arrow keys to step through time or R to replay. Drag to rotate the diagram and scroll to zoom. Press K to return. Move the camera in the planner and press K again to see the flash from the new position. The flash camera points at the hole and uses the selected spin.

Both views trace light in Kerr spacetime with RK4 in Mino time. The regular POV shades objects along each ray. The flash view also tracks arrival times and uses the shared CUDA tools. Thin echoes are sensitive to screen resolution. One planner distance unit equals 2 M.

## Check a render

Run these commands from this folder after building.

~~~bat
build\BlackHolePOV.exe --check-spin-controls
build\BlackHolePOV.exe --capture-spin disk.ppm 95 11 0.21
build\BlackHolePOV.exe --capture-shadow shadow.ppm 0 11 0.21
build\BlackHolePOV.exe --capture-kerr flash.ppm
~~~

For a spin or shadow capture, enter spin as a percentage. The optional values after it are camera radius in planner units, pitch in radians and emitting edge in M. At radius 11 and zero spin, the shadow measured 358 pixels across in a 681-pixel-high image. The analytic prediction was 357.73 pixels.
