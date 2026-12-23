@echo off
setlocal DisableDelayedExpansion
set "REVIEW_ROOT=%~dp0"
set "REVIEW_PACKAGE=%REVIEW_ROOT%vanir-session27-onboarding-review-x64.zip"
set "REVIEW_SCRIPT=%REVIEW_ROOT%Test-VanirSession27Acceptance.ps1"
set "REVIEW_POWERSHELL=%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe"
set "REVIEW_REPORT=%REVIEW_ROOT%session27-observations.json"
set "REVIEW_AUTOMATED="
if "%VANIR_S27_COMPANION_REHEARSAL%"=="1" set "REVIEW_AUTOMATED=1"
if "%VANIR_S27_COMPANION_LAUNCH_ONLY%"=="1" set "REVIEW_AUTOMATED=1"
if not exist "%REVIEW_PACKAGE%" goto missing
if not exist "%REVIEW_SCRIPT%" goto missing
if "%VANIR_S27_COMPANION_REHEARSAL%"=="1" goto rehearsal
if "%VANIR_S27_COMPANION_LAUNCH_ONLY%"=="1" goto launch

echo.
echo Vanir Session 27 x64 - offline acceptance
echo Nothing is uploaded or approved by this companion.
echo [1] Open Vanir and record my observations
echo [2] Open Vanir without recording
echo [3] Record observations from this exact build without launching again
echo [4] Exit
"%SystemRoot%\System32\choice.exe" /c 1234 /n /m "Choose: "
if errorlevel 255 goto choiceerror
if errorlevel 4 exit /b 0
if errorlevel 3 goto record
if errorlevel 2 goto launch
if errorlevel 1 goto launchrecord
goto choiceerror

:launchrecord
"%REVIEW_POWERSHELL%" -NoLogo -NoProfile -File "%REVIEW_SCRIPT%" -Package "%REVIEW_PACKAGE%" -Launch -Report "%REVIEW_REPORT%"
goto done

:launch
"%REVIEW_POWERSHELL%" -NoLogo -NoProfile -File "%REVIEW_SCRIPT%" -Package "%REVIEW_PACKAGE%" -Launch
goto done

:record
"%REVIEW_POWERSHELL%" -NoLogo -NoProfile -File "%REVIEW_SCRIPT%" -Package "%REVIEW_PACKAGE%" -Report "%REVIEW_REPORT%"
goto done

:rehearsal
"%REVIEW_POWERSHELL%" -NoLogo -NoProfile -File "%REVIEW_SCRIPT%" -Package "%REVIEW_PACKAGE%" -Report "%REVIEW_ROOT%synthetic-rehearsal.json" -Rehearsal
goto done

:missing
echo Put the untouched inner vanir-session27-onboarding-review-x64.zip beside this launcher.
echo Both launcher and PowerShell helper must be extracted. See READ-FIRST.txt.
if not defined REVIEW_AUTOMATED pause
exit /b 2

:choiceerror
echo No choice was recorded. No observations were written.
if not defined REVIEW_AUTOMATED pause
exit /b 2

:done
set "REVIEW_EXIT=%ERRORLEVEL%"
if not "%REVIEW_EXIT%"=="0" echo Review did not finish. Check the message above. No existing report was replaced.
if not defined REVIEW_AUTOMATED pause
exit /b %REVIEW_EXIT%
