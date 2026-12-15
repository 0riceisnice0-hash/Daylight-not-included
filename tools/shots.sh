#!/bin/sh
# Role 5 only. Takes the pictures listed in tools/shots.txt (or the file given) into Saved/Shots, off-screen, at low priority.
# Usage: sh tools/shots.sh [list.txt] [extra game arguments]
cd "$(dirname "$0")/.." || exit 1
list=${1:-tools/shots.txt}; [ $# -gt 0 ] && shift
. tools/lock.sh
. tools/user_playing.sh; wait_for_user
take_lock shots
rm -rf Saved/Shots
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -GameArgs "-DNIShots=\"$(cygpath -m "$PWD/$list")\" -DNIPlay -DNITestSaves $*" -Minutes ${SHOTS_MINUTES:-10}
ls Saved/Shots
