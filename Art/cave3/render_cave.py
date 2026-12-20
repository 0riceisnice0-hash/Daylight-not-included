"""Offline previews of the exported Hollow. blender -b -P render.py -- view ... [--w 960] [--s 48]  Pictures: Screenshots/_agents/WORLD/blender_<view>.png"""
import os, sys; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(os.path.dirname(HERE), "scripts")]
import common
from common import *
from layout import *
OUT = os.path.join(os.path.dirname(ART), "Screenshots", "_agents", "CAVE", "blender"); os.makedirs(OUT, exist_ok=True)
CAVE = os.environ.get("DNI_CAVE_EXPORT") or os.path.join(ART, "export", "cave3"); A = sys.argv[sys.argv.index("--") + 1:]
def opt(k, d): return type(d)(A[A.index(k) + 1]) if k in A else d
def ue(c): return Vector((c[0] / 100, -c[1] / 100, c[2] / 100))
up = lambda p: (-math.cos(math.radians(p)), 0, math.sin(math.radians(p)))
VIEWS = {'t01_town_to_mouth': ((-4300, 2300, 2365), (-1500, 2150, 2450), 80), 't02_town_back': ((-2300, 1600, 2365), (-5200, 2800, 2550), 80), 't03_yard': ((2600, 700, 2365), (3650, 1850, 2550), 80), 't04_town_air': ((-500, 5000, 4200), (-3300, 2150, 2200), 70), 's01_slice_fp': ((1400, 1050, 165), (450, 1800, 60), 80), 's02_slice_close': ((720, 1420, 140), (450, 1760, 40), 80), 'c03_mouth_down': ((-2450, 2320, 2274), (900, 1700, 300), 80), 'c05_reveal': ((-1000, 2320, 1437), (-1500, -1200, 600), 80), 'c06_reveal_home': ((-250, 2320, 1004), (2900, 1300, 150), 80), 'c07_ramp_foot_hut': ((1350, 2050, 165), (2950, 1950, 150), 80), 'c08_farm_from_hut': ((2250, 1500, 165), (-3000, -600, 300), 80), 'c10_far_end_back': ((-5400, -1200, 165), (2000, 1500, 500), 80), 'c11_roof': ((-1500, -800, 165), (-2500, 0, 3200), 80), 'c12_overview': ((2900, -3000, 500), (-4000, 800, 900), 95), 'c13_shaft': ((2300, 600, 165), (3000, 1200, 1100), 80)}


def rockmat(name, base):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; b = nt.nodes["Principled BSDF"]; b.inputs["Roughness"].default_value = .85; N = nt.nodes.new; L = nt.links.new
    vc = N("ShaderNodeVertexColor"); vc.layer_name = "Col"; sp = N("ShaderNodeSeparateColor"); L(vc.outputs[0], sp.inputs[0])
    mo = N("ShaderNodeMix"); mo.data_type = "RGBA"; mo.inputs[6].default_value = (*base, 1); mo.inputs[7].default_value = (.12, .25, .08, 1); L(sp.outputs[2], mo.inputs[0])
    mu = N("ShaderNodeMix"); mu.data_type = "RGBA"; mu.blend_type = "MULTIPLY"; mu.inputs[0].default_value = 1; L(mo.outputs[2], mu.inputs[6]); L(sp.outputs[0], mu.inputs[7]); L(mu.outputs[2], b.inputs["Base Color"]); return m


def main():
    reset(); sc = bpy.context.scene; sc.render.threads_mode = "FIXED"; sc.render.threads = 8
    mats = {"M_Hollow_Rock": rockmat("r", (.34, .31, .27)), "M_Hollow_Floor": rockmat("f", (.40, .33, .25)), "M_Water": rockmat("w", (.05, .09, .12))}
    for a in json.load(open(os.path.join(CAVE, "manifest.json")))["assets"]:
        before = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=os.path.join(CAVE, a["file"]), axis_forward="Y", axis_up="Z", colors_type="LINEAR"); o = (set(bpy.data.objects) - before).pop(); me = o.data; me.transform(o.matrix_world); o.matrix_world = Matrix()
        if me.color_attributes: me.color_attributes[0].name = "Col"
        for i, m in enumerate(me.materials): me.materials[i] = mats["M_Hollow_Floor" if "Floor" in m.name else "M_Water" if "Water" in m.name else "M_Hollow_Rock"]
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
        e, t, f = VIEWS[n]; cam.location = ue(e); cam.rotation_euler = (ue(t) - ue(e)).to_track_quat("-Z", "Y").to_euler(); cam.data.angle = math.radians(f); sc.render.filepath = os.path.join(OUT, n + ".png"); bpy.ops.render.render(write_still=True); print("RENDER", n, flush=True)


if __name__ == "__main__": main()
