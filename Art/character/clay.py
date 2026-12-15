"""Clay sculpting kit: every part is a stack of soft distance fields, one per colour of clay, turned into one mesh.

Authored in Unreal cm (X forward, Y right, Z up) with the part's joint at the origin. Run inside Blender.
"""
import bpy, json, math, os, sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.dirname(HERE)
EXPORT = os.path.join(ART, "export", "character")
sys.path.insert(0, HERE)
from sdf import Grid, smin, smax, ell, capsule, rbox, noise, nets  # noqa: E402

PARTS = []      # manifest entries


class View:
    """The same grid seen from a moved and turned frame, so primitives can be placed at any angle."""

    def __init__(s, g, at=(0, 0, 0), x=(1, 0, 0), z=(0, 0, 1)):
        x = np.array(x, float); x /= np.linalg.norm(x)
        z = np.array(z, float); z -= x * (z @ x); z /= np.linalg.norm(z)
        y = np.cross(z, x)
        X, Y, Z = g.X - at[0], g.Y - at[1], g.Z - at[2]
        s.X, s.Y, s.Z = (X * a[0] + Y * a[1] + Z * a[2] for a in (x, y, z))


def union(*fs, k=0.0):
    out = fs[0]
    for f in fs[1:]:
        out = smin(out, f, k) if k else np.minimum(out, f)
    return out


def cut(a, b, k=0.0):
    return smax(a, -b, k) if k else np.maximum(a, -b)


def both(a, b, k=0.0):
    return smax(a, b, k) if k else np.maximum(a, b)


def torus(g, R, r, flat=1.0):
    """Ring round Z."""
    q = np.sqrt(g.X ** 2 + g.Y ** 2) - R
    return np.sqrt(q ** 2 + (g.Z / flat) ** 2) - r


def cylinder(g, r, z0, z1, e=1.0):
    d = np.sqrt(g.X ** 2 + g.Y ** 2) - (r - e)
    h = np.maximum(z0 + e - g.Z, g.Z - (z1 - e))
    return np.sqrt(np.maximum(d, 0) ** 2 + np.maximum(h, 0) ** 2) + np.minimum(np.maximum(d, h), 0) - e


def chain(g, pts, radii, k=0.6):
    """Sausage through points."""
    out = None
    for a, b, ra, rb in zip(pts[:-1], pts[1:], radii[:-1], radii[1:]):
        c = capsule(g, a, b, ra, rb)
        out = c if out is None else smin(out, c, k)
    return out


def seg2(u, v, a, b):
    """Distance in a plane from (u, v) to segment a-b."""
    d = np.array(b, float) - a; L = d @ d
    t = np.clip(((u - a[0]) * d[0] + (v - a[1]) * d[1]) / L, 0, 1)
    return np.sqrt((u - a[0] - t * d[0]) ** 2 + (v - a[1] - t * d[1]) ** 2)


def lumps(g, amount, period=5.0, seed=1):
    """Thumb marks."""
    return noise(g, period, np.random.default_rng(seed)) * amount


class Part:
    def __init__(s, name, lo, hi, dirt=None, note="", keep=.42):
        s.keep = keep
        s.name, s.lo, s.hi, s.dirt, s.note = name, np.array(lo, float), np.array(hi, float), dirt, note
        s.layers = []
        s.tone = None   # B channel: warm flush on skin; raised, worn edges elsewhere
        s.solids = []

    def clay(s, slot, fn, h=0.6, lo=None, hi=None, wobble=0.22, period=4.5):
        """fn(g) -> field. Wobble is the hand-made unevenness in cm."""
        lo = s.lo if lo is None else np.array(lo, float); hi = s.hi if hi is None else np.array(hi, float)
        g = Grid(lo - 2 * h, hi + 2 * h, h)
        F = np.broadcast_to(fn(g), tuple(g.n)).astype(np.float32).copy()
        if wobble:
            F += lumps(g, wobble, period, seed=len(s.layers) * 7 + len(s.name))
        for ax in range(3):     # closed at the edge of the grid
            sl = [slice(None)] * 3
            for e in (0, -1):
                sl[ax] = e; F[tuple(sl)] = np.maximum(F[tuple(sl)], h * .5)
        V, Q = nets(F, g)
        if not len(V):
            print("EMPTY", s.name, slot); return s
        s.layers.append((slot, V, Q)); s.solids.append(fn)
        return s

    def surface(s, start, direction, only=None):
        """First point of the stacked clay hit from start along direction."""
        p = np.array(start, float); d = np.array(direction, float); d /= np.linalg.norm(d)
        for _ in range(60):
            q = Grid(p, p + 1e-3, 1.0); q.X, q.Y, q.Z = (np.full((1, 1, 1), v) for v in p)
            f = min(float(np.ravel(fn(q))[0]) for fn in (only or s.solids))
            if f < 0.02: break
            p = p + d * max(f * .8, .02)
        return p

    def stitches(s, pts, direction, slot="M_Clay_Stitch", gap=1.5, length=.95, r=.2, only=None):
        """Running stitch along a polyline, pressed on to whatever lies in that direction."""
        pts = [np.array(p, float) for p in pts]; run = []
        for a, b in zip(pts[:-1], pts[1:]):
            n = max(1, int(np.linalg.norm(b - a) / gap))
            run += [(a + (b - a) * (i + .5 - length / gap / 2) / n, a + (b - a) * (i + .5 + length / gap / 2) / n) for i in range(n)]
        V, Q = [], []
        for a, b in run:
            a, b = (s.surface(p, direction, only) for p in (a, b))
            pebble(V, Q, a, b, r)
        if V:
            s.layers.append((slot, np.concatenate(V), np.concatenate(Q)))
        return s

    def build(s):
        os.makedirs(EXPORT, exist_ok=True)
        slots = []; V, Q, M, n = [], [], [], 0
        for slot, v, q in s.layers:
            if slot not in slots: slots.append(slot)
            V.append(v); Q.append(q + n); M += [slots.index(slot)] * len(q); n += len(v)
        V = np.concatenate(V); Q = np.concatenate(Q)[:, ::-1]     # mirrored into Blender's space below, so wind the other way
        me = bpy.data.meshes.new("SM_F_" + s.name)
        B = V * [1, -1, 1] / 100
        me.from_pydata(B.tolist(), [], Q.tolist())
        for slot in slots: me.materials.append(bpy.data.materials.get(slot) or bpy.data.materials.new(slot))
        me.polygons.foreach_set("material_index", M)
        me.polygons.foreach_set("use_smooth", [True] * len(Q))
        me.update()
        ob = bpy.data.objects.new(me.name, me); bpy.context.scene.collection.objects.link(ob)
        if s.keep < 1:      # the grid spends triangles evenly; let flat stretches give theirs up
            m = ob.modifiers.new("d", "DECIMATE"); m.ratio = s.keep; m.use_collapse_triangulate = True
            new = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get())); ob.modifiers.clear(); name = me.name
            ob.data = new; bpy.data.meshes.remove(me); me = new; me.name = name
            me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
        V = np.zeros(len(me.vertices) * 3); me.vertices.foreach_get("co", V); V = V.reshape(-1, 3) * [100, -100, 100]
        loops = np.zeros(len(me.loops), int); me.loops.foreach_get("vertex_index", loops)
        sizes = np.zeros(len(me.polygons), int); me.polygons.foreach_get("loop_total", sizes)
        N = np.zeros(len(V) * 3); me.vertices.foreach_get("normal", N); N = N.reshape(-1, 3) * [1, -1, 1]
        # vertex colour: R occlusion, G dirt, B raised edges
        step = max(.8, float((s.hi - s.lo).max()) / 70)
        lo, hi = V.min(0) - 6, V.max(0) + 6; g = Grid(lo, hi, step)
        U = np.full(tuple(g.n), 99., np.float32)
        for fn in s.solids: U = np.minimum(U, np.broadcast_to(fn(g), tuple(g.n)))
        ao = sum(np.clip(g.sample(U, V + N * d) / d, 0, 1) for d in (1.0, 2.0, 4.0)) / 3
        ao = np.clip(.25 + .85 * ao, 0, 1)
        edge = np.clip((g.sample(U, V - N * 1.6) + 1.6) / 1.1, 0, 1)
        if s.tone: edge = s.tone(V)
        dirt = np.clip(s.dirt(V), 0, 1) if s.dirt else np.zeros(len(V))
        col = me.color_attributes.new("Col", "BYTE_COLOR", "CORNER")
        C = np.column_stack([ao, np.broadcast_to(dirt, len(V)), edge, np.ones(len(V))])[loops]
        me.color_attributes.active_color = col
        col.data.foreach_set("color", C.ravel())
        # box-mapped UVs: 1 tile = 10 cm
        uv = me.uv_layers.new(name="UVMap")
        fn_ = np.zeros(len(sizes) * 3); me.polygons.foreach_get("normal", fn_); fn_ = np.abs(fn_.reshape(-1, 3))
        ax = np.repeat(fn_.argmax(1), sizes); P = V[loops] / 10
        uv.data.foreach_set("uv", np.where((ax == 0)[:, None], P[:, [1, 2]], np.where((ax == 1)[:, None], P[:, [0, 2]], P[:, [0, 1]])).ravel())
        me.validate(clean_customdata=False)
        ob["note"] = s.note
        return ob


def pebble(V, Q, a, b, r, rings=5, sides=8):
    """A tiny closed sausage, cheap enough for hundreds of stitches."""
    t = b - a; L = np.linalg.norm(t)
    if L < 1e-6: return
    t /= L; u = np.cross(t, [0, 0, 1.]) if abs(t[2]) < .9 else np.cross(t, [1., 0, 0]); u /= np.linalg.norm(u); w = np.cross(t, u)
    base = sum(len(v) for v in V); ph = np.linspace(-np.pi / 2, np.pi / 2, rings); th = np.arange(sides) * 2 * np.pi / sides
    v = [(a if p < 0 else b) + t * r * np.sin(p) * .9 + r * max(np.cos(p), .12) * (np.cos(q) * u + np.sin(q) * w) for p in ph for q in th]
    if rings % 2:   # the middle ring sits at the middle
        m = rings // 2
        for j in range(sides): v[m * sides + j] = (a + b) / 2 + r * (np.cos(th[j]) * u + np.sin(th[j]) * w)
    q = [[base + i * sides + j, base + i * sides + (j + 1) % sides, base + (i + 1) * sides + (j + 1) % sides, base + (i + 1) * sides + j] for i in range(rings - 1) for j in range(sides)]
    v = np.array(v); q = np.array(q); c = v.mean(0); A, B, C = (v[q[:, k] - base] - c for k in (0, 1, 2))
    if np.einsum("ij,ij->i", A, np.cross(B - A, C - A)).sum() < 0: q = q[:, ::-1]
    V.append(v); Q.append(q)


def swap(a, b):
    import time
    for _ in range(100):
        try: os.replace(a, b); return
        except PermissionError: time.sleep(.1)
    raise RuntimeError("could not replace " + b)


def export(ob, kind="character", note=""):
    """FBX the way the contract asks; whole files only."""
    me = ob.data
    for o in bpy.context.scene.objects: o.select_set(o is ob)
    bpy.context.view_layer.objects.active = ob
    os.makedirs(os.path.join(EXPORT, ".tmp"), exist_ok=True)
    tmp = os.path.join(EXPORT, ".tmp", ob.name + ".fbx")
    bpy.ops.export_scene.fbx(filepath=tmp, use_selection=True, object_types={"MESH"}, axis_forward="Y", axis_up="Z", bake_space_transform=True,
                             apply_scale_options="FBX_SCALE_NONE", mesh_smooth_type="FACE", use_mesh_modifiers=True, use_tspace=False, colors_type="LINEAR",
                             use_triangles=True, bake_anim=False, path_mode="STRIP", add_leaf_bones=False)
    swap(tmp, os.path.join(EXPORT, ob.name + ".fbx"))
    c = np.zeros(len(me.vertices) * 3); me.vertices.foreach_get("co", c); c = c.reshape(-1, 3) * [100, -100, 100]
    PARTS.append(dict(name=ob.name, file=ob.name + ".fbx", kind=kind, pivot="joint", materials=[m.name for m in me.materials], collision="none",
                      tris=sum(len(p.vertices) - 2 for p in me.polygons), bounds_min=np.round(c.min(0), 1).tolist(), bounds_max=np.round(c.max(0), 1).tolist(), note=note))
    print(f"EXPORT {ob.name}: {PARTS[-1]['tris']} tris {PARTS[-1]['bounds_min']} .. {PARTS[-1]['bounds_max']}")


def write_manifest():
    path = os.path.join(EXPORT, "manifest.json")
    old = json.load(open(path))["assets"] if os.path.exists(path) else []
    new = {p["name"] for p in PARTS}
    with open(path + ".tmp", "w") as f:
        json.dump({"assets": sorted([a for a in old if a["name"] not in new] + PARTS, key=lambda a: a["name"])}, f, indent=1)
    swap(path + ".tmp", path)
