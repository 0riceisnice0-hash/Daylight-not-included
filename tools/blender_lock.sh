# Source this, then: take_blender_lock <name>. Only for HEAVY Blender jobs (sculpts, big bakes, > 3 GB). Released when the script exits.
take_blender_lock() {
	mkdir -p Saved
	until mkdir Saved/.blender_lock 2>/dev/null; do
		if [ -n "$(find Saved/.blender_lock -maxdepth 0 -mmin +60 2>/dev/null)" ]; then rm -rf Saved/.blender_lock; continue; fi
		sleep 10
	done
	echo "$1 since $(date +%H:%M:%S)" > Saved/.blender_lock/who
	trap 'rm -rf Saved/.blender_lock' EXIT INT TERM
}
