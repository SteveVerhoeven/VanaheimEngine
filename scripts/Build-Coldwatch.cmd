@echo off
where pwsh.exe >nul 2>nul
if errorlevel 1 (
    echo PowerShell 7 ^(pwsh.exe^) is required to build Coldwatch. 1>&2
    exit /b 1
)
pwsh.exe -NoProfile -File "%~dp0Build-Coldwatch.ps1" %*
exit /b %errorlevel%
