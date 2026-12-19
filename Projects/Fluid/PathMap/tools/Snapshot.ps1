$ErrorActionPreference='Stop'
$map=Split-Path -Parent $PSScriptRoot
$source=Split-Path -Parent $map
$files=[ordered]@{}
Get-ChildItem -LiteralPath $source -File | Where-Object {$_.Extension -in '.h','.cpp','.comp','.frag','.cmd','.ps1'} | Sort-Object Name | ForEach-Object {
    $files[$_.Name]=[IO.File]::ReadAllLines($_.FullName)
}
if(!$files.Contains('Fluid.cpp')){throw "Place PathMap inside Fluid first"}
foreach($name in 'Measure.h','Record.h','Record.ps1'){
    $files["tools/$name"]=[IO.File]::ReadAllLines("$PSScriptRoot/$name")
}
$utf8=New-Object System.Text.UTF8Encoding($false)
[IO.File]::WriteAllText("$map/assets/source.js",("window.SOURCES = "+($files | ConvertTo-Json -Depth 4 -Compress)+";"),$utf8)
Copy-Item -LiteralPath "$source/Fluid.png" -Destination "$map/assets/lab.png" -Force
Write-Output "Saved $($files.Count) source files. Check the line references in paths.js after a source change."
