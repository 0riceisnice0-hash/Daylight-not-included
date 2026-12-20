@echo off
rem TERRAIN: builds /Game/Maps/Valley (tools/valley_build.py). Run through tools/valley_build.sh (takes the shared lock).
call "%~dp0env.bat" || exit /b 1
for /f "usebackq delims=" %%P in (`powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0run_copy.ps1"`) do set "PROJ=%%P"
set "SCRIPT=%~dp0valley_build.py"
if not "%~1"=="" set "SCRIPT=%~dp0%~1"
set "SCRIPT=%SCRIPT:\=/%"
"%UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%PROJ%" -run=pythonscript -script="%SCRIPT%" -AllowCommandletRendering -unattended -nosplash -stdout -FullStdOutLogOutput
