#!/bin/bash
# Role 5: one round of role 4's pictures, off-screen at 1920x1080, from the editor build. Waits while the user plays.
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh; . tools/user_playing.sh; wait_for_user; take_lock shots_round
out=Saved/Shots_round_$(date +%H%M); mkdir -p "$out"
for list in shots_round_farmer shots_round_can; do
	rm -rf Saved/Shots
	powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -GameArgs "-DNIShots=\"$(cygpath -m "$PWD/tools/$list.txt")\" -DNIPlay -DNITestSaves" -Minutes 8 -Width 1920 -Height 1080
	cp Saved/Shots/*.png "$out"/ 2>/dev/null
done
ls "$out"; echo "$out"
