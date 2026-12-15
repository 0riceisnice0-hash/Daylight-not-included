"""Quick workbench contact sheet of the exported crop meshes (vertex colour), for a sanity check before the engine.
usage: blender -b -P preview.py -- out.png Crop"""
import os, sys, math
import bpy
from mathutils import Vector
HERE = os.path.dirname(os.path.abspath(__file__)); EXP = os.path.join(os.path.dirname(HERE), "export", "crops")
A = sys.argv[sys.argv.index("--") + 1:]
out, crop = A[0], A[1]
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene; sc.render.engine = "BLENDER_WORKBENCH"
sc.display.shading.color_type = "VERTEX"; sc.display.shading.light = "STUDIO"; sc.display.shading.show_cavity = False
sc.render.resolution_x, sc.render.resolution_y = 1800, 700; sc.render.film_transparent = False
sc.world = bpy.data.worlds.new("w"); sc.world.color = (.18, .17, .2)
names = [f"SM_{crop}_S{i}" for i in range(4)] + [f"SM_{crop}_Fruit", f"SM_{crop}_Belt"]
x = 0
for n in names:
    p = os.path.join(EXP, n + ".fbx")
    if not os.path.exists(p): continue
    before = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=p, axis_forward="Y", axis_up="Z", colors_type="LINEAR")
    for o in set(bpy.data.objects) - before:
        if o.type == "MESH":
            o.location = (x, 0, 0)
            for ca in o.data.color_attributes: pass
    x += .55 if "Fruit" not in n and "Belt" not in n else .35
cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam
cam.data.type = "ORTHO"; cam.data.ortho_scale = x + .3
cam.location = (x / 2 - .2, -3, .22); cam.rotation_euler = (math.radians(86), 0, 0)
sc.render.filepath = out; bpy.ops.render.render(write_still=True)
