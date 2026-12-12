@echo off
rem Double-click: builds the Nintendo 64 ROM (build\n64\pickle.z64) in Ubuntu
rem under WSL2, with the Modern SDK (run setup_n64.bat once first).
rem The log goes to build\n64\build_log.txt.
rem   build_n64.bat clean   removes the N64 build output first
cd /d "%~dp0"
if not exist build\n64 mkdir build\n64
wsl -d Ubuntu-22.04 --cd "%CD%" -- bash -lc "if [ ! -f n64/Makefile ]; then echo 'n64/Makefile is not written yet'; exit 2; fi; make -f n64/Makefile %*" > build\n64\build_log.txt 2>&1
if errorlevel 1 (
    echo BUILD FAILED>> build\n64\build_log.txt
) else (
    echo BUILD OK>> build\n64\build_log.txt
)
type build\n64\build_log.txt
pause
