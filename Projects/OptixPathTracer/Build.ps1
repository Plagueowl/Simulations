$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../../BuildEnv.ps1"
$build = Join-Path $PSScriptRoot 'build'
& cmake -S $PSScriptRoot -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_CONFIGURATION=Release "-DCUDAToolkit_ROOT=$env:CUDA_PATH" "-DOPTIX_ROOT=$env:OPTIX_ROOT"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& cmake --build $build --parallel
exit $LASTEXITCODE

