"""ENVART: split Poly Haven's fir_tree_01 (CC0, Art/sourced/polyhaven/fir_tree_01/SOURCE.json) into single trees for Unreal.
The FBX holds three firs side by side (a 4.2M tris, b 2.3M, c 0.5M). We keep b and c (a is too heavy to scatter), each moved to the
origin (trunk base at 0,0,0), as Art/export/valley_trees/SM_VT_Fir01b.fbx / SM_VT_Fir01c.fbx. Materials: *twig* -> M_VT_Twig, the rest
-> M_VT_Bark. usage: blender -b -P Art/valley/env/trees.py"""
import os, json, bpy
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
SRC = os.path.join(ROOT, "Art", "sourced", "polyhaven", "fir_tree_01", "fir_tree_01.fbx")
OUT = os.path.join(ROOT, "Art", "export", "valley_trees")
os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SRC)
twig, bark = bpy.data.materials.new("M_VT_Twig"), bpy.data.materials.new("M_VT_Bark")
made = []
for key, name in (("_b_", "SM_VT_Fir01b"), ("_c_", "SM_VT_Fir01c")):
    ob = next(o for o in bpy.context.scene.objects if o.type == "MESH" and key in o.name)
    for i, slot in enumerate(ob.material_slots):
        slot.material = twig if "twig" in (slot.material.name if slot.material else "") else bark
    # merge duplicate slots
    bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); bpy.context.view_layer.objects.active = ob
    bpy.ops.object.material_slot_remove_unused()
    ob.location = (0, 0, 0)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    ob.name = name
    fn = os.path.join(OUT, name + ".fbx")
    bpy.ops.export_scene.fbx(filepath=fn, use_selection=True, object_types={"MESH"}, axis_forward="Y", axis_up="Z", bake_space_transform=True,
                             apply_scale_options="FBX_SCALE_NONE", mesh_smooth_type="FACE", use_tspace=False, bake_anim=False, path_mode="STRIP")
    made.append(dict(name=name, file=name + ".fbx", tris=sum(len(p.vertices) - 2 for p in ob.data.polygons),
                     dims_m=[round(v, 2) for v in ob.dimensions], materials=[s.material.name for s in ob.material_slots]))
    print("EXPORT", made[-1])
json.dump({"source": "polyhaven fir_tree_01 (CC0)", "assets": made}, open(os.path.join(OUT, "manifest.json"), "w"), indent=1)
