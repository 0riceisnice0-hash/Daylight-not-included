"""CAVE fast patch (no full level build): scanned textures/materials/models in, cave meshes re-pointed, scanned rocks re-placed in
Hollow_Try, map saved. Run with tools/cave_patch.sh. Result: Saved/cave_patch.json."""
import json, os, sys, traceback
import unreal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
ROOT = os.path.dirname(os.path.dirname(HERE))
import scan_assets
out = {"status": "ok"}
try:
    meshes = scan_assets.import_all()
    scan_assets.set_cave_materials()
    MAP = os.environ.get("DNI_MAP", "/Game/Maps/Hollow_Try")
    MAP = MAP[MAP.find("/Game/"):]
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(MAP)
    scan_assets.place(meshes)
    if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level():
        out["status"] = "map did not save"
except Exception:
    out["status"] = "crashed"; out["error"] = traceback.format_exc()
out["log"] = scan_assets.LOG
json.dump(out, open(os.path.join(ROOT, "Saved", "cave_patch.json"), "w"), indent=1)
