"""Water for the drip pool: one clean oval just below the lowest floor round the basin. Measures the exported floor, then writes SM_Cavern_DripPool.
blender -b -P pool.py      (also used by build.py through oval())"""
import os, sys; sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "scripts")]
import common
from common import *
from field import DRIP
if "M_Water" not in common.MATS: common.MATS.append("M_Water"); common.FALLBACK["M_Water"] = (.03, .09, .12)
BASIN, DEEP = (135., 115.), 46.          # the hollow cut in field.keep_clear: centre 6 cm up
Z, GROW = -19., 1.16


def radii(z, grow=1.): k = math.sqrt(1 - ((z - 6) / DEEP) ** 2) * grow; return BASIN[0] * k, BASIN[1] * k


def oval(z=Z):
    """A little wider than the basin at that height, so the rim always cuts it and never the sheet's own edge."""
    rx, ry = radii(z, GROW); n = 48; V = [(DRIP[0], DRIP[1], z)] + [(DRIP[0] + rx * math.cos(a), DRIP[1] + ry * math.sin(a), z) for a in np.linspace(0, 2 * math.pi, n, endpoint=False)]; F = [[0, 1 + k, 1 + (k + 1) % n] for k in range(n)]
    m = MB(); m.add(np.array(V), F, "M_Water", [[(V[i][0] / 400, V[i][1] / 400) for i in f] for f in F], True); ob = m.build("SM_Cavern_DripPool", weighted=False); nz = sum(p.normal.z for p in ob.data.polygons)
    if nz < 0: ob.data.flip_normals()
    return ob


def main():
    from mathutils.bvhtree import BVHTree
    common.EXPORT = os.path.join(ART, "export", "cave"); hold = os.path.join(common.EXPORT, "IMPORT_HOLD"); reset(); T = []
    for a in json.load(open(os.path.join(common.EXPORT, "manifest.json")))["assets"]:
        if "_Near_" not in a["name"]: continue
        bpy.ops.import_scene.fbx(filepath=os.path.join(common.EXPORT, a["file"]), axis_forward="Y", axis_up="Z"); ob = bpy.context.selected_objects[0]; me = ob.data; me.transform(ob.matrix_world); me.calc_loop_triangles(); T.append(BVHTree.FromPolygons([(v.co.x * 100, -v.co.y * 100, v.co.z * 100) for v in me.vertices], [t.vertices[:] for t in me.loop_triangles])); bpy.data.objects.remove(ob)
    def floor(x, y): return max(h[0].z for b in T for h in [b.ray_cast(Vector((x, y, 200)), Vector((0, 0, -1)), 400)] if h[0])
    rx, ry = radii(Z, GROW); ring = [floor(DRIP[0] + rx * k * math.cos(a), DRIP[1] + ry * k * math.sin(a)) for a in np.linspace(0, 6.28, 90) for k in (1., 1.01)]; mid = [floor(DRIP[0] + rx * k * math.cos(a), DRIP[1] + ry * k * math.sin(a)) for a in np.linspace(0, 6.28, 24) for k in (0, .3, .6, .8)]
    ok = min(ring) > Z + 1 and max(mid) < Z - 1; print("CHECK" if ok else "FAIL ", "pool: water", Z, "lowest floor at its edge", round(min(ring), 1), "highest bottom inside 80%", round(max(mid), 1))
    if not ok: return
    open(hold, "w").close()
    try: export(oval(), "room", "world origin", "none", "Pool water", nanite=False, cast_shadow=False); print("CHECK exported")
    finally: os.remove(hold)


if __name__ == "__main__": main()
