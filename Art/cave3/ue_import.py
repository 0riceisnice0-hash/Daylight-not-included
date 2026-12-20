"""CAVE: build_level.py runs this for the cave3 area on every level build. Scanned (Poly Haven CC0) textures, models and materials come
in through scan_assets.import_all(); SLOTS points the cave meshes' M_Hollow_Rock / M_Hollow_Floor slots at the scanned materials.
tools/level_world.py places the scanned rocks (scan_assets.place)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import scan_assets

SLOTS = dict(scan_assets.SLOTS)


def main():
    scan_assets.import_all()
