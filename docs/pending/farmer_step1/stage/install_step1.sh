#!/bin/sh
# Role 4: puts farmer step 1 into the project. Run from the project root, only in a slot agreed with role 5.
set -e
S="$(cd "$(dirname "$0")" && pwd)"
[ -f Source/DNI/DNI.Build.cs ] || { echo "run from the project root"; exit 1; }
# Nobody else may have changed these since role 4 started from them.
for f in Story/DNIFarmer.h Story/DNIFarmer.cpp Story/DNIFarmerArms.h Story/DNIFarmerArms.cpp Player/DNIHUD.cpp; do
  cmp -s "Source/DNI/$f" "$S/orig/$(basename $f)" || { echo "changed since: $f"; exit 1; }
done
for f in ue_character.py farmer.py; do cmp -s "Art/character/$f" "$S/orig/$f" || { echo "changed since: $f"; exit 1; }; done
for f in $(cat "$S/gone.txt"); do rm -f "Art/export/character/$f.fbx"; done
mkdir -p Art/export/character/farmer
cp "$S"/Art/export/character/farmer/* Art/export/character/farmer/
cp "$S/Art/export/character/manifest.json" Art/export/character/manifest.json
cp "$S"/Art/character/ue_character.py "$S"/Art/character/farmer_motion.py "$S"/Art/character/farmer_carved.py "$S"/Art/character/farmer.py Art/character/
cp "$S/Content/Story/FarmerMotion.bin" Content/Story/
cp "$S"/Source/DNI/Story/*.h "$S"/Source/DNI/Story/*.cpp Source/DNI/Story/
cp "$S/Source/DNI/Player/DNIHUD.cpp" Source/DNI/Player/
echo installed
