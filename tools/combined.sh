#!/bin/bash
# INTEGRATOR: combined Hollow_Try build (all areas), then the Beta 2 scripted playthrough, then every picture request,
# all under one hold of the shared lock (tools/green_build.sh: runs on the last green DLL).
# Usage: DNI_LOCK_PRIORITY=1 bash tools/combined.sh [noplay] > Saved/combined_run.txt 2>&1
cd "$(dirname "$0")/.." || exit 1
export DNI_CAVE3=1 DNI_MAP=/Game/Maps/Hollow_Try
play=1; [ "$1" = noplay ] && play=0
bash tools/green_build.sh bash -c "
  sh tools/level_build.sh; echo '==LEVEL_DONE'
  if [ $play = 1 ]; then DNI_PLAYTEST=b2 bash tools/playtest.sh > Saved/b2_playtest_run.txt 2>&1; echo \"==PLAY_DONE \$?\"
    cp Saved/Logs/DaylightNotIncluded.log Saved/b2_playtest_game.log 2>/dev/null; fi
  bash tools/shot_batch.sh; echo '==SHOTS_DONE'"
