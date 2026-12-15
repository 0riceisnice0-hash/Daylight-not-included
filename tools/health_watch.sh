#!/bin/bash
# INTEGRATOR: prints one line each time anybody's compile finishes (Saved/compile.log gets its Result line). No compiling of its own.
# A green from tools/green_build.sh (files held back) is tagged and is NOT a snapshot state.
cd "$(dirname "$0")/.." || exit 1
. <(sed -n '/^owner()/,/^}/p' tools/health.sh)
last=""
while true; do
  stamp=$(stat -c %Y Saved/compile.log 2>/dev/null)
  if [ -n "$stamp" ] && [ "$stamp" != "$last" ] && grep -q "^Result:\|not compiled again" Saved/compile.log 2>/dev/null; then
    last=$stamp
    cp Saved/compile.log Saved/compile_watch.log
    tag=""; cmp -s Saved/compile.log Saved/compile_green.log 2>/dev/null && tag=" (green_build, held-back files: not a snapshot)"
    grep -q "not compiled again" Saved/compile_watch.log && tag="$tag (repeat, no source change)"
    if grep -q "Result: Succeeded" Saved/compile_watch.log; then
      snap=""
      # Snapshot only if the tree is exactly what that compile built (never a green_build held-back state).
      python tools/compile_fp.py same >/dev/null 2>&1
      if [ $? -eq 10 ] && ! grep -q green_build Saved/.ue_lock/who 2>/dev/null; then
        git add -A >/dev/null 2>&1
        git diff --cached --quiet || { git commit -q -m "Green $(date +%H:%M) (auto, verified unchanged since compile)" && snap=", snapshot $(git log -1 --format=%h)"; }
      fi
      echo "$(date +%H:%M) GREEN compile$tag$snap"
    else
      files=$(grep -iE "error" Saved/compile_watch.log | grep -oE "Source[\\/][^(:]+\.(cpp|h)" | tr '\\' '/' | sort -u)
      echo "$(date +%H:%M) RED$tag: $(for f in $files; do printf '%s(%s) ' "${f#Source/DNI/}" "$(owner "$f")"; done)"
    fi
  fi
  sleep 15
done
