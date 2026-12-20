@echo off
rem Only INTEGRATOR runs level builds (lead's rule, 15 Dec): tools/level_build.sh sets DNI_LEVEL_OK.
if not defined DNI_LEVEL_OK ( echo Level builds are INTEGRATOR's now: ask INTEGRATOR. Skipped. & exit /b 0 )
call "%~dp0env.bat" || exit /b 1
rem (lead, 20 Dec) open the run copy so this project's DLL stays free for tools/land.sh
for /f "usebackq delims=" %%P in (`powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0run_copy.ps1"`) do set "PROJ=%%P"
rem Forward slashes: Unreal turns \t in a script path into a tab.
set "SCRIPT=%~dp0build_level.py"
set "SCRIPT=%SCRIPT:\=/%"
"%UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%PROJ%" -run=pythonscript -script="%SCRIPT%" -AllowCommandletRendering -unattended -nosplash -stdout -FullStdOutLogOutput
type "%~dp0..\Saved\build_level.json"
