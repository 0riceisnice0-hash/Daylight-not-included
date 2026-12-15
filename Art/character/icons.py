"""Item pictures for the hotbar, bag and shop, rendered from the models the game uses. blender -b --python icons.py -- [names]
-> Art/export/character/ui/T_Icon_<ItemId>.png, 256 px, see-through background."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(os.path.dirname(HERE), "scripts"))
ONLY = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
from common import *
EXP = os.path.join(ART, "export"); OUT = os.path.join(EXP, "character", "ui"); os.makedirs(OUT, exist_ok=True)
FALLBACK.update(M_Splitter_Glass=(.75, .9, 1), M_Fac_Rubber=(.035, .035, .038), M_Fac_Lamp=(.3, 1, .5), M_Fac_Solar=(.02, .05, .16), M_Fac_Strip=(1, .6, .2), M_Gold=(.95, .62, .16), M_Paper=(.93, .87, .74), M_Wax=(.6, .06, .04))


def look(name):
    m = mat(name); b = m.node_tree.nodes["Principled BSDF"]
    if name == "M_Gold": b.inputs["Metallic"].default_value = 1; b.inputs["Roughness"].default_value = .28
    if name == "M_Splitter_Glass": b.inputs["Metallic"].default_value = .6; b.inputs["Roughness"].default_value = .08
    if name == "M_Fac_Solar": b.inputs["Roughness"].default_value = .15
    if name == "M_Fac_Lamp": b.inputs["Emission Color"].default_value = (.2, 1, .4, 1); b.inputs["Emission Strength"].default_value = 2
    return m


def put(area, name, at=(0, 0, 0), yaw=0, pitch=0, roll=0):
    old = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=os.path.join(EXP, area, name + ".fbx"), axis_forward="Y", axis_up="Z")
    o = next(iter(set(bpy.data.objects) - old))
    o.matrix_world = Matrix.Translation((at[0] / 100, -at[1] / 100, at[2] / 100)) @ Matrix.Rotation(-math.radians(yaw), 4, "Z") @ Matrix.Rotation(math.radians(pitch), 4, "Y") @ Matrix.Rotation(math.radians(roll), 4, "X") @ o.matrix_world
    for s in o.material_slots: s.material = look(s.material.name.split(".")[0])


def prim(op, material, **k):
    op(**k); o = bpy.context.object; o.data.materials.append(look(material)); b = o.modifiers.new("b", "BEVEL"); b.width = .006; b.segments = 3; bpy.ops.object.shade_smooth_by_angle(angle=.6); return o


def splitter():
    for n, z in (("Base", 0), ("Body", 150)): put("tools", "SM_Splitter_" + n, (0, 0, z))
    for q in (-64, 64): put("tools", "SM_Splitter_Head", (0, q, 180), q * .3)


def coin():
    for x, y, r, z in ((0, 0, 0, .03), (.02, .015, 0, .09)): prim(bpy.ops.mesh.primitive_cylinder_add, "M_Gold", radius=.3, depth=.055, location=(x, y, z), vertices=64)
    c = prim(bpy.ops.mesh.primitive_cylinder_add, "M_Gold", radius=.3, depth=.055, location=(.2, .02, .34), rotation=(0, math.radians(72), 0), vertices=64)
    t = prim(bpy.ops.mesh.primitive_torus_add, "M_Gold", major_radius=.25, minor_radius=.022, location=(.232, .02, .35), rotation=(0, math.radians(72), 0)); s = prim(bpy.ops.mesh.primitive_uv_sphere_add, "M_Gold", radius=.1, location=(.24, .02, .35)); s.scale = (.5, 1, 1)


def letter():
    prim(bpy.ops.mesh.primitive_cube_add, "M_Paper", size=1, scale=(.03, .84, .58), location=(0, 0, .3))
    f = [(.02, -.42, .59), (.02, .42, .59), (.045, 0, .25)]; me = bpy.data.meshes.new("f"); me.from_pydata(f, [], [(0, 2, 1)]); o = bpy.data.objects.new("f", me); bpy.context.scene.collection.objects.link(o); me.materials.append(look("M_Paper")); m = o.modifiers.new("s", "SOLIDIFY"); m.thickness = .012
    prim(bpy.ops.mesh.primitive_cylinder_add, "M_Wax", radius=.085, depth=.035, location=(.055, 0, .27), rotation=(0, math.pi / 2, 0))


fac = lambda n: (lambda: put("factory/icons", "SM_Fac_Icon_" + n))
# name: (builder, camera yaw round the subject in Unreal degrees, camera pitch)
ICONS = {
    "HandMirror": (lambda: put("tools", "SM_Tool_HandMirror", roll=24), 22, 6), "WateringCan": (lambda: put("tools", "SM_Tool_WateringCan"), 62, 22), "TomatoSeed": (lambda: put("tools", "SM_Tool_SeedPacket", roll=-10), 168, 8),
    "Tomato": (lambda: put("", "SM_Tomato_Fruit", roll=12), 30, 24), "MirrorMount": (lambda: [put("tools", "SM_Mount_" + n, (0, 0, z)) for n, z in (("Base", 0), ("Yoke", 150), ("Panel", 150))], 25, 12), "Splitter": (splitter, 30, 14),
    **{n: (fac(n), y, p) for n, y, p in (("Foundation", 35, 30), ("SolarPanel", 325, 14), ("Conveyor", 40, 28), ("Hopper", 40, 22), ("Crate", 40, 28), ("Footbridge", 50, 22))},
    "Coin": (coin, 18, 20), "Note": (letter, 14, 8), "Lift": (lambda: put("factory", "SM_Fac_LiftBell"), 30, 18)}


def shoot(name, build, yaw, pitch):
    reset(); S = bpy.context.scene; build(); bpy.context.view_layer.update()
    a, p = math.radians(yaw), math.radians(pitch); d = Vector((math.cos(a) * math.cos(p), -math.sin(a) * math.cos(p), math.sin(p)))
    dg = bpy.context.evaluated_depsgraph_get(); P = [o.matrix_world @ v.co for o in S.objects if o.type == "MESH" for v in o.evaluated_get(dg).data.vertices]
    R = (-d).to_track_quat("-Z", "Y").to_matrix(); u, w = R.col[0], R.col[1]; U, W = [q.dot(u) for q in P], [q.dot(w) for q in P]; size = max(max(U) - min(U), max(W) - min(W))
    c = u * (max(U) + min(U)) / 2 + w * (max(W) + min(W)) / 2 + d * (sum(q.dot(d) for q in P) / len(P))
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); S.collection.objects.link(cam); S.camera = cam; cam.data.type = "ORTHO"; cam.data.ortho_scale = size * 1.10; cam.data.clip_start = .001; cam.location = c + d * (size * 4 + 5); cam.rotation_euler = R.to_euler()
    for off, e, s, col in ((u * -1.2 + w * 1.5 + d * 1.6, 95, 1.0, (1, .93, .82)), (u * 1.6 + w * .5 - d * .6, 80, .8, (1, .75, .45)), (u * -1.5 - w * .2 - d * .8, 55, .8, (.65, .82, 1)), (u * .6 - w * .4 + d * 2, 22, 2, (1, 1, 1))):
        l = bpy.data.lights.new("l", "AREA"); l.energy = .8 * e * size * size; l.size = s * size; l.color = col; o = bpy.data.objects.new("l", l); S.collection.objects.link(o); o.location = c + off * size; o.rotation_euler = (c - o.location).to_track_quat("-Z", "Y").to_euler()
    S.world = bpy.data.worlds.new("w"); S.world.use_nodes = True; nt = S.world.node_tree; g = nt.nodes.new("ShaderNodeTexGradient"); t = nt.nodes.new("ShaderNodeTexCoord"); mp = nt.nodes.new("ShaderNodeMapping"); mp.inputs["Rotation"].default_value = (0, math.radians(90), 0); mp.inputs["Location"].default_value = (.5, 0, 0)
    ramp = nt.nodes.new("ShaderNodeValToRGB"); ramp.color_ramp.elements[0].color = (.75, .86, .95, 1); ramp.color_ramp.elements[1].color = (.20, .22, .27, 1); nt.links.new(t.outputs["Generated"], mp.inputs[0]); nt.links.new(mp.outputs[0], g.inputs[0]); nt.links.new(g.outputs[0], ramp.inputs[0]); nt.links.new(ramp.outputs[0], nt.nodes["Background"].inputs[0]); nt.nodes["Background"].inputs[1].default_value = .8
    S.render.engine = "CYCLES"; S.cycles.samples = 96; S.cycles.use_denoising = True; S.render.film_transparent = True; S.render.resolution_x = S.render.resolution_y = 256; S.view_settings.view_transform = "Standard"; S.render.image_settings.color_mode = "RGBA"
    S.render.filepath = os.path.join(OUT, f"T_Icon_{name}.png"); bpy.ops.render.render(write_still=True)


for n, v in ICONS.items():
    if not ONLY or n in ONLY: shoot(n, *v)
