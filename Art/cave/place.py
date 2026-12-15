"""Stands the v1 props on the exported floor and writes Art/export/cave/placements.json. Run after build.py: blender -b -P place.py"""
import os, sys; sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "scripts")]
import common
from common import *
from field import *
from mathutils.bvhtree import BVHTree
common.EXPORT = os.path.join(ART, "export", "cave"); reset(); B = {a["name"]: a for a in json.load(open(os.path.join(ART, "export", "manifest.json")))["assets"]}; V, T, o = [], [], 0
for a in json.load(open(os.path.join(common.EXPORT, "manifest.json")))["assets"]:
    if "_Near_" not in a["name"] and "Rubble_Farm" not in a["name"]: continue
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
# arrivals: power, lamp, the previous owner's things
put(P + "PowerPost", -1110, -240, 20); put(P + "ElecBox", -1095, -235, 20, 120); put(P + "Crate", -1060, -390, 14); put(P + "Toolbox", -1058, -384, -8, 61); put(P + "Mug", -1086, -376, 120, 61); put(P + "Stool", -985, -350, 10); put(P + "WorkLamp", -1060, -80, -20)
put(P + "SoldSign", -700, -640, -66)
# beside the lift
put(P + "Pallet", -900, -1060, 8); put(P + "HarvestCrate", -920, -1062, 12, 11); put(P + "HarvestCrate", -873, -1056, 4, 11); put(P + "HarvestCrate", -900, -1060, 20, 41); put(P + "Barrel", -985, -965, -25)
# past the bed
put(P + "Pallet", 1290, -560, 96); put(P + "SoilBag", 1290, -575, 6, 11); put(P + "SoilBag", 1292, -536, 2, 11); put(P + "SoilBag", 1288, -556, 12, 27); put(P + "Crate", 1360, -420, -20); put(P + "Trowel", 1356, -424, 40, 61); put(P + "Bucket", 1210, -470, 30)
# by the water
put(P + "Barrel", -520, 1180, 60); put(P + "Bucket", -470, 1105, 15); put(P + "Crate", -600, 1110, 33)
write_json(dict(convention="Unreal cm. rotation = FRotator degrees. scale = per axis.", props=L), "placements.json"); print("CHECK placed", len(L))
