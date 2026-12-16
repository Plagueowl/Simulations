# Experiment worksheet

**Prediction under test.** The glass and water prevent the fish from seeing the room.

**Procedure.** Compare presets 1 and 2 at their default orientation. Both use the same room, water height and camera projection. Only the horizontal eye position changes. Then select preset 3 to isolate the flat water–air boundary.

| Preset | Direct to room | First TIR at glass | First TIR at water | What to look for |
|---|---:|---:|---:|---|
| Center | 76.58% | 0.58% | 22.83% | Window, sofa and toys plainly visible |
| Near wall | 62.88% | 24.08% | 12.70% | Strong warping, reflections and dark regions |
| Flat surface | 46.84% | 0.00% | 53.04% | Circular overhead view surrounded by reflected underwater directions |

The percentages are counts over the 640 × 440 image, with equal weight per pixel. They are neither solid-angle fractions nor brightness fractions. “Direct to room” follows transmission at each optical surface and counts paths reaching the procedural room without any total reflection. The first-TIR columns record the incident medium where transmission first became impossible. Reflected paths can still carry room light. In the bowl, remaining paths can hit gravel. In the flat surface preset, exactly horizontal and downward rays never encounter the surface.

## Reproduce

Run from the project folder in PowerShell.

```powershell
./Build.cmd
./build/FishEye.exe --check
./build/FishEye.exe --check-gpu
./build/FishEye.exe --check-ui
./build/FishEye.exe --export
python tools/draw_figures.py
```

The check exercises Snell refraction and reversibility, Fresnel reflectance at normal incidence, water–air and glass–air critical-angle transitions, side-wall exits, total reflection near the wall, the open top and passage through the bowl's upper air gap. The UI check creates a native window and exercises the near-wall and flat-surface keyboard presets. The GPU check compares selected pixels of both renders against host optics and verifies that changing focus affects only the retinal image. The export regenerates three paired views and a defocused retinal image. It prints the bowl classification percentages. The Python script regenerates the documentation figures.

## Observation sheet

Choose a recognizable feature such as the window crossbar. Record its shape and whether it remains visible while moving the eye in small steps. Then keep the eye still and rotate the view. For a physical comparison, place a high-contrast grid behind a clean transparent bowl and inspect it with a waterproof camera. Record camera depth, its offset from the bowl center, bowl shape, the water level, and the camera housing. The housing can add optical interfaces of its own.

| Eye offset | Eye depth | View direction | Target visible | Distortion or reflection observed |
|---|---|---|---|---|
| 0 | 0 | Forward | Yes | Window and grid are visible across the wall |
| 0.83 R | 0 | Forward | Yes, over part of the frame | Near-wall region markedly distorted, with a broad dark patch |
| | | | | |



## Retinal comparison

1. Select preset **1**. Compare window bars, rug borders and toy silhouettes between the point view and the retina.
2. Press **]** several times. The lens ray fan intersects the retinal surface over a wider spot and the right image softens. The left image is independent of retinal distance. Press **0** to reset.
3. Select preset **2**. Both panels show the broad dark area near the wall. The finite aperture softens the edge of the dark area on the retina.
4. Press **R**. The right panel rotates 180° to show the retinal image in anatomical orientation. Press **R** again for same-orientation comparison.

The ray fan checks ideal collimated input. The room renders also respond to finite scene distances, lens aberration, and the bowl interfaces.

## Frame timing

Run `./build/FishEye.exe --benchmark` to measure five renders per quality level and preset after warmup. The RTX 5090 measured approximately 10 / 76 ms for preview / full quality at the center, 37 / 314 ms near the wall, and 2 / 13 ms in the flat-water control. Timings include transferring both images back to the viewer. Near-wall rays can undergo multiple internal reflections and try additional Fresnel branches. The viewer uses the five-path preview during navigation and starts a 49-path render once navigation has been idle for 140 ms.
