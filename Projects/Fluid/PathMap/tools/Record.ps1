param([string]$Scratch=[IO.Path]::GetTempPath())
$ErrorActionPreference='Stop'
$map=Split-Path -Parent $PSScriptRoot
$source=Split-Path -Parent $map
$dir=Join-Path $Scratch ("Fluid profile "+[Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $dir | Out-Null
Write-Output "Compiling temporary copy at $dir"
Get-ChildItem -LiteralPath $source -File | Where-Object {$_.Extension -in '.cpp','.h','.comp','.frag','.ps1'} | ForEach-Object {
    Copy-Item -LiteralPath $_.FullName -Destination $dir
}
Copy-Item -LiteralPath "$PSScriptRoot/Record.h","$PSScriptRoot/Measure.h" -Destination $dir
function Add-FluidMarker([string]$File,[string]$Anchor,[string]$Code){
    $path=Join-Path $dir $File
    $s=[IO.File]::ReadAllText($path)
    if ($s.IndexOf($Anchor) -lt 0 -or $s.IndexOf($Anchor) -ne $s.LastIndexOf($Anchor)){throw "Check the marker in $File at $Anchor"}
    [IO.File]::WriteAllText($path,$s.Replace($Anchor,$Code))
}
Add-FluidMarker 'Tank.h' '#include "Solver.h"' ('#include "Solver.h"'+[Environment]::NewLine+'#include "Record.h"')
$steps='run(1);run(2,count);run(3);run(4);run(5);run(6);run(7);run(8,count);run(13,columns);'
$i=0
$s='mapcapture::stamp(0);'
foreach($part in $steps.Split(';')){if($part){$i++;$s+="$part;mapcapture::stamp($i);"}}
Add-FluidMarker 'Tank.h' $steps $s
$call='readBack(0x90D2,0,sizeof(stat),stat.data());'
Add-FluidMarker 'Tank.h' $call ("mapcapture::beforeRead();"+$call+"mapcapture::afterRead();")
Add-FluidMarker 'Tank.h' 'run(9,8*nodes);run(10,count);run(11,8*nodes);' 'mapcapture::stamp(10);run(9,8*nodes);mapcapture::stamp(11);run(10,count);mapcapture::stamp(12);run(11,8*nodes);mapcapture::stamp(13);'
Add-FluidMarker 'Aquarium.h' 'glRectd(-1,-1,1,1);gpu.use(0);flatView();' 'glRectd(-1,-1,1,1);mapcapture::stamp(14);gpu.use(0);flatView();'
Add-FluidMarker 'Fluid.cpp' '#include "TankControls.h"' ('#include "TankControls.h"'+[Environment]::NewLine+'#include "Measure.h"')
Add-FluidMarker 'Fluid.cpp' 'Text action=argv[1];' 'Text action=argv[1];if(action==L"profile"){mapcapture::record();return;}'
if (!$env:SIMULATION_TOOLS){
    $d=Get-Item -LiteralPath $source
    while($d){
        foreach($suffix in 'Tools','Simulations/Tools'){
            $tools=Join-Path $d.FullName $suffix
            if(Test-Path -LiteralPath "$tools/Set-SimulationEnv.ps1"){$env:SIMULATION_TOOLS=$tools;break}
        }
        if($env:SIMULATION_TOOLS){break}
        $d=$d.Parent
    }
}
Push-Location -LiteralPath $dir
try {
    & "$dir/Build.ps1"
    if($LASTEXITCODE){throw "Compiler error"}
    $p=Start-Process -FilePath "$dir/build/Fluid.exe" -ArgumentList 'profile' -WorkingDirectory $dir -Wait -WindowStyle Hidden -PassThru -RedirectStandardError "$dir/error.log"
    if ($p.ExitCode){throw [IO.File]::ReadAllText("$dir/error.log")}
    $data=Get-Content -Raw -LiteralPath "$dir/run.json" | ConvertFrom-Json
    $data | Add-Member -NotePropertyName samples -NotePropertyValue @(Import-Csv -LiteralPath "$dir/times.csv")
    $utf8=New-Object System.Text.UTF8Encoding($false)
    [IO.File]::WriteAllText("$map/assets/measurement.js",("window.MEASURE = "+($data | ConvertTo-Json -Depth 4 -Compress)+";"),$utf8)
    Copy-Item -LiteralPath "$dir/times.csv" -Destination "$map/assets/times.csv" -Force
    Add-Type -AssemblyName System.Drawing
    $image=[System.Drawing.Image]::FromFile("$dir/impact.bmp")
    try {$image.Save("$map/assets/frame.png",[System.Drawing.Imaging.ImageFormat]::Png)}finally{$image.Dispose()}
    Get-Content -LiteralPath "$dir/run.json"
    Get-Content -LiteralPath "$dir/times.csv" -First 4
}finally{Pop-Location}
