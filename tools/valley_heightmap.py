"""TERRAIN: real Rjukan DTM (Kartverket, CC BY 4.0, docs/valley/DATA_SOURCES.md) -> the Valley landscape heightmap and layout files.

  python -I tools/valley_heightmap.py            # writes Art/valley/terrain/{valley_height.png, valley_terrain.json, preview.png, osm_layout.json}

Coordinates (shared by every agent, docs/valley/LOG.md 23:12):
  UE +X = east, +Y = south, +Z = up, cm. Origin = Rjukan torg (UTM33 E 141722, N 6655269), Z 0 = the square's ground.
Landscape: 5041 x 4033 vertices at 1.5 m (7.56 x 6.05 km), vertex 0,0 at the NW corner, rows run north -> south (+Y).
The terrain is the real DTM at 1:1, bilinear-resampled from 1 m to 1.5 m. Gameplay edits (terraces, pads, roads) are applied here, listed in
valley_terrain.json "edits", so the record of what was changed from the real data stays exact.
"""

import glob
import json
import math
import os
import site
import sys

sys.path.append(site.getusersitepackages())  # tifffile/pyproj installed per-user; -I drops the user site
import numpy as np  # noqa: E402
import tifffile  # noqa: E402
from PIL import Image  # noqa: E402
from pyproj import Transformer  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
SRC = os.path.join(ROOT, "Art", "valley", "source_data")
OUT = os.path.join(ROOT, "Art", "valley", "terrain")

E0, N0 = 141722.0, 6655269.0          # Rjukan torg
STEP = 1.5                            # metres per landscape quad
NX, NY = 5041, 4033                   # vertices (40 x 32 components of 2 x 63 quads)
WEST = E0 - STEP * 2467               # 138021.5: the square falls exactly on a vertex
NORTH = N0 + STEP * 1987              # 6658249.5
LOC_Z_CM = 70000.0                    # landscape mid height (cm, UE)
SCALE_Z = 512.0                       # height range LOC_Z +- 256*SCALE_Z cm = -611 m .. +2011 m, step 4 cm


def mosaic():
    tiles = sorted(glob.glob(os.path.join(SRC, "kartverket_nhm_dtm", "dtm1_*.tif")))
    boxes = [tuple(int(v) for v in os.path.basename(t)[5:-4].split("_")) for t in tiles]
    x0, y0 = min(b[0] for b in boxes), min(b[1] for b in boxes)
    x1, y1 = max(b[2] for b in boxes), max(b[3] for b in boxes)
    grid = np.full((y1 - y0, x1 - x0), np.nan, np.float32)
    for path, (bx0, by0, bx1, by1) in zip(tiles, boxes):
        data = tifffile.imread(path).astype(np.float32)
        assert data.shape == (by1 - by0, bx1 - bx0), (path, data.shape)
        grid[y1 - by1:y1 - by0, bx0 - x0:bx1 - x0] = data
    bad = ~np.isfinite(grid) | (grid < -100) | (grid > 3000)
    print("mosaic", grid.shape, "nodata", int(bad.sum()))
    if bad.any():
        from scipy import ndimage
        index = ndimage.distance_transform_edt(bad, return_distances=False, return_indices=True)
        grid = grid[tuple(index)]
    # pixel (r, c) centre = (x0 + c + 0.5, y1 - r - 0.5)
    return grid, x0, y1


def sample(grid, gx0, gy1, east, north):
    """Bilinear sample of the 1 m mosaic at UTM points (arrays)."""
    c = east - gx0 - 0.5
    r = gy1 - north - 0.5
    c0 = np.clip(np.floor(c).astype(np.int64), 0, grid.shape[1] - 2)
    r0 = np.clip(np.floor(r).astype(np.int64), 0, grid.shape[0] - 2)
    fc = np.clip(c - c0, 0, 1).astype(np.float32)
    fr = np.clip(r - r0, 0, 1).astype(np.float32)
    top = grid[r0, c0] * (1 - fc) + grid[r0, c0 + 1] * fc
    bot = grid[r0 + 1, c0] * (1 - fc) + grid[r0 + 1, c0 + 1] * fc
    return top * (1 - fr) + bot * fr


def ue(east, north, elev, z0):
    return [round(float(east - E0) * 100.0, 1), round(float(-(north - N0)) * 100.0, 1), round(float(elev - z0) * 100.0, 1)]


def main():
    os.makedirs(OUT, exist_ok=True)
    grid, gx0, gy1 = mosaic()
    east = WEST + STEP * np.arange(NX)
    north = NORTH - STEP * np.arange(NY)
    heights = np.empty((NY, NX), np.float32)
    for r in range(0, NY, 256):
        rows = slice(r, min(r + 256, NY))
        ee, nn = np.meshgrid(east, north[rows])
        heights[rows] = sample(grid, gx0, gy1, ee, nn)
    # The square's own ground level (median of 20 x 20 m) is Z 0.
    win = heights[1987 - 7:1987 + 7, 2467 - 7:2467 + 7]
    z0 = float(np.median(win))
    rel_cm = (heights - z0) * 100.0
    print("square elevation %.2f m; relative range %.1f .. %.1f m" % (z0, rel_cm.min() / 100, rel_cm.max() / 100))

    edits = []  # gameplay changes to the real terrain, applied below (none yet: the first build is the untouched DTM)

    stored = np.clip(np.round(32768.0 + (rel_cm - LOC_Z_CM) * 128.0 / SCALE_Z), 0, 65535).astype(np.uint16)
    Image.fromarray(stored).save(os.path.join(OUT, "valley_height.png"))  # 16-bit greyscale, row 0 = north = landscape min Y
    np.save(os.path.join(OUT, "valley_height_m.npy"), (rel_cm / 100.0).astype(np.float32))

    # Preview: hillshade (sun from the SW) with 50 m contours.
    gy, gx = np.gradient(heights, STEP)
    shade = np.clip((-gx * 0.5 + -gy * 0.5 + 1.2) / np.sqrt(gx * gx + gy * gy + 1) / 1.6, 0, 1)
    band = ((heights // 50) % 2).astype(np.float32)
    img = (shade * (0.9 + 0.1 * band) * 255).astype(np.uint8)
    Image.fromarray(img).resize((NX // 4, NY // 4), Image.LANCZOS).save(os.path.join(OUT, "preview.png"))

    # OSM layout in UE coordinates (ODbL data, see DATA_SOURCES.md), heights from the DTM.
    to_utm = Transformer.from_crs(4326, 25833, always_xy=True)
    osm_files = sorted(glob.glob(os.path.join(SRC, "osm", "rjukan_osm_*.json")))
    layout = {"licence": "ODbL 1.0, (c) OpenStreetMap contributors, openstreetmap.org/copyright. Derived database: keep under ODbL.",
              "source": os.path.basename(osm_files[-1]), "ways": [], "points": []}
    with open(osm_files[-1], encoding="utf-8") as handle:
        osm = json.load(handle)
    xmin, xmax = WEST, WEST + STEP * (NX - 1)
    ymin, ymax = NORTH - STEP * (NY - 1), NORTH
    for element in osm["elements"]:
        tags = element.get("tags", {})
        kind = next((k for k in ("highway", "waterway", "railway", "aerialway", "natural") if k in tags), None)
        if element["type"] == "node" or "lat" in element:
            pts = [(element["lon"], element["lat"])]
        else:
            pts = [(p["lon"], p["lat"]) for p in element.get("geometry") or [] if p]
        if not pts:
            continue
        en = np.array([to_utm.transform(lon, lat) for lon, lat in pts])
        inside = (en[:, 0] >= xmin) & (en[:, 0] <= xmax) & (en[:, 1] >= ymin) & (en[:, 1] <= ymax)
        if not inside.any():
            continue
        z = sample(grid, gx0, gy1, en[:, 0], en[:, 1])
        coords = [ue(e, n, h, z0) for (e, n), h in zip(en, z)]
        entry = {"id": element["id"], "kind": kind, "type": tags.get(kind, "") if kind else "", "name": tags.get("name", ""),
                 "tags": {k: v for k, v in tags.items() if k in ("ref", "bridge", "tunnel", "layer", "width", "surface", "lanes", "power", "man_made", "state")},
                 "points": coords}
        (layout["points"] if len(coords) == 1 else layout["ways"]).append(entry)
    with open(os.path.join(OUT, "osm_layout.json"), "w", encoding="utf-8") as handle:
        json.dump(layout, handle)

    info = {
        "dataset": "Kartverket NHM DTM 1 m (nhm_dtm_topo_25833), CC BY 4.0, retrieved 2026-12-20; see docs/valley/DATA_SOURCES.md",
        "crs": "EPSG:25833", "origin_utm": [E0, N0], "square_elevation_m": round(z0, 2),
        "axes": "UE +X = east, +Y = south, +Z = up, cm; Z 0 = square ground",
        "vertices": [NX, NY], "quad_m": STEP, "components": [40, 32], "sections_per_component": 2, "quads_per_section": 63,
        "nw_corner_utm": [WEST, NORTH], "min_corner_ue_cm": [round((WEST - E0) * 100), round(-(NORTH - N0) * 100)],
        "center_ue_cm": [round((WEST - E0) * 100 + STEP * 100 * (NX - 1) / 2), round(-(NORTH - N0) * 100 + STEP * 100 * (NY - 1) / 2), LOC_Z_CM],
        "scale": [STEP * 100, STEP * 100, SCALE_Z], "height_png": "Art/valley/terrain/valley_height.png",
        "relative_range_m": [round(float(rel_cm.min()) / 100, 1), round(float(rel_cm.max()) / 100, 1)],
        "edits": edits,
    }
    with open(os.path.join(OUT, "valley_terrain.json"), "w", encoding="utf-8") as handle:
        json.dump(info, handle, indent=1)
    print(json.dumps(info, indent=1))


if __name__ == "__main__":
    main()
