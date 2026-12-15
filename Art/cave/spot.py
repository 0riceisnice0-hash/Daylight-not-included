"""What surrounds a standing player at given spots, from the live export. blender -b -P spot.py -- x,y ..."""
import os, sys; sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "scripts")]
import common
from common import *
from mathutils.bvhtree import BVHTree
D = os.path.join(ART, "export", "cave"); reset(); T = []
for a in json.load(open(os.path.join(D, "manifest.json")))["assets"]:
    if a["collision"] == "none" or not any(k in a["name"] for k in ("Near", "Hall", "Rubble")): continue
    bpy.ops.import_scene.fbx(filepath=os.path.join(D, a["file"]), axis_forward="Y", axis_up="Z"); ob = bpy.context.selected_objects[0]; me = ob.data; me.transform(ob.matrix_world); me.calc_loop_triangles(); T.append((a["name"], BVHTree.FromPolygons([(v.co.x * 100, -v.co.y * 100, v.co.z * 100) for v in me.vertices], [t.vertices[:] for t in me.loop_triangles])))
def near(p, d, L): return min(((h[3], n, round(h[0].z)) for n, b in T for h in [b.ray_cast(Vector(p), Vector(d), L)] if h[0]), default=None)
for s in [a for a in sys.argv[sys.argv.index("--") + 1:] if "," in a]:
    x, y = map(float, s.split(",")); f = near((x, y, 150), (0, 0, -1), 400); print("SPOT", x, y, "floor", f and (150 - f[0], f[1]))
    for z in (15, 30, 50, 90, 150):
        R = [(q, near((x, y, (f[2] if f else 0) + z), (math.cos(math.radians(q)), math.sin(math.radians(q)), 0), 130)) for q in range(0, 360, 30)]; print("SPOT   height", z, [(q, round(h[0]), h[1][11:]) for q, h in R if h])
# ramp: floor height every 10 cm along three lanes, to find lips the walk check averages over
if "ramp" in sys.argv:
    for lane in (-120, -90, -60, -30, 0, 30, 60, 90, 120):
        prev = None; out = []
        for x in range(230, 1420, 10):
            y = 1170 + (x - 330) / 970 * -40 + lane; h = near((x, y, 520), (0, 0, -1), 700)
            if h is None: out.append((x, "hole")); continue
            z = 520 - h[0]
            if prev is not None and abs(z - prev) > 7: out.append((x, round(prev, 1), round(z, 1), h[1][11:]))
            prev = z
        print("SPOT lane", lane, "steps over 7 cm per 10 cm:", out)
