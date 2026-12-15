"""Stands the v1 props on the exported floor and writes placements.json beside it. Run after build.py: blender -b -P place.py"""
import os, sys; sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "scripts")]
import common
from common import *
from field import *
from mathutils.bvhtree import BVHTree
common.EXPORT = os.path.join(ART, "export", os.environ.get("CAVE_LIVE", "cave_beta2")); reset(); B = {a["name"]: a for a in json.load(open(os.path.join(ART, "export", "manifest.json")))["assets"]}; V, T, o = [], [], 0
for a in json.load(open(os.path.join(common.EXPORT, "manifest.json")))["assets"]:
    if "_Hall_" not in a["name"]: continue
    bpy.ops.import_scene.fbx(filepath=os.path.join(common.EXPORT, a["file"]), axis_forward="Y", axis_up="Z"); ob = bpy.context.selected_objects[0]; me = ob.data; me.transform(ob.matrix_world); v = np.array([q.co[:] for q in me.vertices]) * [100, -100, 100]; me.calc_loop_triangles(); t = np.array([q.vertices[:] for q in me.loop_triangles]); V.append(v); T.append(t + o); o += len(v); bpy.data.objects.remove(ob)
TREE = BVHTree.FromPolygons(np.concatenate(V).tolist(), np.concatenate(T).tolist())
def floor(x, y):
    h = TREE.ray_cast(Vector((x, y, 150)), Vector((0, 0, -1)), 400); return h[0].z if h[0] else None
L = []
def put(n, x, y, yaw=0., dz=None, s=1., pitch=0., roll=0.):
    """dz None = on the ground, else height above the ground at (x, y)."""
    lo, hi = B[n]["bounds_min"], B[n]["bounds_max"]; c, q = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); Z = [floor(x + (a * c - b * q) * s, y + (a * q + b * c) * s) for a in (lo[0] * .8, hi[0] * .8, 0) for b in (lo[1] * .8, hi[1] * .8, 0)]
    if None in Z: print("FAIL no floor under", n, x, y); return
    base = np.median(Z); 
    if max(Z) - min(Z) > 9 and dz is None: print("CHECK uneven", n, x, y, round(max(Z) - min(Z), 1))
    L.append(dict(asset=n, location=[round(x, 1), round(y, 1), round(float(base - 1.0 if dz is None else base + dz), 1)], rotation=dict(yaw=yaw, pitch=pitch, roll=roll), scale=[s, s, s]))
P = "SM_Prop_"
def west(y, off):
    """x this far out from the -X wall at y. The buildable floor starts at -1600, so everything stays behind that line where the wall allows."""
    X = [h[0].x for z in (30, 90, 160) for h in [TREE.ray_cast(Vector((-1000, y, z)), Vector((-1, 0, 0)), 2000)] if h[0]]; return max(X) + off
# the corner behind the player: power, lamp and the previous owner's things, all against the wall. Clear of y 480 to 1320, where the village stairs will open
for n, y, off, yaw, dz in (("PowerPost", 120, 45, 0, None), ("ElecBox", 120, 60, 0, 120), ("WorkLamp", 260, 85, -30, None), ("Crate", -60, 60, 6, None), ("Toolbox", -60, 60, -8, 61), ("Stool", -190, 60, 20, None), ("Pallet", -420, 80, 4, None), ("HarvestCrate", -444, 80, 6, 11), ("HarvestCrate", -396, 80, 0, 11), ("HarvestCrate", -420, 78, 12, 41), ("Barrel", -580, 55, -25, None), ("Pallet", -780, 80, 92, None), ("SoilBag", -795, 80, 6, 11), ("SoilBag", -756, 82, 2, 11), ("SoilBag", -775, 80, 12, 27)):
    put(P + n, west(y, off), y, yaw, dz)
put(P + "SoldSign", -760, -700, -60)
over = [(q["asset"], q["location"][:2]) for q in L if q["location"][0] > -1540 and "Sold" not in q["asset"]]; print("CHECK props past the wall strip:", over)
write_json(dict(convention="Unreal cm. rotation = FRotator degrees. scale = per axis.", props=L), "placements.json"); print("CHECK placed", len(L))
