#!/bin/sh
# FARM (valley): runs dni.Valley.SelfTest headless (-nullrhi), on DNI_MAP if set, else the engine's bare template map with -DNIValley
# (so it works before /Game/Maps/Valley exists). Result: Saved/valley_selftest.txt. Saves go to Saved/SaveGames/Valley/Test.
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
take_run_slot valley_selftest
rm -f Saved/valley_selftest.txt
export DNI_MAP="${DNI_MAP:-/Engine/Maps/Templates/Template_Default}"
MSYS_NO_PATHCONV=1 powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -Yield 0 -GameArgs "-nullrhi -DNIValley -DNIShots=\"$(cygpath -m "$PWD/tools/valley_selftest.txt")\" -DNIPlay -DNITestSaves" -Minutes 6
cat Saved/valley_selftest.txt 2>/dev/null || grep -E "ValleySelfTest|LogDNIValley|Fatal|Ensure|Error" Saved/Logs/DaylightNotIncluded.log | tail -30
