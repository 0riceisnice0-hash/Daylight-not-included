import bpy, sys, math
from mathutils import Matrix, Vector, Euler
P="C:/Users/zacpl/Desktop/Daylight Not Included/Art/export/tools/"
H="C:/Users/zacpl/Desktop/Daylight Not Included/Art/export/character/farmer/"
out=sys.argv[sys.argv.index("--")+1]
F=Matrix.Diagonal((1,-1,1,1))
def ue(M): return Matrix.Scale(0.01,4)@F@M@F@Matrix.Scale(100,4)
def rot(pitch,yaw,roll):
    # UE FRotator to a matrix acting on UE column vectors
    cp,sp,cy,sy,cr,sr=[f(math.radians(a)) for a in (pitch,pitch,yaw,yaw,roll,roll) for f in ()] if False else (math.cos(math.radians(pitch)),math.sin(math.radians(pitch)),math.cos(math.radians(yaw)),math.sin(math.radians(yaw)),math.cos(math.radians(roll)),math.sin(math.radians(roll)))
    X=Vector((cp*cy,cp*sy,sp));Y=Vector((sr*sp*cy-cr*sy,sr*sp*sy+cr*cy,-sr*cp));Z=Vector((-(cr*sp*cy+sr*sy),cy*sr-cr*sp*sy,cr*cp))
    M=Matrix.Identity(4)
    for i in range(3): M[i][0],M[i][1],M[i][2]=X[i],Y[i],Z[i]
    return M
def basis(x,z):
    x=Vector(x).normalized();z=Vector(z);y=z.cross(x).normalized();z=x.cross(y)
    M=Matrix.Identity(4)
    for i in range(3): M[i][0],M[i][1],M[i][2]=x[i],y[i],z[i]
    return M
def load(path,M):
    bpy.ops.import_scene.fbx(filepath=path);ob=bpy.context.selected_objects[0]
    ob.matrix_world=ue(M)@ob.matrix_world
S=1.12;Held=Vector((7.4,0,-3.6))*S
bpy.ops.wm.read_factory_settings(use_empty=True)
for k,(at,p,y) in enumerate((((58,28,-17),0,-10),((58,20,-9),-38,0))):
    off=Matrix.Translation((0,0,200*k))
    Piv=off@Matrix.Translation(at)@rot(p,y,0)
    load(P+"SM_Tool_WateringCan.fbx",Piv@Matrix.Translation((0,0,-35)))
    G=Piv@basis((0,-1,0),(0,0,1))
    R=G.to_3x3();a=G.translation-R@Held
    load(H+"SM_F_Hand_Grip.fbx",Matrix.Translation(a)@R.to_4x4()@Matrix.Diagonal((S,S,S,1)))
sc=bpy.context.scene
sc.world=bpy.data.worlds.new("w");sc.world.color=(0.3,0.3,0.3)
l=bpy.data.objects.new("l",bpy.data.lights.new("l","SUN"));l.data.energy=4;l.rotation_euler=(0.6,0.3,0.4);sc.collection.objects.link(l)
sc.render.engine="BLENDER_EEVEE";sc.render.resolution_x=1280;sc.render.resolution_y=720
for k in range(2):
    cam=bpy.data.objects.new("c",bpy.data.cameras.new("c"));sc.collection.objects.link(cam)
    cam.data.angle=math.radians(85);cam.location=(0,0,2*k)
    cam.rotation_euler=Vector((1,0,0)).to_track_quat('-Z','Y').to_euler()
    sc.camera=cam;sc.render.filepath=f"{out}_{k}.png";bpy.ops.render.render(write_still=True)
