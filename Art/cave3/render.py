"""Offline previews of the exported Hollow. blender -b -P render.py -- view ... [--w 960] [--s 48]  Pictures: Screenshots/_agents/WORLD/blender_<view>.png"""
import os, sys; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(os.path.dirname(HERE), "scripts")]
import common
from common import *
from layout import *
OUT = os.path.join(os.path.dirname(ART), "Screenshots", "_agents", "WORLD"); os.makedirs(OUT, exist_ok=True)
CAVE = os.path.join(ART, "export", "cave3"); A = sys.argv[sys.argv.index("--") + 1:]
def opt(k, d): return type(d)(A[A.index(k) + 1]) if k in A else d
def ue(c): return Vector((c[0] / 100, -c[1] / 100, c[2] / 100))
up = lambda p: (-math.cos(math.radians(p)), 0, math.sin(math.radians(p)))
VIEWS = {"start": ((1700, 1950, 165), (1700 - 5000, 1950, 165 + 5000 * math.tan(math.radians(22))), 80), "home": ((2850, 1000, 165), (-3500, -500, 120), 90), "slope": ((1300, 2000, 165), tuple(MIRROR), 70),
         "over": ((3000, -3300, 450), (-4500, 900, 500), 100), "tunnel": ((-5200, 2150, zf(-5200) + 200), tuple(MIRROR), 70), "farm": ((1000, 1500, 165), (-6500, -2500, 300), 100), "cheek": ((-2500, 300, 165), (-2500, 1700, 700), 90), "wide": ((2800, -3000, 165), (-4000, 800, 500), 100)}


def rockmat(name, base):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; b = nt.nodes["Principled BSDF"]; b.inputs["Roughness"].default_value = .85; N = nt.nodes.new; L = nt.links.new
    vc = N("ShaderNodeVertexColor"); vc.layer_name = "Col"; sp = N("ShaderNodeSeparateColor"); L(vc.outputs[0], sp.inputs[0])
    mo = N("ShaderNodeMix"); mo.data_type = "RGBA"; mo.inputs[6].default_value = (*base, 1); mo.inputs[7].default_value = (.12, .25, .08, 1); L(sp.outputs[2], mo.inputs[0])
    mu = N("ShaderNodeMix"); mu.data_type = "RGBA"; mu.blend_type = "MULTIPLY"; mu.inputs[0].default_value = 1; L(mo.outputs[2], mu.inputs[6]); L(sp.outputs[0], mu.inputs[7]); L(mu.outputs[2], b.inputs["Base Color"]); return m


def main():
    reset(); sc = bpy.context.scene; sc.render.threads_mode = "FIXED"; sc.render.threads = 8
    mats = {"M_Hollow_Rock": rockmat("r", (.34, .31, .27)), "M_Hollow_Floor": rockmat("f", (.40, .33, .25))}
    for a in json.load(open(os.path.join(CAVE, "manifest.json")))["assets"]:
        before = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=os.path.join(CAVE, a["file"]), axis_forward="Y", axis_up="Z", colors_type="LINEAR"); o = (set(bpy.data.objects) - before).pop(); me = o.data; me.transform(o.matrix_world); o.matrix_world = Matrix()
        if me.color_attributes: me.color_attributes[0].name = "Col"
        for i, m in enumerate(me.materials): me.materials[i] = mats["M_Hollow_Floor" if "Floor" in m.name else "M_Hollow_Rock"]
    sc.render.engine = "CYCLES"; p = bpy.context.preferences.addons["cycles"].preferences; p.compute_device_type = "OPTIX"; p.get_devices()
    for d in p.devices: d.use = d.type == "OPTIX"
    cy = sc.cycles; cy.device = "GPU"; cy.samples = opt("--s", 48); cy.use_denoising = True; cy.max_bounces = 6; w = opt("--w", 960); sc.render.resolution_x = w; sc.render.resolution_y = w * 9 // 16
    sc.view_settings.view_transform = "AgX"; sc.view_settings.exposure = opt("--ev", 1.2); wd = bpy.data.worlds.new("w"); sc.world = wd; wd.use_nodes = True; wd.node_tree.nodes["Background"].inputs[0].default_value = (.35, .55, .95, 1); wd.node_tree.nodes["Background"].inputs[1].default_value = 3
    def lamp(loc, e, col, size=3., kind="POINT", **k):
        l = bpy.data.lights.new("l", kind); l.energy = e; l.color = col; l.shadow_soft_size = size
        for a, v in k.items(): setattr(l, a, v)
        o = bpy.data.objects.new("l", l); o.location = ue(loc); sc.collection.objects.link(o); return o
    s = lamp(MIRROR, 900000, (1, .82, .55), .3, "SPOT", spot_size=2 * math.atan(70 / 13700), spot_blend=.1); s.rotation_euler = (ue(SUNSPOT) - ue(MIRROR)).to_track_quat("-Z", "Y").to_euler()
    for c, e, col in (((2900, 1700, 250), 2500, (1, .65, .35)), ((1500, -500, 650), 9000, (.9, .85, .8)), ((-1500, -1000, 650), 9000, (.8, .85, 1)), ((-4500, -500, 650), 7000, (.6, .75, 1)), ((-1500, 1000, 700), 5000, (1, .9, .7)), ((2200, -2000, 600), 5000, (1, .85, .6))): lamp(c, e, col, 4)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.clip_start = .05; cam.data.clip_end = 3000
    for n in [a for a in A if a in VIEWS] or list(VIEWS):
        e, t, f = VIEWS[n]; cam.location = ue(e); cam.rotation_euler = (ue(t) - ue(e)).to_track_quat("-Z", "Y").to_euler(); cam.data.angle = math.radians(f); sc.render.filepath = os.path.join(OUT, "blender_" + n + ".png"); bpy.ops.render.render(write_still=True); print("RENDER", n, flush=True)


if __name__ == "__main__": main()
