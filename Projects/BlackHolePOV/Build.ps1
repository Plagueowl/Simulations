$ErrorActionPreference='Stop'
. "$PSScriptRoot/../../BuildEnv.ps1"
$out=(New-Item -ItemType Directory -Force "$PSScriptRoot/build").FullName
Push-Location $out
try {
    & cl.exe /nologo /std:c++17 /O2 /EHsc /MT "$PSScriptRoot/BlackHole.cpp" /Fe:BlackHolePOV.exe /link /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup user32.lib gdi32.lib opengl32.lib
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    if (Test-Path "$env:SIMULATION_TOOLS/compile-nvrtc.py") {
        & "$env:SIMULATION_TOOLS/python/python.exe" "$env:SIMULATION_TOOLS/compile-nvrtc.py" "$PSScriptRoot/kerr/model.cu" "$out/kerr.ptx"
        if ($LASTEXITCODE) { exit $LASTEXITCODE }
    }
    Copy-Item -LiteralPath "$PSScriptRoot/scene.frag" -Destination $out -Force
} finally { Pop-Location }
