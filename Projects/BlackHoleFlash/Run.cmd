@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "runner=python"
if defined SIMULATION_TOOLS if exist "%SIMULATION_TOOLS%\python\python.exe" goto shared
set "base=%CD%"
:find
for %%T in ("%base%\Tools" "%base%\Simulations\Tools") do (
    if exist "%%~fT\python\python.exe" (
        set "SIMULATION_TOOLS=%%~fT"
        goto shared
    )
)
for %%P in ("%base%\..") do (
    if /i "%%~fP"=="%base%" goto run
    set "base=%%~fP"
)
goto find

:shared
set "runner=%SIMULATION_TOOLS%\python\python.exe"
:run
"%runner%" run.py %*
if errorlevel 1 (
    popd
    exit /b 1
)
if not defined SIMULATION_NO_VIEWER start "" "%CD%\viewer.html"
popd
exit /b 0
