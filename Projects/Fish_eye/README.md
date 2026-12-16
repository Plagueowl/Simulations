# Fish Eye

A Windows ray tracer that compares a point view inside a glass fishbowl with an optical image sampled on a modeled goldfish retina. Both images share the room, eye position and viewing angles. The furnished playroom includes a loveseat, side table, lamp, books, rug, toy train, ball and blocks.

I expected the results to be horrendous because I was seeing fish bowls from outside and assuming that the refractions I saw straight through the bowl was what the fish saw. This project was made to see whether fish bowls were torturous to fishes in vision perspective as well apart from the movement space perspective

## Run

Open **Run.cmd** in this folder. It builds and starts the viewer. You need an NVIDIA RTX GPU. See the [main readme](../../README.md) for the tools I used. If you open **FishEye.exe** directly, keep **rtx_kernel.ptx** next to it in the build folder.

| Control | Action |
|---|---|
| **1 / 2 / 3** | Centered eye, near-wall eye, flat-water control |
| **Arrow keys** | Turn both views |
| **A / D** | Move the eye left or right |
| **W / S** | Raise or lower the eye |
| **[ / ]** | Move the modeled retinal surface to compare focus |
| **0** | Restore the default retinal distance |
| **R** | Toggle the retinal image between upright comparison and anatomical orientation |
| **B** | Cycle single eye, both eyes, left eye, and right eye |
| **G** | Switch between eye and bowl diagrams |
| **F** | Save or replace `FishEye-bowl.bmp` and `FishEye-retina.bmp` |

The left image is a point view. During movement, the right image uses 5 paths per retinal pixel. After 140 ms without navigation input it starts a full 49-path frame. Saved and exported images use full quality. The ray diagram starts with parallel light and shows its path through the lens to the current retinal surface. The bowl diagram shows how water and glass bend the rays.

## Results and documentation

| View | Bowl POV | Retinal image |
|---|---|---|
| Center | [Point view](renders/01-center.bmp) | [Retina](renders/01-center-retina.bmp) |
| Near wall | [Point view](renders/02-near-wall.bmp) | [Retina](renders/02-near-wall-retina.bmp) |
| Flat water | [Point view](renders/03-flat-surface.bmp) | [Retina](renders/03-flat-surface-retina.bmp) |

- [Binocular bowl panorama](renders/05-binocular-bowl.bmp) and [binocular retinal panorama](renders/05-binocular-retina.bmp)
- [Defocused centered retina at 2.55 lens radii](renders/04-center-defocused-retina.bmp)
- [Sourced bowl optics and goldfish eye report](docs/REPORT.md)
- [Experiment worksheet and verification commands](docs/EXPERIMENTS.md)

CUDA runs both renders on the RTX GPU. The analytic sphere and plane intersections and the continuous gradient lens are computed on CUDA cores. The project uses the shared NVRTC build helper and adapts the OptiX sample's dielectric math.
