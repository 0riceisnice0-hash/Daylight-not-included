#!/bin/sh
# sh sheet.sh out a b c   (names in Art/previews/hall, no extension)
cd "$(dirname "$0")/../previews/hall"; o=$1; shift; l=""; for f in "$@"; do l="$l $f.png"; done
D:/blender/blender.exe -b -P ../../cave/sheet.py -- $o.png $l 2>&1 | grep -i error
