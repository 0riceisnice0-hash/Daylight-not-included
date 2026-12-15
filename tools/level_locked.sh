#!/bin/sh
# Role 5 only: build the level without compiling, under the shared lock. Log: Saved/level.log
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
take_lock level
rm -f Saved/build_level.json
cmd //c "tools\\build_level.bat" > Saved/level.log 2>&1; echo "level exit $?"
cat Saved/build_level.json
grep -E "LogPython: Error|Fatal|Assertion|error X|Failed to compile" Saved/level.log | cut -c1-300 | sort -u | head -30
