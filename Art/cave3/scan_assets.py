"""CAVE v5: scanned (Poly Haven CC0) rock + ground for the Hollow, inside Unreal. Runs in two ways:
  - every level build: Art/cave3/ue_import.py calls import_all() and hands SLOTS to build_level (M_Hollow_Rock/Floor -> scanned);
    tools/level_world.py calls place(ctx-less) to put the scanned rock models in the map.
  - fast patch (no full level build): tools/cave_patch.sh runs Art/cave3/scan_patch.py: import_all(), set the cave meshes' materials,
    re-place the scanned rocks in Hollow_Try, save. ~1-2 min.
Placements: Art/cave3/scan_placements.json (written by hand / by Art/cave3/scan_place.py). Sources: Art/sourced/polyhaven/<id>/SOURCE.json.
"""
import json, os, sys, hashlib
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SRC = os.path.join(ROOT, "Art", "sourced", "polyhaven")
DEST = "/Game/Sourced"
MAT = "/Game/Materials/HollowScan"
MPC = "/Game/Materials/Light/MPC_DNI_Light"
PLACEMENTS = os.path.join(HERE, "scan_placements.json")
STAMPS = os.path.join(ROOT, "Saved", "cave_scan_stamps.json")
MAT_VERSION = "v5.4"

assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
edit = unreal.MaterialEditingLibrary

ROCK_TEX = {"RockD": ("rock_face_03", "diff"), "RockN": ("rock_face_03", "nor_dx"), "RockA": ("rock_face_03", "arm"),
            "LayerD": ("cliff_side", "diff"), "TrailD": ("rocky_trail", "diff"), "TrailN": ("rocky_trail", "nor_dx")}
FLOOR_TEX = {"GroundD": ("rock_ground", "diff"), "GroundN": ("rock_ground", "nor_dx"), "GroundA": ("rock_ground", "arm"),
             "TrailD": ("rocky_trail", "diff"), "TrailN": ("rocky_trail", "nor_dx"), "RockD": ("rock_face_03", "diff")}
MODELS = ["namaqualand_cliff_01", "namaqualand_cliff_02", "rock_face_01", "rock_face_02",
          "namaqualand_boulder_02", "namaqualand_boulder_04", "namaqualand_boulder_05"]

SLOTS = {"M_Hollow_Rock": f"{MAT}/M_ScanRock", "M_Hollow_Floor": f"{MAT}/M_ScanFloor"}
LOG = []


def log(text):
    LOG.append(text)
    unreal.log(f"cave_scan: {text}")


def _stamps():
    try:
        return json.load(open(STAMPS))
    except Exception:
        return {}


def _save_stamps(s):
    os.makedirs(os.path.dirname(STAMPS), exist_ok=True)
    json.dump(s, open(STAMPS, "w"), indent=1)


def _digest(*parts):
    h = hashlib.md5()
    for p in parts:
        if isinstance(p, str) and os.path.isfile(p):
            h.update(open(p, "rb").read())
        else:
            h.update(repr(p).encode())
    return h.hexdigest()


def _import(source, folder, name, options=None):
    task = unreal.AssetImportTask()
    for key, value in (("filename", source), ("destination_path", folder), ("destination_name", name),
                       ("automated", True), ("replace_existing", True), ("save", True)):
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    return assets.load_asset(f"{folder}/{name}")


def _tex_file(aid, kind):
    for sub in ("", "textures"):
        for res in ("2k", "1k", "4k"):
            p = os.path.join(SRC, aid, sub, f"{aid}_{kind}_{res}.jpg")
            if os.path.isfile(p):
                return p
    return None


def texture(aid, kind, stamps):
    name = f"T_{aid}_{kind}"
    folder = f"{DEST}/{aid}"
    path = f"{folder}/{name}"
    src = _tex_file(aid, kind)
    if src is None:
        raise RuntimeError(f"missing source texture {aid} {kind} (python tools/fetch_asset.py {aid})")
    stamp = _digest("tex3" if aid in MODELS else "tex2", os.path.getsize(src), src.rsplit(os.sep, 1)[-1])
    if stamps.get(path) == stamp and assets.does_asset_exist(path):
        return assets.load_asset(path)
    tex = _import(src, folder, name)
    if tex is None:
        raise RuntimeError(f"texture {src} did not import")
    tex.set_editor_property("srgb", kind == "diff")
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
    if aid in MODELS:   # VRAM (8 GB card over budget): the models' own maps only add cavities and fine normals: 1k is plenty
        tex.set_editor_property("max_texture_size", 1024)
    assets.save_loaded_asset(tex, False)
    stamps[path] = stamp
    log(f"imported {name}")
    return tex


# ---------------------------------------------------------------- materials

def _node(m, cls, x, y, **props):
    n = edit.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def _link(a, ao, b, bi):
    if not edit.connect_material_expressions(a, ao, b, bi):
        raise RuntimeError(f"could not connect {a.get_name()}.{ao} -> {b.get_name()}.{bi}")


def _prop(e, out, p):
    if not edit.connect_material_property(e, out, p):
        raise RuntimeError(f"could not connect {e.get_name()}.{out} -> {p}")


def _open(name):
    path = f"{MAT}/{name}"
    if assets.does_asset_exist(path):
        m = assets.load_asset(path)
        edit.delete_all_material_expressions(m)
    else:
        m = tools.create_asset(name, MAT, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("tangent_space_normal", False)
    return m


def _near(m, cls, y):
    p = _node(m, cls, -1500, y)
    t = _node(m, unreal.MaterialExpressionTruncateLWC, -1300, y)
    _link(p, "", t, "")
    return t


def _custom(m, title, code, pins, outputs):
    F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
    c = _node(m, unreal.MaterialExpressionCustom, -400, 0, code=code.strip(), description=title,
              output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ins = []
    for name, _, _ in pins:
        i = unreal.CustomInput(); i.set_editor_property("input_name", name); ins.append(i)
    c.set_editor_property("inputs", ins)
    outs = []
    for name, kind in outputs:
        o = unreal.CustomOutput(); o.set_editor_property("output_name", name); o.set_editor_property("output_type", F3 if kind == 3 else F1); outs.append(o)
    c.set_editor_property("additional_outputs", outs)
    for name, src, out in pins:
        _link(src, out, c, name)
    return c


def _texobj(m, tex, y):
    st = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if tex.get_editor_property("srgb") else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
    return _node(m, unreal.MaterialExpressionTextureObject, -900, y, texture=tex, sampler_type=st)


def _const(m, v, y):
    return _node(m, unreal.MaterialExpressionConstant, -900, y, r=float(v))


def _scalar(m, name, v, y):
    return _node(m, unreal.MaterialExpressionScalarParameter, -900, y, parameter_name=name, default_value=float(v))


def _finish(m, nanite=True):
    if nanite:
        edit.set_base_material_usage(m, unreal.MaterialUsage.MATUSAGE_NANITE)
    for flag in ("used_with_instanced_static_meshes", "used_with_nanite"):
        try:
            m.set_editor_property(flag, True)
        except Exception:
            pass
    edit.recompile_material(m)
    assets.save_loaded_asset(m, False)
    log(f"built {m.get_path_name()}")


def _rock_material(name, texs, prop):
    """prop=True: the scanned-model version (its own normal map + albedo cavities through UV0, Prop=1)."""
    import importlib
    sys.path.insert(0, HERE)
    import scan_hlsl; importlib.reload(scan_hlsl)
    m = _open(name)
    P = unreal.MaterialProperty
    pins = [("WorldPos", _near(m, unreal.MaterialExpressionWorldPosition, -900), ""),
            ("Normal", _node(m, unreal.MaterialExpressionVertexNormalWS, -900, -780), "")]
    paint = _node(m, unreal.MaterialExpressionVertexColor, -1300, -660)
    joined = _node(m, unreal.MaterialExpressionAppendVector, -1100, -660)
    _link(paint, "", joined, "A"); _link(paint, "A", joined, "B")
    if prop:
        white = _node(m, unreal.MaterialExpressionConstant4Vector, -1300, -660, constant=unreal.LinearColor(1, 0, 0, 0))
        pins.append(("Paint", white, ""))
    else:
        pins.append(("Paint", joined, ""))
    if prop:
        pins.append(("Prop", _const(m, 1.0, -540), ""))
        nor = _node(m, unreal.MaterialExpressionTextureSampleParameter2D, -1500, -420, parameter_name="PropNormal",
                    sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, texture=texs["_PropN"])
        tw = _node(m, unreal.MaterialExpressionTransform, -1200, -420)
        tw.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_TANGENT)
        tw.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        _link(nor, "RGB", tw, "")
        pins.append(("PropN", tw, ""))
        dif = _node(m, unreal.MaterialExpressionTextureSampleParameter2D, -1500, -300, parameter_name="PropDiffuse",
                    sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, texture=texs["_PropD"])
        pins.append(("PropD", dif, "RGB"))
    else:
        pins.append(("Prop", _const(m, 0.0, -540), ""))
        pins.append(("PropN", _node(m, unreal.MaterialExpressionVertexNormalWS, -900, -420), ""))
        pins.append(("PropD", _node(m, unreal.MaterialExpressionConstant3Vector, -900, -300, constant=unreal.LinearColor(0.5, 0.5, 0.5, 1)), ""))
    pins.append(("Bright", _scalar(m, "Bright", 1.0, -180), ""))
    pins.append(("FloorZ", _scalar(m, "FloorZ", 0.0, -60), ""))
    y = 60
    for pin in scan_hlsl.ROCK_TEX:
        pins.append((pin, _texobj(m, texs[pin], y), "")); y += 120
    c = _custom(m, "DNI scanned rock", scan_hlsl.SCAN_ROCK_HLSL, pins, [("Roughness", 1), ("Occlusion", 1), ("WorldNormal", 3)])
    _prop(c, "", P.MP_BASE_COLOR); _prop(c, "Roughness", P.MP_ROUGHNESS); _prop(c, "Occlusion", P.MP_AMBIENT_OCCLUSION)
    _prop(c, "WorldNormal", P.MP_NORMAL)
    _finish(m)
    return m


def _floor_material(texs):
    import importlib
    sys.path.insert(0, HERE)
    import scan_hlsl; importlib.reload(scan_hlsl)
    m = _open("M_ScanFloor")
    P = unreal.MaterialProperty
    pins = [("WorldPos", _near(m, unreal.MaterialExpressionWorldPosition, -900), ""),
            ("Normal", _node(m, unreal.MaterialExpressionVertexNormalWS, -900, -780), "")]
    paint = _node(m, unreal.MaterialExpressionVertexColor, -1300, -660)
    joined = _node(m, unreal.MaterialExpressionAppendVector, -1100, -660)
    _link(paint, "", joined, "A"); _link(paint, "A", joined, "B")
    pins.append(("Paint", joined, ""))
    mpc = assets.load_asset(MPC)
    y = -540
    for name in ("GridOn", "GridRadius", "GridCentre", "HomeMin", "HomeMax", "SunspotCentre", "SunspotRadii"):
        pins.append((name, _node(m, unreal.MaterialExpressionCollectionParameter, -900, y, collection=mpc, parameter_name=name), "")); y += 100
    for pin in scan_hlsl.FLOOR_TEX:
        pins.append((pin, _texobj(m, texs[pin], y), "")); y += 120
    c = _custom(m, "DNI scanned floor", scan_hlsl.SCAN_FLOOR_HLSL, pins, [("Roughness", 1), ("Occlusion", 1), ("Emissive", 3), ("WorldNormal", 3)])
    _prop(c, "", P.MP_BASE_COLOR); _prop(c, "Roughness", P.MP_ROUGHNESS); _prop(c, "Occlusion", P.MP_AMBIENT_OCCLUSION)
    _prop(c, "Emissive", P.MP_EMISSIVE_COLOR); _prop(c, "WorldNormal", P.MP_NORMAL)
    _finish(m)
    return m


# ---------------------------------------------------------------- models

def _mesh_options():
    ui = unreal.FbxImportUI()
    for k, v in (("import_mesh", True), ("import_as_skeletal", False), ("import_materials", False), ("import_textures", False),
                 ("import_animations", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        ui.set_editor_property(k, v)
    d = ui.static_mesh_import_data
    d.set_editor_property("combine_meshes", True)
    d.set_editor_property("auto_generate_collision", False)
    d.set_editor_property("generate_lightmap_u_vs", False)
    d.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    return ui


def model(aid, stamps, material):
    name = f"SM_{aid}"
    folder = f"{DEST}/{aid}"
    path = f"{folder}/{name}"
    src = os.path.join(SRC, aid, f"{aid}.fbx")
    stamp = _digest("mesh2", os.path.getsize(src))
    if stamps.get(path) == stamp and assets.does_asset_exist(path):
        mesh = assets.load_asset(path)
    else:
        mesh = _import(src, folder, name, _mesh_options())
        if not isinstance(mesh, unreal.StaticMesh):
            raise RuntimeError(f"{aid} did not import as a static mesh")
        mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        ns = mesh.get_editor_property("nanite_settings")
        ns.set_editor_property("enabled", True)
        ns.set_editor_property("fallback_target", unreal.NaniteFallbackTarget.PERCENT_TRIANGLES)
        ns.set_editor_property("fallback_percent_triangles", 0.06)
        mesh.set_editor_property("nanite_settings", ns)
        stamps[path] = stamp
        log(f"imported {name} (Nanite)")
    for i in range(len(mesh.static_materials)):
        if mesh.get_material(i) != material:
            mesh.set_material(i, material)
    assets.save_loaded_asset(mesh, False)
    return mesh


def _instance(aid, parent, stamps):
    name = f"MI_Scan_{aid}"
    path = f"{MAT}/{name}"
    mi = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(name, MAT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    edit.set_material_instance_parent(mi, parent)
    edit.set_material_instance_texture_parameter_value(mi, "PropNormal", texture(aid, "nor_dx", stamps))
    edit.set_material_instance_texture_parameter_value(mi, "PropDiffuse", texture(aid, "diff", stamps))
    assets.save_loaded_asset(mi, False)
    return mi


def import_all():
    """Textures, the three scanned materials, the rock models. Idempotent (stamps in Saved/cave_scan_stamps.json). Returns {aid: mesh}."""
    for f in (DEST, MAT):
        if not assets.does_directory_exist(f):
            assets.make_directory(f)
    stamps = _stamps()
    try:
        rock_t = {pin: texture(aid, kind, stamps) for pin, (aid, kind) in ROCK_TEX.items()}
        floor_t = {pin: texture(aid, kind, stamps) for pin, (aid, kind) in FLOOR_TEX.items()}
        mstamp = _digest(MAT_VERSION, os.path.join(HERE, "scan_hlsl.py"), os.path.join(HERE, "scan_assets.py"), os.path.join(ROOT, "tools", "cave_surfaces.py"))
        fresh = stamps.get("__materials__") == mstamp and all(assets.does_asset_exist(f"{MAT}/{n}") for n in ("M_ScanRock", "M_ScanFloor", "M_ScanRockProp"))
        if not fresh:
            _rock_material("M_ScanRock", rock_t, False)
            prop_t = dict(rock_t); prop_t["_PropN"] = texture(MODELS[0], "nor_dx", stamps); prop_t["_PropD"] = texture(MODELS[0], "diff", stamps)
            _rock_material("M_ScanRockProp", prop_t, True)
            _floor_material(floor_t)
            stamps["__materials__"] = mstamp
        parent = assets.load_asset(f"{MAT}/M_ScanRockProp")
        meshes = {}
        for aid in MODELS:
            if not os.path.isfile(os.path.join(SRC, aid, f"{aid}.fbx")):
                log(f"model {aid} not fetched: skipped"); continue
            meshes[aid] = model(aid, stamps, _instance(aid, parent, stamps))
    finally:
        _save_stamps(stamps)
    return meshes


def set_cave_materials():
    """Point the cave meshes' slots at the scanned materials directly (the fast patch; a full level build does it through SLOTS)."""
    for path in assets.list_assets("/Game/Meshes", recursive=False):
        name = path.rsplit("/", 1)[-1].split(".")[0]
        if not name.startswith("SM_Hollow_"):
            continue
        mesh = assets.load_asset(path.split(".")[0])
        changed = False
        for i, slot in enumerate(mesh.static_materials):
            want = SLOTS.get(str(slot.material_slot_name).split(".")[0])
            if want:
                mat = assets.load_asset(want)
                if mesh.get_material(i) != mat:
                    mesh.set_material(i, mat); changed = True
        if changed:
            assets.save_loaded_asset(mesh, False)
            log(f"{name}: scanned materials set")


def placements():
    try:
        return json.load(open(PLACEMENTS))["rocks"]
    except Exception as exc:
        log(f"no placements: {exc}")
        return []


def place(meshes=None):
    """Spawn the scanned rocks in the open level. Removes earlier ones (label prefix Scan_)."""
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for a in actors.get_all_level_actors():
        if a.get_actor_label().startswith("Scan_"):
            actors.destroy_actor(a)
    n = 0
    for k, r in enumerate(placements()):
        aid = r["id"]
        mesh = (meshes or {}).get(aid) or assets.load_asset(f"{DEST}/{aid}/SM_{aid}")
        if mesh is None:
            log(f"placement {k}: no mesh {aid}"); continue
        loc = unreal.Vector(*r["at"])
        rot = unreal.Rotator(roll=r.get("roll", 0.0), pitch=r.get("pitch", 0.0), yaw=r.get("yaw", 0.0))
        a = actors.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot)
        a.set_actor_label(f"Scan_{k:02d}_{aid}")
        c = a.static_mesh_component
        c.set_static_mesh(mesh)
        s = r.get("scale", 1.0)
        a.set_actor_scale3d(unreal.Vector(*s) if isinstance(s, list) else unreal.Vector(s, s, s))
        c.set_collision_profile_name("BlockAll" if r.get("solid", True) else "NoCollision")
        c.set_editor_property("mobility", unreal.ComponentMobility.STATIC)
        n += 1
    log(f"placed {n} scanned rocks")
    return n
