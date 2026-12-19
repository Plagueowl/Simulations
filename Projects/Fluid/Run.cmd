@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Build.ps1" -IfNeeded
if errorlevel 1 (
    pause
    exit /b 1
)
if "%~1"=="" (
    start "" "%~dp0build\Fluid.exe"
) else (
    "%~dp0build\Fluid.exe" %*
    exit /b
)
