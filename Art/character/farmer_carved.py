"""Astra's Carved farmer into Art/export/character/farmer, ready for ue_character.py. Reads Art/character_astra, never writes there.

blender -b --factory-startup --python farmer_carved.py [-- <output folder>]
Copies the 34 parts and each atlas's DX normal map, packs the four grey maps into one picture
(R neutral, G occlusion, B roughness, A grime) and writes manifest.json with each part's size in Unreal axes for the import check.
"""
import json
import os
import shutil
import sys

import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.environ.get("DNI_ROOT") or os.path.dirname(os.path.dirname(HERE))
CARVED = os.path.join(ROOT, "Art", "character_astra", "Rig", "Carved")
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = args[0] if args else os.path.join(ROOT, "Art", "export", "character", "farmer")


def grey(path):
    image = bpy.data.images.load(path)
    image.colorspace_settings.name = "Non-Color"
    size = tuple(image.size)
    flat = np.empty(size[0] * size[1] * 4, "f")
    image.pixels.foreach_get(flat)
    bpy.data.images.remove(image)
    return size, flat[::4].copy()


def pack(atlas):
    folder = os.path.join(CARVED, "Textures")
    layers = [grey(os.path.join(folder, f"{atlas}_{kind}.png")) for kind in ("Neutral", "AO", "Roughness", "Grime")]
    size = layers[0][0]
    assert all(layer[0] == size for layer in layers), f"{atlas}: maps differ in size"
    image = bpy.data.images.new(atlas, *size, alpha=True, is_data=True)
    image.alpha_mode = "CHANNEL_PACKED"
    image.pixels.foreach_set(np.stack([layer[1] for layer in layers], 1).ravel())
    image.filepath_raw = os.path.join(OUT, f"T_F_{atlas}_Maps.png")
    image.file_format = "PNG"
    image.save()
    bpy.data.images.remove(image)
    shutil.copyfile(os.path.join(folder, f"{atlas}_NormalDX.png"), os.path.join(OUT, f"T_F_{atlas}_N.png"))
    return {"neutral_mean": round(float(layers[0][1].mean()), 3)}


def size(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=path, use_custom_normals=True)
    parts = [o for o in bpy.data.objects if o.type == "MESH"]
    assert len(parts) == 1, f"{path}: {len(parts)} meshes"
    points = np.array([parts[0].matrix_world @ v.co for v in parts[0].data.vertices]) * [100, -100, 100]   # Unreal: cm, Y the other way
    assert parts[0].data.uv_layers, f"{path}: no UVs"
    # Unreal drops slots no face uses (the boot uppers carry two), so list only the used ones.
    used = sorted({p.material_index for p in parts[0].data.polygons})
    return np.round(points.min(0), 1).tolist(), np.round(points.max(0), 1).tolist(), [parts[0].material_slots[i].name for i in used]


def main():
    os.makedirs(OUT, exist_ok=True)
    for old in os.listdir(OUT):
        os.remove(os.path.join(OUT, old))
    with open(os.path.join(CARVED, "manifest.json"), encoding="utf-8") as handle:
        manifest = json.load(handle)
    entries, atlases = [], {}
    for asset in manifest["assets"]:
        source = os.path.join(CARVED, asset["file"])
        low, high, slots = size(source)
        assert set(slots) <= set(asset["materials"]), f"{asset['name']}: slots {slots}"
        shutil.copyfile(source, os.path.join(OUT, asset["name"] + ".fbx"))
        entries.append({"name": asset["name"], "file": asset["name"] + ".fbx", "kind": "character", "pivot": "joint", "atlas": asset["atlas"],
                        "bones": asset["bones"], "materials": slots, "collision": "none", "tris": asset["tris"], "bounds_min": low, "bounds_max": high})
        atlases.setdefault(asset["atlas"], None)
    for atlas in sorted(atlases):
        atlases[atlas] = pack(atlas)
    with open(os.path.join(OUT, "manifest.json"), "w", encoding="utf-8") as handle:
        json.dump({"source": "Art/character_astra/Rig/Carved", "colours_sRGB": manifest["preview_sRGB"], "atlases": atlases, "assets": entries}, handle, indent=1)
    print(f"FARMER {len(entries)} parts, {len(atlases)} atlases -> {OUT}")


main()
