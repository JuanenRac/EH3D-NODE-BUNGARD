@echo off
rem PRETTY_RUN_BEGIN
if not defined PRETTY_MODE set "PRETTY_MODE=build"
set "PRETTY_PY=python"
where py >nul 2>&1 && set "PRETTY_PY=py -3"
if not defined PRETTY_RUN if exist "%~dp0tools\pretty_run.py" (
    set "PRETTY_RUN=1"
    set "NOPAUSE=1"
    %PRETTY_PY% "%~dp0tools\pretty_run.py" --wrap --mode %PRETTY_MODE% -- cmd /d /c "%~f0" %*
    rem 9009: python is not there; the script then runs by itself and waits before it closes
    if not errorlevel 9009 exit /b
    set "NOPAUSE="
)
rem PRETTY_RUN_END
rem EH3D-NODE-BUNGARD: builds the host tests of the core. The firmware itself is built with tools\build_node.sh (WSL or Linux, Docker).
rem   build.bat            runs the host tests
setlocal
cd /d "%~dp0"
cmake -S tests -B build\host
if errorlevel 1 goto :end
cmake --build build\host --config Debug
if errorlevel 1 goto :end
ctest --test-dir build\host -C Debug --output-on-failure
:end
if not defined NOPAUSE pause
endlocal
