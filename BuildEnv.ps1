$ErrorActionPreference = 'Stop'
$portable = Join-Path $PSScriptRoot 'Tools/Set-SimulationEnv.ps1'
if (Test-Path -LiteralPath $portable) {
    . $portable
} elseif (!(Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    throw 'Open the x64 Native Tools Command Prompt and run Build.cmd from the project folder.'
}
