@echo off
rem Double-click: builds the Nintendo 64 ROM (build\n64\pickle.z64) in Ubuntu
rem under WSL2, with the Modern SDK (run setup_n64.bat once first).
rem The log goes to build\n64\build_log.txt.
rem   build_n64.bat clean   removes the N64 build output first
cd /d "%~dp0"
if not exist build\n64 mkdir build\n64
set LOG=build\n64\build_log.txt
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
wsl -d %DISTRO% --cd "%CD%" -- bash -lc "if [ ! -f n64/pickle.mk ]; then echo 'n64/pickle.mk is not written yet'; exit 2; fi; make -f n64/pickle.mk %* && echo BUILD OK || echo BUILD FAILED" >> %LOG% 2>&1
type %LOG%
:end
pause
