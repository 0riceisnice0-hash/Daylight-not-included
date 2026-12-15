"""Offline previews of the cavern from the exported files. blender -b -P render.py -- view ... [--w 960] [--s 48] [--work]"""
import os, sys; sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "scripts")]
import common
from common import *
from field import START, CRACK, POOL, BED, LIFT, LOOK, OUT, PILLARS
common.MATS += ["M_Cavern", "M_Water", "M_Glow"]; common.FALLBACK.update({"M_Cavern": (.2, .23, .31), "M_Water": (.02, .06, .08), "M_Glow": (.1, .9, .8)})
CAVE = os.path.join(ART, "export", os.environ.get("CAVE_LIVE", "cave_beta2")); A = sys.argv[sys.argv.index("--") + 1:]
def opt(k, d): return type(d)(A[A.index(k) + 1]) if k in A else d
def ue(c): return Vector((c[0] / 100, -c[1] / 100, c[2] / 100))
VIEWS = {"start": ((-900, 250, 165), (2200, 700, 250), 90), "shaft": ((-900, 250, 165), (900, -700, 1300), 90), "up": ((300, -300, 165), (1400, -1300, 2600), 70), "lookout": ((-1950, 3500, 485), (4000, 900, 100), 90), "river": ((-700, -1300, 165), (3500, -1900, 100), 90), "river2": ((5200, -1200, 165), (1500, -1950, 150), 90), "middle": ((2800, 1500, 165), (6500, 3800, 400), 90),
         "back": ((6900, 2000, 165), (200, -200, 500), 90), "ramp": ((-700, 900, 165), (-1900, 2800, 300), 90), "lift": ((500, 500, 165), (-900, -1200, 150), 90), "over": ((-1300, 4600, 1900), (3500, 800, 0), 100), "wall": ((1200, 3200, 165), (3000, 5200, 500), 90)}


def imp(n):
    before = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=n, axis_forward="Y", axis_up="Z", colors_type="LINEAR"); o = (set(bpy.data.objects) - before).pop(); me = o.data; me.transform(o.matrix_world); o.matrix_world = Matrix(); 
    if me.color_attributes: me.color_attributes[0].name = "Col"
    for i, m in enumerate(me.materials): me.materials[i] = cavern() if m.name.startswith("M_Cavern") else mat(m.name.split(".")[0].replace("_imported", ""))
    return o


def cavern():
    """Rough stand-in for the Unreal material: banded colour, dirt on the flat, baked AO."""
    m = bpy.data.materials.get("CAVERN_PREVIEW")
    if m: return m
    m = bpy.data.materials.new("CAVERN_PREVIEW"); m.use_nodes = True; nt = m.node_tree; b = nt.nodes["Principled BSDF"]; b.inputs["Roughness"].default_value = .8; N = nt.nodes.new; L = nt.links.new
    geo = N("ShaderNodeNewGeometry"); nz = N("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = .12; L(geo.outputs["Position"], nz.inputs["Vector"]); sp = N("ShaderNodeSeparateXYZ"); L(geo.outputs["Position"], sp.inputs[0])
    ma = N("ShaderNodeMath"); ma.operation = "MULTIPLY_ADD"; L(nz.outputs[0], ma.inputs[0]); ma.inputs[1].default_value = 4; L(sp.outputs[2], ma.inputs[2]); fr = N("ShaderNodeMath"); fr.operation = "PINGPONG"; L(ma.outputs[0], fr.inputs[0]); fr.inputs[1].default_value = 4.; dv = N("ShaderNodeMath"); dv.operation = "DIVIDE"; L(fr.outputs[0], dv.inputs[0]); dv.inputs[1].default_value = 4.
    rp = N("ShaderNodeValToRGB"); L(dv.outputs[0], rp.inputs[0]); e = rp.color_ramp.elements; e[0].color = (.13, .16, .24, 1); e[1].color = (.20, .24, .30, 1)
    for p, c in ((.3, (.22, .19, .28, 1)), (.48, (.16, .20, .28, 1)), (.55, (.36, .26, .17, 1)), (.62, (.17, .21, .29, 1)), (.8, (.25, .22, .30, 1))): q = e.new(p); q.color = c
    tex = N("ShaderNodeTexImage"); tex.projection = "BOX"; tex.projection_blend = .3; tex.image = bpy.data.images.load(os.path.join(TEX, "T_Cavern_M.png"), check_existing=True); mp = N("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (.25,) * 3; L(geo.outputs["Position"], mp.inputs[0]); L(mp.outputs[0], tex.inputs[0])
    vc = N("ShaderNodeVertexColor"); vc.layer_name = "Col"; s2 = N("ShaderNodeSeparateColor"); L(vc.outputs[0], s2.inputs[0])
    def mix(a, b_, f, blend="MIX"):
        x = N("ShaderNodeMix"); x.data_type = "RGBA"; x.blend_type = blend
        for i, v in ((6, a), (7, b_)):
            if isinstance(v, tuple): x.inputs[i].default_value = v
            else: L(v, x.inputs[i])
        if isinstance(f, (int, float)): x.inputs[0].default_value = f
        else: L(f, x.inputs[0])
        return x.outputs[2]
    c = mix(rp.outputs[0], tex.outputs[0], .9, "OVERLAY"); c = mix(c, (.17, .11, .075, 1), s2.outputs[1]); c = mix(c, s2.outputs[0], 1, "MULTIPLY"); L(c, b.inputs["Base Color"]); return m


def main():
    reset(); sc = bpy.context.scene; sc.render.threads_mode = "FIXED"; sc.render.threads = 8
    for a in json.load(open(os.path.join(CAVE, "manifest.json")))["assets"]: 
        if a["kind"] == "room" and a["name"] != "SM_Cavern_Backing": imp(os.path.join(CAVE, a["file"]))
    bx = bpy.data.meshes.new("bed"); import bmesh; bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1); bm.to_mesh(bx)
    for c, s in (((1000, -250, 24), (1.1, 3.6, .48)), ((-500, -900, 130), (2, 1.6, 2.6)), ((700, 200, 88), (.5, .5, 1.76))): o = bpy.data.objects.new("b", bx); o.location = ue(c); o.scale = s; sc.collection.objects.link(o)
    bx.materials.append(mat("M_Wood")); g = mat("M_Glow").node_tree.nodes["Principled BSDF"]; g.inputs["Emission Color"].default_value = (.2, .9, .75, 1); g.inputs["Emission Strength"].default_value = 5
    sc.render.engine = "CYCLES"; p = bpy.context.preferences.addons["cycles"].preferences; p.compute_device_type = "OPTIX"; p.get_devices()
    for d in p.devices: d.use = d.type == "OPTIX"
    cy = sc.cycles; cy.device = "GPU"; cy.samples = opt("--s", 48); cy.use_denoising = True; cy.max_bounces = 5; cy.caustics_reflective = False; cy.sample_clamp_indirect = 6; w = opt("--w", 960); sc.render.resolution_x = w; sc.render.resolution_y = w * 9 // 16; sc.view_settings.view_transform = "AgX"; sc.view_settings.look = "AgX - Medium High Contrast"; sc.view_settings.exposure = opt("--ev", .8)
    wd = bpy.data.worlds.new("w"); sc.world = wd; wd.use_nodes = True; wd.node_tree.nodes["Background"].inputs[0].default_value = (.25, .5, .9, 1); wd.node_tree.nodes["Background"].inputs[1].default_value = 1.2
    def lamp(loc, e, col, size=3., kind="POINT", **k):
        l = bpy.data.lights.new("l", kind); l.energy = e; l.color = col; l.shadow_soft_size = size
        for a, v in k.items(): setattr(l, a, v)
        o = bpy.data.objects.new("l", l); o.location = ue(loc); sc.collection.objects.link(o); return o
    s = lamp(CRACK - OUT * 30, 160000, (1, .82, .55), .25, "SPOT", spot_size=2 * math.atan(62 / 2950), spot_blend=.1); s.rotation_euler = (-(ue(CRACK) - ue(POOL))).to_track_quat("-Z", "Y").to_euler(); lamp(POOL + (0, 0, 90), 260, (1, .72, .42), .5)
    if "--work" in A:
        for c in ((0, 0, 900), (-900, 1500, 900), (1500, 1500, 1500), (3500, 0, 1300), (3500, 3000, 1500), (5500, 1500, 1500), (6500, -1000, 1000), (6500, 4000, 1000), (1400, 4300, 1000), (-1700, 3400, 1000), (4700, 5400, 600)): lamp(c, 7000 if c[0] > 2500 else 2200, (1, .97, .92), 3)
    else:
        for c, e in (((-300, 900, 900), 900), ((1500, 900, 1300), 1600), ((3600, 200, 1300), 2600), ((3400, 3200, 1400), 3000), ((5800, 2000, 1400), 4000), ((6200, -900, 900), 3000), ((4000, -1600, 600), 2200), ((1400, 4200, 1000), 2400), ((-1700, 3400, 1000), 1400), ((6300, 4300, 900), 2400)): lamp(c, e, (.35, .58, .95), 3)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.clip_start = .05; cam.data.clip_end = 3000
    for n in [a for a in A if a in VIEWS] or list(VIEWS):
        e, t, f = VIEWS[n]; cam.location = ue(e); cam.rotation_euler = (ue(t) - ue(e)).to_track_quat("-Z", "Y").to_euler(); cam.data.angle = math.radians(f); sc.render.filepath = os.path.join(PREV, "hall", n + opt("--suffix", "") + ".png"); bpy.ops.render.render(write_still=True); print("RENDER", n, flush=True)


if __name__ == "__main__": main()
