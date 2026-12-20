#!/bin/bash
# LAND YOUR CODE (lead, 20 Dec; replaces pr.sh + the merge train). Run in YOUR worktree D:/DNI_wt/<NAME>:
#   bash tools/land.sh "what changed"
# Commits your worktree, rebases it on main, merges it into the main project, compiles there (~10-60 s), and on a red
# compile puts main back exactly as it was and prints the errors (exit 6). Conflicts: exit 5, fix in your worktree, run again.
# Green = it is in main and in the game DLL: the next tools/snap.sh restarts the picture server on it by itself.
MAIN="/c/Users/zacpl/Desktop/Daylight Not Included"
export GIT_TERMINAL_PROMPT=0
b=$(git rev-parse --abbrev-ref HEAD)
{ [ "$b" = main ] || [ "$b" = valley ] || [ "$b" = HEAD ]; } && { echo "run this in your own worktree D:/DNI_wt/<NAME>, not on $b"; exit 1; }
wt=$(pwd); t0=$(date +%s)
# (lead) Land onto whatever branch the main project has checked out (valley from 20 Dec 22:50).
TGT=$(git -C "$MAIN" rev-parse --abbrev-ref HEAD)
git add -A
git diff --cached --quiet || git commit -q -m "${1:-$b: work in progress}"
cd "$MAIN" || exit 1
. tools/lock.sh
# (lead, 20 Dec) Test games run from a copy (D:/DNI_run), so they no longer block compiles: land does NOT close the picture
# server or wait for playtests. It only waits for other lands and for work that loads this project's DLL itself
# (packaging). Level builds open the run copy now.
until mkdir Saved/.land_lock 2>/dev/null; do
	_lp=$(cat Saved/.land_lock/pid 2>/dev/null); [ -n "$_lp" ] && ! kill -0 "$_lp" 2>/dev/null && rm -rf Saved/.land_lock
	sleep 1
done
echo $$ > Saved/.land_lock/pid; trap 'rm -rf Saved/.land_lock' EXIT INT TERM
_w=0
while [ -d Saved/.ue_lock ] && grep -qE "package" Saved/.ue_lock/who 2>/dev/null; do
	[ $((_w % 60)) -eq 0 ] && echo "waiting for: $(cat Saved/.ue_lock/who)"; sleep 2; _w=$((_w+2))
done
# Main-folder edits (tools, docs, art scripts) go in first so nobody's work is lost in a merge.
git add -A -- tools docs Art CLAUDE.md 2>/dev/null
# (lead, 20 Dec 23:05) Never sweep big files (raw downloads, heightmaps) into git: unstage anything over 5 MB and say so.
git diff --cached --name-only --diff-filter=AM | while read -r f; do
	[ -f "$f" ] && [ "$(stat -c %s "$f")" -gt 5242880 ] && { git reset -q -- "$f"; echo "land.sh: NOT committed (over 5 MB, add an ignore line): $f"; }
done
git diff --cached --quiet || git commit -q -m "Main-folder edits $(date +%H:%M)"
cd "$wt" && { git rebase -q "$TGT" || { git rebase --abort; echo "CONFLICT rebasing $b on main: run 'git rebase $TGT' here, fix, run land.sh again"; exit 5; }; }
cd "$MAIN"
before=$(git rev-parse HEAD)
git merge -q --ff-only "$b" 2>/dev/null || git merge -q --no-edit "$b" || { git merge --abort; echo "CONFLICT merging $b"; exit 5; }
[ "$(git rev-parse HEAD)" = "$before" ] && { echo "nothing new to land"; exit 0; }
powershell.exe -NoProfile -Command "& \"\$env:USERPROFILE\\Epic Games\\UE_5.9\\Engine\\Build\\BatchFiles\\Build.bat\" DaylightNotIncludedEditor Win64 Development \"-Project=$(cygpath -w "$MAIN")\\DaylightNotIncluded.uproject\" -WaitMutex -NoHotReloadFromIDE; exit \$LASTEXITCODE" > Saved/land_compile.log 2>&1
if [ $? -ne 0 ] || ! grep -q "Result: Succeeded" Saved/land_compile.log; then
	git reset -q --keep "$before"
	echo "RED: $b not landed; main is back at ${before:0:7}. Errors:"
	grep -E "error |error:|: error" Saved/land_compile.log | head -25 | cut -c1-300
	echo "$(date +%H:%M:%S) RED $b" >> Saved/land_history.txt
	exit 6
fi
echo "$(date +%H:%M:%S) GREEN $b $(git rev-parse --short HEAD) $(( $(date +%s)-t0 ))s" >> Saved/land_history.txt
( git push -q origin "$TGT" > /dev/null 2>&1 & )
echo "GREEN: $b landed as $(git rev-parse --short HEAD) in $(( $(date +%s)-t0 )) s. To see it: SNAP_FRESH=1 bash tools/snap.sh <list>"
