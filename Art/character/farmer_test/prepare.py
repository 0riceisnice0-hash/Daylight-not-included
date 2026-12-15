"""Blender half of the farmer import test: prepare.py -- <copy of character_astra> <output folder>.

The motion file holds bones only, 100 times too large, and Unreal needs a mesh to make a skeleton from. Until Astra's new
export arrives this makes a stand-in: centimetres, Root on top, one tiny mesh weighted to every bone, a few clips.
Also packs each atlas's four grey maps into one picture: R neutral, G occlusion, B roughness, A grime.
"""
import json
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

SOURCE, OUT = sys.argv[sys.argv.index("--") + 1:][:2]
CLIPS = ["Idle", "Jog", "Tomato_Jog", "Heavy_Lift"]


def rig():
    bpy.ops.wm.open_mainfile(filepath=os.path.join(SOURCE, "Rig", "Work", "Actions.blend"))
    body = bpy.data.objects["DNI_Farmer"]
    scene = bpy.context.scene
    missing = [c for c in CLIPS if c not in bpy.data.actions]
    assert not missing, f"clips missing: {missing}"
    for action in list(bpy.data.actions):
        if action.name not in CLIPS:
            bpy.data.actions.remove(action)
    # Metres to centimetres, in the bones and in every moving bone.
    scene.unit_settings.scale_length = 0.01
    body.animation_data.action = None
    body.data.transform(Matrix.Scale(100, 4))
    for action in bpy.data.actions:
        for curve in action.fcurves:
            if curve.data_path.endswith(".location"):
                for key in curve.keyframe_points:
                    key.co.y *= 100
                    key.handle_left.y *= 100
                    key.handle_right.y *= 100
                curve.update()
    for bone in body.pose.bones:
        bone.matrix_basis = Matrix()
    body.data.pose_position = "REST"
    points, faces, owners = [], [], []
    for bone in body.data.bones:
        first = len(points)
        points += [bone.head_local + Vector(v) for v in ((0, 0, 0), (.1, 0, 0), (0, .1, 0), (0, 0, .1))]
        faces += [[first + i for i in f] for f in ((0, 2, 1), (0, 1, 3), (0, 3, 2), (1, 2, 3))]
        owners.append((bone.name, first))
    mesh = bpy.data.meshes.new("SK_Farmer")
    mesh.from_pydata(points, [], faces)
    carrier = bpy.data.objects.new("SK_Farmer", mesh)
    scene.collection.objects.link(carrier)
    for name, first in owners:
        carrier.vertex_groups.new(name=name).add(range(first, first + 4), 1.0, "REPLACE")
    carrier.parent = body
    carrier.modifiers.new("Rig", "ARMATURE").object = body
    # Unreal drops a top node of this name, which leaves Root as the only top bone.
    body.name = "Armature"
    body.data.pose_position = "POSE"
    bpy.context.view_layer.update()
    bpy.ops.object.select_all(action="DESELECT")
    for thing in (body, carrier):
        thing.hide_set(False)
        thing.hide_select = False
        thing.select_set(True)
    assert set(bpy.context.selected_objects) == {body, carrier}, bpy.context.selected_objects
    bpy.context.view_layer.objects.active = body
    path = os.path.join(OUT, "SK_Farmer.fbx")
    body.animation_data.action = bpy.data.actions["Idle"]
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"ARMATURE", "MESH"}, axis_forward="Y", axis_up="Z",
                             apply_scale_options="FBX_SCALE_NONE", add_leaf_bones=False, mesh_smooth_type="FACE", bake_anim=True,
                             bake_anim_use_nla_strips=False, bake_anim_use_all_actions=True, bake_anim_step=1,
                             bake_anim_simplify_factor=0, bake_anim_force_startend_keying=True)
    with open(path, "rb") as handle:
        data = handle.read()
    assert b"Geometry" in data and b"Cluster" in data, "the stand-in mesh or its weights did not export"
    return [bone.name for bone in body.data.bones]


def grey(path):
    image = bpy.data.images.load(path)
    image.colorspace_settings.name = "Non-Color"
    size = tuple(image.size)
    flat = np.empty(size[0] * size[1] * 4, "f")
    image.pixels.foreach_get(flat)
    bpy.data.images.remove(image)
    return size, flat[::4].copy()


def pack():
    """Every atlas, stage 1 and 2, as {name: normal map path}."""
    atlases = {}
    for folder in (os.path.join(SOURCE, "Textures"), os.path.join(SOURCE, "Stage2", "Textures")):
        for file in sorted(os.listdir(folder)):
            if not file.endswith("_Neutral.png"):
                continue
            name = file[:-len("_Neutral.png")]
            layers = [grey(os.path.join(folder, f"{name}_{kind}.png")) for kind in ("Neutral", "AO", "Roughness", "Grime")]
            size = layers[0][0]
            assert all(layer[0] == size for layer in layers), f"{name}: maps differ in size"
            image = bpy.data.images.new(name, *size, alpha=True, is_data=True)
            image.alpha_mode = "CHANNEL_PACKED"
            image.pixels.foreach_set(np.stack([layer[1] for layer in layers], 1).ravel())
            image.filepath_raw = os.path.join(OUT, f"T_F_{name}_Maps.png")
            image.file_format = "PNG"
            image.save()
            bpy.data.images.remove(image)
            atlases[name] = os.path.join(folder, f"{name}_NormalDX.png")
            assert os.path.isfile(atlases[name]), f"{name}: no NormalDX"
    return atlases


bones = rig()
atlases = pack()
with open(os.path.join(OUT, "prepared.json"), "w", encoding="utf-8") as handle:
    json.dump({"bones": bones, "clips": CLIPS, "atlases": atlases}, handle, indent=1)
print("PREPARED", len(bones), "bones,", len(CLIPS), "clips,", len(atlases), "atlases")
