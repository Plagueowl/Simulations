$ErrorActionPreference='Stop'
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent
while ($root.Parent -and !(Test-Path -LiteralPath "$($root.FullName)/BuildEnv.ps1")) {
    $root = $root.Parent
}
if (Test-Path -LiteralPath "$($root.FullName)/BuildEnv.ps1") {
    . "$($root.FullName)/BuildEnv.ps1"
} else {
    . "$($root.FullName)/Simulations/BuildEnv.ps1"
}
$out=(New-Item -ItemType Directory -Force "$PSScriptRoot/build").FullName
Push-Location $out
try {
    & cl.exe /nologo /std:c++17 /O2 /EHsc /MT "$PSScriptRoot/Wormhole.cpp" /Fe:WormholePOV.exe /link /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup user32.lib gdi32.lib opengl32.lib
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    Copy-Item -LiteralPath "$PSScriptRoot/scene.frag" -Destination $out -Force
} finally { Pop-Location }
