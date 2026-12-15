#!/bin/bash
# INTEGRATOR. A runnable build for tests and pictures even while some owners' files are red.
#   bash tools/green_build.sh                 compile; if red, hold back the broken files (last green snapshot = HEAD), up to 3 rounds
#   bash tools/green_build.sh <command ...>   then, still holding the shared lock, run the command (a test or picture run) on that DLL
# Safety:
# - Holds Saved/.ue_lock for the whole run (compile, restore, command), so no other compile replaces the DLL in between.
#   The command's own take_lock is skipped (DNI_LOCK_HELD=1).
# - Owners' working copies go to Saved/green_stash/<time>/ first and are ALWAYS put back (trap), as soon as the compile is done,
#   before the command runs. A put-back file gets a fresh timestamp, so the next normal compile rebuilds it (no stale objects).
# - If an owner saved a held-back file while it was swapped out, their new file is kept and the stash copy is left in
#   Saved/green_stash/<time>/conflict/ (reported in Saved/green_build.txt). Nothing is ever committed here.
# - Linker errors name no file: those cannot be held back, and the run stops red.
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
. <(sed -n '/^owner()/,/^}/p' tools/health.sh)
take_lock green_build
export DNI_LOCK_HELD=1
stamp=$(date +%H%M%S)
stash="Saved/green_stash/$stamp"
report=Saved/green_build.txt
held=()            # project-relative paths swapped out
heldcount=0
declare -A placed  # path -> md5 of what we put in its place ("gone" if moved aside)

put_back() {
  local f
  for f in "${held[@]}"; do
    local now; now=$( [ -f "$f" ] && md5sum "$f" | cut -d' ' -f1 || echo gone )
    if [ "$now" != "${placed[$f]}" ]; then
      mkdir -p "$stash/conflict/$(dirname "$f")"
      [ -f "$stash/$f" ] && mv "$stash/$f" "$stash/conflict/$f"
      echo "CONFLICT: $f was changed while held back; kept the new file, old working copy in $stash/conflict/$f" | tee -a "$report"
    elif [ -f "$stash/$f" ]; then
      cp "$stash/$f" "$f" && touch "$f"
    else
      rm -f "$f"   # the file did not exist in the working tree
    fi
  done
  held=()
}
trap 'put_back; rm -rf Saved/.ue_lock' EXIT INT TERM

compile() {
  cmd //c "tools\\compile.bat" > Saved/compile.log 2>&1
  cp Saved/compile.log Saved/compile_green.log
  grep -q "Result: Succeeded" Saved/compile.log
}
broken() {  # Source files named by C++/UHT errors, by errors in their generated .gen.cpp, and by linker errors (via the .obj name)
  local log=Saved/compile_green.log n
  { grep -iE "error" "$log" | grep -oE "Source[\\/]DNI[\\/][^(:]+\.(cpp|h)" | tr '\\' '/'
    for n in $(grep -iE "error" "$log" | grep -oE "[A-Za-z0-9_]+\.gen\.cpp" | sed 's/\.gen\.cpp//' | sort -u); do find Source -name "$n.h"; done
    for n in $(grep -E "LNK[0-9]+" "$log" | grep -oE "[A-Za-z0-9_]+\.cpp\.obj" | sed 's/\.cpp\.obj//' | sort -u); do find Source -name "$n.cpp"; done
    # errors in engine headers belong to the file being compiled: the last "Compile [x64] X.cpp" line before them
    for n in $(awk '/Compile \[x64\]/ {f=$NF} /[Ee]rror/ && !/Source[\\\/]DNI/ && f!="" {print f}' "$log" | sed 's/\.cpp$//' | sort -u); do find Source -name "$n.cpp"; done
  } | sort -u
}

echo "green_build $(date '+%F %T') (snapshot $(git log -1 --format=%h))" > "$report"
ok=0
for round in 1 2 3 4; do
  if compile; then ok=1; break; fi
  [ $round -eq 4 ] && break
  files=$(broken)
  [ -n "$files" ] || { echo "red, but no source file could be named: see Saved/compile_green.log" | tee -a "$report"; break; }
  for f in $files; do
    for g in "${f%.*}.h" "${f%.*}.cpp"; do
      [[ " ${held[*]} " == *" $g "* ]] && continue
      [ -f "$g" ] || git cat-file -e "HEAD:$g" 2>/dev/null || continue
      mkdir -p "$stash/$(dirname "$g")"
      [ -f "$g" ] && cp -p "$g" "$stash/$g"
      if git cat-file -e "HEAD:$g" 2>/dev/null; then git show "HEAD:$g" > "$g"; placed[$g]=$(md5sum "$g" | cut -d' ' -f1)
      else rm -f "$g"; placed[$g]=gone; fi
      held+=("$g"); heldcount=$((heldcount + 1))
      echo "round $round: held back $g ($(owner "$g"))" | tee -a "$report"
    done
  done
done
put_back
if [ $ok -eq 1 ]; then
  echo "GREEN build ready, $heldcount file(s) held back" | tee -a "$report"
else
  echo "RED: no runnable build after 3 rounds; errors in Saved/compile_green.log" | tee -a "$report"
  grep -iE "error" Saved/compile_green.log | sort -u | head -5 | cut -c1-240 | tee -a "$report"
  exit 1
fi
[ $# -gt 0 ] && { echo "running: $*" | tee -a "$report"; "$@"; }
