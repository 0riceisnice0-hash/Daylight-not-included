"""CRAFT fast path (PROCESS_V5): rebuild the scanned materials and point the meshes' slots at them, WITHOUT a level build.
Run by tools/craft_mats.sh (editor commandlet, ~1-2 min instead of a 3-5 min level build). Writes Saved/craft_mats.json."""
import glob, json, os, sys, traceback

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
result = {"status": "ok", "notes": []}
try:
    import craft_mats
    craft_mats.build_all()
    result["notes"] += craft_mats.NOTES
    slots = {k: unreal.EditorAssetLibrary.load_asset(v) for k, v in craft_mats.SLOTS.items()}
    if hasattr(craft_mats, "extra"):
        result["notes"] += craft_mats.extra() or []
    changed = 0
    for path in glob.glob(os.path.join(ROOT, "Art", "export", "*", "manifest.json")):
        for entry in json.load(open(path, encoding="utf-8"))["assets"]:
            if not any(s in slots for s in entry.get("materials", [])):
                continue
            asset = f"/Game/Meshes/{entry['name']}"
            if not unreal.EditorAssetLibrary.does_asset_exist(asset):
                continue
            mesh = unreal.EditorAssetLibrary.load_asset(asset)
            if not isinstance(mesh, unreal.StaticMesh):
                continue
            dirty = False
            for i, slot in enumerate(mesh.static_materials):
                name = str(slot.material_slot_name)
                key = next((k for k in slots if name == k or name.startswith(k + ".")), None)
                if key and slots[key] and slot.material_interface != slots[key]:
                    mesh.set_material(i, slots[key]); dirty = True
            if dirty:
                unreal.EditorAssetLibrary.save_loaded_asset(mesh, False); changed += 1
    result["notes"].append(f"{changed} meshes re-slotted")
except Exception:
    result["status"] = "crashed"; result["error"] = traceback.format_exc()
with open(os.path.join(ROOT, "Saved", "craft_mats.json"), "w") as f:
    json.dump(result, f, indent=1)
