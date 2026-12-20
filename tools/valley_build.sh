#!/bin/sh
# TERRAIN: rebuild /Game/Maps/Valley from Art/valley/terrain (run tools/valley_heightmap.py and tools/valley_layout.py first when data or
# layout changed). Takes the shared lock like tools/level_build.sh. ~3-6 min. Report: Saved/valley_build.json, log: Saved/valley_build.log
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
take_lock valley_build
rm -f Saved/valley_build.json
cmd //c "start /belownormal /b /wait cmd /c tools\\valley_build.bat" > Saved/valley_build.log 2>&1
[ -f Saved/valley_build.json ] || { echo "VALLEY BUILD DIED"; grep -m3 -E "appError called|Error:" Saved/valley_build.log | cut -c1-300; exit 1; }
cat Saved/valley_build.json
