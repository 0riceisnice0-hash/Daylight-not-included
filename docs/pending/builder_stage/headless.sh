#!/bin/sh
# BUILDER: SelfTest + Bench 1200 with no rendering (-nullrhi), under the shared lock. Writes Saved/factory_selftest.txt and Saved/factory_bench.txt.
cd "$(dirname "$0")/../../.." || exit 1
. tools/lock.sh
take_lock builder-selftest
rm -f Saved/factory_selftest.txt Saved/factory_bench.txt
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -Yield 0 -GameArgs "-nullrhi -unattended -DNIShots=\"$(cygpath -m "$PWD/docs/pending/builder_stage/headless_list.txt")\" -DNIPlay -DNITestSaves" -Minutes 6
echo "== selftest"; cat Saved/factory_selftest.txt 2>/dev/null || echo "(none)"
echo "== bench"; cat Saved/factory_bench.txt 2>/dev/null || echo "(none)"
grep -E "Fatal|Assertion|Ensure|FactorySelfTest|FactoryBench" Saved/Logs/DaylightNotIncluded.log | tail -15
