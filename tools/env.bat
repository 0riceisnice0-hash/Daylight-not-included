@echo off
set "UE=%USERPROFILE%\Epic Games\UE_5.9"
set "PROJ=%~dp0..\DaylightNotIncluded.uproject"
if not exist "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" ( echo Unreal 5.9 not found at "%UE%". Edit tools\env.bat. & exit /b 1 )
