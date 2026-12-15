@echo off
call "%~dp0env.bat" || exit /b 1
rem Coalescing (INTEGRATOR): no source changed since the last finished compile -> give its result at once (tools/compile_fp.py).
python "%~dp0compile_fp.py" check
if %errorlevel%==10 goto same_ok
if %errorlevel%==11 goto same_failed
call "%UE%\Engine\Build\BatchFiles\Build.bat" DaylightNotIncludedEditor Win64 Development -Project="%PROJ%" -WaitMutex -NoHotReload > "%~dp0..\Saved\compile_last.log" 2>&1
set R=%errorlevel%
type "%~dp0..\Saved\compile_last.log"
python "%~dp0compile_fp.py" save %R%
exit /b %R%
:same_ok
type "%~dp0..\Saved\compile_last.log"
echo Same sources as the last compile, which succeeded: not compiled again.
exit /b 0
:same_failed
type "%~dp0..\Saved\compile_last.log"
echo Same sources as the last compile, which failed: not compiled again.
exit /b 6
