@echo off
rem (lead, 15 Dec 20:50) Compiles moved to the build train (tools/train.sh, D:\DNI_train); nothing is compiled in this project any more.
rem Old callers (queued compile_locked.sh, rebuild.sh, green_build.sh) get the train's latest result at once, so they no longer hold
rem the shared lock while compiling. To wait for a compile of your newest edit, use: sh tools/compile_locked.sh
"C:\Program Files\Git\bin\bash.exe" -c "cd \"$(cygpath -u '%~dp0..')\" && . Saved/train/status.txt && cp -f Saved/train/last_compile.log Saved/compile.log 2>/dev/null; cat Saved/train/last_compile.log 2>/dev/null | tail -5; echo build-train last result: $result; [ \"$result\" = green ] || [ -n \"$last_green\" ]"
if errorlevel 1 exit /b 6
echo Result: Succeeded
exit /b 0
