"""ENVART fast path: build the valley materials (env_mats.py) and import the house kit, without a level build.
Run by tools/env_mats.sh (editor commandlet). Writes Saved/env_mats.json."""
import json, os, sys, traceback

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, HERE)
result = {"status": "ok", "notes": []}
try:
    import env_mats
    env_mats.build_all()
    result["notes"] += env_mats.NOTES
    if os.path.isfile(os.path.join(HERE, "env_meshes.py")):
        import env_meshes
        result["notes"] += env_meshes.import_all() or []
        result["notes"] += env_meshes.import_trees() or []
    if os.environ.get("DNI_ENV_TESTMAP") == "1":
        import env_testmap
        result["notes"] += env_testmap.build()
except Exception:
    result["status"] = "crashed"; result["error"] = traceback.format_exc()
with open(os.path.join(ROOT, "Saved", "env_mats.json"), "w") as f:
    json.dump(result, f, indent=1)
