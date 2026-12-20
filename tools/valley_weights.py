"""TERRAIN: landscape paint weights for the Valley (8-bit PNGs on the 5041 x 4033 grid, row 0 = north), from the final heights
(valley_height.png via valley_layout.py) and the OSM street/river lines (ODbL). Layers: Snow, Rock, Grass, Road, Gravel (they sum to 255).

  python -I tools/valley_weights.py   ->  Art/valley/terrain/weight_<Layer>.png
"""

import json
import os
import site
import sys

sys.path.append(site.getusersitepackages())
import numpy as np  # noqa: E402
from PIL import Image, ImageDraw, ImageFilter  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
OUT = os.path.join(ROOT, "Art", "valley", "terrain")
STEP = 1.5
COL0, ROW0 = 2467, 1987
LOC_Z_CM, SCALE_Z = 70000.0, 512.0

ROAD_WIDTH = {"primary": 9.0, "secondary": 7.0, "tertiary": 6.5, "unclassified": 5.0, "residential": 5.5, "service": 3.5,
              "pedestrian": 6.0, "living_street": 5.0}
GRAVEL_WIDTH = {"track": 3.5, "path": 1.6, "footway": 2.0, "cycleway": 2.5, "steps": 2.0}


def px(p):
    return (p[0] / 100.0 / STEP + COL0, p[1] / 100.0 / STEP + ROW0)


def main():
    stored = np.asarray(Image.open(os.path.join(OUT, "valley_height.png"))).astype(np.float32)
    h = ((stored - 32768.0) * SCALE_Z / 128.0 + LOC_Z_CM) / 100.0
    ny, nx = h.shape
    gy, gx = np.gradient(h, STEP)
    slope = np.degrees(np.arctan(np.hypot(gx, gy)))

    layout = json.load(open(os.path.join(OUT, "osm_layout.json"), encoding="utf-8"))
    road = Image.new("L", (nx, ny), 0)
    gravel = Image.new("L", (nx, ny), 0)
    dr, dg = ImageDraw.Draw(road), ImageDraw.Draw(gravel)
    for way in layout["ways"]:
        if way["kind"] != "highway" or way["tags"].get("tunnel"):
            continue
        pts = [px(p) for p in way["points"]]
        if way["type"] == "pedestrian" and len(pts) > 3 and way["points"][0] == way["points"][-1]:
            dr.polygon(pts, fill=255)  # a square, not a street
        if way["type"] in ROAD_WIDTH:
            dr.line(pts, fill=255, width=max(1, int(round(ROAD_WIDTH[way["type"]] / STEP))), joint="curve")
        elif way["type"] in GRAVEL_WIDTH:
            dg.line(pts, fill=255, width=max(1, int(round(GRAVEL_WIDTH[way["type"]] / STEP))), joint="curve")
    # Pads and yards from the layout's earthworks are gravel.
    lay = json.load(open(os.path.join(OUT, "valley_layout.json"), encoding="utf-8"))
    for e in lay["edits"]:
        if e["name"].startswith(("Greenhouse", "Factory", "Yard", "Ridge", "Mirror", "Cable")):
            cx, cy = e["centre_m"]
            hx, hy = e["half_m"]
            dg.rectangle([(cx - hx) / STEP + COL0, (cy - hy) / STEP + ROW0, (cx + hx) / STEP + COL0, (cy + hy) / STEP + ROW0], fill=255)
    road = np.asarray(road.filter(ImageFilter.GaussianBlur(0.8))).astype(np.float32) / 255
    gravel = np.asarray(gravel.filter(ImageFilter.GaussianBlur(0.8))).astype(np.float32) / 255
    gravel = gravel * (1 - road)

    # Fictional SUMMER valley (siblings brief): no snow anywhere. Rock on the steep; grass everywhere else, breaking up into rock and heath
    # on the high plateau (above ~+600 m) in slow patches so the tops are not a golf course.
    rock = np.clip((slope - 34.0) / 8.0, 0, 1)
    yy, xx = np.mgrid[0:ny, 0:nx].astype(np.float32)
    patch = 0.5 + 0.25 * np.sin(xx * 0.011 + 1.3) * np.cos(yy * 0.013) + 0.25 * np.sin(xx * 0.037 - yy * 0.029)
    high = np.clip((h - 600.0) / 250.0, 0, 1)
    rock = np.maximum(rock, high * np.clip((patch - 0.45) * 2.5, 0, 1) * 0.8)
    rock = rock * (1 - road) * (1 - gravel)
    grass = np.clip(1 - road - gravel - rock, 0, 1)
    snow = np.zeros_like(grass)
    layers = {"Road": road, "Gravel": gravel, "Rock": rock, "Grass": grass, "Snow": snow}
    total = sum(layers.values())
    for name, w in layers.items():
        Image.fromarray(np.clip(np.round(w / np.maximum(total, 1e-6) * 255), 0, 255).astype(np.uint8)).save(os.path.join(OUT, "weight_%s.png" % name))
        print(name, "%.1f%%" % (100 * float(w.mean())))


if __name__ == "__main__":
    main()
