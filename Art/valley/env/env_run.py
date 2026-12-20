"""ENVART fast path, in small batches so the shared lock is never held long (LEAD 23:15: <2 min each, trees last).
Run by tools/env_mats.sh. DNI_ENV_STEPS = comma list of: mats, landscape, meshes, trees, testmap (default: mats,meshes).
Writes Saved/env_mats.json."""
import json, os, sys, traceback

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, HERE)
steps = [s.strip() for s in os.environ.get("DNI_ENV_STEPS", "mats,meshes").split(",") if s.strip()]
result = {"status": "ok", "steps": steps, "notes": []}
try:
    import env_mats
    if "props" in steps:
        env_mats.build_all(only=["props"])
        import env_meshes
        result["notes"] += env_meshes.import_props()
    if "water" in steps:
        env_mats.build_all(only=["water"])
    if "foliage" in steps:
        env_mats.build_all(only=["twig", "bark"])
        result["notes"] += env_mats.NOTES
    if "mats" in steps or "landscape" in steps:
        env_mats.build_all(only_landscape="mats" not in steps)
        result["notes"] += env_mats.NOTES
    if "meshes" in steps or "trees" in steps:
        import env_meshes
        if "meshes" in steps:
            result["notes"] += env_meshes.import_all() or []
        if "trees" in steps:
            result["notes"] += env_meshes.import_trees() or []
    if "testmap" in steps:
        import env_testmap
        result["notes"] += env_testmap.build()
except Exception:
    result["status"] = "crashed"; result["error"] = traceback.format_exc()
with open(os.path.join(ROOT, "Saved", "env_mats.json"), "w") as f:
    json.dump(result, f, indent=1)
