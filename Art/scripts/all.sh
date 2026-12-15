#!/bin/bash
# Rebuild everything. Run from any folder in Git Bash.
cd "$(dirname "$0")"; B=/d/blender/blender.exe
for s in ${@:-textures cave outside props plants dress check}; do echo "== $s"; $B -b -P $s.py 2>&1 | grep -E "EXPORT|Error|line [0-9]|acro|tufts|rubble|CHECK|FAIL"; done
