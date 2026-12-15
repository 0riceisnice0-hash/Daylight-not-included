@echo off
rem The editor module must be compiled first (tools\compile.bat): this builds only the game, so it works while someone plays.
rem Usage: package.bat [Shipping|Development]. Output: Builds\_staging\<config>\Windows; finished betas are copied to Builds\Beta N
call "%~dp0env.bat" || exit /b 1
set "CFG=%~1"
if "%CFG%"=="" set "CFG=Shipping"
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%PROJ%" -noP4 -platform=Win64 -clientconfig=%CFG% -build -nocompileeditor -cook -stage -pak -iostore -compressed -archive -archivedirectory="%~dp0..\Builds\_staging\%CFG%" -unattended -utf8output -WaitForUATMutex
