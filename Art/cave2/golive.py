"""Moves the finished set from Art/export/.cave2_stage into Art/export/cave_beta2 (or CAVE_LIVE). Retries files another program has open; the manifest goes last."""
import json, os, sys, time
ART = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); STAGE, LIVE = os.path.join(ART, "export", ".cave2_stage"), os.path.join(ART, "export", os.environ.get("CAVE_LIVE", "cave_beta2"))


def swap(names):
    """Holds an IMPORT_HOLD file while files change, so the importer can wait."""
    os.makedirs(LIVE, exist_ok=True); hold = os.path.join(LIVE, "IMPORT_HOLD"); open(hold, "w").close(); todo = sorted((f for f in os.listdir(STAGE) if os.path.isfile(os.path.join(STAGE, f))), key=lambda f: f == "manifest.json"); end = time.time() + 900
    while todo:
        f = todo[0]
        try: os.replace(os.path.join(STAGE, f), os.path.join(LIVE, f)); todo.pop(0)
        except PermissionError:
            if time.time() > end: print("FAIL swap: still open elsewhere:", todo[:3], "IMPORT_HOLD left in place", flush=True); return False
            todo = todo[1:-1] + [f] + todo[-1:] if f != "manifest.json" and len(todo) > 2 else todo; time.sleep(1)
    for f in os.listdir(LIVE):
        if f.startswith("SM_Cavern_") and f.endswith(".fbx") and f[:-4] not in names: os.remove(os.path.join(LIVE, f))
    os.remove(hold); print("CHECK swapped in", len(names), flush=True); return True


if __name__ == "__main__": sys.exit(0 if swap([a["name"] for a in json.load(open(os.path.join(STAGE, "manifest.json")))["assets"]]) else 1)
