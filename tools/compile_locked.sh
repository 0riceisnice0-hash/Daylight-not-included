#!/bin/sh
# One build at a time for everybody. Prints errors only; full log in Saved/compile.log.
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
take_lock compile
cmd //c "tools\\compile.bat" > Saved/compile.log 2>&1; r=$?
# The next compile overwrites Saved/compile.log as soon as the lock is free: COMPILE_LOG=<file> keeps your own copy.
[ -n "$COMPILE_LOG" ] && cp Saved/compile.log "$COMPILE_LOG"
grep -E "error|Result" Saved/compile.log | sort -u | cut -c1-320 | head -40
exit $r
