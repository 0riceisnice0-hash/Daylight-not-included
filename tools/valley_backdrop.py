"""TERRAIN: the far mountains around the Valley landscape (Gaustatoppen, the plateaus), from the same Kartverket DTM served at 10 m
(docs/valley/DATA_SOURCES.md), as a SECOND, coarse landscape (30 m quads, ~20.8 x 17.0 km) in the same coordinates, 1:1.
Inside the detailed landscape's box it sinks 6 m so the detailed one always wins; at the box edge it meets it at the real height.
It has collision, so far peaks also block light and cast the valley's real shadow.

  python -I tools/valley_backdrop.py   ->  Art/valley/terrain/valley_far_height.png + valley_far.json
"""

import glob
import json
import os
import site
import sys

sys.path.append(site.getusersitepackages())
import numpy as np  # noqa: E402
import tifffile  # noqa: E402
from PIL import Image  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
SRC = os.path.join(ROOT, "Art", "valley", "source_data", "kartverket_nhm_dtm")
OUT = os.path.join(ROOT, "Art", "valley", "terrain")
QUAD = 30.0
COMPS = (11, 9)           # x 63 quads, 1 section: 694 x 568 vertices (20.8 x 17.0 km)
LOC_Z_CM, SCALE_Z = 70000.0, 512.0


def main():
    info = json.load(open(os.path.join(OUT, "valley_terrain.json"), encoding="utf-8"))
    e0, n0 = info["origin_utm"]
    z0 = info["square_elevation_m"]
    west, north = info["nw_corner_utm"]
    east = west + info["quad_m"] * (info["vertices"][0] - 1)
    south = north - info["quad_m"] * (info["vertices"][1] - 1)
    path = sorted(glob.glob(os.path.join(SRC, "far10_*.tif")))[-1]
    x0, y0, x1, y1 = [int(v) for v in os.path.basename(path)[6:-4].split("_")]
    dem = tifffile.imread(path).astype(np.float32)
    nx, ny = COMPS[0] * 63 + 1, COMPS[1] * 63 + 1
    # Centre the far grid on the detailed landscape's centre.
    cx, cy = (west + east) / 2, (north + south) / 2
    fw = cx - QUAD * (nx - 1) / 2
    fn = cy + QUAD * (ny - 1) / 2
    ee = fw + QUAD * np.arange(nx)
    nn = fn - QUAD * np.arange(ny)
    assert ee[0] >= x0 and ee[-1] <= x1 and nn[-1] >= y0 and nn[0] <= y1, "far DTM box too small"
    E, N = np.meshgrid(ee, nn)
    c = (E - x0) / 10.0 - 0.5
    r = (y1 - N) / 10.0 - 0.5
    c0 = np.floor(c).astype(int); r0 = np.floor(r).astype(int)
    fc = c - c0; fr = r - r0
    h = (dem[r0, c0] * (1 - fc) * (1 - fr) + dem[r0, c0 + 1] * fc * (1 - fr) + dem[r0 + 1, c0] * (1 - fc) * fr + dem[r0 + 1, c0 + 1] * fc * fr)
    rel = h - z0
    # Sink inside the detailed box: 0 at the box edge, -6 m from 60 m inside.
    inside = np.minimum.reduce([E - west, east - E, north - N, N - south])
    # Deep: a 30 m surface sunk only a few metres pokes through every concave gully of the 1.5 m one (CRITIC 09: blocky patches).
    rel -= (2.0 + 200.0 * np.clip(inside / 200.0, 0, 1)) * (inside > 0)
    stored = np.clip(np.round(32768.0 + (rel * 100.0 - LOC_Z_CM) * 128.0 / SCALE_Z), 0, 65535).astype(np.uint16)
    Image.fromarray(stored).save(os.path.join(OUT, "valley_far_height.png"))
    # Paint weights (same layer names as the detailed landscape): rock on steep ground, dead grass low on the valley floor, snow elsewhere.
    gy, gx = np.gradient(rel, QUAD)
    slope = np.degrees(np.arctan(np.hypot(gx, gy)))
    rock = np.clip((slope - 30.0) / 8.0, 0, 1)
    # summer: grass wherever it is not rock, the highest tops (above ~+900 m) more rock than grass. No snow.
    rock = np.maximum(rock, np.clip((rel - 900.0) / 400.0, 0, 1) * 0.6)
    grass = 1 - rock
    snow = 0 * rock
    for name, w in {"Snow": snow, "Rock": rock, "Grass": grass, "Road": 0 * snow, "Gravel": 0 * snow}.items():
        Image.fromarray(np.clip(np.round(w * 255), 0, 255).astype(np.uint8)).save(os.path.join(OUT, "far_weight_%s.png" % name))
    far = {"vertices": [nx, ny], "components": list(COMPS), "sections_per_component": 1, "quads_per_section": 63,
           "scale": [QUAD * 100, QUAD * 100, SCALE_Z],
           "center_ue_cm": [round((fw - e0) * 100 + QUAD * 100 * (nx - 1) / 2), round(-(fn - n0) * 100 + QUAD * 100 * (ny - 1) / 2), LOC_Z_CM],
           "range_m": [round(float(rel.min()), 1), round(float(rel.max()), 1)],
           "source": os.path.basename(path)}
    with open(os.path.join(OUT, "valley_far.json"), "w", encoding="utf-8") as handle:
        json.dump(far, handle, indent=1)
    print(json.dumps(far))


if __name__ == "__main__":
    main()
