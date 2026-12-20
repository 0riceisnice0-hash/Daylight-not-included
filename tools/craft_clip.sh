#!/bin/sh
# CRAFT: style-gate clip. Runs tools/shots_craft_clip.txt in its own game (tools/shots.sh), makes clip.mp4 from the frames,
# copies everything to Screenshots/07 - Beta 3/style_gate/. Run it in the background; it prints the folder last.
cd "$(dirname "$0")/.." || exit 1
out=$(sh tools/shots.sh tools/shots_craft_clip.txt | tail -1)
[ -d "$out" ] || { echo "no pictures"; exit 1; }
ffmpeg -y -loglevel error -framerate 7 -i "$out/gate_clip_%03d.png" -c:v libx264 -pix_fmt yuv420p -crf 20 "$out/gate_clip.mp4"
dest="Screenshots/07 - Beta 3/style_gate"; mkdir -p "$dest"
cp "$out"/gate_H_*.png "$out"/gate_M_*.png "$out/gate_clip.mp4" "$dest"/ 2>/dev/null
echo "$out"
