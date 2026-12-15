import bpy, sys
from mathutils import Matrix, Vector
P="C:/Users/zacpl/Desktop/Daylight Not Included/Art/export/tools/"
H="C:/Users/zacpl/AppData/Local/Temp/claude/s/575876036419/scratchpad/farmer/stage/Art/export/character/farmer/"
out=sys.argv[sys.argv.index("--")+1]
F=Matrix.Diagonal((1,-1,1,1))
def ue(M): return Matrix.Scale(0.01,4)@F@M@F@Matrix.Scale(100,4)
def basis(x,z,at):
    x=Vector(x).normalized();z=Vector(z);y=z.cross(x).normalized();z=x.cross(y)
    M=Matrix.Identity(4)
    for i in range(3): M[i][0],M[i][1],M[i][2],M[i][3]=x[i],y[i],z[i],at[i]
    return M
def load(path,M,mat=None):
    bpy.ops.import_scene.fbx(filepath=path);ob=bpy.context.selected_objects[0]
    ob.matrix_world=ue(M)@ob.matrix_world
    return ob
bpy.ops.wm.read_factory_settings(use_empty=True)
S=1.12;Held=Vector((7.4,0,-3.6))*S
# Mirror: tool at origin; grip in tool space; can: pivot at (60,0,0), mesh 35 below, grip at pivot fingers -Y back up.
for tool,toolM,G in (("SM_Tool_HandMirror",Matrix.Identity(4),basis((1,0,0),(0,1,0),(-6,-13,-2))),
                     ("SM_Tool_WateringCan",Matrix.Translation((60,0,-35)),basis((0,-1,0),(0,0,1),(60,0,0)))):
    load(P+tool+".fbx",toolM)
    R=G.to_3x3();at=G.translation-R@Held
    M=Matrix.Translation(at)@R.to_4x4()@Matrix.Diagonal((S,S,S,1))
    load(H+"SM_F_Hand_Grip.fbx",M)
sc=bpy.context.scene
for name,pos,look in (("a",(-40,-60,25),(10,-6,-6)),("b",(30,-40,40),(60,0,-5))):
    cam=bpy.data.objects.new(name,bpy.data.cameras.new(name));sc.collection.objects.link(cam);cam.data.lens=50
    p=Vector((pos[0],-pos[1],pos[2]))/100;l=Vector((look[0],-look[1],look[2]))/100
    cam.location=p;cam.rotation_euler=(l-p).to_track_quat('-Z','Y').to_euler()
l=bpy.data.objects.new("l",bpy.data.lights.new("l","SUN"));l.data.energy=4;l.rotation_euler=(0.6,0.3,0.4);sc.collection.objects.link(l)
sc.world=bpy.data.worlds.new("w");sc.world.color=(0.25,0.25,0.25)
sc.render.engine="BLENDER_EEVEE";sc.render.resolution_x=640;sc.render.resolution_y=480
for name in("a","b"):
    sc.camera=bpy.data.objects[name];sc.render.filepath=out+"_"+name+".png";bpy.ops.render.render(write_still=True)
