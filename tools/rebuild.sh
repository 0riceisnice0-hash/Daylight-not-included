#!/bin/sh
# Role 5 only: compile, then rebuild the level, under one lock. Logs in Saved/. DNI_HOLD=cave keeps an area's current import.
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
take_lock rebuild
cmd //c "start /belownormal /b /wait cmd /c tools\\compile.bat" > Saved/compile.log 2>&1; r=$?
grep -E "error|Result" Saved/compile.log | sort -u | cut -c1-260 | head -25
# cmd's start /wait does not pass the compiler's failure on, so read the result.
[ $r = 0 ] && grep -q "Result: Succeeded" Saved/compile.log || { echo "COMPILE FAILED"; exit 1; }
rm -f Saved/build_level.json
cmd //c "start /belownormal /b /wait cmd /c tools\\build_level.bat" > Saved/level.log 2>&1
[ -f Saved/build_level.json ] || { echo "LEVEL BUILD DIED"; grep -m1 -A2 "appError called" Saved/level.log | cut -c1-300; grep "Callstack.*DNI" Saved/level.log | cut -c1-260 | head -8; exit 1; }
grep -v '"imported' Saved/build_level.json | cut -c1-600
