$ErrorActionPreference = 'Stop'
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent
while ($root.Parent -and !(Test-Path -LiteralPath "$($root.FullName)/BuildEnv.ps1")) {
    $root = $root.Parent
}
if (Test-Path -LiteralPath "$($root.FullName)/BuildEnv.ps1") {
    . "$($root.FullName)/BuildEnv.ps1"
} else {
    . "$($root.FullName)/Simulations/BuildEnv.ps1"
}
$build = Join-Path $PSScriptRoot 'build'
$cache = Join-Path $build 'CMakeCache.txt'
$options = @()
if (Test-Path -LiteralPath $cache) {
    $source = (Get-Content -LiteralPath $cache | Where-Object { $_ -like 'CMAKE_HOME_DIRECTORY:INTERNAL=*' }) -replace '^.*?=', ''
    if ($source -ne $PSScriptRoot.Replace('\', '/')) { $options += '--fresh' }
}
& cmake @options -S $PSScriptRoot -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_CONFIGURATION=Release "-DCUDAToolkit_ROOT=$env:CUDA_PATH" "-DOPTIX_ROOT=$env:OPTIX_ROOT"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& cmake --build $build --parallel
exit $LASTEXITCODE

