"""Assemble the exported FBX files exactly as Unreal would and render previews.
usage: blender -b -P render.py -- [view ...] [--w 1280] [--s 96] [--bright] [--noprops] [--suffix x]"""
import os, sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
A = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
def opt(k, d): return type(d)(A[A.index(k) + 1]) if k in A else d
VIEWS = {  # eye, target, horizontal fov, mirror aimed at
    "start": ((-560, 40, 165), (100, -60, 200), 90), "mirror": ((-215, -70, 165), (420, -190, 290), 90),
    "bed": ((60, -110, 165), (270, 110, 60), 90), "back": ((470, -60, 165), (-300, 20, 150), 95),
    "opening_start": ((-560, 40, 165), tuple(OPENING), 24), "opening_mirror": ((-170, -75, 165), tuple(OPENING), 24),
    "right": ((-250, -60, 165), (80, 420, 130), 90), "left": ((120, 250, 165), (300, -450, 240), 90), "behind": ((-300, 0, 165), (-700, 100, 120), 90),
    "start_look_left": ((-560, 40, 165), (-330, -400, 130), 90), "mirror_prop": ((10, -260, 165), (-150, -180, 110), 70), "plants": ((20, 80, 150), (250, 80, 80), 75),
    "far_left": ((330, -230, 165), (500, -500, 120), 95), "ceiling": ((100, 0, 120), (250, -150, 500), 100), "bedclose": ((130, 235, 120), (240, 130, 70), 75)}


def ue(c): return Vector((c[0] / 100, -c[1] / 100, c[2] / 100))


def imp(name):
    if name in bpy.data.meshes: me = bpy.data.meshes[name]
    else:
        before = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=os.path.join(EXPORT, name + ".fbx"), axis_forward="Y", axis_up="Z", colors_type="LINEAR")
        o = (set(bpy.data.objects) - before).pop(); me = o.data; me.transform(o.matrix_world); me.name = name; bpy.data.objects.remove(o)
        if "Col" not in me.color_attributes and me.color_attributes: me.color_attributes[0].name = "Col"
        for i, m in enumerate(me.materials): me.materials[i] = mat(m.name.split(".")[0].replace('_imported', ''))
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); return ob


def place(name, loc, yaw=0, pitch=0, roll=0, scale=1):
    """Unreal FRotator: in a Y-flipped right-handed frame yaw, pitch negate about Z / Y and roll keeps sign about X."""
    ob = imp(name); R = Matrix.Rotation(-math.radians(yaw), 4, "Z") @ Matrix.Rotation(-math.radians(pitch), 4, "Y") @ Matrix.Rotation(math.radians(roll), 4, "X")
    ob.matrix_world = Matrix.Translation(ue(loc)) @ R @ Matrix.Diagonal((*(scale if isinstance(scale, list) else [scale] * 3), 1)); return ob


def assemble(stage=3, props=True, aim=(250, 80, 75)):
    for n in (*SHELL, "SM_Cave_Backing", "SM_Cave_Floor", "SM_Cave_Rubble", "SM_Cave_Greenery", "SM_Outside"):
        if os.path.exists(os.path.join(EXPORT, n + ".fbx")): place(n, (0, 0, 0))
    a = OPENING - MIRROR; a /= np.linalg.norm(a); b = np.array(aim, float) - MIRROR; b /= np.linalg.norm(b); n = a + b; n /= np.linalg.norm(n)
    yaw, pitch = math.degrees(math.atan2(n[1], n[0])), math.degrees(math.asin(n[2]))
    place("SM_Mirror_Base", (*MIRROR[:2], 0)); place("SM_Mirror_Yoke", MIRROR, yaw); place("SM_Mirror_Panel", MIRROR, yaw, pitch); place("SM_CropBed", BED)
    pts = json.load(open(os.path.join(EXPORT, "tomato_fruit_points.json")))["points"]
    stages = [stage] * 6 if stage < 9 else [0, 1, 2, 3, 3, 3]
    for i, s in enumerate(stages):
        c = (250, 80 + (i - 2.5) * 55, 45); yw = (0, 14, -11, 7, -16, 10)[i]; place(f"SM_Tomato_S{s}", c, yw); place("SM_Tomato_Stake", c, yw)
        if s == 3:
            for q in pts:
                r = math.radians(yw); place("SM_Tomato_Fruit", (c[0] + q[0] * math.cos(r) - q[1] * math.sin(r), c[1] + q[0] * math.sin(r) + q[1] * math.cos(r), c[2] + q[2]), yw)
    P = json.load(open(os.path.join(EXPORT, "placements.json")))["props"]
    if props:
        for p in P:
            r = p["rotation"]; place(p["asset"], p["location"], r["yaw"], r["pitch"], r["roll"], p.get("scale", 1))
    return P


def light(name, kind, loc, energy, col, **k):
    l = bpy.data.lights.new(name, kind); l.energy = energy; l.color = col
    for a, v in k.items(): setattr(l, a, v)
    o = bpy.data.objects.new(name, l); o.location = ue(loc); bpy.context.scene.collection.objects.link(o); return o


def main():
    reset(); P = assemble(opt("--stage", 3), "--noprops" not in A)
    sc = bpy.context.scene; sc.render.engine = "CYCLES"
    pr = bpy.context.preferences.addons["cycles"].preferences; pr.compute_device_type = "OPTIX"; pr.get_devices()
    for d in pr.devices: d.use = d.type == "OPTIX"
    cy = sc.cycles; cy.device = "GPU"; cy.samples = opt("--s", 96); cy.use_denoising = True; cy.max_bounces = 8; cy.caustics_reflective = False; cy.sample_clamp_indirect = 8
    w = opt("--w", 1280); sc.render.resolution_x = w; sc.render.resolution_y = w * 9 // 16
    sc.view_settings.view_transform = "AgX"; sc.view_settings.look = "AgX - Medium High Contrast"; sc.view_settings.exposure = opt("--ev", 0.6)
    wd = bpy.data.worlds.new("w"); sc.world = wd; wd.use_nodes = True; nt = wd.node_tree; bg = nt.nodes["Background"]
    tc = nt.nodes.new("ShaderNodeTexCoord"); sp = nt.nodes.new("ShaderNodeSeparateXYZ"); rp = nt.nodes.new("ShaderNodeValToRGB")
    nt.links.new(tc.outputs["Generated"], sp.inputs[0]); nt.links.new(sp.outputs[2], rp.inputs[0]); nt.links.new(rp.outputs[0], bg.inputs[0])
    rp.color_ramp.elements[0].color = (.45, .68, .9, 1); rp.color_ramp.elements[1].color = (.1, .3, .75, 1); rp.color_ramp.elements[1].position = .7; bg.inputs[1].default_value = 1.6
    sun = light("sun", "SUN", (0, 0, 2000), 9, (1, .86, .62), angle=.009)
    d = ue(MIRROR) - ue(OPENING); sun.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
    bm = place("SM_Mirror_Panel", (0, 0, -9999)); bpy.data.objects.remove(bm)
    tgt = np.array((250, 80, 75.)); bd = ue(tgt) - ue(MIRROR); o = MIRROR + (tgt - MIRROR) / np.linalg.norm(tgt - MIRROR) * 8
    s = light("beam", "SPOT", o, 2600, (1, .83, .52), spot_size=math.radians(24), spot_blend=.35, shadow_soft_size=.3); s.rotation_euler = bd.to_track_quat("-Z", "Y").to_euler()
    for p in P:                                                                    # lamps in the set
        if p.get("light"):
            q = p["light"]; light("lamp", "POINT", q["location"], q["watts"] * 1.6, q["color"], shadow_soft_size=.06)
    light("fill", "POINT", (-420, 60, 250), 9, (.5, .65, 1), shadow_soft_size=.5); light("fill2", "POINT", (150, 60, 290), 14, (.55, .68, 1), shadow_soft_size=.6)
    if "--bright" in A:
        for c in ((-450, 40, 210), (-100, 60, 240), (120, 0, 250), (430, -200, 300), (450, 250, 200), (-150, -330, 200)): light("b", "POINT", c, 70, (1, .97, .92), shadow_soft_size=.8)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.clip_start = .05; cam.data.clip_end = 2000
    skip = False; names = []
    for a in A:
        if skip: skip = False; continue
        if a in ("--cut", "--w", "--s", "--ev", "--stage", "--suffix"): skip = True; continue
        if not a.startswith("--"): names.append(a)
    for n in names or list(VIEWS):
        if n == "plan":                                                            # cutaway from above
            cam.data.type = "ORTHO"; cam.data.ortho_scale = 15; cam.location = ue((-30, -30, 1500)); cam.rotation_euler = (0, 0, 0); cam.data.clip_start = 15 - opt("--cut", 2.1)
            sc.render.filepath = os.path.join(PREV, "plan.png"); bpy.ops.render.render(write_still=True); cam.data.type = "PERSP"; cam.data.clip_start = .05; continue
        e, t, f = VIEWS[n]; cam.location = ue(e); cam.rotation_euler = (ue(t) - ue(e)).to_track_quat("-Z", "Y").to_euler(); cam.data.angle = math.radians(f)
        sc.render.filepath = os.path.join(PREV, n + opt("--suffix", "") + ".png"); bpy.ops.render.render(write_still=True); print("RENDER", n)


if __name__ == "__main__":
    main()
