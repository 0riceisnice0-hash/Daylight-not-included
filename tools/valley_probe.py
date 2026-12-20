"""TERRAIN: loads /Game/Maps/Valley and prints the landscape's ground Z at known points vs the DTM (valley_layout heights). Commandlet:
  cmd //c "tools\\valley_build.bat valley_probe.py"   -> Saved/valley_probe.json"""
import json, os
import unreal
ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
TERRAIN = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Art", "valley", "terrain")
out = {}
try:
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/Maps/Valley")
    world = unreal.EditorLevelLibrary.get_editor_world()
    lay = json.load(open(os.path.join(TERRAIN, "valley_layout.json"), encoding="utf-8"))
    for row in lay["actors"]:
        if row["class"] in ("PlayerStart", "DNIValleyMarker", "DNICableCar", "DNIRidgeCollector"):
            x, y, z = row["loc"]
            r = unreal.DNITerrainTools.ground_z(world, x, y); ok, gz = (r if isinstance(r, tuple) else (None, r))
            out[row["label"]] = {"expected_z": z, "hit": ok, "ground_z": round(gz, 1)}
    land = unreal.get_editor_subsystem(unreal.LandscapeEditorSubsystem)
    out["landscapes"] = [str(l.get_actor_label()) + " " + str(l.get_actor_location()) + " " + str(l.get_actor_scale3d()) for l in land.get_landscapes()]
except Exception as e:
    import traceback; out["error"] = traceback.format_exc()
json.dump(out, open(os.path.join(ROOT, "Saved", "valley_probe.json"), "w"), indent=1)
