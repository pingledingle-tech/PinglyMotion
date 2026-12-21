@echo off
setlocal
cd /d "%~dp0"
echo Wear one updated SL measure HUD and enable MCP in Aurora.
echo Capture stays local. Owner chat will contain the measurement rows.
choice /C 123Q /M "1 = 5 min, 2 = 15 min, 3 = 60 min, Q = quit"
if errorlevel 4 exit /b
if not errorlevel 1 exit /b
set "pick=%errorlevel%"
set "minutes=5"
if "%pick%"=="2" set "minutes=15"
if "%pick%"=="3" set "minutes=60"
set "PY=py -3"
where py >nul 2>&1 || set "PY=python"
if exist "%~dp0pinglyscript.exe" set "PATH=%~dp0;%PATH%"
%PY% -X utf8 aurora.py --minutes %minutes%
if errorlevel 1 echo Capture or import failed. The HUD stops its solo session automatically.
pause
