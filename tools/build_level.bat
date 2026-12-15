@echo off
call "%~dp0env.bat" || exit /b 1
rem Forward slashes: Unreal turns \t in a script path into a tab.
set "SCRIPT=%~dp0build_level.py"
set "SCRIPT=%SCRIPT:\=/%"
"%UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%PROJ%" -run=pythonscript -script="%SCRIPT%" -AllowCommandletRendering -unattended -nosplash -stdout -FullStdOutLogOutput
type "%~dp0..\Saved\build_level.json"
