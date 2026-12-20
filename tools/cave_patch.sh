#!/bin/sh
# CAVE fast patch (20 Dec): scanned rock/ground materials + scanned rock models into Hollow_Try WITHOUT a full level build (~1-2 min).
# Takes the lock (writes assets + the map). Then tools/snap.sh restarts its game on the new map by itself.
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
export DNI_STOP_GAMES=1      # running games hold the assets this rewrites open (Windows error 32 -> 'map did not save')
take_lock cave_patch
for _sd in Saved/ShotServer Saved/ShotServer/A Saved/ShotServer/B; do   # wait for the picture games to really close
	_sp=$(cat $_sd/wrapper.pid 2>/dev/null); _w=0
	while [ -n "$_sp" ] && kill -0 "$_sp" 2>/dev/null && [ $_w -lt 90 ]; do sleep 1; _w=$((_w + 1)); done
done
rm -f Saved/cave_patch.json
UE="$USERPROFILE/Epic Games/UE_5.9"
SCRIPT="$(cygpath -m "$PWD/Art/cave3/scan_patch.py")"
"$UE/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$(powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_copy.ps1 | tail -1 | tr -d '\r')" -run=pythonscript -script="$SCRIPT" \
	-AllowCommandletRendering -unattended -nosplash -stdout -FullStdOutLogOutput > Saved/cave_patch.log 2>&1
[ -f Saved/cave_patch.json ] || { echo "PATCH DIED"; grep -E "Error|appError" Saved/cave_patch.log | head -20 | cut -c1-300; exit 1; }
cat Saved/cave_patch.json | cut -c1-400
