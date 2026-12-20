"""ENVART: import the valley kit (Art/export/valley_env/manifest.json, from houses.py) into /Game/Valley/Env/Meshes and slot the M_V_*
materials by slot name. Complex-as-simple collision (the light solver and the player stop on what they see). Nanite on the
naturalistic (_N) meshes; Nanite fallback keeps half the triangles so collision and light traces keep the shape.
Re-imports only when the FBX is newer than the asset's import stamp (or DNI_ENV_REIMPORT=1)."""
import json, os

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
EXPORT = os.path.join(ROOT, "Art", "export", "valley_env")
DEST = "/Game/Valley/Env/Meshes"
MATS = "/Game/Valley/Env"
STAMPS = os.path.join(ROOT, "Saved", "env_mesh_stamps.json")
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def options():
    ui = unreal.FbxImportUI()
    for key, value in (("import_mesh", True), ("import_as_skeletal", False), ("import_materials", False), ("import_textures", False),
                       ("import_animations", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        ui.set_editor_property(key, value)
    data = ui.static_mesh_import_data
    data.set_editor_property("combine_meshes", True)
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    data.set_editor_property("auto_generate_collision", False)
    data.set_editor_property("generate_lightmap_u_vs", False)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    return ui


def import_all():
    notes = []
    path = os.path.join(EXPORT, "manifest.json")
    if not os.path.isfile(path):
        return ["no valley_env manifest yet"]
    if not assets.does_directory_exist(DEST):
        assets.make_directory(DEST)
    stamps = json.load(open(STAMPS)) if os.path.isfile(STAMPS) else {}
    again = os.environ.get("DNI_ENV_REIMPORT") == "1"
    for entry in json.load(open(path, encoding="utf-8"))["assets"]:
        name = entry["name"]
        fbx = os.path.join(EXPORT, entry["file"])
        if not os.path.isfile(fbx):
            notes.append(f"{name}: FBX missing"); continue
        stamp = f"{os.path.getmtime(fbx):.0f}"
        asset = f"{DEST}/{name}"
        mesh = assets.load_asset(asset) if assets.does_asset_exist(asset) else None
        if mesh is None or again or stamps.get(name) != stamp:
            task = unreal.AssetImportTask()
            for key, value in (("filename", fbx), ("destination_path", DEST), ("destination_name", name), ("automated", True),
                               ("replace_existing", True), ("save", False), ("options", options())):
                task.set_editor_property(key, value)
            tools.import_asset_tasks([task])
            mesh = assets.load_asset(asset)
            if not isinstance(mesh, unreal.StaticMesh):
                notes.append(f"{name}: did not import"); continue
            mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            nanite = mesh.get_editor_property("nanite_settings")
            nanite.set_editor_property("enabled", entry.get("tris", 0) > 4000)
            nanite.set_editor_property("fallback_target", unreal.NaniteFallbackTarget.PERCENT_TRIANGLES)
            nanite.set_editor_property("fallback_percent_triangles", 0.5)
            mesh.set_editor_property("nanite_settings", nanite)
            stamps[name] = stamp
            notes.append(f"imported {name} ({entry.get('tris')} tris)")
        for i, slot in enumerate(mesh.static_materials):
            want = str(slot.material_slot_name).split(".")[0]
            mat = assets.load_asset(f"{MATS}/{want}") if assets.does_asset_exist(f"{MATS}/{want}") else None
            if mat is None:
                notes.append(f"{name}: no material {want}")
            elif slot.material_interface != mat:
                mesh.set_material(i, mat)
        box = mesh.get_bounding_box()
        want = list(entry.get("bounds_min", [])) + list(entry.get("bounds_max", []))
        got = [box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z]
        if want and max(abs(a - b) for a, b in zip(got, want)) > 3.0:
            notes.append(f"{name}: BOUNDS OFF got {[round(v) for v in got]} want {[round(v) for v in want]}")
        assets.save_loaded_asset(mesh, False)
    json.dump(stamps, open(STAMPS, "w"), indent=1)
    return notes


def import_trees():
    """Poly Haven fir_tree_01 split by trees.py -> /Game/Valley/Env/Trees/SM_VT_*. Nanite with area preservation (foliage), no collision."""
    notes = []
    folder = os.path.join(ROOT, "Art", "export", "valley_trees")
    path = os.path.join(folder, "manifest.json")
    if not os.path.isfile(path):
        return ["no valley_trees manifest"]
    dest = "/Game/Valley/Env/Trees"
    if not assets.does_directory_exist(dest):
        assets.make_directory(dest)
    stamps = json.load(open(STAMPS)) if os.path.isfile(STAMPS) else {}
    for entry in json.load(open(path))["assets"]:
        name, fbx = entry["name"], os.path.join(folder, entry["file"])
        asset = f"{dest}/{name}"
        stamp = f"{os.path.getmtime(fbx):.0f}"
        mesh = assets.load_asset(asset) if assets.does_asset_exist(asset) else None
        if mesh is None or stamps.get(name) != stamp or os.environ.get("DNI_ENV_REIMPORT") == "1":
            ui = options()
            ui.static_mesh_import_data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.IGNORE)
            ui.static_mesh_import_data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_COMPUTE_NORMALS)
            task = unreal.AssetImportTask()
            for key, value in (("filename", fbx), ("destination_path", dest), ("destination_name", name), ("automated", True),
                               ("replace_existing", True), ("save", False), ("options", ui)):
                task.set_editor_property(key, value)
            tools.import_asset_tasks([task])
            mesh = assets.load_asset(asset)
            if not isinstance(mesh, unreal.StaticMesh):
                notes.append(f"{name}: did not import"); continue
            stamps[name] = stamp
            notes.append(f"imported {name} ({entry['tris']} tris)")
        # Foliage thins to sticks in the distance unless Nanite voxelises it (CRITIC 23:30: "bare sticks").
        nanite = mesh.get_editor_property("nanite_settings")
        want = unreal.NaniteShapePreservation.VOXELIZE
        if not nanite.get_editor_property("enabled") or nanite.get_editor_property("shape_preservation") != want:
            nanite.set_editor_property("enabled", True)
            nanite.set_editor_property("shape_preservation", want)
            mesh.set_editor_property("nanite_settings", nanite)
            notes.append(f"{name}: Nanite voxelize")
        for i, slot in enumerate(mesh.static_materials):
            want = "M_VT_Twig" if "Twig" in str(slot.material_slot_name) else "M_VT_Bark"
            mat = assets.load_asset(f"{MATS}/{want}")
            if mat and slot.material_interface != mat:
                mesh.set_material(i, mat)
        assets.save_loaded_asset(mesh, False)
    json.dump(stamps, open(STAMPS, "w"), indent=1)
    return notes


def import_props():
    """(TERRAIN) Poly Haven CC0 props (env_mats.PROPS) -> /Game/Valley/Env/Props/SM_VP_<id>, material M_VP_<id>. Parts combined into one
    mesh; simple box collision; no Nanite (a few thousand tris each)."""
    import env_mats
    notes = []
    dest = "/Game/Valley/Env/Props"
    if not assets.does_directory_exist(dest):
        assets.make_directory(dest)
    stamps = json.load(open(STAMPS)) if os.path.isfile(STAMPS) else {}
    for aid in env_mats.PROPS:
        fbx = os.path.join(ROOT, "Art", "sourced", "polyhaven", aid, aid + ".fbx")
        name = "SM_VP_" + aid
        asset = f"{dest}/{name}"
        if not os.path.isfile(fbx):
            notes.append(f"{aid}: no FBX"); continue
        stamp = f"{os.path.getmtime(fbx):.0f}"
        mesh = assets.load_asset(asset) if assets.does_asset_exist(asset) else None
        if mesh is None or stamps.get(name) != stamp or os.environ.get("DNI_ENV_REIMPORT") == "1":
            ui = options()
            ui.static_mesh_import_data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.IGNORE)
            ui.static_mesh_import_data.set_editor_property("auto_generate_collision", True)
            task = unreal.AssetImportTask()
            for key, value in (("filename", fbx), ("destination_path", dest), ("destination_name", name), ("automated", True),
                               ("replace_existing", True), ("save", False), ("options", ui)):
                task.set_editor_property(key, value)
            tools.import_asset_tasks([task])
            mesh = assets.load_asset(asset)
            if not isinstance(mesh, unreal.StaticMesh):
                notes.append(f"{name}: did not import"); continue
            stamps[name] = stamp
            notes.append(f"imported {name}")
        mat = assets.load_asset(f"{MATS}/M_VP_{aid}") if assets.does_asset_exist(f"{MATS}/M_VP_{aid}") else None
        if mat is None:
            notes.append(f"{name}: no material M_VP_{aid}")
        else:
            for i in range(len(mesh.static_materials)):
                mesh.set_material(i, mat)
        box = mesh.get_bounding_box()
        notes.append(f"{name} bounds {[round(v) for v in (box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z)]}")
        assets.save_loaded_asset(mesh, False)
    json.dump(stamps, open(STAMPS, "w"), indent=1)
    return notes
