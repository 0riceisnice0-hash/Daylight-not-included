#!/bin/bash
# Lead's watchdog (20 Dec): exits (and so wakes the lead) as soon as the pipeline stalls. Prints why.
# Stalls: anything queued for the exclusive lock > 120 s; a picture request unanswered > 90 s; a land waiting > 120 s;
# the same agent RED twice in a row; the exclusive lock held > 8 min.
cd "$(dirname "$0")/.." || exit 1
age() { echo $(( $(date +%s) - $(stat -c %Y "$1" 2>/dev/null || date +%s) )); }
seen=Saved/.stall_seen; touch $seen
new() { grep -qxF "$1" $seen && return 1; echo "$1" >> $seen; return 0; }
while true; do
	for t in Saved/.ue_queue/*; do [ -e "$t" ] && [ $(age "$t") -gt 120 ] && new "$t" && { echo "STALL: $(basename "$t") queued $(age "$t") s behind: $(cat Saved/.ue_lock/who 2>/dev/null)"; exit 0; }; done
	for r in Saved/ShotServer/*/inbox/*.txt; do [ -e "$r" ] && [ $(age "$r") -gt 90 ] && new "$r" && { echo "STALL: picture request $(basename "$r") waiting $(age "$r") s; in $(dirname $(dirname "$r")); lock: $(cat Saved/.ue_lock/who 2>/dev/null)"; exit 0; }; done
	[ -d Saved/.ue_lock ] && [ $(age Saved/.ue_lock) -gt 480 ] && new "lock $(cat Saved/.ue_lock/who)" && { echo "STALL: exclusive lock held $(age Saved/.ue_lock) s by $(cat Saved/.ue_lock/who)"; exit 0; }
	last2=$(tail -2 Saved/land_history.txt 2>/dev/null | awk '{print $2,$3}' | sort -u)
	[ "$(echo "$last2" | wc -l)" = 1 ] && echo "$last2" | grep -q RED && [ $(age Saved/land_history.txt) -lt 30 ] && { echo "RED twice: $last2"; exit 0; }
	sleep 10
done
