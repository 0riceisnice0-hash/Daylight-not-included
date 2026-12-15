@echo off
call "%~dp0env.bat" || exit /b 1
call "%UE%\Engine\Build\BatchFiles\Build.bat" DaylightNotIncludedEditor Win64 Development -Project="%PROJ%" -WaitMutex -NoHotReload
