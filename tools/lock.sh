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
	# (lead, 20 Dec, later) Level builds and material scripts open the run copy and only need each other out of the way: they no
	# longer stop test games. Only work that needs the whole machine quiet (perf benches, packaging) sets DNI_STOP_GAMES=1.
	[ -n "$DNI_STOP_GAMES" ] || return 0
	: > Saved/.ue_lock/stop_games
	# (lead, 20 Dec) Exclusive work (level build, DLL copy, package, perf) also waits for picture runs already going to finish.
	_w=0
	# The picture server (tools/snap.sh) holds a slot for hours: ask it to close; snap.sh starts it again when next needed.
	for _sd in Saved/ShotServer Saved/ShotServer/A Saved/ShotServer/B; do
		_sp=$(cat $_sd/wrapper.pid 2>/dev/null)
		if [ -n "$_sp" ] && kill -0 "$_sp" 2>/dev/null; then mkdir -p $_sd/inbox; echo quit > $_sd/inbox/000_quit.txt; fi
	done
	while ls -d Saved/.ue_run/slot* >/dev/null 2>&1; do
		for s in Saved/.ue_run/slot*; do
			[ -d "$s" ] || continue
			_sp=$(cat "$s/pid" 2>/dev/null); if [ -n "$_sp" ] && ! kill -0 "$_sp" 2>/dev/null; then rm -rf "$s"; fi
			[ -n "$(find "$s" -maxdepth 0 -mmin +40 2>/dev/null)" ] && rm -rf "$s"
		done
		[ $((_w % 60)) -eq 0 ] && echo "waiting for picture runs to finish: $(cat Saved/.ue_run/slot*/who 2>/dev/null | tr '\n' ' ')"
		sleep 2; _w=$((_w + 2))
	done
}

# (lead, 20 Dec) Game runs that only READ the project (pictures, playtests) share it: up to DNI_RUN_SLOTS (default 3; the two picture games do not count) at once.
# They still wait for any exclusive holder or waiter (level build, train DLL copy, package). Released when the script exits.
take_run_slot() {
	[ -n "$DNI_LOCK_HELD" ] && [ -d Saved/.ue_lock ] && return 0
	mkdir -p Saved/.ue_run
	_slots=${DNI_RUN_SLOTS:-3}; _w=0
	while true; do
		if [ ! -f Saved/.ue_lock/stop_games ]; then
			_i=1
			while [ $_i -le $_slots ]; do
				_slot=Saved/.ue_run/slot$_i
				_sp=$(cat "$_slot/pid" 2>/dev/null); if [ -n "$_sp" ] && ! kill -0 "$_sp" 2>/dev/null; then rm -rf "$_slot"; fi
				if mkdir "$_slot" 2>/dev/null; then
					echo $$ > "$_slot/pid"; echo "$1 since $(date +%H:%M:%S)" > "$_slot/who"
					# An exclusive holder that got in at the same moment goes first.
					if [ -f Saved/.ue_lock/stop_games ]; then rm -rf "$_slot"; break; fi
					trap "rm -rf '$_slot'" EXIT INT TERM
					DNI_RUN_SLOT=$_i; return 0
				fi
				_i=$((_i + 1))
			done
		fi
		[ $((_w % 60)) -eq 0 ] && echo "waiting for a run slot: $(cat Saved/.ue_lock/who Saved/.ue_run/slot*/who 2>/dev/null | tr '\n' ' ')"
		sleep 2; _w=$((_w + 2))
	done
}
