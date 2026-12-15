#!/bin/sh
# Waits until my three land.sh jobs have left the queue, then runs the headless test.
cd "$(dirname "$0")/../../.." || exit 1
while ls Saved/.ue_queue 2>/dev/null | grep -q builder-land || grep -q builder-land Saved/.ue_lock/who 2>/dev/null; do sleep 10; done
echo "== landings"; for f in Saved/builder_land.txt Saved/builder_land2.txt Saved/builder_land3.txt; do echo "$f:"; grep -E "Result|BUILD FAILED|error" $f | tail -5; done
sh docs/pending/builder_stage/headless.sh
