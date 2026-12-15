import bpy,os,json,sys
P="C:/Users/zacpl/Desktop/Daylight Not Included/Art/"
def load(f):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=f,use_custom_normals=True)
    ms=[o for o in bpy.data.objects if o.type=="MESH"]
    vs=[o.matrix_world@v.co for o in ms for v in o.data.vertices]
    lo=[round(min(v[i] for v in vs),3) for i in range(3)];hi=[round(max(v[i] for v in vs),3) for i in range(3)]
    return lo,hi,[(o.name,[round(x,3) for x in o.scale],[round(x,2) for x in o.rotation_euler],[s.name for s in o.material_slots],len(o.data.uv_layers),[c.name for c in o.data.color_attributes]) for o in ms]
mine={a["name"]:a for a in json.load(open(P+"export/character/manifest.json"))["assets"]}
for n in ("SM_F_Boot","SM_F_Head_Round"):
    print("MINE",n,load(P+"export/character/"+n+".fbx"),mine[n]["bounds_min"],mine[n]["bounds_max"])
st=json.load(open(P+"character_astra/manifest.json"))
e=[a for a in st["assets"] if a["name"]=="SM_F_Boot"][0]
print("ST1",load(P+"character_astra/"+e["file"]),e.get("bounds_min"),e.get("bounds_max"))
for n in ("SM_F_Boot","SM_F_BootTop","SM_F_ThighPatch","SM_F_Hand_Grip","SM_F_Hips"):
    print("CARVED",n,load(P+"character_astra/Rig/Carved/FBX/"+n+".fbx"))
