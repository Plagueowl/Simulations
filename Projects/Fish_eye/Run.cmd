@echo off
call "%~dp0Build.cmd" || exit /b 1
cd /d "%~dp0"
"%~dp0build\FishEye.exe"
