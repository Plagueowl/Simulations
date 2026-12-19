param([switch]$IfNeeded)
$ErrorActionPreference = 'Stop'
$project = $PSScriptRoot
$out = (New-Item -ItemType Directory -Force -Path (Join-Path $project 'build')).FullName
$exe = Join-Path $out 'Fluid.exe'
$source = Get-ChildItem -LiteralPath $project -File | Where-Object { $_.Extension -in '.cpp', '.h', '.frag', '.comp', '.ps1' }
$shaders = @('View.frag','Flow.comp','Tank.frag','Tank.comp')
$missing = $shaders | Where-Object { !(Test-Path -LiteralPath (Join-Path $out $_)) }
if ($IfNeeded -and !$missing -and (Test-Path -LiteralPath $exe)) {
    $built = (Get-Item -LiteralPath $exe).LastWriteTimeUtc
    if (!($source | Where-Object { $_.LastWriteTimeUtc -gt $built })) { return }
}
$paths = @()
if ($env:SIMULATION_TOOLS) { $paths += "$env:SIMULATION_TOOLS/Set-SimulationEnv.ps1" }
$parent = (Get-Item -LiteralPath $project).Parent
while ($parent) {
    $paths += "$($parent.FullName)/Tools/Set-SimulationEnv.ps1"
    $paths += "$($parent.FullName)/Simulations/Tools/Set-SimulationEnv.ps1"
    $parent = $parent.Parent
}
$setup = $paths | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if ($setup) { . $setup }
if (!(Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    throw 'Open the x64 Native Tools prompt for Visual Studio or set SIMULATION_TOOLS to your Tools folder.'
}
Push-Location -LiteralPath $out
try {
    & cl.exe /nologo /std:c++17 /utf-8 /W4 /O2 /EHsc /MT "$project/Fluid.cpp" /Fe:Fluid.exe /link /SUBSYSTEM:WINDOWS /ENTRY:wmainCRTStartup user32.lib gdi32.lib opengl32.lib
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    foreach ($shader in $shaders) {
        Copy-Item -LiteralPath (Join-Path $project $shader) -Destination $out -Force
    }
} finally { Pop-Location }
