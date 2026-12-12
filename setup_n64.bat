@echo off
rem Double-click once: installs the N64 toolchain (the Modern SDK) in Ubuntu
rem 22.04 under WSL2 (install it first: wsl --install -d Ubuntu-22.04).
rem Runs tools\setup_n64.sh as root; log in build\n64\setup_log.txt.
cd /d "%~dp0"
if not exist build\n64 mkdir build\n64
wsl -d Ubuntu-22.04 -u root --cd "%CD%" -- bash tools/setup_n64.sh
if errorlevel 1 (
    echo.
    echo Setup did not finish: see build\n64\setup_log.txt
) else (
    echo.
    echo Setup finished.
)
pause
