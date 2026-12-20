"""CRAFT: Blender previews of the hut as ADNIHome assembles it, from fixed cameras (outside, door, inside, eave, base).
usage: blender -b -P preview_craft.py -- <prefix> [cam ...]   -> Screenshots/_agents/CRAFT/blender/<prefix>_<cam>.png
Reads the exported FBX (Art/export/home), so run home.py first. Lighting: dim cool fill + warm lamps, like the cave."""
import os, sys; sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "scripts")); sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import common; common.EXPORT = os.path.join(common.ART, "export", "home")
import home  # registers material hook
import hut  # M_HutWood fallback colour
from common import *
import render as R
R.EXPORT = common.EXPORT
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
prefix = args[0] if args else "hut"
CAMS = {"outside": ((-1050, -420, 165), (0, 0, 150), 70), "door": ((-560, -140, 165), (-262, 10, 110), 60),
        "inside": ((-130, 110, 165), (240, -160, 90), 80), "eave": ((-330, -470, 150), (-200, -330, 250), 60),
        "base": ((-420, -470, 60), (-262, -330, 20), 55), "back": ((900, 650, 250), (0, 0, 150), 60), "roof": ((-300, -900, 700), (-250, -150, 300), 50), "spring": ((-1130, -860, 150), (-880, -700, 50), 55)}
cams = args[1:] or list(CAMS)
reset()
def put(n, loc, yaw=0, s=1):
    try: return R.place(n, loc, yaw, 0, 0, s)
    except Exception as e: print("MISSING", n, e)
put("SM_Home_Deck", (-95, 0, -1)); put("SM_Home_Hut", (0, 0, 0)); put("SM_Home_Bed", (150, -200, 8)); put("SM_Home_Stove", (200, 235, 8))
put("SM_Home_Shelves", (232, 0, 8)); put("SM_Home_Rug", (-20, 0, 8)); put("SM_Home_Workbench", (20, 285, 8), 90)
for p in ((0, 0, 332), (-90, -150, 290), (-90, 150, 290)): put("SM_Home_Lantern", p)
for y in (-250, 250): put("SM_Home_LanternPost", (-430, y, 0))
put("SM_Home_SpringBasin", (-900, -700, 0)); put("SM_Home_Doormat", (-352, 0, 0)); put("SM_Home_Woodpile", (-60, -345, 0), -90); put("SM_Home_FernPot", (-330, -92, 0), 25)
import hut
pw = hut.preview_wood()
for me in bpy.data.meshes:
    for i, mt in enumerate(me.materials):
        if mt and mt.name.startswith(hut.HW): me.materials[i] = pw
sc = bpy.context.scene; sc.render.engine = "BLENDER_EEVEE_NEXT" if "BLENDER_EEVEE_NEXT" in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items] else "BLENDER_EEVEE"
sc.view_settings.view_transform = "AgX" if "AgX" in [i.identifier for i in sc.view_settings.bl_rna.properties["view_transform"].enum_items] else "Filmic"
sc.render.resolution_x, sc.render.resolution_y = 1280, 720
try: sc.eevee.use_gtao = True; sc.eevee.use_shadows = True
except Exception: pass
w = bpy.data.worlds.new("w"); w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (.035, .045, .07, 1); w.node_tree.nodes["Background"].inputs[1].default_value = 1.0; sc.world = w
sun = bpy.data.lights.new("s", "SUN"); sun.energy = 1.2; sun.color = (1, .82, .6); so = bpy.data.objects.new("s", sun); so.rotation_euler = (math.radians(55), 0, math.radians(-60)); sc.collection.objects.link(so)
for i, p in enumerate(((0, 0, 300), (-90, -150, 262), (-90, 150, 262), (-430, -250, 160), (-430, 250, 160), (190, 220, 40))):
    R.light("L%d" % i, "POINT", p, 260 if i == 0 else 120, (1, .62, .32), shadow_soft_size=.06)
outdir = os.path.join(os.path.dirname(common.ART), "Screenshots", "_agents", "CRAFT", "blender"); os.makedirs(outdir, exist_ok=True)
cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); sc.collection.objects.link(co); sc.camera = co
for k in cams:
    eye, at, fov = CAMS[k]; cam.angle = math.radians(fov)
    co.location = R.ue(eye); d = R.ue(at) - co.location; co.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
    sc.render.filepath = os.path.join(outdir, f"{prefix}_{k}.png"); bpy.ops.render.render(write_still=True); print("RENDERED", sc.render.filepath)
