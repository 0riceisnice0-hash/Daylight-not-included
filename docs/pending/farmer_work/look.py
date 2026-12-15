import bpy, struct, json, sys, os, math
import numpy as np
from mathutils import Matrix, Quaternion, Vector
ST="C:/Users/zacpl/AppData/Local/Temp/claude/s/575876036419/scratchpad/farmer/stage/"
args=sys.argv[sys.argv.index("--")+1:]
clip_name, frame, outpng = args[0], int(args[1]), args[2]
view = args[3] if len(args)>3 else "front"
d=open(ST+"Content/Story/FarmerMotion.bin","rb").read()
assert d[:4]==b"DNFM"; ver,fps,nb,nc=struct.unpack_from("<IHHH",d,4); o=14
bones=[];parents=[]
for i in range(nb):
    l=d[o];o+=1;bones.append(d[o:o+l].decode());o+=l;parents.append(struct.unpack_from("<h",d,o)[0]);o+=2
clips={}
for c in range(nc):
    l=d[o];o+=1;name=d[o:o+l].decode();o+=l;loop,nf,ne=struct.unpack_from("<BHB",d,o);o+=4
    for e in range(ne):
        l=d[o];o+=1+l+2
    ctrl=[struct.unpack_from("<4B",d,o+4*f) for f in range(nf)];o+=4*nf
    data=np.frombuffer(d,dtype="<i2",count=nf*nb*10,offset=o).reshape(nf,nb,10);o+=nf*nb*20
    clips[name]=(ctrl,data)
assert o==len(d)
ctrl,data=clips[clip_name]
F=Matrix.Diagonal((1,-1,1,1))
comp=[]
for b in range(nb):
    t=data[frame,b,:3]/100;q=data[frame,b,3:7]/32767;s=data[frame,b,7:]/4096
    M=Matrix.Translation(Vector(t))@Quaternion((q[3],q[0],q[1],q[2])).to_matrix().to_4x4()@Matrix.Diagonal((*s,1))
    comp.append(comp[parents[b]]@M if parents[b]>=0 else M)
C={bones[i]:comp[i] for i in range(nb)}
man=json.load(open(ST+"Art/export/character/farmer/manifest.json"))
poses=["Relaxed","Grip","Flat","Pinch","Point"]
bpy.ops.wm.read_factory_settings(use_empty=True)
cols=man["colours_sRGB"]
def mat(slot):
    m=bpy.data.materials.get(slot)
    if m: return m
    m=bpy.data.materials.new(slot);m.use_nodes=True
    c=cols.get(slot.replace("M_Clay_",""),"ff00ff");m.node_tree.nodes["Principled BSDF"].inputs[0].default_value=(*[(int(c[i:i+2],16)/255)**2.2 for i in (0,2,4)],1)
    return m
want={"Head_Round","Hair_Curls_Hat","Hat_Beanie","Mouth_Smile","Whiskers_Moustache"}
for a in man["assets"]:
    n=a["name"][5:]
    if a["bones"]==["Neck"] and n not in want: continue
    if n.startswith("Hand_"):
        pass
    for bone in a["bones"]:
        if n.startswith("Hand_"):
            side=0 if bone.endswith("_R") else 1
            if poses[ctrl[frame][side]]!=n[5:]: continue
        bpy.ops.import_scene.fbx(filepath=ST+"Art/export/character/farmer/"+a["file"])
        ob=bpy.context.selected_objects[0]
        for s in ob.material_slots: s.material=mat(s.material.name.split(".")[0])
        mirror = bone.endswith("_L") and not bone.startswith(("Eye","Lid"))
        Mi=Matrix.Diagonal((1,-1 if mirror else 1,1,1))
        Mu=C[bone]@Mi
        ob.matrix_world=Matrix.Scale(0.01,4)@F@Mu@F@Matrix.Scale(100,4)@ob.matrix_world
sc=bpy.context.scene
cam=bpy.data.objects.new("c",bpy.data.cameras.new("c"));sc.collection.objects.link(cam)
pos={"front":(3.6,-1.2,1.0),"side":(0.2,-3.8,1.0),"back":(-3.5,1.3,1.0)}[view]
cam.location=pos;cam.data.lens=60
dirv=Vector((0,0,0.78))-Vector(pos);cam.rotation_euler=dirv.to_track_quat('-Z','Y').to_euler();sc.camera=cam
for r,e in (((0.7,0.2,0.5),5),((-0.5,0.8,0.3),2)):
    l=bpy.data.objects.new("l",bpy.data.lights.new("l","SUN"));l.data.energy=e;l.rotation_euler=r;sc.collection.objects.link(l)
sc.world=bpy.data.worlds.new("w");sc.world.color=(0.2,0.2,0.2)
sc.render.engine="BLENDER_EEVEE";sc.render.resolution_x=700;sc.render.resolution_y=900;sc.render.filepath=outpng
bpy.ops.render.render(write_still=True)
