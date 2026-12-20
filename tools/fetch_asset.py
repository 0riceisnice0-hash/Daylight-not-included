"""Fetch a CC0 scanned asset from Poly Haven (polyhaven.com, licence CC0: no attribution needed, but we keep the source anyway).
Usage: python tools/fetch_asset.py <id> [--res 2k|4k|1k]          e.g.  python tools/fetch_asset.py rock_face_03
       python tools/fetch_asset.py --search rock [--type textures|models]
Writes Art/sourced/polyhaven/<id>/: textures as JPG (diff, nor_dx = Unreal's normal, rough, ao, arm, disp) and, for models,
the FBX + its textures (JPG maps; normal/rough EXRs swapped for JPG where Poly Haven has them), plus SOURCE.json (url, licence,
authors, date). Unreal: import <id>.fbx / the maps; normal = *_nor_dx_*, ORM = *_arm_* (AO, Rough, Metal in R, G, B), sRGB off
for everything but diff. Lead, 20 Dec."""
import json, os, sys, urllib.request, datetime

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
API = "https://api.polyhaven.com"
UA = {"User-Agent": "DNI-asset-fetch/1.0"}


def get(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=120) as r:
        return r.read()


def save(url, path):
    if os.path.isfile(path) and os.path.getsize(path) > 0:
        return
    os.makedirs(os.path.dirname(path), exist_ok=True)
    data = get(url)
    with open(path + ".part", "wb") as f:
        f.write(data)
    os.replace(path + ".part", path)
    print("  ", os.path.relpath(path, ROOT), f"{len(data)//1024} KB")


def fetch(aid, res):
    info = json.loads(get(f"{API}/info/{aid}"))
    files = json.loads(get(f"{API}/files/{aid}"))
    out = os.path.join(ROOT, "Art", "sourced", "polyhaven", aid)
    kind = {0: "hdri", 1: "texture", 2: "model"}.get(info.get("type"), "?")
    print(f"{aid}: {info.get('name')} ({kind}) -> {os.path.relpath(out, ROOT)}")
    maps = {"Diffuse": "diff", "nor_dx": "nor_dx", "Rough": "rough", "AO": "ao", "arm": "arm", "Displacement": "disp"}
    if kind == "texture":
        for key, short in maps.items():
            entry = files.get(key, {}).get(res, {})
            fmt = entry.get("jpg") or entry.get("png")
            if fmt:
                save(fmt["url"], os.path.join(out, f"{aid}_{short}_{res}.{fmt['url'].rsplit('.', 1)[-1]}"))
    elif kind == "model":
        fbx = files["fbx"][res]["fbx"]
        save(fbx["url"], os.path.join(out, f"{aid}.fbx"))
        for rel, inc in fbx.get("include", {}).items():
            save(inc["url"], os.path.join(out, rel))
        # JPG versions of the maps are easier in Unreal than EXR
        for key, short in maps.items():
            entry = files.get(key, {}).get(res, {})
            if "jpg" in entry:
                save(entry["jpg"]["url"], os.path.join(out, "textures", f"{aid}_{short}_{res}.jpg"))
    else:
        print("  hdri/unknown: not fetched"); return
    with open(os.path.join(out, "SOURCE.json"), "w") as f:
        json.dump({"source": f"https://polyhaven.com/a/{aid}", "licence": "CC0 1.0 (public domain)", "authors": info.get("authors"),
                   "name": info.get("name"), "resolution": res, "fetched": datetime.date.today().isoformat(),
                   "dimensions_mm": info.get("dimensions")}, f, indent=1)


def search(word, kind):
    d = json.loads(get(f"{API}/assets?t={kind}"))
    for k, v in sorted(d.items()):
        hay = " ".join([k, v.get("name", "")] + v.get("tags", []) + v.get("categories", [])).lower()
        if word.lower() in hay:
            print(f"{k:40s} {v.get('name','')[:40]:40s} {','.join(v.get('categories', []))[:60]}")


if __name__ == "__main__":
    a = sys.argv[1:]
    res = a[a.index("--res") + 1] if "--res" in a else "2k"
    if "--search" in a:
        search(a[a.index("--search") + 1], a[a.index("--type") + 1] if "--type" in a else "all")
    else:
        for aid in [x for x in a if not x.startswith("--") and x not in (res,)]:
            fetch(aid, res)
