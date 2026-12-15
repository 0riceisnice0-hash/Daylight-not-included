"""Shared helpers. Everything is authored in Unreal centimetres (X fwd, Y right, Z up)
and converted to Blender metres (x/100, -y/100, z/100) when the mesh is created."""
import bpy, json, math, os, sys
import numpy as np
from mathutils import Vector, Matrix

ART = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXPORT, TEX, PREV = (os.path.join(ART, d) for d in ("export", "textures", "previews"))
LAYOUT = json.load(open(os.path.join(os.path.dirname(ART), "tools", "layout.json")))
MIRROR = np.array(LAYOUT["mirror_pivot"], float)
OPENING = np.array(LAYOUT["opening_centre"], float)
BED = np.array(LAYOUT["bed_centre"], float)
START = np.array(LAYOUT["player_start"], float)
EYE = START + [0, 0, 165]

MATS = ["M_Rock", "M_Dirt", "M_Metal", "M_MetalPainted", "M_Wood", "M_Glass_Mirror", "M_Leaf",
        "M_Stem", "M_Tomato", "M_Soil", "M_Village", "M_Grass"]
SHELL = ["SM_Cave_" + n for n in ("Opening", "Ceiling_Entrance", "Ceiling_Mid", "Ceiling_Bed", "Wall_Entrance", "Wall_Left", "Wall_Right", "Wall_Back")]
FALLBACK = {"M_Rock": (.2, .24, .33), "M_Dirt": (.24, .16, .11), "M_Metal": (.5, .52, .55), "M_MetalPainted": (.9, .4, .08),
            "M_Wood": (.5, .29, .13), "M_Glass_Mirror": (.9, .95, 1), "M_Leaf": (.12, .4, .08), "M_Stem": (.25, .5, .12),
            "M_Tomato": (.85, .06, .02), "M_Soil": (.1, .055, .035), "M_Village": (.85, .75, .6), "M_Grass": (.25, .5, .1)}


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def mat(name):
    """Preview material wired from the exported textures (green flipped back for Blender)."""
    m = bpy.data.materials.get(name)
    if m and m.get("dni"):
        return m
    if m:
        m.name = name + "_imported"
    m = bpy.data.materials.new(name)
    m["dni"] = True
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*FALLBACK[name], 1)
    b.inputs["Roughness"].default_value = .7
    stem = "T_" + name[2:]

    def img(kind, data):
        p = os.path.join(TEX, f"{stem}_{kind}.png")
        if not os.path.exists(p):
            return None
        n = nt.nodes.new("ShaderNodeTexImage")
        n.image = bpy.data.images.load(p, check_existing=True)
        if data:
            n.image.colorspace_settings.name = "Non-Color"
        return n
    bc, n, orm = img("BC", False), img("N", True), img("ORM", True)
    if bc:
        out = bc.outputs[0]
        if name in ("M_Rock", "M_Dirt"):  # vertex colour R = baked AO
            vc = nt.nodes.new("ShaderNodeVertexColor"); vc.layer_name = "Col"
            sep = nt.nodes.new("ShaderNodeSeparateColor"); nt.links.new(vc.outputs[0], sep.inputs[0])
            mx = nt.nodes.new("ShaderNodeMix"); mx.data_type = "RGBA"; mx.blend_type = "MULTIPLY"; mx.inputs[0].default_value = 1
            nt.links.new(out, mx.inputs[6]); nt.links.new(sep.outputs[0], mx.inputs[7]); out = mx.outputs[2]
        nt.links.new(out, b.inputs["Base Color"])
    if n:
        s = nt.nodes.new("ShaderNodeSeparateColor"); c = nt.nodes.new("ShaderNodeCombineColor")
        i = nt.nodes.new("ShaderNodeMath"); i.operation = "SUBTRACT"; i.inputs[0].default_value = 1
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(n.outputs[0], s.inputs[0]); nt.links.new(s.outputs[1], i.inputs[1])
        nt.links.new(s.outputs[0], c.inputs[0]); nt.links.new(i.outputs[0], c.inputs[1]); nt.links.new(s.outputs[2], c.inputs[2])
        nt.links.new(c.outputs[0], nm.inputs["Color"]); nt.links.new(nm.outputs[0], b.inputs["Normal"])
    if orm:
        s = nt.nodes.new("ShaderNodeSeparateColor"); nt.links.new(orm.outputs[0], s.inputs[0])
        nt.links.new(s.outputs[1], b.inputs["Roughness"]); nt.links.new(s.outputs[2], b.inputs["Metallic"])
    if name == "M_Glass_Mirror":
        b.inputs["Metallic"].default_value = 1; b.inputs["Roughness"].default_value = .03
    return m


class MB:
    """Mesh accumulator in Unreal cm. Faces are given counter-clockwise seen from outside *in Blender space*."""

    def __init__(self):
        self.v, self.f, self.m, self.uv, self.sm = [], [], [], [], []
        self.slots = []
        self.late = None    # unbevelled detail (lettering), joined after the bevel

    def slot(self, name):
        if name not in self.slots:
            self.slots.append(name)
        return self.slots.index(name)

    def add(self, verts, faces, material, uvs=None, smooth=False):
        """verts Nx3 (Unreal cm), faces list of index lists, uvs list of per-corner uv lists."""
        o = len(self.v)
        self.v.extend(np.asarray(verts, float).tolist())
        s = self.slot(material)
        for i, f in enumerate(faces):
            self.f.append([o + k for k in f]); self.m.append(s); self.sm.append(smooth)
            self.uv.append(uvs[i] if uvs is not None else None)
        return self

    def build(self, name, bevel=0, seg=1, angle=35, uvscale=100., weighted=True):
        me = bpy.data.meshes.new(name)
        V = np.array(self.v)
        B = np.column_stack([V[:, 0], -V[:, 1], V[:, 2]]) / 100
        me.from_pydata(B.tolist(), [], self.f)
        for s in self.slots:
            me.materials.append(mat(s))
        me.polygons.foreach_set("material_index", self.m)
        uvl = me.uv_layers.new(name="UVMap")
        for p, u in zip(me.polygons, self.uv):
            if u is None:
                boxuv(me, p, uvl, uvscale)
            else:
                for li, c in zip(p.loop_indices, u):
                    uvl.data[li].uv = c
        me.validate(clean_customdata=False)
        ob = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(ob)
        finish(ob, bevel, seg, angle, weighted)
        return ob


def boxuv(me, p, uvl, scale):
    n = p.normal; a = max(range(3), key=lambda i: abs(n[i]))
    for li in p.loop_indices:
        c = me.vertices[me.loops[li].vertex_index].co * 100 / scale
        uvl.data[li].uv = (c.y, c.z) if a == 0 else (c.x, c.z) if a == 1 else (c.x, c.y)


def join(a, b):
    bpy.ops.object.select_all(action="DESELECT"); a.select_set(True); b.select_set(True)
    bpy.context.view_layer.objects.active = a; bpy.ops.object.join()


def apply_mods(ob):
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg), preserve_all_data_layers=True, depsgraph=dg)
    old = ob.data
    ob.modifiers.clear(); ob.data = me; n = old.name
    bpy.data.meshes.remove(old); me.name = n


def finish(ob, bevel=0, seg=1, angle=35, weighted=True):
    if bevel:
        m = ob.modifiers.new("b", "BEVEL"); m.width = bevel / 100; m.segments = seg
        m.limit_method = "ANGLE"; m.angle_limit = math.radians(angle); m.use_clamp_overlap = True; m.harden_normals = False
        apply_mods(ob)
    ob.data.polygons.foreach_set("use_smooth", [True] * len(ob.data.polygons))
    bpy.context.view_layer.update()
    if weighted:
        ob.data.set_sharp_from_angle(angle=math.radians(50))
        m = ob.modifiers.new("w", "WEIGHTED_NORMAL"); m.keep_sharp = True; m.weight = 60
        apply_mods(ob)


def tris(ob):
    return sum(len(p.vertices) - 2 for p in ob.data.polygons)


def swap(a, b):
    import time
    for _ in range(100):
        try: os.replace(a, b); return
        except PermissionError: time.sleep(.1)                                      # a reader has it open
    raise RuntimeError("could not replace " + b)


def write_json(data, name):
    t = os.path.join(EXPORT, ".tmp"); os.makedirs(t, exist_ok=True); t = os.path.join(t, name + str(os.getpid()))
    with open(t, "w") as f: json.dump(data, f, indent=1)
    swap(t, os.path.join(EXPORT, name))


def update_manifest(entries, remove=()):
    """Locked read-modify-write, so scripts may run side by side."""
    import time
    lock = os.path.join(EXPORT, ".lock")
    for _ in range(300):
        try: os.mkdir(lock); break
        except OSError: time.sleep(.1)
    try:
        p = os.path.join(EXPORT, "manifest.json"); man = json.load(open(p)) if os.path.exists(p) else {"assets": []}
        gone = {e["name"] for e in entries} | set(remove); man["assets"] = sorted([a for a in man["assets"] if a["name"] not in gone] + entries, key=lambda a: a["name"]); write_json(man, "manifest.json")
    finally: os.rmdir(lock)
    for n in remove:
        f = os.path.join(EXPORT, n + ".fbx")
        if os.path.exists(f): os.remove(f)


def export(ob, kind, pivot, collision, note="", **extra):
    """Write FBX. forward=Y/up=Z is Unreal's own convention, so vertex data arrives as (x,-y,z) with or without 'Convert Scene'."""
    os.makedirs(EXPORT, exist_ok=True)
    tm = ob.modifiers.new("t", "TRIANGULATE"); tm.keep_custom_normals = True
    apply_mods(ob)
    for o in bpy.context.scene.objects:
        o.select_set(o is ob)
    bpy.context.view_layer.objects.active = ob
    fn = ob.name + ".fbx"
    tmp = os.path.join(EXPORT, ".tmp"); os.makedirs(tmp, exist_ok=True); tmp = os.path.join(tmp, fn)      # whole files only: write aside, then swap in
    bpy.ops.export_scene.fbx(filepath=tmp, use_selection=True, object_types={"MESH"}, axis_forward="Y", axis_up="Z",
                             bake_space_transform=True, apply_scale_options="FBX_SCALE_NONE", mesh_smooth_type="FACE",
                             use_mesh_modifiers=True, use_tspace=True, colors_type="LINEAR", bake_anim=False, path_mode="STRIP", add_leaf_bones=False)
    c = np.array([v.co for v in ob.data.vertices]) * 100 * [1, -1, 1]
    lo, hi = c.min(0), c.max(0)
    e = dict(name=ob.name, file=fn, kind=kind, pivot=pivot, materials=[m.name for m in ob.data.materials], collision=collision,
             tris=tris(ob), bounds_min=np.round(lo, 1).tolist(), bounds_max=np.round(hi, 1).tolist())
    if note:
        e["note"] = note
    e.update(extra)
    swap(tmp, os.path.join(EXPORT, fn)); update_manifest([e])
    print(f"EXPORT {ob.name}: {e['tris']} tris  {e['bounds_min']} .. {e['bounds_max']}")
    return e


# ---------- primitive pieces (Unreal cm) ----------
def rot(yaw=0, pitch=0, roll=0):
    """Right-handed rotation matrices about Z, Y, X in degrees, in authored coordinates."""
    y, p, r = map(math.radians, (yaw, pitch, roll))
    return np.array(Matrix.Rotation(y, 3, "Z") @ Matrix.Rotation(p, 3, "Y") @ Matrix.Rotation(r, 3, "X"))


BOXF = [[0, 1, 3, 2], [4, 6, 7, 5], [0, 4, 5, 1], [2, 3, 7, 6], [0, 2, 6, 4], [1, 5, 7, 3]]


def box(mb, c, s, material, R=None, uv=None, taper=1.):
    """Centre c, full size s. uv='grain' maps the longest axis to V (wood), ('cell', i) maps to palette cell i."""
    s = np.array(s, float) / 2
    v = np.array([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)], float)
    loc = v * s
    loc[v[:, 2] > 0, :2] *= taper
    V = loc @ (R.T if R is not None else np.eye(3)) + c
    uvs = None
    if uv == "grain":
        L = int(np.argmax(s)); o = RNG.random(2)
        uvs = []
        for f in BOXF:
            q = loc[f]; n = int(np.argmin(np.ptp(q, 0)))
            ax = [a for a in range(3) if a != n]
            if L in ax:
                ax.remove(L); uvs.append([(q[k][ax[0]] / 60 + o[0], q[k][L] / 120 + o[1]) for k in range(4)])
            else:
                uvs.append([(q[k][ax[0]] / 60 + o[0], q[k][ax[1]] / 400 + o[1]) for k in range(4)])
    elif isinstance(uv, tuple):
        uvs = [cell(uv[1], 4) for f in BOXF]
    mb.add(V, [list(f) for f in BOXF], material, uvs)


def cell(i, n, pad=.12):
    """UV corners inside palette cell i of a 4x4 atlas (row 0 at the top)."""
    cx, cy = i % 4, 3 - i // 4
    q = [(0, 0), (1, 0), (1, 1), (0, 1)] if n == 4 else [(.5 + .5 * math.cos(2 * math.pi * k / n), .5 + .5 * math.sin(2 * math.pi * k / n)) for k in range(n)]
    return [((cx + pad + (1 - 2 * pad) * u) / 4, (cy + pad + (1 - 2 * pad) * w) / 4) for u, w in q]


def frame(t):
    t = np.array(t, float); t /= np.linalg.norm(t)
    a = np.array([0, 0, 1.]) if abs(t[2]) < .9 else np.array([1., 0, 0])
    u = np.cross(a, t); u /= np.linalg.norm(u)
    return u, np.cross(t, u), t


def tube(mb, pts, rad, material, n=8, uv=None, caps=True, smooth=True, vscale=60.):
    """Swept tube along pts; rad scalar or per-point. uv ('cell', i) uses the palette."""
    pts = np.array(pts, float); k = len(pts); rad = np.broadcast_to(np.array(rad, float), (k,))
    T = np.gradient(pts, axis=0); V = []; u, w, _ = frame(T[0]); L = 0
    Ls = []
    for i in range(k):
        t = T[i] / (np.linalg.norm(T[i]) + 1e-9)
        u = u - t * (u @ t); u /= np.linalg.norm(u); w = np.cross(t, u)
        a = np.arange(n) * 2 * np.pi / n
        V.append(pts[i] + rad[i] * (np.cos(a)[:, None] * u + np.sin(a)[:, None] * w))
        if i: L += np.linalg.norm(pts[i] - pts[i - 1])
        Ls.append(L)
    V = np.concatenate(V); F, U = [], []
    per = max(1, round(2 * math.pi * rad.max() / vscale))
    for i in range(k - 1):
        for j in range(n):
            j2 = (j + 1) % n
            F.append([i * n + j, (i + 1) * n + j, (i + 1) * n + j2, i * n + j2])
            if isinstance(uv, tuple): U.append(cell(uv[1], 4))
            else:
                a, b = j / n * per, (j + 1) / n * per
                U.append([(a, Ls[i] / vscale), (a, Ls[i + 1] / vscale), (b, Ls[i + 1] / vscale), (b, Ls[i] / vscale)])
    if caps:
        F += [list(range(n)), list(range((k - 1) * n, k * n))[::-1]]
        for q in (0, 1):
            U.append(cell(uv[1], n) if isinstance(uv, tuple) else [(.5 + rad[0] / vscale * math.cos(2 * math.pi * j / n), .5 + rad[0] / vscale * math.sin(2 * math.pi * j / n)) for j in range(n)])
    mb.add(V, F, material, U, smooth)


def cyl(mb, a, b, r, material, n=12, uv=None, r2=None, **k):
    tube(mb, [a, b], [r, r if r2 is None else r2], material, n, uv, **k)


def lathe(mb, prof, material, n=16, c=(0, 0, 0), R=None, uv=None, closed=False):
    """prof list of (radius, z), bottom to top along the outside."""
    V = []; k = len(prof); a = np.arange(n) * 2 * np.pi / n
    for r, z in prof:
        V.append(np.column_stack([r * np.cos(a), r * np.sin(a), np.full(n, z)]))
    V = np.concatenate(V) @ (R.T if R is not None else np.eye(3)) + np.array(c)
    F, U = [], []; rm = max(p[0] for p in prof); per = max(1, round(2 * math.pi * rm / 60)); L = 0
    for i in range(k - 1):
        d = math.dist(prof[i], prof[i + 1])
        for j in range(n):
            j2 = (j + 1) % n
            F.append([i * n + j, (i + 1) * n + j, (i + 1) * n + j2, i * n + j2])
            U.append(cell(uv[1], 4) if isinstance(uv, tuple) else [(j / n * per, L / 60), (j / n * per, (L + d) / 60), ((j + 1) / n * per, (L + d) / 60), ((j + 1) / n * per, L / 60)])
        L += d
    for i, rev in ((0, False), (k - 1, True)):
        if prof[i][0] > .01:
            f = list(range(i * n, i * n + n)); F.append(f[::-1] if rev else f)
            r = prof[i][0] / 60
            U.append(cell(uv[1], n) if isinstance(uv, tuple) else [(r * math.cos(t), r * math.sin(t)) for t in a])
    mb.add(V, F, material, U, True)


RNG = np.random.default_rng(7)


def outward(ob):
    """Make every closed island face outwards."""
    import bmesh
    bm = bmesh.new(); bm.from_mesh(ob.data); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(ob.data); bm.free()
