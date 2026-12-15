"""The notice board by the lift and the papers on it, lettered from Content/Story/story.json. blender -b --python paper.py
-> Art/export/character/SM_F_NoticeBoard, SM_F_Paper_*.fbx and papers/T_Paper_*.png"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from clay import *
from mathutils import Vector
ROOT = os.path.dirname(ART); FONTS = os.path.join(ROOT, "Content", "Fonts"); OUT = os.path.join(EXPORT, "papers"); os.makedirs(OUT, exist_ok=True)
story = json.load(open(os.path.join(ROOT, "Content", "Story", "story.json"), encoding="utf-8")); who = {p["id"]: p for p in story["people"]}
HAND = dict(typed=("Typed", .80), neat=("Neat", 1.0), scrawl=("Scrawl", 1.06), print=("Barlow-Medium", .92))
lin = lambda h: tuple((c / 12.92 if c <= .04045 else ((c + .055) / 1.055) ** 2.4) for c in (int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)))


# ---------------------------------------------------------------- lettering, drawn flat and photographed from above (cm, y down the page)

class Sheet:
    def __init__(s, name, w, h, paper="E9DFC6"):
        for o in list(bpy.data.objects): bpy.data.objects.remove(o)
        s.name, s.w, s.h, s.z = name, w, h, 0; s.box(0, 0, w, h, paper); s.grain(paper)

    def ink(s, colour, alpha=1.0, worn=0.0):
        m = bpy.data.materials.new("ink"); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear(); e = nt.nodes.new("ShaderNodeEmission"); e.inputs[0].default_value = (*lin(colour), 1)
        t = nt.nodes.new("ShaderNodeBsdfTransparent"); x = nt.nodes.new("ShaderNodeMixShader"); o = nt.nodes.new("ShaderNodeOutputMaterial"); x.inputs[0].default_value = alpha
        nt.links.new(t.outputs[0], x.inputs[1]); nt.links.new(e.outputs[0], x.inputs[2]); nt.links.new(x.outputs[0], o.inputs[0])
        if worn:
            n = nt.nodes.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = 1.6; n.inputs["Detail"].default_value = 8; n.inputs["Roughness"].default_value = .8; r = nt.nodes.new("ShaderNodeMapRange"); r.inputs[1].default_value = .5 - .22 * worn; r.inputs[2].default_value = .62; r.inputs[3].default_value = alpha; r.inputs[4].default_value = alpha * (1 - worn)
            c = nt.nodes.new("ShaderNodeTexCoord"); nt.links.new(c.outputs["Object"], n.inputs[0]); nt.links.new(n.outputs[0], r.inputs[0]); nt.links.new(r.outputs[0], x.inputs[0])
        return m

    def add(s, ob, x, y, turn=0):
        s.z += .01; ob.location = (x, -y, s.z); ob.rotation_euler = (0, 0, math.radians(turn)); bpy.context.scene.collection.objects.link(ob) if not ob.users_collection else None; return ob

    def box(s, x, y, w, h, colour, alpha=1., turn=0, worn=0, image=None):
        me = bpy.data.meshes.new("b"); me.from_pydata([(0, 0, 0), (w, 0, 0), (w, -h, 0), (0, -h, 0)], [], [(3, 2, 1, 0)]); uv = me.uv_layers.new(); uv.data.foreach_set("uv", [0, 0, 1, 0, 1, 1, 0, 1])
        m = s.ink(colour, alpha, worn)
        if image: n = m.node_tree.nodes.new("ShaderNodeTexImage"); n.image = bpy.data.images.load(image, check_existing=True); m.node_tree.links.new(n.outputs[0], next(q for q in m.node_tree.nodes if q.type == "EMISSION").inputs[0])
        me.materials.append(m); return s.add(bpy.data.objects.new("b", me), x, y, turn)

    def grain(s, paper):
        """Foxing, a fold each way and a darker rim."""
        s.box(0, 0, s.w, s.h, "B08A4E", .22, worn=.9); s.box(0, 0, s.w, s.h, "7A5A32", .10, worn=1)
        for a in (.5, .333, .667)[:3 if s.h > 40 else 1]: s.box(0, s.h * a, s.w, .12, "8A744C", .35); s.box(0, s.h * a + .12, s.w, .12, "FFF8E4", .5)
        for x, y, w, h in ((0, 0, s.w, .5), (0, s.h - .5, s.w, .5), (0, 0, .5, s.h), (s.w - .5, 0, .5, s.h)): s.box(x, y, w, h, "8C6E42", .28, worn=.6)

    def text(s, words, font, size, x, y, w, colour="2B2A28", align="LEFT", gap=1.0, turn=0, worn=.12):
        """Returns the y below the block."""
        c = bpy.data.curves.new("t", "FONT"); c.body = words; c.font = bpy.data.fonts.load(os.path.join(FONTS, font + ".ttf"), check_existing=True); c.size = size; c.align_x = align; c.align_y = "TOP"; c.space_line = gap
        c.text_boxes[0].width = w; c.materials.append(s.ink(colour, .95, worn)); o = s.add(bpy.data.objects.new("t", c), x, y, turn); bpy.context.view_layer.update()
        return y + max(o.dimensions.y, size * .8) + size * .25

    def save(s, px=1024):
        sc = bpy.context.scene; k = s.w / s.h
        for o in list(sc.objects): o.matrix_world = Matrix.Diagonal((1 / s.w, 1 / s.h, 1, 1)) @ o.matrix_basis      # squashed into a square texture
        cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.type = "ORTHO"; cam.data.ortho_scale = 1; cam.location = (.5, -.5, 10)
        sc.render.engine = "CYCLES"; sc.cycles.samples = 24; sc.cycles.transparent_max_bounces = 40; sc.render.resolution_x = sc.render.resolution_y = px; sc.view_settings.view_transform = "Standard"; sc.render.image_settings.color_mode = "RGB"
        sc.render.filepath = os.path.join(OUT, f"T_{s.name}.png"); bpy.ops.render.render(write_still=True)


from mathutils import Matrix  # noqa: E402


def paras(t): return t if isinstance(t, list) else [t]


def listing():
    n = next(n for n in story["notes"] if n["id"] == "listing"); s = Sheet("Paper_Listing", 46, 60, "EBE1C9")
    s.box(0, 0, 46, 6.6, "1F3B3A", .95, worn=.35); s.text("TAPSELL & TAPSELL", "Stencil", 3.9, 0, 1.6, 46, "EBE1C9", "CENTER")
    y = s.text("GARDEN PLOT, LOWER GROUND", "Barlow-Bold", 3.5, 3, 8, 40, "8A2A1E")
    s.box(2.6, y - .1, 40.8, 22.4, "F6F0DF"); photo = s.box(3.2, y + .5, 39.6, 21.2, "FFFFFF", image=os.path.join(HERE, "ref", "listing_photo.png"))
    photo.data.uv_layers[0].data.foreach_set("uv", [0, .36, 1, .36, 1, .9, 0, .9]); s.photo = photo
    y += 23.6
    for p in paras(n["text"]): y = s.text(p, "Barlow-Medium", 2.4, 3.2, y, 39.6, gap=.95) + .5
    stamp = "SOLD"; a = -14; s.text(stamp, "Stencil", 12, 4, 29, 38, "A82A1C", "CENTER", turn=12, worn=.75)
    s.save(); return s


def order(o, number):
    p = who[o["from"]]; font, k = HAND[p["hand"]]; s = Sheet("Paper_Order_" + o["id"], 38, 46, "F0E7D0")
    s.box(2, 2, 34, 4.6, p["ink"], .92, worn=.35); s.text(f"VILLAGE ORDER  No. {number}", "Stencil", 2.7, 3, 3, 32, "F0E7D0")
    y = s.text(o["title"], font if font != "Typed" else "Typed-Bold", 4.6 * k, 3, 9, 32, p["ink"], gap=.9) + 1
    s.box(3, y, 32, .16, p["ink"], .6); y += 1.6
    for t in paras(o["text"]): y = s.text(t, font, 3.3 * k, 3, y, 32, p["ink"]) + .6
    s.text(p["name"], font, 3.2 * k, 3, max(y + .5, 40), 32, p["ink"], "RIGHT"); s.save(); return s


def plain(name, w, h, head, words):
    s = Sheet(name, w, h, "F0E7D0")
    if head: s.box(2, 2, w - 4, 4.6, "2B2A28", .92, worn=.35); s.text(head, "Stencil", 2.7, 3, 3, w - 6, "F0E7D0"); [s.box(3, 12 + 4 * i, w - 6, .12, "8A7A5C", .7) for i in range(int((h - 16) / 4))]
    if words: s.text(words, "Neat", 2.6, 1, h * .30, w - 2, "23364F", "CENTER", gap=.9)
    s.save(512); return s


def sign():
    s = Sheet("Paper_Sign", 92, 15, "1F3B3A"); s.box(0, 0, 92, 15, "17403E"); s.box(1.2, 1.2, 89.6, 12.6, "EFE5CB"); s.box(1.8, 1.8, 88.4, 11.4, "17403E"); s.text("NOTICES & ORDERS", "Stencil", 8.6, 0, 4.1, 92, "EFE5CB", "CENTER", worn=.1); s.save(); return s


# ---------------------------------------------------------------- the sheets themselves

def leaf(name, w, h, curl=1.2, pin=True, thick=.12, n=12):
    """A curled sheet facing +X, hung from a pin at its top; origin at its centre. Slot 0 is the lettering."""
    for o in list(bpy.data.objects): bpy.data.objects.remove(o)
    r = np.random.default_rng(len(name)); a, b = r.uniform(.6, 1.2, 2); V, F, UV, M = [], [], [], []
    u, v = np.meshgrid(np.linspace(0, 1, n + 1), np.linspace(0, 1, n + 1)); lift = .25 + curl * (v ** 3 * (.55 + a * (u - .4) ** 2 * 2.4) + b * .35 * (np.abs(u - .5) * 2) ** 3 * (1 - v))
    for side, d in ((0, thick), (1, 0)):
        for j in range(n + 1):
            for i in range(n + 1): V.append((lift[j, i] + d, w * (.5 - u[j, i]), h * (.5 - v[j, i])))
        o = side * (n + 1) ** 2
        for j in range(n):
            for i in range(n):
                q = [o + j * (n + 1) + i, o + j * (n + 1) + i + 1, o + (j + 1) * (n + 1) + i + 1, o + (j + 1) * (n + 1) + i]; F.append(q if side == 0 else q[::-1]); UV += [(k % ((n + 1) ** 2) % (n + 1) / n, 1 - k % ((n + 1) ** 2) // (n + 1) / n) for k in F[-1]]; M.append(0)
    e = (n + 1) ** 2; rim = [i for i in range(n + 1)] + [j * (n + 1) + n for j in range(1, n + 1)] + [n * (n + 1) + i for i in range(n - 1, -1, -1)] + [j * (n + 1) for j in range(n - 1, 0, -1)]
    for k in range(len(rim)): p, q = rim[k], rim[(k + 1) % len(rim)]; F.append([p, p + e, q + e, q]); UV += [(.02, .02)] * 4; M.append(0)
    me = bpy.data.meshes.new("SM_F_" + name); V = np.array(V); B = V * [1, -1, 1] / 100
    # wound for Unreal's handedness above; Blender's copy is mirrored, so the front must end up facing +X there
    f = F[0]; N = np.cross(B[f[1]] - B[f[0]], B[f[2]] - B[f[0]]); flip = N[0] < 0
    if flip: F = [q[::-1] for q in F]; UV = [c for k in range(0, len(UV), 4) for c in UV[k:k + 4][::-1]]
    me.from_pydata(B.tolist(), [], F); me.uv_layers.new(name="UVMap").data.foreach_set("uv", np.array(UV).ravel()); me.materials.append(bpy.data.materials.get("M_" + name) or bpy.data.materials.new("M_" + name)); me.polygons.foreach_set("use_smooth", [True] * len(F))
    ob = bpy.data.objects.new(me.name, me); bpy.context.scene.collection.objects.link(ob)
    if pin:
        t = Part("Pin", (-.5, -2, h / 2 - 5), (3.5, 2, h / 2)); z = h / 2 - 2.2
        t.clay("M_Clay_Pin", lambda g: smin(ell(g, (1.9, 0, z), (.9, 1.25, 1.25)), capsule(g, (.2, 0, z), (1.6, 0, z), .55, .6), .5), h=.3, wobble=.05); q = t.build(); ob["n"] = 1
        bpy.ops.object.select_all(action="DESELECT"); q.select_set(True); ob.select_set(True); bpy.context.view_layer.objects.active = ob; bpy.ops.object.join()
    col = ob.data.color_attributes.get("Col")
    if col is None: col = ob.data.color_attributes.new("Col", "BYTE_COLOR", "CORNER"); col.data.foreach_set("color", np.tile([1, 0, 0, 1.], len(ob.data.loops)))
    ob.name = ob.data.name = "SM_F_" + name; export(ob)


def board():
    for o in list(bpy.data.objects): bpy.data.objects.remove(o)
    p = Part("NoticeBoard", (-14, -70, -1), (12, 70, 208), dirt=lambda V: .12 + np.clip((26 - V[:, 2]) / 26, 0, 1) * .8 + .25 * np.clip((V[:, 2] - 168) / 12, 0, 1) * (V[:, 2] < 182), keep=.5)
    plank = lambda g, c, s, e=1.1: rbox(g, c, s, e)
    p.clay("M_Clay_Plank", lambda g: union(*[plank(g, (-.5, 0, 89 + 17.6 * i), (5, 122 - 1.5 * (i % 2), 16.6)) for i in range(5)]), h=.9, wobble=.35, period=9)
    p.clay("M_Clay_Post", lambda g: union(*[rbox(View(g, (-3, s * 61, 0), z=(0, .012 * s, 1)), (0, 0, 98), (9, 9, 198), 1.6) for s in (1, -1)], rbox(g, (-1, 0, 79), (9, 128, 5.5), 1.4), rbox(g, (2.5, 0, 173), (7, 130, 5.5), 1.4)), h=1.0, wobble=.4, period=10)
    roof = lambda g: union(*[rbox(View(g, (0, s * 34, 199), x=(1, 0, 0), z=(0, .20 * s, 1)), (0, 0, 0), (26, 74, 2.6), 1.0) for s in (1, -1)])
    p.clay("M_Clay_Tin", roof, h=1.0, lo=(-14, -74, 180), hi=(14, 74, 210), wobble=.3, period=8)
    p.clay("M_Clay_Leather", lambda g: union(*[rbox(g, (-3, s * 61, 5), (13, 14, 12), 2) for s in (1, -1)]), h=.8, wobble=.3)
    p.clay("M_Clay_Enamel", lambda g: rbox(g, (4.6, 0, 184), (2.6, 95, 17.5), 1.2), h=.8, wobble=.1)
    p.clay("M_Clay_Brass", lambda g: union(*[ell(g, (6.3, y, z), (1.1, 1.3, 1.3)) for y in (-44.6, 44.6) for z in (178, 190)] + [ell(g, (6.2, y, 173), (.9, 1.3, 1.3)) for y in (-61, 61)]), h=.5, lo=(3, -64, 170), hi=(8, 64, 193), wobble=0)
    ob = p.build()
    # lettered face on the enamel
    me = bpy.data.meshes.new("s"); me.from_pydata([(.0606, 0.43, 1.772), (.0606, -0.43, 1.772), (.0606, -0.43, 1.908), (.0606, .43, 1.908)], [], [(0, 1, 2, 3)])
    # seen from +X, Unreal's +Y (Blender's -Y) is on the left
    uv = me.uv_layers.new(name="UVMap"); uv.data.foreach_set("uv", [1, 0, 0, 0, 0, 1, 1, 1]); me.materials.append(bpy.data.materials.new("M_Paper_Sign")); c = me.color_attributes.new("Col", "BYTE_COLOR", "CORNER"); c.data.foreach_set("color", [1, 0, 0, 1] * 4)
    f = me.polygons[0]; s = bpy.data.objects.new("s", me); bpy.context.scene.collection.objects.link(s)
    if f.normal.x < 0: me.flip_normals()
    bpy.ops.object.select_all(action="DESELECT"); s.select_set(True); ob.select_set(True); bpy.context.view_layer.objects.active = ob; bpy.ops.object.join(); export(ob)


bpy.ops.wm.read_factory_settings(use_empty=True)
sign(); made = [listing()] + [order(o, i + 1) for i, o in enumerate(story["orders"])] + [plain("Paper_Order", 38, 46, "VILLAGE ORDER", ""), plain("Paper_Slip", 13, 16, "", "For the\nfarmer")]
for s in [(m.name, m.w, m.h) for m in made]: leaf(*s, curl=2.4 if s[0] == "Paper_Slip" else 1.6)
board(); write_manifest()
