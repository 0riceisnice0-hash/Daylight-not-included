"""Preview renders of the valley building kit. usage:
  D:/blender/blender.exe -b -P Art/valley/env/preview_houses.py -- [HouseA HouseB Terrace Shed MarketHut ...] [--s 48] [--w 1280]
Writes Art/previews/valley_env/<Name>_near_N.png, _near_S.png, _far.png (N left, S right, same sun), _back_N.png"""
import os, sys, math
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "scripts"))
import numpy as np
import common
common.EXPORT = os.path.join(common.ART, "export", "valley_env")
common.FALLBACK.update({"M_V_Paint": (.42, .10, .07), "M_V_Trim": (.78, .76, .70), "M_V_Roof": (.035, .035, .04), "M_V_Snow": (.9, .93, .97), "M_V_Glass": (.02, .03, .045),
                        "M_V_Stone": (.30, .29, .27), "M_V_Brick": (.36, .15, .10), "M_V_Wood": (.16, .10, .06), "M_V_Metal": (.32, .33, .35)})
from common import *
import render as R
R.EXPORT = common.EXPORT
PREVD = os.path.join(common.PREV, "valley_env"); os.makedirs(PREVD, exist_ok=True)
A = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
def opt(k, d): return type(d)(A[A.index(k) + 1]) if k in A else d
names = [a for a in A if not a.startswith("--") and not a.replace(".", "").isdigit()] or ["HouseA", "HouseB", "Terrace", "Shed", "MarketHut"]
DIM = {"HouseA": (750, 900, 560), "HouseB": (650, 750, 435), "Terrace": (800, 1800, 560), "Shed": (280, 350, 230), "MarketHut": (300, 400, 270)}
PAINT = {"HouseA": (.40, .09, .06), "HouseB": (.62, .46, .20), "Terrace": (.80, .78, .72), "Shed": (.07, .06, .055), "MarketHut": (.22, .30, .26)}


def setup():
    sc = bpy.context.scene; sc.render.engine = "CYCLES"
    pr = bpy.context.preferences.addons["cycles"].preferences; pr.compute_device_type = "OPTIX"; pr.get_devices()
    for d in pr.devices: d.use = d.type == "OPTIX"
    cy = sc.cycles; cy.device = "GPU"; cy.samples = opt("--s", 48); cy.use_denoising = True; cy.max_bounces = 6
    w = opt("--w", 1280); sc.render.resolution_x = w; sc.render.resolution_y = w * 9 // 16
    sc.view_settings.view_transform = "AgX"; sc.view_settings.look = "AgX - Base Contrast"; sc.view_settings.exposure = -0.7
    wd = bpy.data.worlds.new("w"); sc.world = wd; wd.use_nodes = True; nt = wd.node_tree; bg = nt.nodes["Background"]
    sk = nt.nodes.new("ShaderNodeTexSky"); sk.sky_type = "NISHITA"; sk.sun_disc = False; sk.sun_elevation = math.radians(14); sk.sun_rotation = math.radians(250); sk.air_density = 1.0; sk.dust_density = 1.0
    nt.links.new(sk.outputs[0], bg.inputs[0]); bg.inputs[1].default_value = .35
    # winter sun, low, from the front-left (lights the -X street face)
    sun = bpy.data.lights.new("sun", "SUN"); sun.energy = 2.0; sun.angle = math.radians(.6); sun.color = (1, .93, .82)
    so = bpy.data.objects.new("sun", sun); so.rotation_euler = (math.radians(66), 0, math.radians(-62)); bpy.context.scene.collection.objects.link(so)
    # snowy ground
    bpy.ops.mesh.primitive_plane_add(size=400, location=(0, 0, 0)); gp = bpy.context.object
    m = bpy.data.materials.new("gnd"); m.use_nodes = True; m.node_tree.nodes["Principled BSDF"].inputs[0].default_value = (.62, .65, .68, 1); m.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = .95
    gp.data.materials.append(m)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); bpy.context.scene.collection.objects.link(cam); sc.camera = cam; cam.data.clip_start = .1; cam.data.clip_end = 3000
    return cam


def tint(ob, col):
    for i, s in enumerate(ob.material_slots):
        if s.material and s.material.name.startswith("M_V_Paint"):
            m = s.material.copy(); m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*col, 1); ob.material_slots[i].material = m
        if s.material and s.material.name.startswith("M_V_Snow"):
            s.material.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = .9


def shoot(cam, eye, tgt, fov, path):
    cam.location = R.ue(eye); cam.rotation_euler = (R.ue(tgt) - R.ue(eye)).to_track_quat("-Z", "Y").to_euler(); cam.data.angle = math.radians(fov)
    bpy.context.scene.render.filepath = path; bpy.ops.render.render(write_still=True); print("RENDERED", path)


def main():
    for base in names:
        reset(); cam = setup(); S, L, H = DIM[base]
        n = R.place(f"SM_VH_{base}_N", (0, 0, 0)); tint(n, PAINT[base])
        s = R.place(f"SM_VH_{base}_S", (0, L + 500, 0)); tint(s, PAINT[base])
        d = max(S, L * .6)
        for tag, off, ob in (("N", 0, n), ("S", L + 500, s)):
            shoot(cam, (-S / 2 - 520, off - L / 2 - 120, 170), (0, off - L * .1, 270), 62, os.path.join(PREVD, f"{base}_near_{tag}.png"))
        shoot(cam, (-S / 2 - 520, L / 2 + 120, 170), (0, 0, 270), 62, os.path.join(PREVD, f"{base}_near_front_N.png")) if False else None
        # 30 m views: N then S from the same distance
        for tag, off in (("N", 0), ("S", L + 500)):
            shoot(cam, (-3000, off - 600, 170), (0, off, H * .5), 28, os.path.join(PREVD, f"{base}_far_{tag}.png"))
        # back/side
        shoot(cam, (S / 2 + 650, -L / 2 - 520, 170), (0, 0, H * .5), 55, os.path.join(PREVD, f"{base}_back_N.png"))
        # low roof / top detail
        shoot(cam, (-S / 2 - 900, -L / 2 - 200, 650), (0, -L * .2, H * .8), 45, os.path.join(PREVD, f"{base}_roof_N.png"))
        bpy.ops.wm.read_factory_settings(use_empty=True)


main()
