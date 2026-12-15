"""Pictures of the factory kit in Blender, to judge shapes only. usage: blender -b -P preview.py -- [view]"""
import os, sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.argv_keep = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
sys.argv = sys.argv[:sys.argv.index("--")] if "--" in sys.argv else sys.argv
from factory import *
reset(); S = bpy.context.scene; made = {}


def put(n, at=(0, 0, 0), yaw=0, flip=False, scale=1.):
    if n not in made: o = make(n); made[n] = o.data; S.collection.objects.unlink(o)
    o = bpy.data.objects.new(n, made[n]); S.collection.objects.link(o)
    o.location = (at[0] / 100, -at[1] / 100, at[2] / 100); o.rotation_euler = (0, 0, -math.radians(yaw)); o.scale = (scale, -scale if flip else scale, scale); return o


def belt(x, y, yaw, corner=0):
    n = "Corner" if corner else ""; put(f"SM_Fac_Belt{n}Frame", (x, y, 20), yaw, corner > 0); put(f"SM_Fac_Belt{'CornerRubber' if corner else 'Rubber'}", (x, y, 20), yaw, corner > 0); put("SM_Fac_BeltLamp", (x, y, 20), yaw)
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    for a, b, r in ((42, 0, 0), (0, corner * 42, 90) if corner else (-42, 0, 0)): put("SM_Fac_Roller", (x + a * c - b * s, y + a * s + b * c, 46), yaw + r)


for x in (-100, 100, 300):
    for y in (-100, 100):
        put("SM_Fac_Deck", (x, y, 20)); put("SM_Fac_DeckStrip", (x, y, 20))
        for a in (-84, 84):
            for b in (-84, 84): put("SM_Fac_Leg", (x + a, y + b, 6)).scale.z = .1; put("SM_Fac_Foot", (x + a, y + b, 0))
put("SM_Fac_Hopper", (350, 50, 20), 180)
for x in (250, 150, 50): belt(x, 50, 180)
belt(-50, 50, -90, 1); belt(-50, -50, 180, 1)          # two corners, one of each hand would need a third; enough to see both faces
put("SM_Fac_Crate", (-150, -50, 20)); put("SM_Fac_SolarStand", (150, -50, 20), 90); put("SM_Fac_SolarFace", (150, -50, 20), 90); put("SM_Fac_SolarLamp", (150, -50, 20), 90)
L = (-420, -60); put("SM_Fac_LiftBase", (*L, 0)); put("SM_Fac_LiftCage", (L[0], L[1] - 14, 46)); put("SM_Fac_LiftWheel", (L[0], L[1] - 92, 285)); put("SM_Fac_LiftGate", (L[0], L[1] + 60, 164))
put("SM_Fac_LiftTray", (L[0] - 48, L[1] + 82, 84)); put("SM_Fac_LiftBell", (L[0] + 62, L[1] + 82, 84)); put("SM_Fac_LiftChute", (*L, 0)); put("SM_Fac_LiftChute", (*L, 0), 180)
put("SM_Fac_Parcel", (L[0] - 38, L[1] - 30, 48), -40); put("SM_Fac_SeedSack", (L[0] + 5, L[1] - 10, 48)); put("SM_Fac_Parcel", (L[0] + 36, L[1] - 30, 48), 100)
put("SM_Fac_BridgeSection", (300, -420, 20)); put("SM_Fac_BridgeSection", (400, -420, 20)); put("SM_Fac_BridgeBarrier", (270, -420, 20), 0)
m = MB(); lathe(m, [(.02, -8.4), (5, -7), (8.4, 0), (5, 7), (.02, 7)], "M_Tomato", 18); t = m.build("tom")
for x, y in ((220, 46), (180, 53), (130, 49), (60, 52), (-28, 46), (-52, 8), (-80, -52)):
    o = t.copy(); S.collection.objects.link(o); o.location = (x / 100, -y / 100, .62)
t.hide_render = True
rub = mat(RUB).node_tree; tx = rub.nodes.new("ShaderNodeTexImage"); tx.image = bpy.data.images.load(os.path.join(HERE, "textures", "T_Fac_Rubber_BC.png")); rub.links.new(tx.outputs[0], rub.nodes["Principled BSDF"].inputs["Base Color"])
for n, e, c in ((STRIP, 1.2, (1, .45, .08)), (LAMP, 4, (.1, 1, .35))):
    b = mat(n).node_tree.nodes["Principled BSDF"]; b.inputs["Emission Color"].default_value = (*c, 1); b.inputs["Emission Strength"].default_value = e
bpy.ops.mesh.primitive_plane_add(size=30); bpy.context.object.data.materials.append(mat("M_Dirt")); S.world = bpy.data.worlds.new("w"); S.world.use_nodes = True
S.world.node_tree.nodes["Background"].inputs[0].default_value = (.25, .32, .5, 1); S.world.node_tree.nodes["Background"].inputs[1].default_value = .5
for at, e, s, c in (((3, 4, 5), 420, 1.2, (1, .86, .66)), ((-5, -5, 5), 160, 3, (.6, .75, 1)), ((-4, -3, 3), 60, 1, (1, .9, .8))):
    l = bpy.data.lights.new("l", "AREA"); l.energy = e; l.size = s; l.color = c; o = bpy.data.objects.new("l", l); S.collection.objects.link(o); o.location = at
    o.rotation_euler = (Vector((0, 0, .5)) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
VIEWS = {"all": ((520, 560, 420), (-60, -20, 60), 32), "belt": ((120, 230, 120), (60, 20, 50), 35), "lift": ((-330, 300, 165), (-420, -60, 150), 24), "solar": ((210, 330, 150), (150, -50, 100), 40),
         "corner": ((-190, 230, 190), (-40, 10, 50), 35), "hopper": ((420, 300, 210), (340, 50, 80), 40), "bridge": ((80, -260, 200), (320, -420, 60), 35), "side": ((-250, 90, 190), (-420, -60, 80), 28)}
S.render.engine = "CYCLES"; S.cycles.samples = 24; S.cycles.use_denoising = True; S.render.resolution_x, S.render.resolution_y = 1100, 700; S.view_settings.view_transform = "AgX"
cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); S.collection.objects.link(cam); S.camera = cam
out = os.path.join(HERE, "previews"); os.makedirs(out, exist_ok=True)
for n in sys.argv_keep or VIEWS:
    a, b, f = VIEWS[n]; a, b = Vector((a[0], -a[1], a[2])) / 100, Vector((b[0], -b[1], b[2])) / 100
    cam.location = a; cam.rotation_euler = (b - a).to_track_quat("-Z", "Y").to_euler(); cam.data.lens = f; S.render.filepath = os.path.join(out, n + ".png"); bpy.ops.render.render(write_still=True)
