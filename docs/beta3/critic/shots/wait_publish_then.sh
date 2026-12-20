#!/bin/bash
# CRITIC: wait until the main project has a newer published head than $1, then run run_shots.sh with the rest of the args.
cd "$(dirname "$0")/../../../.." || exit 1
old=$1; shift
while [ "$(cat Saved/train/published_head.txt)" = "$old" ]; do sleep 20; done
echo "published $(cat Saved/train/published_head.txt) at $(date +%H:%M)"
bash docs/beta3/critic/shots/run_shots.sh "$@"
