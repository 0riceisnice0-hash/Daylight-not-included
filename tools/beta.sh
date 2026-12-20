#!/bin/bash
# Role 5 only. Package, play the package through, and only if everything passes copy it to Builds/Beta N.
# Usage: bash tools/beta.sh <N>            package and play it; the candidate stays in _staging
#        bash tools/beta.sh <N> release    copy the candidate that passed to Builds/Beta N
# Needs docs/beta_readme/<N>.txt
cd "$(dirname "$0")/.." || exit 1
n=$1; out="Builds/Beta $n"; readme="docs/beta_readme/$n.txt"; stage=Builds/_staging/Development/Windows
[ -n "$n" ] && [ -f "$readme" ] || { echo "no $readme"; exit 1; }
[ -e "$out" ] && { echo "$out exists already; finished betas are never overwritten"; exit 1; }
passed=Saved/beta_passed.txt
if [ "$2" = release ]; then
	# Only the very files that passed may go out.
	[ "$(cat "$passed" 2>/dev/null)" = "$n $(stat -c %Y "$stage/DaylightNotIncluded/Binaries/Win64/DaylightNotIncluded.exe")" ] || { echo "this candidate has not passed"; exit 1; }
	cp -r "$stage" "$out" && rm -rf "$out/DaylightNotIncluded/Saved" && cp "$readme" "$out/README.txt"
	du -sh "$out"; ls "$out"; exit 0
fi
rm -f "$passed"
( . tools/lock.sh; DNI_STOP_GAMES=1 take_lock package
  rm -rf "$stage"
  cmd //c "start /belownormal /b /wait cmd /c tools\\package.bat Development" > Saved/package.log 2>&1 )
grep -E "error |Error:|BUILD (SUCCESSFUL|FAILED)|ExitCode" Saved/package.log | sort -u | cut -c1-260 | tail -20
[ -f "$stage/DaylightNotIncluded.exe" ] || { echo "PACKAGING FAILED"; exit 1; }
bash tools/playtest.sh "$stage/DaylightNotIncluded.exe" || { echo "NOT RELEASED: the packaged game did not pass"; exit 1; }
echo "$n $(stat -c %Y "$stage/DaylightNotIncluded/Binaries/Win64/DaylightNotIncluded.exe")" > "$passed"
echo "CANDIDATE PASSED: $stage"
