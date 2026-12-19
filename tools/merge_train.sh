#!/bin/bash
# THE MERGE TRAIN (lead, 15 Dec 21:00). The user: "use prs. don't do any checks or github actions or cis. just put all code
# together, compile, fix. play, repeat."  Repo: github.com/0riceisnice0-hash/Daylight-not-included, branch main.
#
# Every agent works in its own git worktree D:/DNI_wt/<NAME> on branch <name> and opens PRs with tools/pr.sh.
# This loop (run once, in the background, by the lead):
#   1. commits whatever changed in the MAIN project folder (art scripts, tools, docs, exports' manifests...) straight to main;
#   2. puts main + every open PR together in D:/DNI_int (a PR that does not merge cleanly is left out: its owner rebases);
#   3. compiles that in D:/DNI_train (a separate copy, so it never blocks the game or level builds);
#   4. RED: leaves out the PRs whose changed files the errors name, and compiles again (up to 3 rounds);
#   5. GREEN: pushes it to main (GitHub marks those PRs merged), fast-forwards the main project folder, and copies the
#      DNI DLL into it under the shared lock (a few seconds). Then INTEGRATOR plays and takes pictures on it.
# Results per PR: Saved/train/pr/<branch>.txt (read by tools/pr.sh --wait). Summary: Saved/train/status.txt, history.txt.
MAIN="/c/Users/zacpl/Desktop/Daylight Not Included"
INT="D:/DNI_int"
BUILD="/d/DNI_train"
GH="/c/Program Files/GitHub CLI/gh.exe"
cd "$MAIN" || exit 1
mkdir -p Saved/train/pr Saved/train/logs Saved/train/red
. <(sed -n '/^owner()/,/^}/p' tools/health.sh)
. tools/lock.sh
export GIT_TERMINAL_PROMPT=0

note() { echo "$(date +%H:%M:%S) $*" | tee -a Saved/train/history.txt; }
status() { printf 'state=%s\nresult=%s\nhead=%s\nwhen=%s\nincluded=%s\nleft_out=%s\nlast_green=%s\nlast_green_time=%s\n' \
  "$1" "$RESULT" "$HEAD" "$(date +%H:%M:%S)" "$(echo $INCLUDED | tr ' ()' ',:_')" "$(echo $LEFT_OUT | tr ' (),' ',:__')" "$LAST_GREEN" "$LAST_GREEN_TIME" > Saved/train/status.tmp &&
  mv -f Saved/train/status.tmp Saved/train/status.txt; }
prfile() { echo "Saved/train/pr/$1.txt"; }

compile_build() {  # mirror $INT into $BUILD and compile; log path in $LOG; returns 0 if green
  cmd //c "tools\\train_sync.bat" > /dev/null 2>&1
  [ -f "$BUILD/Source/DaylightNotIncludedEditor.Target.cs" ] || { echo "sync failed" > Saved/train/last_compile.log; return 1; }
  LOG="Saved/train/logs/compile_$(date +%H%M%S).log"
  while true; do
    env -u MSYS_NO_PATHCONV -u MSYS2_ARG_CONV_EXCL cmd //c "start /belownormal /b /wait cmd /c tools\\train_build.bat" > "$LOG" 2>&1
    # (lead, 19 Dec) An open Unreal Editor with Live Coding blocks every compile on this engine. That is not a red PR: wait.
    grep -q "Live Coding is active" "$LOG" || break
    status "waiting: close the Unreal Editor (Live Coding blocks compiles)"; sleep 60
  done
  cp -f "$LOG" Saved/train/last_compile.log
  grep -q "Result: Succeeded" "$LOG"
}
error_files() {  # project-relative Source files named by errors in $LOG
  grep -iE "error" "$LOG" | sed 's#\\#/#g' | grep -oE "Source/DNI/[^(:]+\.(cpp|h)" | sort -u
  for n in $(awk '/Compile \[x64\]/ {f=$NF} /[Ee]rror/ && !/Source[\\\/]DNI/ && f!="" {print f}' "$LOG" | sed 's/\.cpp$//' | sort -u); do
    (cd "$INT" && find Source -name "$n.cpp"); done
}
publish() {  # stage the green DLL, then a background publisher copies it in under the lock (never blocks the train)
  local S=Saved/train/staged f; rm -rf "$S.tmp"; mkdir -p "$S.tmp"
  for f in UnrealEditor-DNI.dll UnrealEditor-DNI.pdb UnrealEditor.modules; do
    [ -f "$BUILD/Binaries/Win64/$f" ] && cp -f "$BUILD/Binaries/Win64/$f" "$S.tmp/$f"; done
  echo "$HEAD" > "$S.tmp/head.txt"; rm -rf "$S"; mv "$S.tmp" "$S"
  nohup bash tools/train_publish.sh >> Saved/train/publisher.log 2>&1 &
  return 0
}

RESULT=none; HEAD=; INCLUDED=; LEFT_OUT=; LAST_GREEN=; LAST_GREEN_TIME=; built=""; pending_publish=""
[ -f Saved/train/status.txt ] && { LAST_GREEN=$(grep ^last_green= Saved/train/status.txt | cut -d= -f2 | tr -d "'"); LAST_GREEN_TIME=$(grep ^last_green_time= Saved/train/status.txt | cut -d= -f2 | tr -d "'"); }
status idle
[ -d "$INT/.git" ] || [ -f "$INT/.git" ] || git worktree add --detach "$INT" main >/dev/null 2>&1

while true; do
  # 1. edits made in the main project folder go straight to main (anything; Source here only from agents not yet moved)
  if [ -n "$(git status --porcelain)" ]; then
    git add -A && git commit -q -m "Main-folder edits $(date +%H:%M) ($(git diff --cached --name-only HEAD~0 2>/dev/null | wc -l) files)" 2>/dev/null
    git commit -q -m "Main-folder edits $(date +%H:%M)" 2>/dev/null
  fi
  git fetch -q origin --prune
  if [ "$(git rev-parse HEAD)" != "$(git rev-parse origin/main 2>/dev/null)" ]; then
    git merge -q --no-edit origin/main 2>/dev/null || { git merge --abort; note "main folder could not merge origin/main: lead must look"; sleep 60; continue; }
    git push -q origin HEAD:main || { note "push of main-folder edits failed"; sleep 30; continue; }
  fi
  # 2. main + all open PRs
  mapfile -t PRS < <("$GH" pr list --state open --base main --limit 100 --json number,headRefName --jq '.[] | "\(.number) \(.headRefName)"' 2>/dev/null | sort -n)
  declare -A out=()
  for round in 1 2 3 4; do
    (cd "$INT" && git checkout -q --detach origin/main && git reset -q --hard && git clean -qfd)
    INCLUDED=""; LEFT_OUT=""
    for line in "${PRS[@]}"; do
      n=${line%% *}; b=${line#* }
      [ -n "${out[$n]}" ] && { LEFT_OUT+="#$n($b,${out[$n]}) "; continue; }
      if (cd "$INT" && git merge -q --no-edit "origin/$b" >/dev/null 2>&1); then INCLUDED+="#$n($b) "
      else (cd "$INT" && git merge --abort); out[$n]=conflict; LEFT_OUT+="#$n($b,conflict) "
        echo "$(date +%H:%M:%S) CONFLICT: PR #$n does not merge with main + the PRs before it. Run tools/pr.sh again (it rebases on main) and fix the conflict." > "$(prfile "$b")"
      fi
    done
    HEAD=$(cd "$INT" && git rev-parse HEAD)
    [ "$HEAD" = "$built" ] && break           # nothing new since the last compile
    status compiling
    if compile_build; then
      RESULT=green; built=$HEAD
      (cd "$INT" && git push -q origin HEAD:main) || { note "push to main failed"; break; }
      LAST_GREEN=$HEAD; LAST_GREEN_TIME=$(date +%H:%M:%S)
      git fetch -q origin && git merge -q --ff-only origin/main || note "main folder could not fast-forward (local edits?)"
      for line in "${PRS[@]}"; do n=${line%% *}; b=${line#* }; [[ "$INCLUDED" == *"#$n("* ]] &&
        echo "$(date +%H:%M:%S) GREEN: PR #$n compiled with everything else and is merged into main (${HEAD:0:7})." > "$(prfile "$b")"; done
      publish; pending_publish=""
      note "GREEN ${HEAD:0:7} in: $INCLUDED out: $LEFT_OUT"
      break
    fi
    RESULT=red; built=$HEAD
    files=$(error_files)
    blamed=0
    for line in "${PRS[@]}"; do
      n=${line%% *}; b=${line#* }
      [[ "$INCLUDED" == *"#$n("* ]] || continue
      changed=$(cd "$INT" && git diff --name-only origin/main..."origin/$b" 2>/dev/null)
      hit=$(comm -12 <(echo "$files" | sort -u) <(echo "$changed" | sort -u))
      if [ -n "$hit" ]; then
        out[$n]=red; blamed=1
        { echo "$(date +%H:%M:%S) RED: PR #$n breaks the build together with main. Errors in your files:"
          grep -iE "error" "$LOG" | sed 's#\\#/#g; s#D:/DNI_train/##I' | grep -F -f <(echo "$hit") | sort -u | cut -c1-400 | head -30
        } > "$(prfile "$b")"
      fi
    done
    if [ $blamed -eq 0 ]; then
      note "RED with no PR to blame (main itself, or a PR changed something another file uses): $(echo $files | head -c 300)"
      grep -iE "error" "$LOG" | sed 's#\\#/#g; s#D:/DNI_train/##I' | sort -u | cut -c1-400 | head -30 > Saved/train/red/main.txt
      # last resort: leave out every PR that touched a header in the same folder as an error
      for line in "${PRS[@]}"; do n=${line%% *}; b=${line#* }; [[ "$INCLUDED" == *"#$n("* ]] || continue
        changed=$(cd "$INT" && git diff --name-only origin/main..."origin/$b" | grep '\.h$')
        for f in $files; do d=$(dirname "$f"); echo "$changed" | grep -q "^$d/" && { out[$n]=red-suspect; cp Saved/train/red/main.txt "$(prfile "$b")"; }; done
      done
      [ ${#out[@]} -eq 0 ] && break
    fi
    note "red round $round, leaving out: ${!out[*]}"
  done
  unset out
  [ -n "$pending_publish" ] && publish && pending_publish=""
  status idle
  sleep 30
done
