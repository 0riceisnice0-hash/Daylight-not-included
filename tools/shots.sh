#!/bin/sh
# Takes the pictures listed in tools/shots.txt (or the file given), off-screen, at low priority.
# Usage: sh tools/shots.sh [list.txt] [extra game arguments]
# (lead, 20 Dec) Up to 2 picture runs go at once (tools/lock.sh take_run_slot), each into ITS OWN folder:
#   Saved/Shots_runs/<time>_<list>_<pid>. The last line printed is that folder. DNI_SHOTS_OUT=<folder> picks it yourself.
#   Saved/Shots is no longer cleared or shared, so the old race (someone else's run deleting your pictures) is gone.
cd "$(dirname "$0")/.." || exit 1
list=${1:-tools/shots.txt}; [ $# -gt 0 ] && shift
. tools/lock.sh
. tools/user_playing.sh; wait_for_user
take_run_slot shots
out=${DNI_SHOTS_OUT:-Saved/Shots_runs/$(date +%m%d_%H%M%S)_$(basename "$list" .txt)_$$}
mkdir -p "$out"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -GameArgs "-DNIShots=\"$(cygpath -m "$PWD/$list")\" -DNIShotsOut=\"$(cygpath -m "$PWD/$out")\" -DNIPlay -DNITestSaves $*" -Minutes ${SHOTS_MINUTES:-10}
ls "$out"
echo "$out"
