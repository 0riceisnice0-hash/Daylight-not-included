#!/bin/bash
# FAST PICTURES (lead, 20 Dec). Usage: bash tools/snap.sh <list.txt> [copy-to-folder]
# A POOL of two picture games (Saved/ShotServer/A and B) stays open off-screen and takes lists, so no launch per picture.
# Your list goes to a server that runs the newest code and is idle; a server on old code is restarted while the other keeps
# serving. SNAP_ANY=1: any idle server will do, even one on older code (fastest; fine for looking at art).
# Last line printed = the folder with the pictures. Same list format as tools/shots.txt, plus "player" (back to own eyes).
# Each game is SHARED: set up what you need in your list. Lists that wait a long time (crop growth) hold a server: keep them short,
# or use the one-shot `sh tools/shots.sh <list>`.
cd "$(dirname "$0")/.." || exit 1
list=$1; dest=$2
[ -f "$list" ] || { echo "usage: bash tools/snap.sh <list.txt> [copy-to-folder]"; exit 2; }
P=Saved/ShotServer; mkdir -p "$P"
alive() { local p; p=$(cat "$1/wrapper.pid" 2>/dev/null); [ -n "$p" ] && kill -0 "$p" 2>/dev/null; }
fresh() {
	[ -n "$SNAP_ANY" ] && return 0
	[ -f "$1/started" ] || return 1
	for f in Binaries/Win64/UnrealEditor-DNI.dll Content/Maps/Hollow_Try.umap; do [ "$f" -nt "$1/started" ] && return 1; done
	return 0
}
idle() { [ -f "$1/ready" ] && [ ! -f "$1/busy" ] && [ -z "$(ls "$1/inbox" 2>/dev/null)" ]; }
queued() { ls "$1/inbox" 2>/dev/null | wc -l; }
start_server() {
	local S=$1
	if alive "$S"; then echo quit > "$S/inbox/000_quit.txt"; for _ in $(seq 60); do alive "$S" || break; sleep 1; done; fi
	mkdir -p "$S/inbox" "$S/out"; rm -f "$S"/inbox/* "$S/ready" "$S/busy"; : > "$S/warm.txt"; touch "$S/started"
	echo "starting picture server $(basename "$S") (~60 s)"
	nohup bash -c '
		cd "$1"; S=$2
		. tools/lock.sh; . tools/user_playing.sh; wait_for_user
		take_run_slot "shotserver_$(basename "$S")"
		powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -GameArgs "-DNIShots=\"$(cygpath -m "$PWD/$S/warm.txt")\" -DNIShotServer=\"$(cygpath -m "$PWD/$S")\" -DNIPlay -DNITestSaves" -Minutes 300 -Width 1920 -Height 1080 > "$S/server.log" 2>&1
		rm -f "$S/wrapper.pid" "$S/ready" "$S/busy"
	' _ "$PWD" "$S" > /dev/null 2>&1 &
	echo $! > "$S/wrapper.pid"; disown
}
# One client at a time chooses.
until mkdir "$P/.client" 2>/dev/null; do [ -n "$(find "$P/.client" -maxdepth 0 -mmin +2 2>/dev/null)" ] && rm -rf "$P/.client"; sleep 0.5; done
pick=""
for S in $P/A $P/B; do alive "$S" && fresh "$S" && idle "$S" && { pick=$S; break; }; done
if [ -z "$pick" ]; then   # restart a dead one, or an idle one on old code (the other keeps serving)
	for S in $P/A $P/B; do alive "$S" || { start_server "$S"; pick=$S; break; }; done
fi
if [ -z "$pick" ]; then
	for S in $P/A $P/B; do fresh "$S" || { [ -f "$S/busy" ] || [ "$(queued "$S")" -gt 0 ]; } || { start_server "$S"; pick=$S; break; }; done
fi
if [ -z "$pick" ]; then   # everyone busy: the shortest queue among servers on new code, else any
	best=999
	for S in $P/A $P/B; do fresh "$S" || continue; q=$(( $(queued "$S") + $([ -f "$S/busy" ] && echo 1 || echo 0) )); [ $q -lt $best ] && { best=$q; pick=$S; }; done
	[ -z "$pick" ] && pick=$P/A
fi
name=$(date +%H%M%S)_$$_$(basename "$list" .txt)
trap 'rm -f "$pick/inbox/$name.txt"' EXIT INT TERM
cp "$list" "$pick/inbox/$name.tmp" && mv "$pick/inbox/$name.tmp" "$pick/inbox/$name.txt"
rmdir "$P/.client" 2>/dev/null
t=0
until [ -f "$pick/out/$name/DONE" ]; do
	alive "$pick" || { echo "picture server $(basename "$pick") died (see $pick/server.log and Saved/Logs/DaylightNotIncluded.log)"; exit 1; }
	sleep 1; t=$((t+1)); [ $t -gt ${SNAP_TIMEOUT:-600} ] && { echo "timed out after $t s"; exit 1; }
done
out="$pick/out/$name"
if [ -n "$dest" ]; then mkdir -p "$dest"; cp "$out"/*.png "$dest"/ 2>/dev/null; out=$dest; fi
ls "$out" | grep -v DONE
echo "took ${t}s on server $(basename "$pick")"
echo "$out"
