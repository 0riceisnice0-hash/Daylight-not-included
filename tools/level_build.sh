#!/bin/sh
# INTEGRATOR: the level build only (no compile), under the shared lock. Use after tools/green_build.sh:
#   DNI_CAVE3=1 DNI_MAP=/Game/Maps/Hollow_Try bash tools/green_build.sh sh tools/level_build.sh
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
take_lock level_build
rm -f Saved/build_level.json
export DNI_LEVEL_OK=1
cmd //c "start /belownormal /b /wait cmd /c tools\\build_level.bat" > Saved/level.log 2>&1
[ -f Saved/build_level.json ] || { echo "LEVEL BUILD DIED"; grep -m1 -A2 "appError called" Saved/level.log | cut -c1-300; exit 1; }
grep -v '"imported' Saved/build_level.json | cut -c1-600
