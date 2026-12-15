#!/bin/bash
# Wait for the merge train (tools/merge_train.sh) to finish a cycle that started after this call, then print its compile result.
# For agents still editing in the main project folder: the train commits those edits itself at the start of each cycle.
# Agents in their own worktree use: bash tools/pr.sh "msg" --wait   (exit 0 green, 6 red).
cd "$(dirname "$0")/.." || exit 1
t0=$(date +%s); seen_compiling=0
while true; do
  st=$(grep ^state= Saved/train/status.txt | cut -d= -f2 | tr -d "'")
  [ "$st" = compiling ] && seen_compiling=1
  if [ $seen_compiling -eq 1 ] && [ "$st" = idle ]; then break; fi
  # nothing to compile (main unchanged): the last result stands
  if [ $(( $(date +%s) - t0 )) -gt 150 ] && [ "$st" = idle ]; then break; fi
  [ $(( $(date +%s) - t0 )) -gt 2700 ] && { echo "no train result after 45 min"; exit 8; }
  sleep 5
done
cp -f Saved/train/last_compile.log Saved/compile.log 2>/dev/null
r=$(grep ^result= Saved/train/status.txt | cut -d= -f2 | tr -d "'")
if [ "$r" = green ]; then echo "Result: Succeeded (merge train, $(grep ^when= Saved/train/status.txt | cut -d= -f2 | tr -d "'"))"; exit 0; fi
grep -iE "error" Saved/train/last_compile.log | sed 's#\\#/#g; s#D:/DNI_train/##I' | sort -u | cut -c1-320 | head -40
echo "Result: Failed (merge train). The main project keeps the last green DLL ($(grep ^last_green_time= Saved/train/status.txt | cut -d= -f2 | tr -d "'"))."
exit 6
