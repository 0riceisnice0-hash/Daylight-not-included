#!/bin/bash
# Agents: ship your work as a PR. Run in YOUR worktree (D:/DNI_wt/<NAME>):
#   bash tools/pr.sh "what changed"        commit everything, rebase on main, push, open (or update) your PR
#   bash tools/pr.sh --wait                wait for the merge train's verdict on your branch (GREEN = merged into main; RED/CONFLICT = fix)
#   bash tools/pr.sh "what changed" --wait both
# The merge train (lead) puts main + every open PR together every few minutes, compiles, drops red ones, pushes green to main,
# and puts the new DLL into the main project. You never compile in the main project and never take the shared lock to compile.
GH="/c/Program Files/GitHub CLI/gh.exe"
MAIN="/c/Users/zacpl/Desktop/Daylight Not Included"
export GIT_TERMINAL_PROMPT=0
b=$(git rev-parse --abbrev-ref HEAD)
[ "$b" = main ] || [ "$b" = master ] && { echo "You are on $b: run this in your own worktree D:/DNI_wt/<NAME>."; exit 1; }
msg=""; wait=0
for a in "$@"; do [ "$a" = --wait ] && wait=1 || msg="$a"; done
t0=$(date +%s)
if [ -n "$msg" ]; then
  git add -A
  git diff --cached --quiet || git commit -q -m "$msg"
  git fetch -q origin
  if ! git rebase -q origin/main; then
    echo "CONFLICT rebasing on main. Fix the files listed by 'git status', then: git add <files>; git rebase --continue; and run this again."
    exit 3
  fi
  git push -q -f origin "HEAD:$b" || { echo "push failed"; exit 4; }
  if ! "$GH" pr view "$b" --json state --jq .state 2>/dev/null | grep -q OPEN; then
    "$GH" pr create -B main -H "$b" -t "$(echo "$b" | tr a-z A-Z): $msg" -b "$msg" >/dev/null && echo "PR opened for $b" || { echo "could not open PR"; exit 5; }
  else echo "PR for $b updated"; fi
fi
[ $wait -eq 1 ] || exit 0
f="$MAIN/Saved/train/pr/$b.txt"
echo "waiting for the merge train..."
while true; do
  if [ -f "$f" ] && [ "$(stat -c %Y "$f")" -gt "$t0" ]; then cat "$f"; grep -q GREEN "$f" && exit 0 || exit 6; fi
  [ $(( $(date +%s) - t0 )) -gt 2700 ] && { echo "no verdict after 45 min; ask the lead"; exit 8; }
  sleep 10
done
