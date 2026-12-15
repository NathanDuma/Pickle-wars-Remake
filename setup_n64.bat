@echo off
rem Double-click once: installs the N64 toolchain (the Modern SDK) in Ubuntu
rem 22.04 under WSL2 (install it first: wsl --install -d Ubuntu-22.04).
rem Runs tools\setup_n64.sh as root; log in build\n64\setup_log.txt
rem (anything WSL itself says goes to build\n64\setup_wsl.txt).
cd /d "%~dp0"
if not exist build\n64 mkdir build\n64
set LOG=build\n64\setup_wsl.txt
rem Which Ubuntu: "Ubuntu-22.04", or plain "Ubuntu"
set WSL_UTF8=1
set DISTRO=
for /f "tokens=*" %%d in ('wsl -l -q') do if "%%d"=="Ubuntu-22.04" set DISTRO=Ubuntu-22.04
if not defined DISTRO for /f "tokens=*" %%d in ('wsl -l -q') do if "%%d"=="Ubuntu" set DISTRO=Ubuntu
wsl -l -v > %LOG% 2>&1
if not defined DISTRO (
    echo No Ubuntu found in WSL. Install it: wsl --install -d Ubuntu-22.04
    echo NO UBUNTU>> %LOG%
    goto end
)
echo Installing the N64 tools in %DISTRO%; this takes a few minutes...
echo distro %DISTRO%>> %LOG%
if exist build\n64\setup_log.txt del build\n64\setup_log.txt
wsl -d %DISTRO% -u root --cd "%CD%" -- bash tools/setup_n64.sh >> %LOG% 2>&1
findstr /c:"SETUP OK" build\n64\setup_log.txt >nul 2>&1
if errorlevel 1 (
    echo SETUP FAILED>> %LOG%
    echo Setup did not finish: see build\n64\setup_log.txt and setup_wsl.txt
) else (
    echo SETUP OK>> %LOG%
    echo Setup finished.
)
:end
pause
