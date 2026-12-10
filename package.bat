@echo off
rem Double-click to build and make dist\PickleWars.zip to send to others (calls build.ps1 -Package).
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" -Package %*
pause
