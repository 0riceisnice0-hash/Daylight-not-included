@echo off
call "%~dp0env.bat" || ( pause & exit /b 1 )
start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%PROJ%" /Game/Maps/Cavern -game -fullscreen -nosplash
