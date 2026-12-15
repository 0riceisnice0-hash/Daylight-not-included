import bpy,sys
for n in ("Hopper","SolarFace","LiftChute","Crate"):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=sys.argv[-1]+"/SM_Fac_%s.fbx"%n)
    v=[o.matrix_world@x.co for o in bpy.data.objects if o.type=='MESH' for x in o.data.vertices]
    k=100 if max(abs(p.x) for p in v)<5 else 1
    v=[(p.x*k,p.y*k,p.z*k) for p in v]
    for a in (0,1):
        for s in (1,-1):
            o=[p for p in v if p[a]*s>50]
            if o: print("M",n,"xy"[a],s,"overhang",round(max(p[a]*s for p in o),1),"z",round(min(p[2] for p in o),1),round(max(p[2] for p in o),1))
