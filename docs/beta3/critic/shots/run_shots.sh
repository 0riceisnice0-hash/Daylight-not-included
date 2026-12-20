#!/bin/bash
# CRITIC: take docs/beta3/critic/shots/route.txt pictures. Usage: run_shots.sh <label> [packaged exe]   (no exe = newest main, editor -game)
# Waits for the user, takes the shared lock, copies pictures to Screenshots/_agents/CRITIC/<label>/.
cd "$(dirname "$0")/../../../.." || exit 1
export DNI_MAP=${DNI_MAP:-/Game/Maps/Hollow_Try}   # the Beta 3 Hollow (plain Cavern is the old map)
label=$1; exe=$2; list=${LIST:-docs/beta3/critic/shots/route.txt}
. tools/lock.sh
. tools/user_playing.sh; wait_for_user
take_lock "critic-shots-$label"
if [ -n "$exe" ]; then unset DNI_MAP
	real="$(dirname "$exe")/DaylightNotIncluded/Binaries/Win64/DaylightNotIncluded.exe"; saved="$(dirname "$exe")/DaylightNotIncluded/Saved"
	rm -rf "$saved/Shots"
	powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -GameArgs "-DNIShots=\"$(cygpath -m "$PWD/$list")\" -DNIPlay -DNITestSaves" -Minutes 12 -Width 1920 -Height 1080 -Exe "$(cygpath -w "$real")"
else
	saved=Saved; rm -rf Saved/Shots
	powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -GameArgs "-DNIShots=\"$(cygpath -m "$PWD/$list")\" -DNIPlay -DNITestSaves" -Minutes 12 -Width 1920 -Height 1080
fi
mkdir -p "Screenshots/_agents/CRITIC/$label"; cp "$saved"/Shots/*.png "Screenshots/_agents/CRITIC/$label/" 2>/dev/null
grep -hE "\[Shots\]|Error" "$saved/Logs/DaylightNotIncluded.log" | grep -v LogD3D | tail -40 > "Screenshots/_agents/CRITIC/$label/shots.log"
ls "Screenshots/_agents/CRITIC/$label"
