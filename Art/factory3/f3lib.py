"""Factory3 shared kit: registry, merge/mirror helpers, build + export. Authored in Unreal cm (X fwd, Y right, Z up).
Every part's origin is stated in its registry note. Level floor z=0, belt surface z=30, level height 100."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ART = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ART, "scripts")); sys.path.insert(0, os.path.join(ART, "factory"))
_argv = sys.argv; sys.argv = [sys.argv[0]]          # props.py reads argv for filters
import common
from common import *
import factory as F0                                # yesterday's helpers: ring, beltloop, hexa (also sets EXPORT)
from props import *
sys.argv = _argv
common.EXPORT = os.path.join(ART, "export", "factory3")
common.FALLBACK.update({"M_Fac_Rubber": (.035, .035, .04), "M_Fac_Lamp": (.1, .9, .3), "M_Fac_Strip": (1., .55, .12), "M_Fac_Solar": (.03, .07, .22),
                        "M_Fac_Glass": (.75, .92, 1), "M_Fac_GlassHalf": (.8, .88, .95), "M_Fac_GlassFrost": (.95, .93, .85), "M_Fac_Soil": (.1, .055, .035)})
RUB, LAMP, STRIP, SOLAR = "M_Fac_Rubber", "M_Fac_Lamp", "M_Fac_Strip", "M_Fac_Solar"
GLASS, HALF, FROST = "M_Fac_Glass", "M_Fac_GlassHalf", "M_Fac_GlassFrost"
ring, hexa, beltloop = F0.ring, F0.hexa, F0.beltloop
PARTS = {}
LEVEL, BELT_Z = 100., 30.


def part(name, kind, bevel=.6, seg=1, coll="simple", note="", sockets=None, pivots=None, footprint=None):
    def deco(fn):
        PARTS[name] = dict(fn=fn, kind=kind, bevel=bevel, seg=seg, coll=coll, note=note, sockets=sockets or {}, pivots=pivots or {}, footprint=footprint); return fn
    return deco


def merge(m, t, R=None, T=(0, 0, 0), mirror=False):
    """Copy the solid parts of MB t into MB m, rotated by R, moved by T, optionally mirrored across Y (faces re-wound)."""
    V = np.array(t.v, float)
    if R is not None: V = V @ np.array(R).T
    V = V + np.array(T, float)
    if mirror: V[:, 1] *= -1
    groups = {}
    for i in range(len(t.f)): groups.setdefault((t.m[i], t.sm[i]), []).append(i)
    for (s, sm), ids in groups.items():
        used = sorted({v for i in ids for v in t.f[i]}); idx = {v: k for k, v in enumerate(used)}
        Fc = [[idx[v] for v in t.f[i]] for i in ids]; U = [t.uv[i] for i in ids]
        if mirror: Fc = [f[::-1] for f in Fc]; U = [u[::-1] if u else u for u in U]
        m.add(V[used], Fc, t.slots[s], U, sm)


def strip_quad(m, x0, x1, y0, y1, z, d, mat_=RUB):
    """Flat quad (the top of a rubber arm). d = unit flow direction (x, y); v runs along it in metres, u across, rising to the right of the flow."""
    d = np.array(d, float); r = np.array([-d[1], d[0]])
    corners = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    ctr = np.array([(x0 + x1) / 2, (y0 + y1) / 2]); half = np.array([(x1 - x0) / 2, (y1 - y0) / 2])
    wide = abs(r[0]) * (x1 - x0) + abs(r[1]) * (y1 - y0)
    uv = [(((np.array(c) - ctr) @ r + wide / 2) / wide, ((np.array(c) - ctr) @ d) / 100.) for c in corners]
    m.add([[x, y, z] for x, y in corners], [[0, 1, 2, 3]], mat_, [uv])


def build3(name):
    import bmesh
    p = PARTS[name]; m = MB(); p["fn"](m); ob = m.build(name, weighted=False)
    bm = bmesh.new(); bm.from_mesh(ob.data); bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=.00005)
    solar = [k for k, s in enumerate(m.slots) if s in (SOLAR, "M_Glass_Mirror")]          # open quads already face the right way
    bmesh.ops.recalc_face_normals(bm, faces=[f for f in bm.faces if f.material_index not in solar]); bm.to_mesh(ob.data); bm.free()
    finish(ob, p["bevel"], p["seg"])
    if m.late: lt = m.late.build(name + "_text", weighted=False); outward(lt); join(ob, lt)
    return ob


def export_all(filters=()):
    reset(); n = 0
    if not filters:
        stale = [a["name"] for a in json.load(open(os.path.join(common.EXPORT, "manifest.json")))["assets"] if a["name"] not in PARTS] if os.path.exists(os.path.join(common.EXPORT, "manifest.json")) else []
        if stale: update_manifest([], remove=stale); print("REMOVED", stale)
    for name, p in PARTS.items():
        if filters and not any(f.lower() in name.lower() for f in filters): continue
        ob = build3(name)
        extra = {"nanite": False}
        if p["sockets"]: extra["sockets"] = p["sockets"]
        if p["pivots"]: extra["pivots"] = p["pivots"]
        if p["footprint"]: extra["footprint"] = p["footprint"]
        export(ob, p["kind"], "see note", p["coll"], p["note"], **extra); n += 1
        for o in list(bpy.context.scene.objects): bpy.data.objects.remove(o)
    print("EXPORTED", n)


def facequad(m, pts, normal, material, uvs=None):
    """One open quad whose front faces `normal` (authored coords). Order is fixed for you."""
    P_ = [np.array(q, float) for q in pts]; n = np.cross(P_[1] - P_[0], P_[2] - P_[0])
    idx = [0, 1, 2, 3] if n @ np.array(normal, float) < 0 else [3, 2, 1, 0]
    uvs = uvs or [(0, 0), (1, 0), (1, 1), (0, 1)]
    m.add([P_[i] for i in idx], [[0, 1, 2, 3]], material, [[uvs[i] for i in idx]])
