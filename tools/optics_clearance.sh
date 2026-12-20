#!/bin/sh
# OPTICS (milestone 1, the blocker): dni.Optics.Clearance on /Game/Maps/Valley, no rendering. Prints Saved/optics_clearance.txt.
# Real map, real collision: incoming sun on the glass, outgoing rays to the beds, terrain profile, mast/spot candidates, sun arc.
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
take_run_slot optics_clearance
trap "rm -rf '$_slot'" EXIT INT TERM
rm -f Saved/optics_clearance.txt
export DNI_MAP="${DNI_MAP:-/Game/Maps/Valley}"
MSYS_NO_PATHCONV=1 powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -Yield 0 -GameArgs "-nullrhi -DNIShots=\"$(cygpath -m "$PWD/tools/optics_clearance.txt")\" -DNIPlay -DNITestSaves" -Minutes 4
cat Saved/optics_clearance.txt 2>/dev/null || grep -E "Clearance|Fatal|Ensure|Error" Saved/Logs/DaylightNotIncluded.log | tail -30
grep -E "dni.Sun:|dni.Optics.Collector" Saved/Logs/DaylightNotIncluded.log | tail -4
