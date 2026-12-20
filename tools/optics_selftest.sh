#!/bin/sh
# OPTICS: runs dni.Optics.ValleyTest with no rendering (can run while the user plays), prints Saved/optics_valley_selftest.txt.
#   sh tools/optics_selftest.sh            (map: DNI_MAP or the runner's default; the test builds its own stand-in valley far away)
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
take_run_slot optics_selftest
trap "rm -rf '$_slot'" EXIT INT TERM
rm -f Saved/optics_valley_selftest.txt
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -Yield 0 -GameArgs "-nullrhi -DNIShots=\"$(cygpath -m "$PWD/tools/optics_selftest.txt")\" -DNIPlay -DNITestSaves" -Minutes 4
cat Saved/optics_valley_selftest.txt 2>/dev/null || grep -E "ValleyTest|Fatal|Ensure|error" Saved/Logs/DaylightNotIncluded.log | tail -30
