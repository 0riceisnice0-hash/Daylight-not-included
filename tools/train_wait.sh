#!/bin/bash
# Wait for the build train (tools/train.sh) to compile a copy of Source taken AFTER this call, then report it.
#   exit 0 green, 6 red (your errors: Saved/train/red/<OWNER>.txt), 7 train not running, 8 timed out (40 min).
# DNI_WAIT_PUBLISH=1: when green, also wait until that DLL is in the main project's Binaries (for a test run right after).
# Never takes the shared lock. Prints like the old compile: errors and a "Result:" line. Saved/compile.log gets the train's log.
cd "$(dirname "$0")/.." || exit 1
t0=$(date +%s)
mainsig() { find Source Config DaylightNotIncluded.uproject -type f -print0 | sort -z | xargs -0 md5sum | md5sum | cut -d' ' -f1; }
alive() { pgrep -f "tools/train.sh" >/dev/null 2>&1 || ps -W 2>/dev/null | grep -q "train.sh" || [ -n "$(find Saved/train/status.txt -mmin -15 2>/dev/null)" ]; }
[ -f Saved/train/status.txt ] || { echo "The build train is not running (no Saved/train/status.txt). Tell the lead."; exit 7; }
while true; do
  . Saved/train/status.txt
  now=$(date +%s)
  done_after=0
  [ "$attempt_start" -gt "$t0" ] 2>/dev/null && [ "$attempt_end" -ge "$attempt_start" ] 2>/dev/null && [ "$state" != compiling ] && done_after=1
  # nothing changed since the last attempt: that attempt already covers this call
  if [ $done_after -eq 0 ] && [ "$state" = idle ] && [ $((now - t0)) -gt 45 ] && [ "$(mainsig)" = "$content" ]; then done_after=1; fi
  if [ $done_after -eq 1 ]; then
    if [ "$result" = green ] && [ -n "$DNI_WAIT_PUBLISH" ] && [ "$published" != "$content" ]; then sleep 5; continue; fi
    break
  fi
  [ $((now - t0)) -gt 2400 ] && { echo "Timed out after 40 min waiting for the build train (state=$state)."; exit 8; }
  sleep 5
done
cp -f Saved/train/last_compile.log Saved/compile.log 2>/dev/null
if [ "$result" = green ]; then
  echo "Result: Succeeded (build train, $(date -d @"$attempt_end" +%H:%M:%S), $((attempt_end - attempt_start)) s)"
  [ "$published" = "$content" ] && echo "This DLL is in the main project now." || echo "Being copied into the main project (needs a few seconds with the shared lock free)."
  exit 0
fi
grep -iE "error" Saved/train/last_compile.log | sed 's#\\#/#g; s#D:/DNI_train/##I' | sort -u | cut -c1-320 | head -40
echo "Result: Failed (build train, $(date -d @"$attempt_end" +%H:%M:%S)). Errors by owner: $(ls Saved/train/red | sed 's/\.txt//' | tr '\n' ' ')"
echo "The main project keeps the last green DLL ($last_green_time), so tests and pictures still run. Fix your own file(s); the train retries on the next save."
exit 6
