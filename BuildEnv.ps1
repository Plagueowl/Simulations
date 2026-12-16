$ErrorActionPreference = 'Stop'
$toolsRoot = if ($env:SIMULATION_TOOLS) { $env:SIMULATION_TOOLS } else { Join-Path $PSScriptRoot 'Tools' }
$portable = Join-Path $toolsRoot 'Set-SimulationEnv.ps1'
if (Test-Path -LiteralPath $portable) {
    . $portable
} elseif (!(Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    throw 'Open the x64 Native Tools Command Prompt or set SIMULATION_TOOLS to your Tools folder.'
}

function Build-CudaShader([string]$Source, [string]$OutputFile) {
    if (Test-Path -LiteralPath "$toolsRoot/compile-nvrtc.py") {
        & "$toolsRoot/python/python.exe" "$toolsRoot/compile-nvrtc.py" $Source $OutputFile
    } elseif (Get-Command nvcc.exe -ErrorAction SilentlyContinue) {
        & nvcc.exe -ptx -std=c++17 -arch=compute_75 $Source -o $OutputFile
    } else {
        throw 'Set SIMULATION_TOOLS to your Tools folder or add the CUDA Toolkit to PATH.'
    }
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
}
