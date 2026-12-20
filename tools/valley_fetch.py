"""TERRAIN: downloads the real Rjukan terrain and map data for the Valley. Licences and attribution: docs/valley/DATA_SOURCES.md.

  python -I tools/valley_fetch.py dtm      # Kartverket NHM DTM, 1 m, 2 km tiles over the Valley box (EPSG:25833), ~16 MB each
  python -I tools/valley_fetch.py far      # Kartverket NHM DTM resampled to 10 m over a wider box, for the far backdrop
  python -I tools/valley_fetch.py osm      # OpenStreetMap roads, rivers, rail, landmarks (Overpass API, ODbL)

Downloads go to Art/valley/source_data/<dataset>/ (untrusted data: only read, never run). Existing tiles are kept.
Sends nothing but the map box: no user details, generic client name.
"""

import os
import sys
import time
import urllib.parse
import urllib.request

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
SRC = os.path.join(ROOT, "Art", "valley", "source_data")
WCS = "https://wcs.geonorge.no/skwms1/wcs.hoyde-dtm-nhm-25833"
AGENT = "DNI-terrain-tool/1.0"

# The Valley box in EPSG:25833 (ETRS89 / UTM 33N), metres. Must match tools/valley_heightmap.py.
X0, X1 = 138000, 145600
Y0, Y1 = 6652100, 6658300
TILE = 2000
FAR = (131000, 6646000, 153000, 6664000, 10)  # x0, y0, x1, y1, metres per pixel


def get(url, path, data=None):
    if os.path.exists(path) and os.path.getsize(path) > 10000:
        return "kept"
    request = urllib.request.Request(url, data=data, headers={"User-Agent": AGENT})
    for attempt in range(4):
        try:
            with urllib.request.urlopen(request, timeout=300) as response:
                body = response.read()
            if body[:2] not in (b"II", b"MM") and not path.endswith(".json"):
                raise RuntimeError("not a TIFF: " + body[:200].decode("latin-1"))
            with open(path + ".part", "wb") as handle:
                handle.write(body)
            os.replace(path + ".part", path)
            return "%d bytes" % len(body)
        except Exception as error:  # noqa: BLE001 (retry anything, report the last)
            last = error
            time.sleep(3 * (attempt + 1))
    return "FAILED " + str(last)


def coverage(x0, y0, x1, y1, width, height):
    query = {
        "service": "WCS", "request": "GetCoverage", "version": "1.0.0", "coverage": "nhm_dtm_topo_25833",
        "format": "GeoTIFF", "crs": "EPSG:25833", "bbox": "%d,%d,%d,%d" % (x0, y0, x1, y1), "width": width, "height": height,
    }
    return WCS + "?" + urllib.parse.urlencode(query)


def dtm():
    folder = os.path.join(SRC, "kartverket_nhm_dtm")
    os.makedirs(folder, exist_ok=True)
    for y in range(Y0, Y1, TILE):
        for x in range(X0, X1, TILE):
            x1, y1 = min(x + TILE, X1), min(y + TILE, Y1)
            name = "dtm1_%d_%d_%d_%d.tif" % (x, y, x1, y1)
            print(name, get(coverage(x, y, x1, y1, x1 - x, y1 - y), os.path.join(folder, name)), flush=True)


def far():
    folder = os.path.join(SRC, "kartverket_nhm_dtm")
    os.makedirs(folder, exist_ok=True)
    x0, y0, x1, y1, step = FAR
    name = "far%d_%d_%d_%d_%d.tif" % (step, x0, y0, x1, y1)
    print(name, get(coverage(x0, y0, x1, y1, (x1 - x0) // step, (y1 - y0) // step), os.path.join(folder, name)))


def osm():
    folder = os.path.join(SRC, "osm")
    os.makedirs(folder, exist_ok=True)
    box = "59.855,8.48,59.905,8.72"
    query = ("[out:json][timeout:90];(way[\"highway\"](%s);way[\"waterway\"](%s);way[\"natural\"=\"water\"](%s);way[\"railway\"](%s);"
             "way[\"aerialway\"](%s);nwr[\"name\"~\"Solspeil|Torget|Rjukan torg|Krossobanen|Gvepseborg\"](%s););out geom;") % ((box,) * 6)
    data = urllib.parse.urlencode({"data": query}).encode()
    print(get("https://overpass-api.de/api/interpreter", os.path.join(folder, "rjukan_osm_%s.json" % time.strftime("%Y%m%d")), data))


if __name__ == "__main__":
    for what in sys.argv[1:] or ["dtm"]:
        {"dtm": dtm, "far": far, "osm": osm}[what]()
