# Simulations

These are my simulations and a short Blender scene. All the projects are in **Projects**. On my PC they share one **Tools** folder next to Projects. Git skips that folder and the local builds.

These projects are as detailed and documented as possible. This is something that I'm practicing while working as a software engineer. Like before, I was trained by my previous manager (Nick Hurley) on the importance of documentation and the importance of being well informed of things, leaving no stone unturned. I'm also getting trained on principles of system design, platform engineering and architecture design under my new manager (Prateek Paranjpe) which I implement as much as I can in this overall project. These projects are crossed between my hobbies and cool things and theories I learn from working full time. 

## Run one on this PC

If you just want to see the results, open **viewer.html** in BlackHoleFlash or TrefoilKnot. For Sosaiti, open **Sosaiti.html**. These run in a browser.

If a project has **Run.cmd**, open that to run it. For the rest, open **Build.cmd** and then the program named in its readme. Close the program before you build it again.

I keep the whole project in one folder so I can move it around. The scripts look for **Tools** on the way up. If you keep it somewhere else, set **SIMULATION_TOOLS** to the full path of your Tools folder. Run **Build.cmd** again after moving a project that needs a build.

## Set up another Windows PC

1. Install Visual Studio 2022 Build Tools. In the installer, choose **Desktop development with C++**, the **MSVC v143 x64** tools and a Windows SDK. Update your graphics driver so the OpenGL previews can run. [Microsoft C++ Build Tools](https://visualstudio.microsoft.com/visual-cpp-build-tools/)
2. Open **x64 Native Tools Command Prompt for VS 2022** from Start. Go to the project folder and run **Build.cmd** there. For example, if you put the repo on D, use the commands below.

```bat
cd /d D:\Simulations\Projects\WormholePOV
Build.cmd
build\WormholePOV.exe
```

## For the GPU projects

I use an NVIDIA GPU for Fish Eye, Black Hole Flash, Trefoil Knot and the flash view in Black Hole POV. I used Python 3.12 and the CUDA Toolkit 12.8. If you set these up on your PC, make sure `python` works in the x64 prompt above and `CUDA_PATH` points to your CUDA Toolkit folder. The repo comes with **CompileCuda.py** for these projects.

## Extra tools for the path tracer

1. Install the NVIDIA driver for your RTX GPU and the Windows x64 CUDA Toolkit 12.8. [CUDA download](https://developer.nvidia.com/cuda-12-8-1-download-archive)
2. Install CMake 3.24 or newer and Ninja. Add their program folders to PATH so you can run both from the command prompt. [CMake](https://cmake.org/download/) and [Ninja](https://github.com/ninja-build/ninja/releases)
3. Download and unpack the OptiX 9.1 headers. Set OPTIX_ROOT to the folder that contains **include/optix.h**. The example below assumes you unpacked it into C:\SDKs\OptiX. [OptiX headers](https://github.com/NVIDIA/optix-dev/tree/v9.1.0)
4. Open a fresh x64 Native Tools Command Prompt and run these commands. Change the paths to match your PC.

```bat
set "OPTIX_ROOT=C:\SDKs\OptiX"
cd /d D:\Simulations\Projects\OptixPathTracer
Build.cmd
build\bin\OptixPathTracer.exe
```

## Pick a project

[Black hole](Projects/BlackHole/README.md)

See how light bends around a black hole with planets nearby.

[Black hole POV](Projects/BlackHolePOV/README.md)

Place a camera near the black hole and see what it looks like from there.

[Black hole flash](Projects/BlackHoleFlash/README.md)

If something flashes once near a black hole, why do I see it more than once? Follow the light that takes the longer way around.

[Wormhole](Projects/Wormhole/README.md)

Drop a probe through a wormhole or fire a single light ray and follow its path.

[Wormhole POV](Projects/WormholePOV/README.md)

Put the camera on the wormhole and fly through the long passage to the other side.

[Caustics](Projects/Caustics/README.md)

Move a light around glass and see where the light lands on the floor.

[Fish Eye](Projects/Fish_eye/README.md)

I wanted to see what a fish sees from inside a fishbowl. Move closer to the glass and see how the room changes.

[Trefoil knot](Projects/TrefoilKnot/README.md)

Watch a knot in a fluid come apart. Move the slider to see where the loops split.

[Fluid](Projects/Fluid/README.md)

Drop a steel ball into water, make waves or turn up the heat until the water boils. I also made a [map](Projects/Fluid/PathMap/README.md) to show how a line of code turns into what you see on the screen.

[Sosaiti](Projects/Sosaiti/README.md)

I wanted to see how the same people would do under different governments. Give them the same drought and see who gets enough food and which governments fall.

[Simulation starter](Projects/Template/README.md)

Start here when you want to make a new simulation. The example is a swinging pendulum.

[OptiX path tracer](Projects/OptixPathTracer/README.md)

Render a room with glass, metal and soft shadows on an NVIDIA RTX GPU.

[Pillar Break](Projects/Pillar%20Break/README.md)

A short Blender scene where the pillar breaks and the fall continues down the stairs.

To edit Pillar Break, install [Blender](https://www.blender.org/download/) and open the scene.
