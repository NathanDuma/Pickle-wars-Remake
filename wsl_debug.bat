@echo off
cd /d "%~dp0"
wsl --shutdown > build\n64\t6.txt 2>&1
echo shutdown done>> build\n64\t6.txt
start "" /b cmd /c "wsl -d Ubuntu -- echo plain ok > build\n64\t7.txt 2>&1"
start "" /b cmd /c "wsl -d Ubuntu -u root -- head -3 /etc/os-release > build\n64\t8.txt 2>&1"
timeout /t 40
