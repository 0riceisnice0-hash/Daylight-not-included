# Source this, then: take_lock <name>. Released when the calling script exits.
take_lock() {
	mkdir -p Saved
	waited=0
	until mkdir Saved/.ue_lock 2>/dev/null; do
		# A lock nobody has touched for 40 minutes belongs to something that died.
		if [ -n "$(find Saved/.ue_lock -maxdepth 0 -mmin +40 2>/dev/null)" ]; then rm -rf Saved/.ue_lock; continue; fi
		[ $((waited % 60)) -eq 0 ] && echo "waiting for: $(cat Saved/.ue_lock/who 2>/dev/null)"
		sleep 5; waited=$((waited + 5))
	done
	echo "$1 since $(date +%H:%M:%S)" > Saved/.ue_lock/who
	trap 'rm -rf Saved/.ue_lock' EXIT INT TERM
}
