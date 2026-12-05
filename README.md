# Simulations

These are my simulations and a short Blender scene. All the projects are in **Projects**. On my PC they share one **Tools** folder next to Projects. Git skips that folder and the local builds.

## Run one on this PC

Open Projects and pick a simulation. Open **Build.cmd**, then open the program named in its readme. For Caustics and Template, **Run.cmd** does both. Close the program before you build it again.

## Set up another Windows PC

1. Install Visual Studio 2022 Build Tools. In the installer, choose **Desktop development with C++**, the **MSVC v143 x64** tools and a Windows SDK. Update your graphics driver so the OpenGL previews can run. [Microsoft C++ Build Tools](https://visualstudio.microsoft.com/visual-cpp-build-tools/)
2. Open **x64 Native Tools Command Prompt for VS 2022** from Start. Go to the project folder and run **Build.cmd** there. For example, if you put the repo on D, use the commands below.

```bat
cd /d D:\Simulations\Projects\WormholePOV
Build.cmd
build\WormholePOV.exe
```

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

[Wormhole](Projects/Wormhole/README.md)

Drop a probe through a wormhole or fire a single light ray and follow its path.

[Wormhole POV](Projects/WormholePOV/README.md)

Put the camera on the wormhole and fly through the long passage to the other side.

[Caustics](Projects/Caustics/README.md)

Move a light around glass and see where the light lands on the floor.

[Simulation starter](Projects/Template/README.md)

Start here when you want to make a new simulation. The example is a swinging pendulum.

[OptiX path tracer](Projects/OptixPathTracer/README.md)

Render a room with glass, metal and soft shadows on an NVIDIA RTX GPU.

[Pillar Break](Projects/Pillar%20Break/README.md)

A short Blender scene where the pillar breaks and the fall continues down the stairs.

To edit Pillar Break, install [Blender](https://www.blender.org/download/) and open the scene.
