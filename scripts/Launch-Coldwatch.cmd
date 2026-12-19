@echo off
setlocal
if exist "%~dp0Coldwatch\Coldwatch.exe" (
    start "Coldwatch - Signal 07" "%~dp0Coldwatch\Coldwatch.exe"
    exit /b
)
rem Compatibility launch for the Win32 editor package.
cd /d "%~dp0Vanir" || exit /b 1
start "Coldwatch - Signal 07" Vanir.exe --coldwatch
