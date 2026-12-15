"""Contact sheets of the exported tools. usage: blender -b -P Art/tools/preview.py -- <out folder>"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(os.path.dirname(HERE), "scripts"))
from common import *
SRC = os.path.join(ART, "export", "tools"); OUT = sys.argv[-1]
FALLBACK.update(M_Marker_Water=(.05, .45, 1), M_Marker_Sun=(1, .6, .05), M_Marker_Ripe=(.95, .05, .03), M_Marker_Leaf=(.1, .7, .12), M_Splitter_Glass=(.75, .9, 1))
reset(); S = bpy.context.scene


def put(name, loc, yaw=0):
    bpy.ops.object.select_all(action="DESELECT"); bpy.ops.import_scene.fbx(filepath=os.path.join(SRC, name + ".fbx"), axis_forward="Y", axis_up="Z")
    o = bpy.context.selected_objects[0]; o.matrix_world = Matrix.Translation((loc[0] / 100, -loc[1] / 100, loc[2] / 100)) @ Matrix.Rotation(-math.radians(yaw), 4, "Z") @ o.matrix_world
    for i, s in enumerate(o.material_slots): s.material = mat(s.material.name.split(".")[0])


# yaw 180 shows the side that faces the player (-X)
for k, (n, z, yaw) in enumerate((("SM_Tool_HandMirror", 40, 0), ("SM_Tool_HandMirror", 40, 180), ("SM_Tool_WateringCan", 0, 60), ("SM_Tool_SeedPacket", 0, 180), ("SM_Marker_Drop", 10, 0), ("SM_Marker_Sun", 10, 0), ("SM_SeedHole", 0, 0), ("SM_Marker_Ripe", 25, 0))):
    put(n, (0, -190 + [0, 75, 145, 185, 205, 220, 245, 212][k], z), yaw)
for y, yaw in ((0, 20), (220, 200)): [put(n, (-1000, y, z), yaw) for n, z in (("SM_Mount_Base", 0), ("SM_Mount_Yoke", 150), ("SM_Mount_Panel", 150))]
[put(n, (-1000, 440 + y, z), 25) for n, y, z in (("SM_Splitter_Base", 0, 0), ("SM_Splitter_Body", 0, 150))]
c, s = math.cos(math.radians(25)), math.sin(math.radians(25))
for q in (-64, 64): put("SM_Splitter_Head", (-1000 - s * q, 440 + c * q, 180), 25 + q * .3)
bpy.ops.mesh.primitive_plane_add(size=60); S.world = bpy.data.worlds.new("w"); S.world.use_nodes = True; S.world.node_tree.nodes["Background"].inputs[0].default_value = (.35, .4, .5, 1)
l = bpy.data.lights.new("s", "SUN"); l.energy = 3; o = bpy.data.objects.new("s", l); o.rotation_euler = (.7, .5, 0); S.collection.objects.link(o)
cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); S.collection.objects.link(cam); S.camera = cam
S.render.engine = "CYCLES"; S.cycles.samples = 24; S.cycles.use_denoising = True; S.render.resolution_x, S.render.resolution_y = 1500, 620
for n, at, to, f in (("hand", (330, -55, 90), (0, -55, 28), 34), ("stands", (-380, 220, 190), (-1000, 220, 100), 40)):
    d = Vector(((to[0] - at[0]), -(to[1] - at[1]), to[2] - at[2])); cam.location = (at[0] / 100, -at[1] / 100, at[2] / 100); cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler(); cam.data.lens = f
    S.render.filepath = os.path.join(OUT, f"tools_{n}.png"); bpy.ops.render.render(write_still=True)
