#!/bin/sh
# Role 5 only. Runs dni.Factory.Bench 1000 in a scratch farm with no rendering at all, so it can run while the user plays.
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
DNI_STOP_GAMES=1 take_lock bench
rm -f Saved/factory_bench.txt
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -Yield 0 -GameArgs "-nullrhi -DNIShots=\"$(cygpath -m "$PWD/tools/bench.txt")\" -DNIPlay -DNITestSaves" -Minutes 8
cat Saved/factory_bench.txt || grep -E "LogDNI|Fatal|Ensure" Saved/Logs/DaylightNotIncluded.log | tail -20
