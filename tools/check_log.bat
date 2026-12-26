@echo off
rem Double-click: builds the game (build.ps1) and runs the checks
rem (tools\check.py), with everything written to build\check_log.txt.
cd /d "%~dp0.."
if not exist build mkdir build
powershell -NoProfile -ExecutionPolicy Bypass -Command "& '.\build.ps1' *>&1 | Out-File -Encoding ascii build\check_log.txt"
if errorlevel 1 (
    echo BUILD FAILED>> build\check_log.txt
    exit /b 1
)
python tools\check.py >> build\check_log.txt 2>&1
echo CHECK DONE>> build\check_log.txt
