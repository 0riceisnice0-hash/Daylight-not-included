@echo off
call "%~dp0env.bat" || ( pause & exit /b 1 )
start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%PROJ%" /Game/Maps/Hollow_Try -DNIMap=/Game/Maps/Hollow_Try -game -fullscreen -nosplash
