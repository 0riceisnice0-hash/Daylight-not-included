"""usage: blender -b -P build.py [-- NameFilter ...]  writes Art/export/factory3/"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
filters = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
import f3lib
import f3_belts
for mod in ("f3_machines", "f3_optics", "f3_structures", "f3_decor", "f3_wave2", "f3_wave3", "f3_wave4", "f3_wave5", "f3_wave6", "f3_wave7", "f3_wave8", "f3_wave9", "f3_rocks"):
    try: __import__(mod)
    except ModuleNotFoundError as e:
        if e.name != mod: raise
f3lib.export_all(filters)
