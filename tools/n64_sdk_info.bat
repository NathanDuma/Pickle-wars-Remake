@echo off
rem Copies N64 SDK headers and samples to build\n64\reference\sdk (for Claude to read).
cd /d "%~dp0.."
wsl -d Ubuntu -u root --cd "%CD%" -- bash tools/n64_sdk_info.sh
