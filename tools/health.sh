#!/bin/bash
# INTEGRATOR only. Build health in one command.
#   bash tools/health.sh            compile; green -> git snapshot; red -> list broken files, owners and minutes red
#   bash tools/health.sh restore    copy the broken files to docs/pending/restored/<time>/ and put back the last snapshot's version
#                                   (a new untracked file is moved aside instead). Then compile again.
# State: Saved/health_red_since (epoch seconds of the first red compile in a row), log in Saved/health.log.
cd "$(dirname "$0")/.." || exit 1
state=Saved/health_red_since

owner() {
  case "$1" in
    Source/DNI/Optics/DNILightingRig*) echo LOOK ;;
    Source/DNI/Optics/*) echo OPTICS ;;
    Source/DNI/Factory/*) echo BUILDER ;;
    Source/DNI/Machines/*) echo MACHINES ;;
    Source/DNI/Core/DNILayout3*) echo WORLD ;;
    Source/DNI/Core/DNIGame.cpp|Source/DNI/Core/DNIItemIds*) echo PROGRESSION ;;
    Source/DNI/Core/*|Source/DNI/Testing/*|Source/DNI/DNI.*) echo INTEGRATOR ;;
    Source/DNI/Player/DNIHUD*) echo UI ;;
    Source/DNI/Player/*) echo PLAYER ;;
    Source/DNI/Crops/*) echo CROPS ;;
    Source/DNI/Story/DNIStorySubsystem*|Source/DNI/Story/DNIStoryData*|Source/DNI/Story/DNINoticeBoard*|Source/DNI/Story/DNITutorial*|Source/DNI/Story/DNIUpgrades*) echo PROGRESSION ;;
    Source/DNI/Story/*) echo UI ;;
    Source/DNI/Settings/SDNISettingsMenu*) echo UI ;;
    Source/DNI/Settings/*|Source/DNI/Save/*) echo SAVEPERF ;;
    Source/DNI/Audio/*) echo AUDIO ;;
    Source/DNI/Home/*) echo HOME ;;
    *) echo "?" ;;
  esac
}

broken() {  # project-relative paths of files with compile errors (C++ errors and UHT errors)
  grep -iE "error" "${log:-Saved/compile_health.log}" | grep -oE "Source[\\/][^(:]+\.(cpp|h)" | tr '\\' '/' | sort -u
}

if [ "$1" = restore ]; then
  files=$(broken)
  [ -n "$files" ] || { echo "nothing to restore"; exit 0; }
  dir="docs/pending/restored/$(date +%H%M)"
  mkdir -p "$dir"
  for f in $files; do
    pair="${f%.*}"; for g in "$pair.h" "$pair.cpp"; do
      [ -f "$g" ] || continue
      mkdir -p "$dir/$(dirname "$g")"; cp "$g" "$dir/$g"
      if git cat-file -e "HEAD:$g" 2>/dev/null; then git checkout HEAD -- "$g"; echo "restored $g ($(owner "$g"))"
      else mv "$g" "$dir/$g.new"; echo "moved new file $g aside ($(owner "$g"))"; fi
    done
  done
  echo "copies of the broken versions: $dir"
  echo "$(date '+%F %T') restore: $files -> $dir" >> Saved/health.log
  exit 0
fi

COMPILE_LOG=Saved/compile_health.log sh tools/compile_locked.sh > /dev/null; r=$?
log=Saved/compile_health.log
now=$(date +%s)
if [ $r -eq 0 ] && grep -q "Result: Succeeded" "$log"; then
  rm -f "$state"
  git add -A >/dev/null 2>&1
  if git diff --cached --quiet; then echo "GREEN (nothing new to snapshot)"
  else
    changed=$(git diff --cached --name-only | grep '^Source/' | sed 's|Source/DNI/||' | cut -d/ -f1 | sort -u | tr '\n' ' ')
    git commit -q -m "Green $(date +%H:%M): ${changed:-docs/tools/art}${1:+ - $1}" && echo "GREEN, snapshot $(git log -1 --format=%h): $changed"
  fi
  echo "$(date '+%F %T') green" >> Saved/health.log
else
  [ -f "$state" ] || echo "$now" > "$state"
  mins=$(( (now - $(cat "$state")) / 60 ))
  echo "RED for $mins min"
  for f in $(broken); do echo "  $f  owner $(owner "$f")  ($(grep -c "$(basename "$f")" "$log") lines)"; done
  grep -iE "error" "$log" | sort -u | head -5 | cut -c1-240
  echo "$(date '+%F %T') red $mins min: $(broken | tr '\n' ' ')" >> Saved/health.log
fi
# PROGRESSION's item/upgrade/story data check (exit 1 on problems).
[ -f tools/econ_sim.py ] && { python tools/econ_sim.py --check > Saved/econ_check.txt 2>&1 && echo "econ data OK" || { echo "econ data PROBLEMS (PROGRESSION):"; tail -5 Saved/econ_check.txt; }; }
