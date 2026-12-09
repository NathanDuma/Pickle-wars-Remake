@echo off
rem Double-click to build and run OpenPickleWars (calls build.ps1 -Run).
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" -Run %*
if errorlevel 1 pause
