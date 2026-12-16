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
$outputDir = (New-Item -ItemType Directory -Force (Join-Path $PSScriptRoot 'build')).FullName
Push-Location $outputDir
try {
    & cl.exe /nologo /std:c++17 /EHsc /O2 /MT /DUNICODE /D_UNICODE "$PSScriptRoot/src/main.cpp" /Fe:Simulation.exe /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib opengl32.lib comctl32.lib
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    Write-Host "Built $outputDir\Simulation.exe"
} finally {
    Pop-Location
}

