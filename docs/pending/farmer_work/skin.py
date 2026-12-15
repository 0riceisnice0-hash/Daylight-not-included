import bpy, sys, math
from mathutils import Vector
H="C:/Users/zacpl/Desktop/Daylight Not Included/Art/export/character/farmer/"
T="C:/Users/zacpl/Desktop/Daylight Not Included/Art/character_astra/Rig/Carved/Textures/"
out=sys.argv[sys.argv.index("--")+1]
bpy.ops.wm.read_factory_settings(use_empty=True)
def srgb(h): return [((int(h[i:i+2],16)/255+.055)/1.055)**2.4 for i in (0,2,4)]
def mat(name,atlas,tint,ao,grime):
    m=bpy.data.materials.new(name);m.use_nodes=True;nt=m.node_tree;N=nt.nodes;L=nt.links
    b=N["Principled BSDF"]
    def tex(kind,nc=True):
        t=N.new("ShaderNodeTexImage");t.image=bpy.data.images.load(T+f"{atlas}_{kind}.png",check_existing=True);t.image.colorspace_settings.name="Non-Color";return t
    n,a,g,r,nm=tex("Neutral"),tex("AO"),tex("Grime"),tex("Roughness"),tex("NormalGL")
    c=N.new("ShaderNodeRGB");c.outputs[0].default_value=(*tint,1)
    m1=N.new("ShaderNodeMix");m1.data_type="RGBA";m1.blend_type="MULTIPLY";m1.inputs[0].default_value=1
    L.new(c.outputs[0],m1.inputs[6]);L.new(n.outputs[0],m1.inputs[7])
    aom=N.new("ShaderNodeMix");aom.data_type="FLOAT";aom.inputs[0].default_value=ao;aom.inputs[2].default_value=1;L.new(a.outputs[0],aom.inputs[3])
    m2=N.new("ShaderNodeMix");m2.data_type="RGBA";m2.blend_type="MULTIPLY";m2.inputs[0].default_value=1
    L.new(m1.outputs[2],m2.inputs[6]);L.new(aom.outputs[0],m2.inputs[7])
    gm=N.new("ShaderNodeMath");gm.operation="MULTIPLY";gm.inputs[1].default_value=grime;L.new(g.outputs[0],gm.inputs[0])
    m3=N.new("ShaderNodeMix");m3.data_type="RGBA";L.new(gm.outputs[0],m3.inputs[0]);L.new(m2.outputs[2],m3.inputs[6]);m3.inputs[7].default_value=(.16,.085,.036,1)
    L.new(m3.outputs[2],b.inputs["Base Color"]);L.new(r.outputs[0],b.inputs["Roughness"])
    nmap=N.new("ShaderNodeNormalMap");L.new(nm.outputs[0],nmap.inputs[1]);L.new(nmap.outputs[0],b.inputs["Normal"])
    return m
V=[("A now: Sand, AO .62, grime .45","DDA27A",.62,.45),("B Astra skin","D78C60",.62,.45),("C Astra skin, AO 1, grime .75","D78C60",1.,.75),("D Sand, AO 1, grime .75","DDA27A",1.,.75)]
for k,(label,hexc,ao,gr) in enumerate(V):
    for part,atlas,dx in (("SM_F_Head_Round","Face",0),("SM_F_Hand_Relaxed","Hands",0.3)):
        bpy.ops.import_scene.fbx(filepath=H+part+".fbx",use_custom_normals=True);ob=bpy.context.selected_objects[0]
        ob.location=(0,(k-1.5)*0.5+dx*0, 0 if atlas=="Face" else -0.25)
        m=mat(f"{part}{k}",atlas,srgb(hexc),ao,gr)
        for s in ob.material_slots:
            if "Skin" in s.material.name: s.material=m
            elif "Hair" in s.material.name: s.material=mat(f"h{k}{part}",atlas,srgb("4A2F22"),ao,gr)
            elif "Nail" in s.material.name: s.material=mat(f"n{k}{part}",atlas,srgb("E9BC9C"),ao,gr)
        if atlas=="Hands": ob.location.x=0.08
sc=bpy.context.scene
cam=bpy.data.objects.new("c",bpy.data.cameras.new("c"));sc.collection.objects.link(cam);cam.data.type="ORTHO";cam.data.ortho_scale=2.1
cam.location=(2,0,0.05);cam.rotation_euler=(math.radians(90),0,math.radians(90));sc.camera=cam
for r,e,c in (((0.9,0.1,0.9),3.0,(1,.85,.65)),((-0.6,0.9,-1.2),0.5,(.6,.7,1))):
    l=bpy.data.objects.new("l",bpy.data.lights.new("l","SUN"));l.data.energy=e;l.data.color=c;l.rotation_euler=r;sc.collection.objects.link(l)
sc.world=bpy.data.worlds.new("w");sc.world.color=(0.04,0.04,0.045)
sc.view_settings.view_transform="AgX" if "AgX" in [i.name for i in bpy.types.ColorManagedViewSettings.bl_rna.properties["view_transform"].enum_items] else "Filmic"
sc.render.engine="BLENDER_EEVEE";sc.render.resolution_x=1600;sc.render.resolution_y=600;sc.render.filepath=out
bpy.ops.render.render(write_still=True)
