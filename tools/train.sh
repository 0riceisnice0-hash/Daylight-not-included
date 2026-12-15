#!/bin/bash
# THE BUILD TRAIN (lead, 15 Dec 20:50). Compiles never take the shared editor lock again.
#
# A separate copy of the project lives in D:/DNI_train (Source, Config, .uproject only; its own Intermediate and Binaries).
# This loop, run once in the background by the lead:
#   1. waits until Source has been quiet for QUIET seconds (no half-saved multi-file edits get compiled),
#   2. mirrors Source + Config + .uproject into D:/DNI_train,
#   3. compiles there (no running editor or game of the main project can block it, and it blocks none of them),
#   4. GREEN: publishes the DNI module (UnrealEditor-DNI.dll/.pdb + UnrealEditor.modules) into the main Binaries, taking the
#      shared lock at priority 1 for a few seconds only, so no game session is using the DLL while it is swapped.
#      RED: writes each owner's errors to Saved/train/red/<OWNER>.txt. The main project keeps the LAST GREEN DLL, so tests,
#      pictures and level builds keep running on working code while the owner fixes it.
#   5. writes Saved/train/status.txt (one line per field) and appends to Saved/train/history.txt.
# Agents never run this. They run tools/compile_locked.sh, which now just waits for the train to compile a copy taken after
# they called it, then prints that result (see that file).
cd "$(dirname "$0")/.." || exit 1
MAIN="$(pwd)"
TRAIN="/d/DNI_train"
QUIET=${QUIET:-20}
mkdir -p "$TRAIN" Saved/train/red Saved/train/logs
. <(sed -n '/^owner()/,/^}/p' tools/health.sh)
. tools/lock.sh
UEBUILD="C:/Users/zacpl/Epic Games/UE_5.9/Engine/Build/BatchFiles/Build.bat"
TRAIN_WIN="D:\\DNI_train\\DaylightNotIncluded.uproject"

srcsig() {  # path|size|mtime of every Source file and the uproject: changes whenever anyone saves
  find Source Config DaylightNotIncluded.uproject -type f -printf '%p|%s|%T@\n' 2>/dev/null | sort | md5sum | cut -d' ' -f1
}
contentsig() {  # content hash of the train copy: what was actually compiled
  (cd "$TRAIN" && find Source Config DaylightNotIncluded.uproject -type f -print0 | sort -z | xargs -0 md5sum | md5sum | cut -d' ' -f1)
}
status() {  # status <key> <value>...
  {
    echo "state=$STATE"; echo "attempt_start=$ATTEMPT_START"; echo "attempt_end=$ATTEMPT_END"; echo "result=$RESULT"
    echo "content=$CONTENT"; echo "last_green=$LAST_GREEN"; echo "last_green_time=$LAST_GREEN_TIME"; echo "published=$PUBLISHED"
    echo "log=$LOG"
  } > Saved/train/status.tmp && mv -f Saved/train/status.tmp Saved/train/status.txt
}

STATE=idle; ATTEMPT_START=0; ATTEMPT_END=0; RESULT=none; CONTENT=; LAST_GREEN=; LAST_GREEN_TIME=; PUBLISHED=; LOG=
if [ -f Saved/train/status.txt ]; then . Saved/train/status.txt 2>/dev/null; LAST_GREEN=$last_green; LAST_GREEN_TIME=$last_green_time; PUBLISHED=$published; fi
STATE=idle; status
last_compiled=""
pending_publish=""

publish() {  # copy the green DNI module into the main project; needs nobody running the main project's editor or game
  DNI_LOCK_PRIORITY=1 take_lock train-publish
  local ok=1 f
  for f in UnrealEditor-DNI.dll UnrealEditor-DNI.pdb UnrealEditor.modules; do
    [ -f "$TRAIN/Binaries/Win64/$f" ] || continue
    cp -f "$TRAIN/Binaries/Win64/$f" "Binaries/Win64/$f.train_new" && mv -f "Binaries/Win64/$f.train_new" "Binaries/Win64/$f" || ok=0
  done
  rm -rf Saved/.ue_lock; trap - EXIT INT TERM
  return $((1 - ok))
}

while true; do
  sig=$(srcsig)
  # wait for QUIET seconds of no saves
  sleep "$QUIET"
  [ "$(srcsig)" = "$sig" ] || continue
  # mirror into the train copy (only changed files are copied; deleted files are removed)
  mkdir -p "$TRAIN/Source" "$TRAIN/Config"
  cp -f DaylightNotIncluded.uproject "$TRAIN/"
  cmd //c "robocopy \"$(cygpath -w "$MAIN/Source")\" \"D:\\DNI_train\\Source\" /MIR /NFL /NDL /NJH /NJS /NP" > /dev/null
  cmd //c "robocopy \"$(cygpath -w "$MAIN/Config")\" \"D:\\DNI_train\\Config\" /MIR /NFL /NDL /NJH /NJS /NP" > /dev/null
  CONTENT=$(contentsig)
  if [ "$CONTENT" = "$last_compiled" ]; then
    if [ -n "$pending_publish" ]; then publish && { PUBLISHED=$LAST_GREEN; pending_publish=""; status; }; fi
    sleep 5; continue
  fi
  STATE=compiling; ATTEMPT_START=$(date +%s); ATTEMPT_END=0; RESULT=running
  LOG="Saved/train/logs/compile_$(date +%H%M%S).log"; status
  env -u MSYS_NO_PATHCONV -u MSYS2_ARG_CONV_EXCL cmd //c "start /belownormal /b /wait cmd /c tools\\train_build.bat" > "$LOG" 2>&1
  if grep -q "Result: Succeeded" "$LOG"; then RESULT=green; else RESULT=red; fi
  ATTEMPT_END=$(date +%s); last_compiled=$CONTENT
  cp -f "$LOG" Saved/train/last_compile.log
  rm -f Saved/train/red/*.txt
  if [ "$RESULT" = green ]; then
    LAST_GREEN=$CONTENT; LAST_GREEN_TIME=$(date +%H:%M:%S)
    rm -rf Saved/train/green_src; mkdir -p Saved/train/green_src
    cp -r "$TRAIN/Source" Saved/train/green_src/   # the last known-good sources, for anyone who needs to compare
    STATE=publishing; status
    if publish; then PUBLISHED=$CONTENT; pending_publish=""; else pending_publish=1; fi
  else
    # errors by owner (paths in the train copy are mapped back to project paths)
    grep -iE "error" "$LOG" | sed 's#\\#/#g; s#D:/DNI_train/##I' | while IFS= read -r line; do
      f=$(echo "$line" | grep -oE "Source/DNI/[^(:]+\.(cpp|h)" | head -1)
      o=$( [ -n "$f" ] && owner "$f" || echo UNKNOWN )
      echo "$line" | cut -c1-400 >> "Saved/train/red/$o.txt"
    done
  fi
  echo "$(date +%H:%M:%S) $RESULT $(( ATTEMPT_END - ATTEMPT_START ))s content=$CONTENT published=$PUBLISHED red=[$(ls Saved/train/red 2>/dev/null | sed 's/\.txt//' | tr '\n' ' ')]" >> Saved/train/history.txt
  STATE=idle; status
done
