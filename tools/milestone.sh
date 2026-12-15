#!/bin/bash
# Role 5 only. Adds Screenshots/NN - <name>: the fixed views of milestone_shots.txt, straight from the game.
# Usage: sh tools/milestone.sh "Greybox cavern" [extra list to append, for what is new]
cd "$(dirname "$0")/.." || exit 1
name=$1
[ -n "$name" ] || { echo "give the milestone a name"; exit 1; }
cat tools/milestone_shots.txt ${2:+"$2"} > Saved/milestone_list.txt
sh tools/shots.sh Saved/milestone_list.txt || exit 1
[ -n "$(ls Saved/Shots/*.png 2>/dev/null)" ] || { echo "no pictures were taken"; exit 1; }
last=$(ls Screenshots | sed -n 's/^\([0-9][0-9]\) - .*/\1/p' | sort -n | tail -1)
dir=$(printf 'Screenshots/%02d - %s' $((10#${last:-0} + 1)) "$name")
mkdir "$dir" || exit 1
for f in Saved/Shots/*.png; do cp "$f" "$dir/$(basename "$f" | tr _ ' ')"; done
ls "$dir"
