#!/bin/sh
# CRAFT: takes tools/shots_craft.txt (or $1) into Screenshots/_agents/CRAFT/<$2>. Waits for the user, takes the shared lock.
cd "$(dirname "$0")/.." || exit 1
export DNI_MAP=${DNI_MAP:-/Game/Maps/Hollow_Try}   # the Beta 3 Hollow; plain Cavern is the old map
list=${1:-tools/shots_craft.txt}; out=Screenshots/_agents/CRAFT/${2:-run_$(date +%H%M)}
. tools/lock.sh
. tools/user_playing.sh; wait_for_user
take_lock craft_shots
echo "$(date +%H:%M) CRAFT: rendered pictures -> $out (lock held)" >> docs/beta3/LOG.md
rm -rf Saved/Shots
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -GameArgs "-DNIShots=\"$(cygpath -m "$PWD/$list")\" -DNIPlay -DNITestSaves" -Minutes ${SHOTS_MINUTES:-12} -Width 1920 -Height 1080
mkdir -p "$out"; cp Saved/Shots/*.png "$out"/ 2>/dev/null
ls "$out"
