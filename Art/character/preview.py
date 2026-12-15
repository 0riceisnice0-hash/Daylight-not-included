"""Puts the exported parts together the way the game does and renders them. blender -b --python preview.py -- out.png [key=value ...]
Keys: hair, hat, face, whiskers, mouth, skin, shirt, cloth, boot, yaw, cam (full|head|hands), size"""
import bpy, math, os, sys
import numpy as np
from mathutils import Matrix, Vector
HERE = os.path.dirname(os.path.abspath(__file__)); EXP = os.path.join(os.path.dirname(HERE), "export", "character"); TEX = os.path.join(EXP, "relief")
a = sys.argv[sys.argv.index("--") + 1:]; out = os.path.abspath(a[0]); o = dict(hair="Curls", hat="Beanie", face="Round", whiskers="", mouth="Smile", skin="DDA27A", shirt="C9912E", cloth="3E5A56", boot="5C4231", hairc="4A2F22", yaw="25", cam="full", size="900x1100")
o.update(x.split("=", 1) for x in a[1:])
bpy.ops.wm.read_factory_settings(use_empty=True)
lin = lambda h: tuple((c / 12.92 if c <= .04045 else ((c + .055) / 1.055) ** 2.4) for c in (int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)))
COL = dict(Skin=o["skin"], Shirt=o["shirt"], Patch="8A4F2C", Cloth=o["cloth"], Stitch="C9AE7E", Boot=o["boot"], Lace="A8392B", Hair=o["hairc"], Leather="5A3622", Brass="B08D4A", White="EFE9DC", Iris="5A3517",
           Dark="1C1410", Wool="A22F28", Enamel="D69A22", Tweed="6E5B43", Glass="C9D6DA", Sole="3A2A20", Lamp="FFF0C0", Nail=None, Sacking="A58A62", Plank="7A5A3A", Post="4A3626", Tin="8E3B2A", Pin="B5402E")
KIND = dict(Shirt="Cloth", Patch="Cloth", Cloth="Cloth", Sacking="Cloth", Wool="Wool", Tweed="Cloth")


def mat(slot):
    if slot.startswith("M_Paper"): return paper(slot.split(".")[0])
    k = slot.split(".")[0].replace("M_Clay_", ""); m = bpy.data.materials.get("P_" + k)
    if m: return m
    m = bpy.data.materials.new("P_" + k); m.use_nodes = True; nt = m.node_tree; b = nt.nodes["Principled BSDF"]
    c = lin(COL[k]) if COL.get(k) else tuple(min(1, x * 1.18 + .02) for x in lin(o["skin"]))
    kind = KIND.get(k, "Clay"); vc = nt.nodes.new("ShaderNodeVertexColor"); vc.layer_name = "Col"; s = nt.nodes.new("ShaderNodeSeparateColor"); nt.links.new(vc.outputs[0], s.inputs[0])
    im = nt.nodes.new("ShaderNodeTexImage"); im.image = bpy.data.images.load(os.path.join(TEX, f"T_{kind}_D.png"), check_existing=True); im.image.colorspace_settings.name = "Non-Color"; D = nt.nodes.new("ShaderNodeSeparateColor"); nt.links.new(im.outputs[0], D.inputs[0])
    def ma(op, x, y, clamp=False):
        n = nt.nodes.new("ShaderNodeMath"); n.operation = op; n.use_clamp = clamp
        for q, v in zip(n.inputs, (x, y)): (nt.links.new(v, q) if hasattr(v, "node") else setattr(q, "default_value", v))
        return n.outputs[0]
    def vm(op, x, y):
        n = nt.nodes.new("ShaderNodeVectorMath"); n.operation = op; ports = (n.inputs[0], n.inputs[3] if op == "SCALE" else n.inputs[1])
        for q, v in zip(ports, (x, y)): (nt.links.new(v, q) if hasattr(v, "node") else setattr(q, "default_value", v))
        return n.outputs[0]
    def lerp(x, y, f):
        n = nt.nodes.new("ShaderNodeMix"); n.data_type = "RGBA"
        for q, v in zip((n.inputs[6], n.inputs[7], n.inputs[0]), (x, y, f)): (nt.links.new(v, q) if hasattr(v, "node") else setattr(q, "default_value", v))
        return n.outputs[2]
    C = vm("SCALE", c, ma("ADD", .66, ma("MULTIPLY", .68, D.outputs[0]))); B = s.outputs[2]; G = s.outputs[1]
    C = lerp(C, vm("MULTIPLY", C, (1, .5, .42)), B) if k == "Skin" else lerp(C, vm("ADD", vm("SCALE", C, 1.25), (.07,) * 3), ma("MULTIPLY", .6, B))
    mud = ma("MULTIPLY", ma("MULTIPLY", ma("ADD", G, ma("SUBTRACT", D.outputs[2], 1.)), 3.5, True), ma("ADD", .6, ma("MULTIPLY", G, .4)))
    C = vm("SCALE", lerp(C, (.16, .085, .036, 1), ma("MULTIPLY", mud, .85)), ma("ADD", .25, ma("MULTIPLY", .75, s.outputs[0])))
    nt.links.new(C, b.inputs["Base Color"]); b.inputs["Roughness"].default_value = .25 if k in ("White", "Iris", "Dark", "Brass", "Glass", "Enamel") else .78
    if k in ("Brass", "Glass"): b.inputs["Metallic"].default_value = .9
    t = os.path.join(TEX, f"T_{KIND.get(k, 'Clay')}_N.png")
    if os.path.exists(t) and k not in ("White", "Iris", "Glass", "Lamp"):
        n = nt.nodes.new("ShaderNodeTexImage"); n.image = bpy.data.images.load(t, check_existing=True); n.image.colorspace_settings.name = "Non-Color"
        nm = nt.nodes.new("ShaderNodeNormalMap"); nm.inputs[0].default_value = .8; nt.links.new(n.outputs[0], nm.inputs["Color"]); nt.links.new(nm.outputs[0], b.inputs["Normal"])
    return m


S = np.diag([1, -1, 1, 1.])
def rot(p=0, y=0, r=0):
    """FRotationMatrix, as column-vector 4x4 in Unreal's axes."""
    p, y, r = (math.radians(v) for v in (p, y, r)); SP, CP, SY, CY, SR, CR = math.sin(p), math.cos(p), math.sin(y), math.cos(y), math.sin(r), math.cos(r)
    M = np.eye(4); M[:3, 0] = (CP * CY, CP * SY, SP); M[:3, 1] = (SR * SP * CY - CR * SY, SR * SP * SY + CR * CY, -SR * CP); M[:3, 2] = (-(CR * SP * CY + SR * SY), CY * SR - CR * SP * SY, CR * CP); return M
def at(*v): M = np.eye(4); M[:3, 3] = v; return M
def axes(x, y, z): M = np.eye(4); M[:3, 0], M[:3, 1], M[:3, 2] = x, y, z; return M


def put(name, M):
    p = os.path.join(EXP, f"SM_F_{name}.fbx")
    if not os.path.exists(p): print("missing", name); return
    old = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=p); ob = next(iter(set(bpy.data.objects) - old))
    ob.data.transform(ob.matrix_world); ob.matrix_world = Matrix.Identity(4)
    B = S @ M @ S; B[:3, 3] /= 100; ob.matrix_world = Matrix(B.tolist())
    for i, m in enumerate(ob.data.materials): ob.data.materials[i] = mat(m.name)


def paper(slot):
    m = bpy.data.materials.new("Q_" + slot); m.use_nodes = True; n = m.node_tree.nodes.new("ShaderNodeTexImage"); n.image = bpy.data.images.load(os.path.join(EXP, "papers", "T_" + slot[2:] + ".png")); m.node_tree.links.new(n.outputs[0], m.node_tree.nodes["Principled BSDF"].inputs["Base Color"]); m.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = .86; return m


yaw = rot(0, float(o["yaw"]))
if o["cam"] == "board":
    put("NoticeBoard", yaw); put("Paper_Listing", yaw @ at(5, -30, 142)); put("Paper_Order_" + o.get("order", "first"), yaw @ at(5, 22, 146) @ rot(0, 0, 2.5))
    for i in range(3): put("Paper_Slip", yaw @ at(5.5, 6 + 15 * i, 102 - 3 * (i % 2)) @ rot(0, 0, -5 if i % 2 else 4))
elif o["cam"] == "hold":      # seen from the side, with a handle, a tomato and a packet at the hold points in DNIFarmerArms.cpp
    for i, (n, h) in enumerate((("Grip", (7.4, 0, -3.6)), ("Flat", (7.5, 0, -2.3)), ("Pinch", (12.2, -2.8, -4.6)))):
        for j, t in enumerate((rot(0, 70), rot(0, -110))):
            M = at(0, (i - 1) * 30, -j * 26) @ t; put("Hand_" + n, M); q = (S @ M @ np.array([*h, 1.]))[:3] / 100; Rm = Matrix((S @ M @ S)[:3, :3].tolist()).to_euler()
            if n == "Grip": bpy.ops.mesh.primitive_cylinder_add(radius=.0143, depth=.16, location=q, rotation=(Matrix((S @ M @ S)[:3, :3].tolist()) @ Matrix.Rotation(math.pi / 2, 3, "X")).to_euler())
            elif n == "Flat": bpy.ops.mesh.primitive_uv_sphere_add(radius=.04, location=q)
            else: bpy.ops.mesh.primitive_cube_add(size=1, scale=(.011, .075, .11), location=q - np.array([0, 0, .03]), rotation=Rm)
elif o["cam"] == "hands":
    for i, n in enumerate(("Relaxed", "Grip", "Flat", "Pinch", "Point")):
        M = at(0, (i - 2) * 22, 0) @ rot(70, 0, 0); put("Hand_" + n, M)
        put("Hand_" + n, at(0, (i - 2) * 22, -34) @ rot(70, 0, 0) @ rot(0, 0, 180))
else:
    root = yaw; hips = root @ at(0, 0, 62); chest = hips @ at(0, 0, 14); neck = chest @ at(.5, 0, 26.5) @ rot(0, 6, 0)
    put("Hips", hips); put("Torso", chest)
    for s in (1, -1):
        f = np.diag([1, s, 1, 1.]); sh = chest @ at(0, 17 * s, 24) @ rot(6, 0, -19 * s); el = sh @ at(0, 0, -18) @ rot(16); wr = el @ at(0, 0, -17)
        put("UpperArm", sh @ f); put("Forearm", el @ f); put("Hand_Relaxed", wr @ axes((0, 0, -1), np.cross((0, s, 0), (0, 0, -1)), (0, s, 0)) @ f)
        hp = hips @ at(0, 9 * s, -2) @ rot(0, 9 * s, -3 * s); kn = hp @ at(0, 0, -19); an = kn @ at(0, 0, -27) @ rot(0, 0, 3 * s)
        put("Thigh" if s > 0 else "ThighPatch", hp @ f); put("Shin", kn @ f); put("Boot", an @ f)
        put("Eye", neck @ at(9.6, 4.7 * s, 21.5) @ rot(0, -10, 0)); put("Lid", neck @ at(9.6, 4.7 * s, 21.5) @ rot(24)); put("Brow", neck @ at(10.6, 5 * s, 26) @ f)
    put("Head_" + o["face"], neck); put("Mouth_" + o["mouth"], neck)
    if o["hair"]: put("Hair_" + o["hair"] + ("_Hat" if o["hat"] else ""), neck)
    if o["hat"]: put("Hat_" + o["hat"], neck)
    if o["whiskers"]: put("Whiskers_" + o["whiskers"], neck)

sc = bpy.context.scene; sc.render.engine = "CYCLES"; sc.cycles.samples = 48; sc.cycles.use_denoising = True
try:
    pr = bpy.context.preferences.addons["cycles"].preferences; pr.compute_device_type = "OPTIX"; pr.get_devices(); [setattr(d, "use", True) for d in pr.devices]; sc.cycles.device = "GPU"
except Exception as e: print(e)
w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (.5, .5, .52, 1); w.node_tree.nodes["Background"].inputs[1].default_value = .7
def light(loc, e, s, c):
    l = bpy.data.lights.new("l", "AREA"); l.energy = e; l.size = s; l.color = c; ob = bpy.data.objects.new("l", l); sc.collection.objects.link(ob); ob.location = loc; ob.rotation_euler = (Vector((0, 0, .8)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
light((2.4, 1.8, 2.8), 90, 1.2, (1, .92, .8)); light((-2, -1.6, 2.4), 60, 1, (.75, .85, 1))
cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); sc.collection.objects.link(co); sc.camera = co
eye, look, cam.lens = {"full": ((5.2, 0, 1.0), (0, 0, .74), 85), "head": ((3.2, 0, 1.4), (0, 0, 1.28), 130), "board": ((4.6, 0, 1.5), (0, 0, 1.1), 70), "hold": ((2.2, 0, .25), (0, 0, -.1), 70), "hands": ((3, 0, -.1), (0, 0, -.1), 75)}[o["cam"]]
co.location = eye; co.rotation_euler = (Vector(look) - Vector(eye)).to_track_quat("-Z", "Y").to_euler()
sc.render.resolution_x, sc.render.resolution_y = map(int, o["size"].split("x")); sc.view_settings.view_transform = "Standard"; sc.render.filepath = out; bpy.ops.render.render(write_still=True)
