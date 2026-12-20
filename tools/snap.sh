#!/bin/bash
# FAST PICTURES (lead, 20 Dec). Usage: bash tools/snap.sh <list.txt> [copy-to-folder]
# A POOL of two picture games (Saved/ShotServer/A and B) stays open off-screen and takes lists: no launch per picture.
# Default: the first IDLE game answers, even if it runs code from a few landings ago (looking at art/level: fine).
# SNAP_FRESH=1: only a game started after the newest DLL and map (use right after YOUR land or level build; may cost ~60 s).
# Games on old code are refreshed in the background, one at a time, only while idle. Last line printed = the picture folder.
# MAP: the pool ALWAYS runs /Game/Maps/Valley (lead, 20 Dec 23:58), whatever DNI_MAP the caller has. Test maps: one-shot tools/shots.sh.
# Same list format as tools/shots.txt, plus "player" (back to own eyes). Games are SHARED: set up what you need in your list.
# Lists that wait long (crop growth) hold a game: keep waits short, or use the one-shot `sh tools/shots.sh <list>`.
cd "$(dirname "$0")/.." || exit 1
list=$1; dest=$2
[ -f "$list" ] || { echo "usage: bash tools/snap.sh <list.txt> [copy-to-folder]"; exit 2; }
P=Saved/ShotServer; mkdir -p "$P"
alive() { local p; p=$(cat "$1/wrapper.pid" 2>/dev/null); [ -n "$p" ] && kill -0 "$p" 2>/dev/null; }
fresh() {
	[ -f "$1/started" ] || return 1
	for f in Binaries/Win64/UnrealEditor-DNI.dll Content/Maps/*.umap; do [ "$f" -nt "$1/started" ] && return 1; done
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
		# The two picture games are the lead-managed pool: they do not use test run slots (those stay free for playtests and
		# one-shot pictures). They only stand aside for work that needs the machine quiet (perf, packaging).
		while [ -f Saved/.ue_lock/stop_games ]; do sleep 3; done
		export DNI_MAP=/Game/Maps/Valley; echo "$DNI_MAP" > "$S/map"
		powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -GameArgs "-DNIShots=\"$(cygpath -m "$PWD/$S/warm.txt")\" -DNIShotServer=\"$(cygpath -m "$PWD/$S")\" -DNIPlay -DNITestSaves" -Minutes 300 -Width 1920 -Height 1080 > "$S/server.log" 2>&1
		rm -f "$S/wrapper.pid" "$S/ready" "$S/busy"
	' _ "$PWD" "$S" > /dev/null 2>&1 &
	echo $! > "$S/wrapper.pid"; disown
}
# One client at a time chooses.
until mkdir "$P/.client" 2>/dev/null; do [ -n "$(find "$P/.client" -maxdepth 0 -mmin +2 2>/dev/null)" ] && rm -rf "$P/.client"; sleep 0.5; done
pick=""; starting=0
for S in $P/A $P/B; do alive "$S" && [ ! -f "$S/ready" ] && starting=1; done
ok() { alive "$1" && { [ -z "$SNAP_FRESH" ] || fresh "$1"; }; }
for S in $P/A $P/B; do ok "$S" && fresh "$S" && idle "$S" && { pick=$S; break; }; done        # idle and new
[ -z "$pick" ] && for S in $P/A $P/B; do ok "$S" && idle "$S" && { pick=$S; break; }; done     # idle (older code is fine)
[ -z "$pick" ] && for S in $P/A $P/B; do alive "$S" || { start_server "$S"; pick=$S; starting=1; break; }; done   # a dead one
if [ -z "$pick" ] && [ -n "$SNAP_FRESH" ]; then                                                     # must be new: refresh one
	for S in $P/A $P/B; do fresh "$S" && { pick=$S; break; }; done
	[ -z "$pick" ] && for S in $P/A $P/B; do [ ! -f "$S/busy" ] && { start_server "$S"; pick=$S; starting=1; break; }; done
fi
if [ -z "$pick" ]; then                                                                              # all busy: shortest queue
	best=999
	for S in $P/A $P/B; do ok "$S" || continue; q=$(( $(queued "$S") + $([ -f "$S/busy" ] && echo 1 || echo 0) )); [ $q -lt $best ] && { best=$q; pick=$S; }; done
	[ -z "$pick" ] && pick=$P/A
fi
# Rolling refresh: one OTHER game on old code that is idle restarts now, unless one is already starting.
if [ $starting -eq 0 ]; then
	for S in $P/A $P/B; do [ "$S" != "$pick" ] && alive "$S" && ! fresh "$S" && idle "$S" && { ( start_server "$S" > /dev/null 2>&1 & ); break; }; done
fi
name=$(date +%H%M%S)_$$_$(basename "$list" .txt)
trap 'rm -f "$pick/inbox/$name.txt"' EXIT INT TERM
cp "$list" "$pick/inbox/$name.tmp" && mv "$pick/inbox/$name.tmp" "$pick/inbox/$name.txt"
rmdir "$P/.client" 2>/dev/null
t=0
until [ -f "$pick/out/$name/DONE" ]; do
	# Still waiting in a queue while the other game is idle? Move there (work stealing).
	if [ -f "$pick/inbox/$name.txt" ] && [ $((t % 2)) -eq 0 ]; then
		for S in $P/A $P/B; do
			[ "$S" = "$pick" ] && continue
			if alive "$S" && idle "$S" && { [ -z "$SNAP_FRESH" ] || fresh "$S"; } && mv "$pick/inbox/$name.txt" "$S/inbox/$name.txt" 2>/dev/null; then
				pick=$S; trap 'rm -f "$pick/inbox/$name.txt"' EXIT INT TERM; break
			fi
		done
	fi
	alive "$pick" || { echo "picture server $(basename "$pick") died (see $pick/server.log and Saved/Logs/DaylightNotIncluded.log)"; exit 1; }
	sleep 1; t=$((t+1)); [ $t -gt ${SNAP_TIMEOUT:-600} ] && { echo "timed out after $t s"; exit 1; }
done
out="$pick/out/$name"
if [ -n "$dest" ]; then mkdir -p "$dest"; cp "$out"/*.png "$dest"/ 2>/dev/null; out=$dest; fi
ls "$out" | grep -v DONE
echo "took ${t}s on server $(basename "$pick") map $(cat "$pick/map" 2>/dev/null || echo UNKNOWN-old-server)$(fresh "$pick" || echo " (older code: SNAP_FRESH=1 for your newest)")"
echo "$out"
