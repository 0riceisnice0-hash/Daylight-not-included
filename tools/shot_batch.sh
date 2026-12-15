#!/bin/bash
# INTEGRATOR only. Takes every picture request in Saved/shot_requests/<NAME>.txt in ONE game session.
# Request format: the tools/shots.sh list format (view/shot/stand/press/release/wait/exec lines), plus optional lines
#   out Screenshots/_agents/<NAME>/<sub>     where the pictures go (default Screenshots/_agents/<NAME>/<HHMM>)
# Requests run in name order, one after the other in the same world: exec commands (spawned actors, cvars) carry over
# into later requests, so undo them at the end of your list if that matters.
# Usage: bash tools/shot_batch.sh            (map: DNI_MAP, default /Game/Maps/Hollow_Try)
cd "$(dirname "$0")/.." || exit 1
export MSYS_NO_PATHCONV=1
export DNI_MAP=${DNI_MAP:-/Game/Maps/Hollow_Try}
stamp=$(date +%H%M)
# fewest exec lines first: spawned things carry over into later requests
reqs=$(for f in Saved/shot_requests/*.txt; do [ -e "$f" ] && echo "$(grep -c "^exec" "$f") $f"; done | sort -n | cut -d" " -f2-)
[ -z "$reqs" ] && { echo "no picture requests"; exit 0; }
work=Saved/shot_requests/run_$stamp; mkdir -p "$work"
list=$work/all.txt; : > "$list"; : > "$work/routes.txt"
for r in $reqs; do
  name=$(basename "$r" .txt)
  mv "$r" "$work/$name.txt"
  out=$(grep -m1 -E "^out " "$work/$name.txt" | cut -d' ' -f2- | tr -d '\r')
  [ -z "$out" ] && out="Screenshots/_agents/$name/$stamp"
  echo "$name|$out" >> "$work/routes.txt"
  echo "# ---- $name" >> "$list"
  printf 'exec DNI.Screen none\nexec dni.Optics.Unpause\nwait 0.5\n' >> "$list"   # close any screen (and its pause) left open by the request before
  tr -d '\r' < "$work/$name.txt" | awk -v p="${name}__" '
    /^(view|shot)[ \t]/ { $2 = p $2; print; next }
    /^out / { next }
    { print }' >> "$list"
done
echo "requests: $(cut -d'|' -f1 "$work/routes.txt" | tr '\n' ' ')"
SHOTS_MINUTES=${SHOTS_MINUTES:-25} sh tools/shots.sh "$list" > "$work/shots.log" 2>&1
cp "$(ls -t Saved/Logs/*.log 2>/dev/null | head -1)" "$work/game.log" 2>/dev/null; echo "game log: $work/game.log"
while IFS='|' read -r name out; do
  mkdir -p "$out"; n=0
  for f in Saved/Shots/${name}__*; do [ -e "$f" ] || continue; cp "$f" "$out/${f##*/${name}__}"; n=$((n+1)); done
  want=$(grep -cE "^(view|shot)[ \t]" "$work/$name.txt")
  echo "$name: $n of $want pictures -> $out"
done < "$work/routes.txt" | tee "$work/result.txt"
