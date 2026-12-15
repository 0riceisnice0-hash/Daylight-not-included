"""Pictures. blender -b -P f3_preview.py -- sheet [group]   |  -- icons [item ...]   |  -- view Item [az] [el]
sheet: Screenshots/_agents/FACTORYART/contact sheet - <group>.png     icons: Art/export/factory3/icons/T_Icon_<Item>.png (256 px, transparent)"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
import f3lib
from f3lib import *
import f3_belts
for mod in ("f3_machines", "f3_optics", "f3_structures", "f3_decor", "f3_wave2", "f3_wave3", "f3_wave4", "f3_wave5", "f3_wave6", "f3_wave7", "f3_wave8", "f3_wave9", "f3_rocks"):
    try: __import__(mod)
    except ModuleNotFoundError as e:
        if e.name != mod: raise
from f3_items import ITEMS, GROUPS
SHOTS = os.path.join(os.path.dirname(ART), "Screenshots", "_agents", "FACTORYART")
ICONS = os.path.join(ART, "export", "factory3", "icons")
S3 = np.diag([1., -1., 1.])


class Scene:
    def __init__(self):
        reset(); self.S = bpy.context.scene; self.cache = {}; self.objs = []
        self.S.render.engine = "CYCLES"; self.S.cycles.samples = 40; self.S.cycles.use_denoising = True; self.S.view_settings.view_transform = "AgX"
        self.S.cycles.device = "CPU"
        rub = mat(RUB).node_tree; tx = rub.nodes.new("ShaderNodeTexImage")
        tx.image = bpy.data.images.load(os.path.join(ART, "factory", "textures", "T_Fac_Rubber_BC.png")); rub.links.new(tx.outputs[0], rub.nodes["Principled BSDF"].inputs["Base Color"])
        for n, e, c in ((STRIP, 1.2, (1, .45, .08)), (LAMP, 4, (.2, 1, .45))):
            b = mat(n).node_tree.nodes["Principled BSDF"]; b.inputs["Emission Color"].default_value = (*c, 1); b.inputs["Emission Strength"].default_value = e
        for n, a, tr, rough in ((GLASS, .35, .9, .03), (HALF, .5, .6, .05), (FROST, .9, .5, .45)):
            b = mat(n).node_tree.nodes["Principled BSDF"]
            b.inputs["Alpha"].default_value = a; b.inputs["Roughness"].default_value = rough
            if n == FROST: b.inputs["Emission Color"].default_value = (1, .85, .55, 1); b.inputs["Emission Strength"].default_value = .8
            bpy.data.materials[n].blend_method = "BLEND" if hasattr(bpy.data.materials[n], "blend_method") else None
        for n in ("M_Fac_Soil",):
            pass

    def put(self, name, at=(0, 0, 0), yaw=0, mirror=False, scale=(1, 1, 1), R=None):
        if name not in PARTS: return None
        if name not in self.cache:
            o = build3(name); self.cache[name] = o.data; self.S.collection.objects.unlink(o)
        o = bpy.data.objects.new(name, self.cache[name]); self.S.collection.objects.link(o)
        A = (rot(yaw) if R is None else np.array(R)) @ np.diag(scale) @ (np.diag([1, -1, 1]) if mirror else np.eye(3))
        Mb = S3 @ A @ S3
        M4 = Matrix.Identity(4)
        for i in range(3):
            for j in range(3): M4[i][j] = Mb[i][j]
        M4.translation = Vector((at[0], -at[1], at[2])) / 100
        o.matrix_world = M4; self.objs.append(o); return o

    def lights(self, key_scale=1.):
        self.S.world = bpy.data.worlds.new("w"); self.S.world.use_nodes = True
        bg = self.S.world.node_tree.nodes["Background"]; bg.inputs[0].default_value = (.55, .5, .46, 1); bg.inputs[1].default_value = .9
        for at, e, s, c in (((4, 5, 7), 700, 2.2, (1, .84, .62)), ((-6, -4, 5), 250, 4, (.6, .75, 1)), ((5, -5, 3), 160, 3, (1, .92, .8))):
            l = bpy.data.lights.new("l", "AREA"); l.energy = e * key_scale; l.size = s; l.color = c
            o = bpy.data.objects.new("l", l); self.S.collection.objects.link(o); o.location = at
            o.rotation_euler = (Vector((0, 0, .4)) - Vector(at)).to_track_quat("-Z", "Y").to_euler()

    def camera(self, centre, radius, az=-35, el=30, ortho=True, aspect=1.):
        c = Vector((centre[0], -centre[1], centre[2])) / 100
        d = Vector((math.cos(math.radians(el)) * math.cos(math.radians(az)), -math.cos(math.radians(el)) * math.sin(math.radians(az)), math.sin(math.radians(el))))
        cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); self.S.collection.objects.link(cam); self.S.camera = cam
        cam.location = c + d * 30; cam.rotation_euler = (c - cam.location).to_track_quat("-Z", "Y").to_euler()
        cam.data.type = "ORTHO"; cam.data.ortho_scale = radius * 2 / 100 * 1.12; cam.data.clip_end = 100
        return cam

    def points(self):
        pts = []
        for o in self.objs:
            for v in o.bound_box: q = o.matrix_world @ Vector(v); pts.append((q.x * 100, -q.y * 100, q.z * 100))
        return np.array(pts)

    def bounds(self):
        a = self.points(); return (a.min(0) + a.max(0)) / 2, np.linalg.norm(a.max(0) - a.min(0)) / 2

    def fit(self, cam, aspect=1., pad=1.1, pts=None):
        """Centre the orthographic camera on the screen-space extent of the objects."""
        bpy.context.view_layer.update(); P_ = self.points() if pts is None else pts
        B = np.array([[p[0], -p[1], p[2]] for p in P_]) / 100
        M = np.array(cam.matrix_world.to_3x3()); right, up, fwd = M[:, 0], M[:, 1], M[:, 2]
        xs, ys = B @ right, B @ up; cx, cy = (xs.min() + xs.max()) / 2, (ys.min() + ys.max()) / 2
        w, h = xs.max() - xs.min(), ys.max() - ys.min()
        cam.location = Vector(right * cx + up * cy + fwd * 30)
        cam.data.ortho_scale = max(w, h * aspect) * pad

    def render(self, path, w, h, transparent):
        self.S.render.resolution_x, self.S.render.resolution_y = w, h; self.S.render.film_transparent = transparent
        self.S.render.filepath = path; self.S.render.image_settings.file_format = "PNG"; self.S.render.image_settings.color_mode = "RGBA"
        os.makedirs(os.path.dirname(path), exist_ok=True); bpy.ops.render.render(write_still=True)


def assemble(sc, item, at=(0, 0, 0)):
    for entry in ITEMS[item]["parts"]:
        n, p = entry[0], entry[1]; kw = dict(entry[2]) if len(entry) > 2 else {}
        R = kw.pop("R", None)
        sc.put(n, (p[0] + at[0], p[1] + at[1], p[2] + at[2]), R=R, **kw)


def icons(which):
    for item in (which or ITEMS):
        sc = Scene(); sc.lights(); assemble(sc, item)
        if not sc.objs: continue
        c, r = sc.bounds(); I = ITEMS[item]; cam = sc.camera(c, r, I.get("az", -35), I.get("el", 28)); sc.fit(cam, 1., 1.08 / I.get("zoom", 1))
        sc.S.cycles.samples = 64; out = os.path.join(ICONS, f"T_Icon_{item}.png")
        sc.render(out, 512, 512, True)
        im = bpy.data.images.load(out); im.scale(256, 256); im.filepath_raw = out; im.file_format = "PNG"; im.save(); print("ICON", item)


def sheet(group):
    names = GROUPS[group]; sc = Scene(); sc.lights(1.3)
    cols = min(len(names), 4); rows = (len(names) + cols - 1) // cols; gap = 330
    bpy.ops.mesh.primitive_plane_add(size=1); fl = bpy.context.object; fl.scale = (60, 60, 1); fl.location = (0, 0, -.002)
    fm = bpy.data.materials.new("floor"); fm.use_nodes = True; fm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (.46, .34, .24, 1); fm.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = .9
    fl.data.materials.append(fm)
    lab = bpy.data.materials.new("lab"); lab.use_nodes = True; lab.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (1, .93, .75, 1)
    for k, n in enumerate(names):
        cx, cy = (k // cols) * gap, (k % cols) * gap                       # columns run along Y (screen right), rows towards -X (away)
        assemble(sc, n, (-cx, cy, 0))
        cu = bpy.data.curves.new("t", "FONT"); cu.body = n; cu.size = .2; cu.align_x = "CENTER"; cu.materials.append(lab)
        t = bpy.data.objects.new("t", cu); sc.S.collection.objects.link(t); t.location = ((-cx + 150) / 100, -cy / 100, .01); t.rotation_euler = (0, 0, math.radians(90))
    c, r = sc.bounds(); cam = sc.camera(c, r, -20, 38); sc.S.cycles.samples = 48
    sc.fit(cam, 1600 / 1100, 1.06, sc.points()); sc.render(os.path.join(SHOTS, f"contact sheet - {group}.png"), 1600, 1100, False)


CROPS = os.path.join(ART, "export", "crops"); TOOLS = os.path.join(ART, "export", "tools"); PROPS = os.path.join(ART, "export")
TINT = {"Tomato": (.8, .05, .02), "Carrot": (.95, .35, .05), "Strawberry": (.85, .05, .12), "Chili": (.75, .04, .02), "Pumpkin": (.95, .42, .06), "Glowcap": (.55, .85, 1.0)}
common.FALLBACK.setdefault("M_Crop", (.8, .2, .1))


def bring(sc, path, at=(0, 0, 0), scale=1., tint=None, yaw=0):
    """Import one FBX (cm) into the scene, authored-space location `at`."""
    before = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=path)
    new = [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
    for o in new:
        o.parent = None
        for i, s in enumerate(o.material_slots):
            n = s.material.name if s.material else "M_Crop"; base = n.split(".")[0]
            try: m = mat(base) if base in common.FALLBACK else mat("M_Crop")
            except Exception: m = mat("M_Crop")
            if tint and base == "M_Crop":
                m = m.copy(); m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*tint, 1)
            o.material_slots[i].material = m
        o.rotation_euler = (0, 0, 0); o.scale = (1, 1, 1)
    bpy.context.view_layer.update()
    big = max(max(o.dimensions) for o in new)
    k = (.01 if big > 5 else 1.) * scale                                       # FBX in cm may arrive as metres*100
    for o in new:
        o.scale = (k, k, k); o.rotation_euler = (0, 0, -math.radians(yaw)); o.location = (at[0] / 100, -at[1] / 100, at[2] / 100)
        sc.objs.append(o)
    bpy.context.view_layer.update(); return new


def extra_icons(which):
    def rest(path, name, items):
        sc = Scene(); sc.lights()
        for fn, at, kw in items: bring(sc, fn, at, **kw)
        c, r = sc.bounds(); cam = sc.camera(c, r, -35, 28); sc.fit(cam, 1., 1.15); sc.S.cycles.samples = 64
        out = os.path.join(ICONS, f"T_Icon_{name}.png"); sc.render(out, 512, 512, True)
        im = bpy.data.images.load(out); im.scale(256, 256); im.filepath_raw = out; im.file_format = "PNG"; im.save(); print("ICON", name)
    jobs = {}
    for crop in TINT:
        fruit = os.path.join(CROPS, "SM_Tomato_Belt.fbx" if crop == "Tomato" else f"SM_{crop}_Fruit.fbx")
        jobs[crop] = [(fruit, (0, 0, 0), dict(tint=TINT[crop], scale=3.0 if crop != "Pumpkin" else 1.5))]
        jobs[crop + "Seed"] = [(os.path.join(TOOLS, "SM_Tool_SeedPacket.fbx"), (0, 0, 0), dict(scale=3.0)), (fruit, (-6, -30, 0), dict(tint=TINT[crop], scale=2.2 if crop != "Pumpkin" else 1.1))]
    bed = [(os.path.join(CROPS, "SM_Bed_Soil.fbx"), (0, 0, 0), {})] + [(os.path.join(CROPS, "SM_Bed_Wall.fbx"), (0, 0, 0), dict(yaw=a)) for a in (0, 90, 180, 270)] \
        + [(os.path.join(CROPS, "SM_Bed_Post.fbx"), (0, 0, 0), dict(yaw=a)) for a in (0, 90, 180, 270)]
    jobs["CropBed"] = bed
    jobs["Fertiliser"] = [(os.path.join(PROPS, "SM_Prop_SoilBag.fbx"), (0, 0, 0), dict(scale=1.0))]
    jobs["WateringCan"] = [(os.path.join(TOOLS, "SM_Tool_WateringCan.fbx"), (0, 0, 0), {})]
    jobs["HandMirror"] = [(os.path.join(TOOLS, "SM_Tool_HandMirror.fbx"), (0, 0, 0), dict(yaw=0))]
    for name, items in jobs.items():
        if which and name not in which: continue
        try: rest(None, name, items)
        except Exception as e: print("ICONFAIL", name, e)


if ARGS and ARGS[0] == "extra": extra_icons(ARGS[1:])
elif ARGS and ARGS[0] == "icons": icons(ARGS[1:])
elif ARGS and ARGS[0] == "sheet": sheet(ARGS[1])
elif ARGS and ARGS[0] == "view":
    sc = Scene(); sc.lights(); assemble(sc, ARGS[1]); c, r = sc.bounds()
    sc.S.cycles.samples = 32; cam = sc.camera(c, r, float(ARGS[2]) if len(ARGS) > 2 else -35, float(ARGS[3]) if len(ARGS) > 3 else 28); sc.fit(cam, 900 / 700, 1.1); sc.render(os.path.join(SHOTS, "view_" + ARGS[1] + ".png"), 900, 700, False)
