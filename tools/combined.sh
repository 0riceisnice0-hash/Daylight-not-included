#!/bin/bash
# INTEGRATOR: combined Hollow_Try build (all areas), then the Beta 2 scripted playthrough, then every picture request,
# all under ONE hold of the shared lock, on whatever DLL the merge train last published (does not wait for a new train run).
# Usage: DNI_LOCK_PRIORITY=1 bash tools/combined.sh [noplay] [nolevel] > Saved/combined_run.txt 2>&1
cd "$(dirname "$0")/.." || exit 1
export DNI_CAVE3=1 DNI_MAP=/Game/Maps/Hollow_Try
play=1; level=1
for a in "$@"; do [ "$a" = noplay ] && play=0; [ "$a" = nolevel ] && level=0; done
. tools/lock.sh
take_lock combined
export DNI_LOCK_HELD=1
trap 'rm -rf Saved/.ue_lock' EXIT INT TERM
. Saved/train/status.txt 2>/dev/null
echo "combined $(date +%H:%M:%S) on DLL published=$published (last green $last_green_time)"
[ $level = 1 ] && { sh tools/level_build.sh; echo '==LEVEL_DONE'; }
if [ $play = 1 ]; then
  DNI_PLAYTEST=b2 bash tools/playtest.sh > Saved/b2_playtest_run.txt 2>&1; echo "==PLAY_DONE $?"
  cp Saved/Logs/DaylightNotIncluded.log Saved/b2_playtest_game.log 2>/dev/null
fi
# PROGRESSION's headless tutorial check rides along with every batch (it logs PASSED or FAILED).
printf 'out Screenshots/_agents/INTEGRATOR/selftests\nexec dni.Story.TutorialSelfTest\nwait 3\n' > Saved/shot_requests/INTEGRATOR.txt
bash tools/shot_batch.sh; echo '==SHOTS_DONE'
d=$(ls -dt Saved/shot_requests/run_* | head -1); grep -hoE "TutorialSelfTest (PASSED|FAILED).*" "$d/game.log" | head -1
