#!/bin/sh
# Role 5 only. Runs dni.Factory.SelfTest in a scratch farm with no rendering at all, so it can run while the user plays.
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
take_lock selftest
rm -f Saved/factory_selftest.txt
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -Yield 0 -GameArgs "-nullrhi -DNIShots=\"$(cygpath -m "$PWD/tools/selftest.txt")\" -DNIPlay -DNITestSaves" -Minutes 6
cat Saved/factory_selftest.txt || grep -E "LogDNI|Fatal|Ensure" Saved/Logs/DaylightNotIncluded.log | tail -20
