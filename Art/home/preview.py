"""Blender preview of the home set assembled as ADNIHome places it. usage: blender -b -P preview.py -- view  (hut|cat|mirror|lift|dress)"""
import os, sys; sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "scripts")); sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import common; common.EXPORT = os.path.join(common.ART, "export", "home")
import home  # registers material hook
from common import *
import render as R
R.EXPORT = common.EXPORT
view = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "hut"
reset()
def put(n, loc, yaw=0, s=1): return R.place(n, loc, yaw, 0, 0, s)
if view in ("hut", "all"):
    put("SM_Home_Hut", (0, 0, 0)); put("SM_Home_Bed", (150, -200, 8)); put("SM_Home_Stove", (200, 235, 8)); put("SM_Home_Shelves", (243, 0, 8)); put("SM_Home_Rug", (-20, 0, 8))
    put("SM_Home_Workbench", (20, 285, 8), 90); put("SM_Home_OrderBoard", (-340, -230, 0)); put("SM_Home_Mailbox", (-360, 250, 0)); put("SM_Home_Lantern", (0, 0, 332)); put("SM_Home_Lantern", (-150, 100, 262))
    put("SM_Home_LanternPost", (-420, 0, 0))
    for i in range(-5, 6): put("SM_Home_FenceSeg", (-600, i * 100, 0))
    put("SM_Home_Cat_Body", (-20, 60, 8)); put("SM_Home_Cat_Head", (4, 60, 32)); put("SM_Home_Cat_Tail", (-44, 60, 22)); put("SM_Home_Cat_Eyes", (4, 60, 32))
    put("SM_Home_Moss_B", (0, 0, 0)); 
cams = {"hut": ((-900, -500, 330), (0, 0, 130), 70), "hutin": ((-300, 40, 190), (150, 0, 100), 85), "cat": ((60, 100, 50), (-20, 60, 25), 40)}
if view == "cat":
    put("SM_Home_Cat_Body", (0, 0, 0)); put("SM_Home_Cat_Head", (24, 0, 24)); put("SM_Home_Cat_Tail", (-24, 0, 14)); put("SM_Home_Cat_Eyes", (24, 0, 24)); cams["cat"] = ((80, 90, 60), (0, 0, 22), 45)
if view == "mirror":
    put("SM_Home_PerfectMirror_Stand", (0, 0, 0)); put("SM_Home_PerfectMirror_Panel", (0, 0, 300)); cams["mirror"] = ((1300, -700, 350), (0, 0, 250), 55)
if view == "lift":
    put("SM_Home_LiftFrame", (0, 0, 0)); put("SM_Home_LiftCage", (0, 0, 20)); put("SM_Home_Pulley", (0, 0, 300)); put("SM_Home_ChuteBin", (-420, 0, 0)); put("SM_Home_SpringBasin", (-300, 330, 0)); cams["lift"] = ((-800, -500, 300), (-150, 100, 120), 60)
if view == "dress":
    for i, n in enumerate(("Moss_A", "Moss_B", "Roots_A", "Roots_B", "Glowcap_A", "Glowcap_B", "Crystal_A", "Crystal_C", "ShaftTop")): put("SM_Home_" + n, (i * 90, 0, 60 if "Roots" not in n else 150))
    cams["dress"] = ((350, -500, 120), (350, 0, 40), 50)
sc = bpy.context.scene; sc.render.engine = "BLENDER_EEVEE_NEXT" if "BLENDER_EEVEE_NEXT" in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items] else "BLENDER_EEVEE"
sc.view_settings.view_transform = "Standard"; sc.render.resolution_x, sc.render.resolution_y = 1280, 720
w = bpy.data.worlds.new("w"); w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (.09, .1, .14, 1); sc.world = w
sun = bpy.data.lights.new("s", "SUN"); sun.energy = 0.5; so = bpy.data.objects.new("s", sun); so.rotation_euler = (.7, .3, .5); sc.collection.objects.link(so)
for i, p in enumerate(((0, 0, 300), (-150, 100, 240), (-420, 0, 190), (150, -200, 120), (200, 235, 60))): R.light("L%d" % i, "POINT", p, 200, (1, .75, .5), shadow_soft_size=.1)
key = view if view in cams else "hut"
cam = bpy.data.cameras.new("c"); cam.angle = math.radians(cams[key][2]); co = bpy.data.objects.new("c", cam); sc.collection.objects.link(co); sc.camera = co
co.location = R.ue(cams[key][0]); d = R.ue(cams[key][1]) - co.location; co.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
out = os.path.join(os.path.dirname(os.path.dirname(HERE if False else os.path.dirname(os.path.abspath(__file__)))), "Screenshots", "_agents", "HOME", f"blender {view}.png")
sc.render.filepath = out; bpy.ops.render.render(write_still=True); print("RENDERED", out)
