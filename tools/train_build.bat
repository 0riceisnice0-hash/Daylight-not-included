@echo off
rem The build train's compile (tools/train.sh): the separate copy in D:\DNI_train, never this project.
call "%USERPROFILE%\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" DaylightNotIncludedEditor Win64 Development -Project="D:\DNI_train\DaylightNotIncluded.uproject" -WaitMutex -NoHotReload -NoHotReloadFromIDE
