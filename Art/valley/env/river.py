"""TERRAIN: the river Måna as a water ribbon on the real line (OSM, ODbL, docs/valley/DATA_SOURCES.md) over the real DTM.
run: D:/blender/blender.exe -b -P Art/valley/env/river.py   -> Art/export/valley_env/SM_V_River.fbx (+ manifest), material slot M_V_Water.

World-placed mesh: its vertices are already in Valley coordinates (place the actor at 0,0,0). The water surface follows the lowest ground
across the channel (+0.35 m) and never rises downstream (east), smoothed, so it sits in the real channel as a flat-ish sheet.
"""
import json
import os
import sys

import numpy as np
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "scripts"))
import common  # noqa: E402

common.EXPORT = os.path.join(common.ART, "export", "valley_env")
common.FALLBACK["M_V_Water"] = (.05, .08, .07)
TER = os.path.join(common.ART, "valley", "terrain")
STEP, COL0, ROW0 = 1.5, 2467, 1987
H = np.load(os.path.join(TER, "valley_height_m.npy"))
NY, NX = H.shape
XMIN, XMAX = -COL0 * STEP + 20, (NX - 1 - COL0) * STEP - 20
YMIN, YMAX = -ROW0 * STEP + 20, (NY - 1 - ROW0) * STEP - 20
WIDTH = {"Måna": 22.0}


def ground(x, y):
    c = np.clip(x / STEP + COL0, 0, NX - 2); r = np.clip(y / STEP + ROW0, 0, NY - 2)
    c0, r0 = int(c), int(r); fc, fr = c - c0, r - r0
    return float(H[r0, c0] * (1 - fr) * (1 - fc) + H[r0, c0 + 1] * (1 - fr) * fc + H[r0 + 1, c0] * fr * (1 - fc) + H[r0 + 1, c0 + 1] * fr * fc)


def resample(pts, spacing=6.0):
    out = [pts[0]]
    for a, b in zip(pts, pts[1:]):
        d = np.hypot(*(b - a))
        for k in range(1, max(1, int(d / spacing)) + 1):
            out.append(a + (b - a) * k / max(1, int(d / spacing)))
    return np.array(out)


def main():
    lay = json.load(open(os.path.join(TER, "osm_layout.json"), encoding="utf-8"))
    lines = []
    for w in lay["ways"]:
        if w["kind"] == "waterway" and w["type"] == "river" and w["name"] in WIDTH:
            pts = np.array([[p[0] / 100.0, p[1] / 100.0] for p in w["points"]])
            lines.append((w["name"], pts))
    # join the OSM pieces end to start (west -> east), then keep what is inside the landscape
    lines.sort(key=lambda t: t[1][:, 0].min())
    path = np.concatenate([l[1] for l in lines])
    if path[0, 0] > path[-1, 0]:
        path = path[::-1]
    inside = (path[:, 0] > XMIN) & (path[:, 0] < XMAX) & (path[:, 1] > YMIN) & (path[:, 1] < YMAX)
    path = resample(path[inside])
    half = WIDTH["Måna"] / 2
    tang = np.gradient(path, axis=0)
    tang /= np.linalg.norm(tang, axis=1, keepdims=True) + 1e-9
    nrm = np.stack([-tang[:, 1], tang[:, 0]], 1)
    z = np.array([min(ground(*(p + nrm[i] * s)) for s in (-half * 0.6, 0, half * 0.6)) for i, p in enumerate(path)]) + 0.35
    z = np.minimum.accumulate(z)                                      # never uphill downstream
    z = np.convolve(np.pad(z, 6, mode="edge"), np.ones(13) / 13, mode="valid")
    mb = common.MB() if hasattr(common, "MB") else None
    verts, faces, uvs = [], [], []
    u = 0.0
    for i, p in enumerate(path):
        if i:
            u += np.linalg.norm(path[i] - path[i - 1])
        for s in (-half, half):
            q = p + nrm[i] * s
            verts.append((q[0], -q[1], z[i]))                           # Blender metres, UE = (x, -y, z) * 100
    for i in range(len(path) - 1):
        a = 2 * i
        faces.append((a, a + 2, a + 3, a + 1))
    me = bpy.data.meshes.new("SM_V_River")
    me.from_pydata(verts, [], faces)
    me.update()
    uvl = me.uv_layers.new(name="UV")
    acc = [0.0]
    for i in range(1, len(path)):
        acc.append(acc[-1] + float(np.linalg.norm(path[i] - path[i - 1])))
    for poly in me.polygons:
        for li in poly.loop_indices:
            vi = me.loops[li].vertex_index
            uvl.data[li].uv = (acc[vi // 2] / 10.0, (vi % 2) * WIDTH["Måna"] / 10.0)
    me.materials.append(common.mat("M_V_Water"))
    ob = bpy.data.objects.new("SM_V_River", me)
    bpy.context.scene.collection.objects.link(ob)
    # face normals up: flip if the ribbon came out wound downwards
    if me.polygons[0].normal.z < 0:
        for poly in me.polygons:
            poly.flip()
    common.export(ob, "water", "world", "none", note="Måna on the OSM line, world coordinates; place at 0,0,0")


common.reset()
main()
