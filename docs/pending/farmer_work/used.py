import bpy, os, json
F="C:/Users/zacpl/Desktop/Daylight Not Included/Art/export/character/farmer/"
res={}
for f in sorted(os.listdir(F)):
    if not f.endswith(".fbx"): continue
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=F+f)
    o=[o for o in bpy.data.objects if o.type=="MESH"][0]
    used=sorted({p.material_index for p in o.data.polygons})
    names=[s.material.name.split(".")[0] if s.material else None for s in o.material_slots]
    res[f[:-4]]={"all":names,"used":[names[i] for i in used]}
print("USED",json.dumps({k:v for k,v in res.items() if v["all"]!=v["used"]}))
json.dump(res,open("used.json","w"))
