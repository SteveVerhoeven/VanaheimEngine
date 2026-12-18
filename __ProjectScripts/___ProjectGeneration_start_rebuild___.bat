pushd ..\
powershell -NoProfile -File scripts\Fetch-Physics.ps1
if errorlevel 1 (popd & exit /b 1)
call Libs\Premake\premake5.exe vs2019

start VanaheimEngine.sln
MSBuild VanaheimEngine.sln

popd

PAUSE