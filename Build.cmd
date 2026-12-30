@echo off
cd /d "%~dp0"
cmake -S . -B smooth -A x64 || exit /b 1
cmake --build smooth --config Release || exit /b 1

