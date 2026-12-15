# Source this, then: take_lock <name>. Released when the calling script exits.
# Fair queue (INTEGRATOR, 15 Dec): each waiter leaves a ticket in Saved/.ue_queue/<prio>_<time>_<pid>_<name>; the oldest live ticket goes next.
# DNI_LOCK_PRIORITY=1 puts the ticket ahead of normal ones (the lead decides; e.g. the Hollow pictures).
# Compiles coalesce in tools/compile.bat: when no source changed since the last finished compile, its result comes back at once.
take_lock() {
	# Already held by the script that started this one (tools/green_build.sh <command>).
	[ -n "$DNI_LOCK_HELD" ] && [ -d Saved/.ue_lock ] && return 0
	mkdir -p Saved/.ue_queue
	_prio=5; [ -n "$DNI_LOCK_PRIORITY" ] && _prio=1
	_ticket="Saved/.ue_queue/${_prio}_$(date +%s%N)_$$_$1"
	: > "$_ticket"
	trap 'rm -f "$_ticket"' EXIT INT TERM
	waited=0
	while true; do
		for t in Saved/.ue_queue/*; do      # tickets of shells that are gone
			[ -e "$t" ] || continue
			pid=$(basename "$t" | cut -d_ -f3)
			kill -0 "$pid" 2>/dev/null || rm -f "$t"
		done
		first=$(ls Saved/.ue_queue | sort | head -1)
		if [ "Saved/.ue_queue/$first" = "$_ticket" ] && mkdir Saved/.ue_lock 2>/dev/null; then break; fi
		# A lock nobody has touched for 40 minutes belongs to something that died.
		if [ -n "$(find Saved/.ue_lock -maxdepth 0 -mmin +40 2>/dev/null)" ]; then rm -rf Saved/.ue_lock; continue; fi
		# A holder whose shell is gone (killed hard, so its trap never ran) left the lock behind.
		_hp=$(cat Saved/.ue_lock/pid 2>/dev/null); if [ -n "$_hp" ] && ! kill -0 "$_hp" 2>/dev/null; then rm -rf Saved/.ue_lock; continue; fi
		[ $((waited % 60)) -eq 0 ] && echo "waiting for: $(cat Saved/.ue_lock/who 2>/dev/null) (place $(ls Saved/.ue_queue | sort | grep -n "$(basename "$_ticket")" | cut -d: -f1) in the queue)"
		sleep 2; waited=$((waited + 2))
	done
	rm -f "$_ticket"
	echo "$1 since $(date +%H:%M:%S)" > Saved/.ue_lock/who
	echo $$ > Saved/.ue_lock/pid
	trap 'rm -rf Saved/.ue_lock' EXIT INT TERM
}
