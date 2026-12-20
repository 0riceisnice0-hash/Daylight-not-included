#!/bin/sh
# Role 5 only. Runs dni.Factory.SelfTest in a scratch farm with no rendering at all, so it can run while the user plays.
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
take_run_slot selftest   # (lead, 20 Dec) a game run, not exclusive: pictures and lands keep going
# one selftest at a time (they share report files)
until mkdir Saved/.selftest_only 2>/dev/null; do _o=$(cat Saved/.selftest_only/pid 2>/dev/null); [ -n "$_o" ] && ! kill -0 "$_o" 2>/dev/null && rm -rf Saved/.selftest_only; sleep 3; done
echo $$ > Saved/.selftest_only/pid; trap "rm -rf Saved/.selftest_only '$_slot'" EXIT INT TERM
rm -f Saved/factory_selftest.txt
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -Yield 0 -GameArgs "-nullrhi -DNIShots=\"$(cygpath -m "$PWD/tools/selftest.txt")\" -DNIPlay -DNITestSaves" -Minutes 6
cat Saved/factory_selftest.txt || grep -E "LogDNI|Fatal|Ensure" Saved/Logs/DaylightNotIncluded.log | tail -20
