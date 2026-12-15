#!/bin/bash
# Rebuild all factory art. Names after the command limit the meshes: all.sh Belt
cd "$(dirname "$0")"; B=/d/blender/blender.exe
[ -z "$1" ] && for s in textures sounds; do $B -b -P $s.py 2>&1 | grep -E "TEXTURE|SOUND|Error|line [0-9]"; done
$B -b -P factory.py -- "$@" 2>&1 | grep -E "EXPORT|Error|line [0-9]"
