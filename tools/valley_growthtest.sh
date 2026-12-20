#!/bin/sh
# FARM (valley, milestone 1): dni.Valley.GrowthTest on /Game/Maps/Valley (DNI_MAP to override = TEST MAP, which the output says).
# Real ridge-collector light; beds planted and soil wet/dry set by code (said in the output). Result: Saved/valley_growthtest.txt
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
take_run_slot valley_growthtest
rm -f Saved/valley_growthtest.txt
export DNI_MAP="${DNI_MAP:-/Game/Maps/Valley}"
MSYS_NO_PATHCONV=1 powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -Yield 0 -GameArgs "-nullrhi -DNIShots=\"$(cygpath -m "$PWD/tools/valley_growthtest.txt")\" -DNIPlay -DNITestSaves" -Minutes 9
cat Saved/valley_growthtest.txt 2>/dev/null || grep -E "ValleyGrowthTest|LogDNIValley|Fatal|Ensure|Error" Saved/Logs/DaylightNotIncluded.log | tail -30
