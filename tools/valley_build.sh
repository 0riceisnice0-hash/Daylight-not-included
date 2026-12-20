#!/bin/sh
# TERRAIN: rebuild /Game/Maps/Valley from Art/valley/terrain (run tools/valley_heightmap.py and tools/valley_layout.py first when data or
# layout changed). Takes the shared lock like tools/level_build.sh. ~3-6 min. Report: Saved/valley_build.json, log: Saved/valley_build.log
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
# (lead, 21 Dec) While the LIVE editor (tools/live_editor.ps1) has the Valley open, a scripted rebuild would overwrite the map under it.
# Run your build step INSIDE the live editor instead: python tools/live.py run <script.py>. DNI_LIVE_OVERRIDE=1 only if the lead says so.
lp=$(cat Saved/LiveEditor/pid 2>/dev/null | tr -d '\r ')
if [ -n "$lp" ] && [ -z "$DNI_LIVE_OVERRIDE" ] && tasklist //FI "PID eq $lp" 2>/dev/null | grep -qi UnrealEditor; then
	echo "REFUSED: the live editor (pid $lp) has /Game/Maps/Valley open. Push the change live: python tools/live.py run <script.py>"; exit 3
fi
take_lock valley_build
rm -f Saved/valley_build.json
cmd //c "start /belownormal /b /wait cmd /c tools\\valley_build.bat" > Saved/valley_build.log 2>&1
[ -f Saved/valley_build.json ] || { echo "VALLEY BUILD DIED"; grep -m3 -E "appError called|Error:" Saved/valley_build.log | cut -c1-300; exit 1; }
cat Saved/valley_build.json
