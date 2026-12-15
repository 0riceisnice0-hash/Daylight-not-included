"""Unreal half of the farmer import test; run by run.sh in a scratch project. Writes result.json and, if it can, pose.png.

Everything goes to /Game/FarmerTest. Checks the skeleton, the clips against Astra's own numbers, every part's size and slots,
the packed maps and the recolouring, then puts the parts on the bones of one jog frame.
"""
import json
import os
import traceback

import unreal

PROJECT, SOURCE, OUT = (os.environ[k].replace("\\", "/") for k in ("DNI_FARMER_PROJECT", "DNI_FARMER_SOURCE", "DNI_FARMER_OUT"))
HOME = "/Game/FarmerTest"
assets = unreal.EditorAssetLibrary
edit = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
maths = unreal.MathLibrary
checks = []

# bone: part. Left limbs are the right ones mirrored.
ONCE = {"Hips": ["Hips"], "TorsoShape": ["Torso"], "Neck": ["Head_Round", "Mouth_Smile", "Hair_Curls_Hat", "Hat_Beanie"]}
SIDES = {"Eye": "Eye", "Lid": "Lid", "Brow": "Brow", "UpperArmShape": "UpperArm", "ForearmShape": "Forearm", "Hand": "Hand_Relaxed",
         "ThighShape": "Thigh", "ShinShape": "Shin", "Boot": "Boot"}


def check(name, good, detail=""):
    checks.append({"check": name, "passed": bool(good), "detail": str(detail)})
    (unreal.log if good else unreal.log_error)(f"[farmer test] {'PASS' if good else 'FAIL'} {name} {detail}")


def linear(code):
    v = [int(code[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return unreal.LinearColor(*[x / 12.92 if x <= .04045 else ((x + .055) / 1.055) ** 2.4 for x in v], 1)


def bring(source, name, options=None):
    task = unreal.AssetImportTask()
    for key, value in (("filename", source), ("destination_path", HOME), ("destination_name", name), ("automated", True), ("replace_existing", True), ("save", False)):
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    return assets.load_asset(f"{HOME}/{name}")


def rig():
    ui = unreal.FbxImportUI()
    for key, value in (("import_mesh", True), ("import_as_skeletal", True), ("import_animations", True), ("import_materials", False), ("import_textures", False),
                       ("create_physics_asset", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)):
        ui.set_editor_property(key, value)
    made = bring(f"{OUT}/SK_Farmer.fbx", "SK_Farmer", ui)
    check("skeletal mesh", isinstance(made, unreal.SkeletalMesh), made)
    clips = {}
    for path in assets.list_assets(HOME, recursive=True):
        thing = assets.load_asset(path)
        if isinstance(thing, unreal.AnimSequence):
            clips[thing.get_name()] = thing
    return made, clips


def component_pose(clip, parents, seconds):
    """Bone transforms relative to the actor, worked out from the clip's own local ones."""
    done = {}

    def place(bone):
        if bone not in done:
            local = unreal.AnimationLibrary.get_bone_pose_for_time(clip, bone, seconds, False)
            parent = parents[bone]
            done[bone] = maths.compose_transforms(local, place(parent)) if parent else local
        return done[bone]

    for bone in parents:
        place(bone)
    return done


def compare(clips, prepared):
    with open(f"{SOURCE}/Rig/Motion/index.json", encoding="utf-8") as handle:
        index = json.load(handle)
    parents = index["parents"]
    check("bones match index.json", set(prepared["bones"]) == set(parents), f"{len(prepared['bones'])} bones")
    pose = None
    for name in prepared["clips"]:
        found = [c for key, c in clips.items() if key == name or key.endswith("_" + name) or key.endswith("|" + name)]
        # "Jog" would also find "Tomato_Jog"; the shortest name is the plain one.
        clip = min(found, key=lambda c: len(c.get_name())) if found else None
        if not clip:
            check(f"{name}: imported", False, sorted(clips))
            continue
        frames = next(c["frames"] for c in index["clips"] if c["name"] == name)
        length = clip.get_play_length()
        check(f"{name}: length", abs(length - frames / index["fps"]) < .02, f"{length:.3f} s, wanted {frames / index['fps']:.3f}")
        with open(f"{SOURCE}/Rig/Motion/{name}.json", encoding="utf-8") as handle:
            wanted = json.load(handle)
        away, turned, scaled, where = 0., 0., 0., ""
        for frame in sorted({0, frames // 4, frames // 2}):
            got = component_pose(clip, parents, frame / index["fps"])
            for bone, rows in zip(wanted["order"], wanted["component3x4"][frame]):
                t = got[bone]
                miss = max(abs(a - b) for a, b in zip((t.translation.x, t.translation.y, t.translation.z), (rows[3], rows[7], rows[11])))
                if miss > away:
                    away, where = miss, f"{bone} at frame {frame}"
                for axis, column in ((unreal.Vector(1, 0, 0), 0), (unreal.Vector(0, 0, 1), 2)):
                    want = unreal.Vector(rows[column], rows[4 + column], rows[8 + column])
                    size = want.length()
                    have = t.rotation.rotate_vector(axis)
                    turned = max(turned, max(abs(a * size - b) for a, b in ((have.x, want.x), (have.y, want.y), (have.z, want.z))))
                    scaled = max(scaled, abs((t.scale3d.x if column == 0 else t.scale3d.z) - size))
        check(f"{name}: bones where Astra has them", away < .2, f"worst {away:.3f} cm, {where}")
        check(f"{name}: bones turned the same way", turned < .02, f"worst {turned:.4f}")
        check(f"{name}: stretch kept", scaled < .02, f"worst {scaled:.4f}")
        if name == "Jog":
            pose = component_pose(clip, parents, 9 / index["fps"])
    return pose


def master(maps, normal):
    made = tools.create_asset("M_FarmerClay", HOME, unreal.Material, unreal.MaterialFactoryNew())
    made.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)

    def node(cls, x, y, **props):
        expression = edit.create_material_expression(made, cls, x, y)
        for key, value in props.items():
            expression.set_editor_property(key, value)
        return expression

    tint = node(unreal.MaterialExpressionVectorParameter, -900, -200, parameter_name="Tint", default_value=unreal.LinearColor(.5, .5, .5, 1))
    pack = node(unreal.MaterialExpressionTextureSampleParameter2D, -900, 100, parameter_name="Maps", texture=maps, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    bump = node(unreal.MaterialExpressionTextureSampleParameter2D, -900, 400, parameter_name="Bump", texture=normal, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    fade = node(unreal.MaterialExpressionScalarParameter, -900, 700, parameter_name="Fade", default_value=1.)
    # Astra's recipe: neutral x colour, occlusion at 62%, then towards dirt.
    colour = node(unreal.MaterialExpressionCustom, -400, 0, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="Farmer colour",
                  code="float3 C = Tint * RGB.r * lerp(1.0, RGB.g, 0.62);\nreturn lerp(C, float3(0.16, 0.085, 0.036), Dirt * 0.85);")
    pins = []
    for name in ("Tint", "RGB", "Dirt"):
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    colour.set_editor_property("inputs", pins)
    solid = node(unreal.MaterialExpressionMaterialFunctionCall, -400, 700)
    dither = assets.load_asset("/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA")
    solid.set_material_function(dither)
    names = [str(n) for n in edit.get_material_expression_input_names(solid)]
    threshold = next((n for n in names if "alpha" in n.lower()), names[0] if names else "")
    P = unreal.MaterialProperty
    wired = [edit.connect_material_expressions(tint, "", colour, "Tint"), edit.connect_material_expressions(pack, "RGB", colour, "RGB"),
             edit.connect_material_expressions(pack, "A", colour, "Dirt"), edit.connect_material_expressions(fade, "", solid, threshold),
             edit.connect_material_property(colour, "", P.MP_BASE_COLOR), edit.connect_material_property(pack, "B", P.MP_ROUGHNESS),
             edit.connect_material_property(bump, "RGB", P.MP_NORMAL), edit.connect_material_property(solid, "", P.MP_OPACITY_MASK)]
    edit.recompile_material(made)
    check("material wired", all(wired), wired)
    return made


def textures(prepared):
    C = unreal.TextureCompressionSettings
    made = {}
    for atlas, normal in prepared["atlases"].items():
        pair = []
        for source, name, compression in ((f"{OUT}/T_F_{atlas}_Maps.png", f"T_F_{atlas}_Maps", C.TC_BC7), (normal, f"T_F_{atlas}_N", C.TC_NORMALMAP)):
            picture = bring(source, name)
            if isinstance(picture, unreal.Texture2D):
                picture.set_editor_property("srgb", False)
                picture.set_editor_property("compression_settings", compression)
            pair.append(picture)
        made[atlas] = pair
    bad = [a for a, pair in made.items() if not all(isinstance(t, unreal.Texture2D) for t in pair)]
    check("textures", not bad, f"{len(made)} atlases, failed: {bad}")
    return made


def parts(pictures):
    ui = unreal.FbxImportUI()
    for key, value in (("import_mesh", True), ("import_as_skeletal", False), ("import_materials", False), ("import_textures", False), ("import_animations", False),
                       ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        ui.set_editor_property(key, value)
    for key, value in (("combine_meshes", True), ("auto_generate_collision", False), ("generate_lightmap_u_vs", False),
                       ("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)):
        ui.static_mesh_import_data.set_editor_property(key, value)
    tints, entries = {}, []
    for folder in ("", "/Stage2"):
        with open(f"{SOURCE}{folder}/manifest.json", encoding="utf-8") as handle:
            manifest = json.load(handle)
        tints.update(manifest["preview_sRGB"])
        entries += [(f"{SOURCE}{folder}/{e['file']}", e) for e in manifest["assets"]]
    parent = master(*next(iter(pictures.values())))
    made, skins, bad = {}, {}, []
    for source, entry in entries:
        part = bring(source, entry["name"], ui)
        if not isinstance(part, unreal.StaticMesh):
            bad.append(f"{entry['name']} did not import")
            continue
        box = part.get_bounding_box()
        got = (box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z)
        off = max(abs(a - b) for a, b in zip(got, entry["bounds_min"] + entry["bounds_max"]))
        if off > .2:
            bad.append(f"{entry['name']} size off by {off:.2f} cm")
        slots = [str(s.material_slot_name) for s in part.static_materials]
        if set(slots) != set(entry["materials"]):
            bad.append(f"{entry['name']} slots {slots}")
        for number, slot in enumerate(slots):
            key = (entry["atlas"], slot)
            if key not in skins:
                skin = tools.create_asset(f"MI_{entry['atlas']}_{slot}", HOME, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
                edit.set_material_instance_parent(skin, parent)
                colour = tints.get(slot.replace("M_Clay_", ""))
                if colour is None:
                    bad.append(f"no preview colour for {slot}")
                edit.set_material_instance_vector_parameter_value(skin, "Tint", linear(colour or "FF00FF"))
                edit.set_material_instance_texture_parameter_value(skin, "Maps", pictures[entry["atlas"]][0])
                edit.set_material_instance_texture_parameter_value(skin, "Bump", pictures[entry["atlas"]][1])
                edit.update_material_instance(skin)
                skins[key] = skin
            part.set_material(number, skins[key])
        made[entry["name"][len("SM_F_"):]] = part
    check("parts: size and slots", not bad, f"{len(made)} of {len(entries)}; {bad}")
    sample = skins.get(("Workwear", "M_Clay_Cloth"))
    if sample:
        edit.set_material_instance_vector_parameter_value(sample, "Tint", linear("3A536E"))
        now = edit.get_material_instance_vector_parameter_value(sample, "Tint")
        check("recolouring", abs(now.b - linear("3A536E").b) < .001, "dungarees set to denim")
    return made


def picture(made, pose):
    """Best effort: a commandlet may not be able to draw, and that says nothing about the import."""
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).new_level(f"{HOME}/L_FarmerTest")
    mounts = [(bone, name, 1) for bone, names in ONCE.items() for name in names]
    for bone, name in SIDES.items():
        for side, sign in (("_R", 1), ("_L", -1)):
            mounts.append((bone + side, "ThighPatch" if (name, side) == ("Thigh", "_L") else name, 1 if name in ("Eye", "Lid") else sign))
    low, high = 1e9, -1e9
    for bone, name, sign in mounts:
        actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector())
        actor.static_mesh_component.set_static_mesh(made[name])
        actor.set_actor_transform(maths.compose_transforms(unreal.Transform(scale=unreal.Vector(1, sign, 1)), pose[bone]), False, False)
        centre, half = actor.get_actor_bounds(False)
        low, high = min(low, centre.z - half.z), max(high, centre.z + half.z)
    check("assembled on the bones", -3 < low < 5 and 135 < high < 165, f"{len(mounts)} parts, from {low:.1f} to {high:.1f} cm")
    try:
        for turn, power in ((unreal.Rotator(pitch=-35, yaw=140), 6.), (unreal.Rotator(pitch=-20, yaw=-130), 2.)):
            sun = actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 300), turn)
            sun.light_component.set_editor_property("intensity", power)
        eye = unreal.Vector(330, -190, 110)
        camera = actors.spawn_actor_from_class(unreal.SceneCapture2D, eye, maths.find_look_at_rotation(eye, unreal.Vector(0, 0, 76)))
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        target = unreal.RenderingLibrary.create_render_target2d(world, 1000, 1000, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
        lens = camera.capture_component2d
        lens.set_editor_property("texture_target", target)
        lens.set_editor_property("fov_angle", 35.)
        lens.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        for _ in range(4):
            lens.capture_scene()
        unreal.RenderingLibrary.export_render_target(world, target, OUT, "pose.png")
    except Exception:
        unreal.log_warning("[farmer test] no picture: " + traceback.format_exc())


def main():
    here = os.path.normcase(os.path.abspath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())))
    if here != os.path.normcase(os.path.abspath(PROJECT)):
        raise RuntimeError(f"open project is {here}, expected {PROJECT}")
    if assets.does_directory_exist(HOME):
        assets.delete_directory(HOME)
    assets.make_directory(HOME)
    with open(f"{OUT}/prepared.json", encoding="utf-8") as handle:
        prepared = json.load(handle)
    _, clips = rig()
    pose = compare(clips, prepared)
    made = parts(textures(prepared))
    if pose:
        picture(made, pose)


try:
    main()
except Exception:
    check("ran to the end", False, traceback.format_exc())
with open(f"{OUT}/result.json", "w", encoding="utf-8") as out:
    json.dump({"passed": bool(checks) and all(c["passed"] for c in checks), "checks": checks, "picture": os.path.isfile(f"{OUT}/pose.png")}, out, indent=1)
