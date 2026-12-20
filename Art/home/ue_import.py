"""HOME / CRAFT editor part (run by tools/build_level.py): the scanned PBR materials for the hut and the hardware.
Everything lives in Art/home/craft_mats.py (also run on its own, without a level build, by tools/craft_mats.sh).
The old M_HutWood (script-only, failed import on 20 Dec: Noise.Position pin, and C++ holds the name) is replaced by M_HutTimber."""
import os, sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import craft_mats

SLOTS = dict(craft_mats.SLOTS)


def main():
    craft_mats.build_all()
    unreal.log("home ue_import: craft materials done")
