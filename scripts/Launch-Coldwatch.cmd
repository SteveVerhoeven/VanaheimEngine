@echo off
setlocal
cd /d "%~dp0Vanir" || exit /b 1
start "Coldwatch - Signal 07" Vanir.exe --coldwatch
