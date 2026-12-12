@echo off
rem Double-click: builds the game, then checks it still plays exactly like the
rem recorded baseline (tools\check.py). The first run records the baseline.
rem Re-record on purpose: check.bat record
cd /d "%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -File build.ps1
if errorlevel 1 goto end
python tools\check.py %*
:end
pause
