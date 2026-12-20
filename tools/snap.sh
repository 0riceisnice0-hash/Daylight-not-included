#!/bin/bash
# FAST PICTURES (lead, 20 Dec). Usage: bash tools/snap.sh <list.txt> [copy-to-folder]
# Sends the list to the picture server: a game that stays open (off-screen) and takes requests, so no ~50 s launch per picture.
# Starts the server if it is not running; restarts it when the game DLL or the Hollow_Try map changed since it started.
# Last line printed = the folder with the pictures. Same list format as tools/shots.txt, plus "player" (back to own eyes)
# and "quit". The game is SHARED between requests: set up what you need (beds, machines, time) in your own list.
# Takes ~5-15 s for a few pictures once the server is warm; the first start costs ~60 s.
cd "$(dirname "$0")/.." || exit 1
list=$1; dest=$2
[ -f "$list" ] || { echo "usage: bash tools/snap.sh <list.txt> [copy-to-folder]"; exit 2; }
S=Saved/ShotServer; mkdir -p "$S/inbox" "$S/out"
alive() { local p; p=$(cat "$S/wrapper.pid" 2>/dev/null); [ -n "$p" ] && kill -0 "$p" 2>/dev/null; }
stale() {
	[ -f "$S/started" ] || return 0
	for f in Binaries/Win64/UnrealEditor-DNI.dll Content/Maps/Hollow_Try.umap; do [ "$f" -nt "$S/started" ] && return 0; done
	return 1
}
start_server() {
	echo "starting picture server (one-off ~60 s)..."
	: > "$S/warm.txt"; rm -f "$S/inbox/000_quit.txt"
	nohup bash -c '
		cd "$1"; S=$2
		. tools/lock.sh; . tools/user_playing.sh; wait_for_user
		take_run_slot shotserver
		touch "$S/started"; rm -f "$S/ready"
		powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -GameArgs "-DNIShots=\"$(cygpath -m "$PWD/$S/warm.txt")\" -DNIShotServer=\"$(cygpath -m "$PWD/$S")\" -DNIPlay -DNITestSaves" -Minutes 300 -Width 1920 -Height 1080 > "$S/server.log" 2>&1
		rm -f "$S/wrapper.pid"
	' _ "$PWD" "$S" > /dev/null 2>&1 &
	echo $! > "$S/wrapper.pid"; disown
	sleep 2
}
# One client at a time decides about (re)starting.
until mkdir "$S/.client" 2>/dev/null; do [ -n "$(find "$S/.client" -maxdepth 0 -mmin +10 2>/dev/null)" ] && rm -rf "$S/.client"; sleep 1; done
if alive && stale; then
	echo "code or map changed: restarting picture server"
	echo quit > "$S/inbox/000_quit.txt"
	for _ in $(seq 60); do alive || break; sleep 1; done
fi
alive || start_server
rmdir "$S/.client" 2>/dev/null
name=$(date +%H%M%S)_$$_$(basename "$list" .txt)
trap 'rm -f "$S/inbox/$name.txt"' EXIT INT TERM
cp "$list" "$S/inbox/$name.tmp" && mv "$S/inbox/$name.tmp" "$S/inbox/$name.txt"
t=0
until [ -f "$S/out/$name/DONE" ]; do
	alive || { echo "picture server died (see $S/server.log and Saved/Logs/DaylightNotIncluded.log)"; exit 1; }
	sleep 1; t=$((t+1)); [ $t -gt ${SNAP_TIMEOUT:-600} ] && { echo "timed out after $t s"; exit 1; }
done
out="$S/out/$name"
if [ -n "$dest" ]; then mkdir -p "$dest"; cp "$out"/*.png "$dest"/ 2>/dev/null; out=$dest; fi
ls "$out" | grep -v DONE
echo "took ${t}s"
echo "$out"
