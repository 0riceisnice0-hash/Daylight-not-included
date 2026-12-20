#!/bin/sh
# ENVART fast path: valley materials + house kit (Art/valley/env/env_run.py), no level build. Takes the exclusive lock
# (which also closes the picture server; the next snap.sh starts it again). Usage: bash tools/env_mats.sh
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
take_lock env_mats
rm -f Saved/env_mats.json
SCRIPT="$(cygpath -m "$PWD/Art/valley/env/env_run.py")"
UE="$USERPROFILE/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
"$UE" "$(powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_copy.ps1 | tail -1 | tr -d '\r')" -run=pythonscript -script="$SCRIPT" -AllowCommandletRendering -unattended -nosplash -stdout -FullStdOutLogOutput > Saved/env_mats.log 2>&1
# the picture server restarts when the map is newer than its start; materials alone do not count, so nudge it
[ -f Saved/ShotServer/started ] && touch -d '2000-01-01' Saved/ShotServer/started
cat Saved/env_mats.json 2>/dev/null || { echo "ENV MATS DIED"; grep -m3 -i "error" Saved/env_mats.log | cut -c1-300; exit 1; }
