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
$build = (New-Item -ItemType Directory -Force "$PSScriptRoot/build").FullName
Push-Location $build
try {
    Build-CudaShader "$PSScriptRoot/src/rtx_kernel.cu" "$build/rtx_kernel.ptx"
    & cl.exe /nologo /std:c++17 /EHsc /O2 /W4 /MT "$PSScriptRoot/src/main.cpp" "/I$env:CUDA_PATH/include" /Fe:FishEye.exe /link user32.lib gdi32.lib "$env:CUDA_PATH/lib/x64/cuda.lib"
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
} finally {
    Pop-Location
}
