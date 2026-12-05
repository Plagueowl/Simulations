@echo off
call "%~dp0Build.cmd"
if errorlevel 1 exit /b 1
start "" "%~dp0build\Simulation.exe"
