"""TERRAIN: builds /Game/Maps/Valley from Art/valley/terrain (tools/valley_heightmap.py + tools/valley_layout.py). Editor commandlet script:

  bash tools/valley_build.sh            # under the shared lock, opens the run copy; writes Saved/valley_build.json

Non-World-Partition level: the whole 7.6 x 6.0 km landscape is always loaded, so the light solver can trace any distance and nothing
streams out from under a beam. Rebuilds the level from scratch each time (landscape import ~1-3 min). Other agents' actors that should
live in the map belong in Art/valley/terrain/valley_layout.json (tools/valley_layout.py): ask TERRAIN, or add a row there.
"""

import json
import os
import time
import traceback

import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
TERRAIN = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Art", "valley", "terrain")  # the real project (ROOT is the run copy)
MAP = "/Game/Maps/Valley"
MAT_DIR = "/Game/Valley/Terrain"
MAT = MAT_DIR + "/M_ValleyTerrain_Placeholder"
REPORT = os.path.join(ROOT, "Saved", "valley_build.json")

assets = unreal.EditorAssetLibrary
edit = unreal.MaterialEditingLibrary
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
report = {"map": MAP, "problems": [], "notes": [], "placed": {}}


def note(text):
    report["notes"].append(text)
    unreal.log("valley_build: " + text)


def problem(text):
    report["problems"].append(text)
    unreal.log_error("valley_build: " + text)


def placeholder_material():
    """Slope/height-tinted stand-in so the terrain reads before ENVART's landscape material exists. ENVART: replace freely."""
    if assets.does_asset_exist(MAT):
        return assets.load_asset(MAT)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    material = tools.create_asset("M_ValleyTerrain_Placeholder", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    normal = edit.create_material_expression(material, unreal.MaterialExpressionVertexNormalWS, -600, 0)
    position = edit.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -600, 200)
    custom = edit.create_material_expression(material, unreal.MaterialExpressionCustom, -300, 0)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property("inputs", [unreal.CustomInput(input_name="N"), unreal.CustomInput(input_name="P")])
    custom.set_editor_property("code", "\n".join([
        "float slope = 1 - saturate(N.z);",
        "float h = P.z * 0.01;",
        "float rock = smoothstep(0.22, 0.40, slope);",
        "float high = smoothstep(150, 500, h);",
        "float n = frac(sin(dot(floor(P.xy / 900), float2(12.9898, 78.233))) * 43758.5453);",
        "float3 ground = lerp(float3(0.15, 0.13, 0.09), float3(0.21, 0.18, 0.12), n);",
        "float3 rockc = lerp(float3(0.17, 0.17, 0.18), float3(0.24, 0.23, 0.22), n);",
        "float3 snow = float3(0.78, 0.80, 0.84);",
        "float snowamt = saturate((1 - rock) * (0.30 + 0.70 * high));",
        "float3 c = lerp(ground, snow, snowamt);",
        "return lerp(c, rockc, rock * (1 - 0.4 * high));",
    ]))
    edit.connect_material_expressions(normal, "", custom, "N")
    edit.connect_material_expressions(position, "", custom, "P")
    edit.connect_material_property(custom, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = edit.create_material_expression(material, unreal.MaterialExpressionConstant, -300, 250)
    rough.set_editor_property("r", 0.9)
    edit.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    edit.recompile_material(material)
    assets.save_loaded_asset(material, False)
    note("made " + MAT)
    return material


def spawn(cls, loc, yaw, label):
    actor = actors.spawn_actor_from_class(cls, unreal.Vector(*[float(v) for v in loc]), unreal.Rotator(0.0, 0.0, float(yaw)))
    if actor and label:
        actor.set_actor_label(label)
    return actor


def enum_value(enum, name):
    snake = "".join(("_" + ch if ch.isupper() and i else ch) for i, ch in enumerate(name)).upper()
    return getattr(enum, snake)


def apply_props(actor, props):
    for key, value in props.items():
        if key == "look_pitch":
            continue
        prop = "".join(("_" + ch.lower() if ch.isupper() and i else ch.lower()) for i, ch in enumerate(key))
        if key == "Type":
            value = enum_value(unreal.DNIHouseType, value)
        elif key == "Paint":
            value = enum_value(unreal.DNIHousePaint, value)
        elif key in ("Kind", "PlotName", "PlayerStartTag"):
            value = unreal.Name(value)
        elif key == "PlotExtent":
            value = unreal.Vector2D(*value)
        elif isinstance(value, list) and len(value) == 3:
            value = unreal.Vector(*[float(v) for v in value])
        elif isinstance(value, list) and len(value) == 2:
            value = unreal.Vector2D(*[float(v) for v in value])
        try:
            actor.set_editor_property(prop, value)
        except Exception as error:  # noqa: BLE001
            problem("%s.%s: %s" % (actor.get_actor_label(), prop, error))


LAYER_INFOS = {}


def paint(land, landscape, prefix):
    """Imports Art/valley/terrain/<prefix><Layer>.png into every target layer the material has (Snow, Rock, Grass, Road, Gravel)."""
    names = [str(n) for n in landscape.get_target_layer_names()]
    done = []
    for name in names:
        path = os.path.join(TERRAIN, "%s%s.png" % (prefix, name))
        if not os.path.exists(path):
            continue
        try:
            info = LAYER_INFOS.get(name)
            if info is None:
                folder = MAT_DIR + "/Layers"
                existing = folder + "/%s_LayerInfo" % name
                info = assets.load_asset(existing) if assets.does_asset_exist(existing) else land.create_target_layer_info(unreal.Name(name), folder)
                LAYER_INFOS[name] = info
            landscape.set_target_layer_info(unreal.Name(name), info)
            land.import_weightmap_from_file(landscape, unreal.Name("Layer"), unreal.Name(name), path.replace("\\", "/"))
            done.append(name)
        except Exception as error:  # noqa: BLE001
            problem("paint %s %s: %s" % (prefix, name, error))
    note("%s painted %s (material layers %s)" % (landscape.get_actor_label(), done, names))


def main():
    t0 = time.time()
    info = json.load(open(os.path.join(TERRAIN, "valley_terrain.json"), encoding="utf-8"))
    layout = json.load(open(os.path.join(TERRAIN, "valley_layout.json"), encoding="utf-8"))
    # ENVART's layered landscape material when it exists, else my slope/height stand-in.
    material = assets.load_asset("/Game/Valley/Env/M_V_Landscape") if assets.does_asset_exist("/Game/Valley/Env/M_V_Landscape") else placeholder_material()
    note("landscape material " + material.get_path_name())

    # Rebuild in place: open the existing map and clear it (deleting the asset fails while it is referenced), else make it.
    if assets.does_asset_exist(MAP):
        if not levels.load_level(MAP):
            problem("load_level failed")
            return
        doomed = [a for a in actors.get_all_level_actors() if not isinstance(a, (unreal.WorldSettings, unreal.Brush))]
        actors.destroy_actors(doomed)
        note("cleared %d actors from the existing map" % len(doomed))
    elif not levels.new_level(MAP, False):
        problem("new_level failed")
        return

    land = unreal.get_editor_subsystem(unreal.LandscapeEditorSubsystem)
    centre = info["center_ue_cm"]
    scale = info["scale"]
    comps = info["components"]
    landscape = land.create_landscape(unreal.Vector(centre[0], centre[1], centre[2]), unreal.Rotator(0, 0, 0),
                                      unreal.Vector(scale[0], scale[1], scale[2]), unreal.IntPoint(comps[0], comps[1]),
                                      info["sections_per_component"], info["quads_per_section"], material)
    landscape.set_actor_label("Valley_Terrain_Kartverket_DTM")
    note("landscape resolution %s after %.0f s" % (land.get_landscape_resolution(landscape), time.time() - t0))
    land.import_heightmap_from_file(landscape, unreal.Name("Layer"), os.path.join(TERRAIN, "valley_height.png").replace("\\", "/"))
    flushed = unreal.DNITerrainTools.flush_landscape(landscape) if hasattr(unreal, "DNITerrainTools") else "no DNITerrainTools"
    paint(land, landscape, "weight_")
    if hasattr(unreal, "DNITerrainTools"):
        unreal.DNITerrainTools.flush_landscape(landscape)
    note("heightmap imported, flushed=%s, %.0f s" % (flushed, time.time() - t0))

    far_json = os.path.join(TERRAIN, "valley_far.json")
    if os.path.exists(far_json):
        far = json.load(open(far_json, encoding="utf-8"))
        fc, fs, fk = far["center_ue_cm"], far["scale"], far["components"]
        backdrop = land.create_landscape(unreal.Vector(fc[0], fc[1], fc[2]), unreal.Rotator(0, 0, 0), unreal.Vector(fs[0], fs[1], fs[2]),
                                         unreal.IntPoint(fk[0], fk[1]), far["sections_per_component"], far["quads_per_section"], material)
        backdrop.set_actor_label("Valley_FarMountains_Kartverket_DTM10")
        land.import_heightmap_from_file(backdrop, unreal.Name("Layer"), os.path.join(TERRAIN, "valley_far_height.png").replace("\\", "/"))
        paint(land, backdrop, "far_weight_")
        if hasattr(unreal, "DNITerrainTools"):
            unreal.DNITerrainTools.flush_landscape(backdrop)
        note("far mountains landscape %s, %.0f s" % (land.get_landscape_resolution(backdrop), time.time() - t0))

    for row in layout["actors"]:
        if row["class"] == "StaticMesh":   # TERRAIN dressing: a plain mesh with pitch/roll
            pr = row["props"]
            mesh = unreal.EditorAssetLibrary.load_asset(pr["Mesh"]) if unreal.EditorAssetLibrary.does_asset_exist(pr["Mesh"]) else None
            if mesh is None:
                problem("no mesh %s: %s skipped" % (pr["Mesh"], row["label"]))
                continue
            actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*[float(v) for v in row["loc"]]),
                                                  unreal.Rotator(float(pr.get("Roll", 0.0)), float(pr.get("Pitch", 0.0)), float(row["yaw"])))
            actor.set_actor_label(row["label"])
            actor.static_mesh_component.set_static_mesh(mesh)
            actor.tags = [unreal.Name("DNIKeepClear")]
            report["placed"]["StaticMesh"] = report["placed"].get("StaticMesh", 0) + 1
            continue
        cls = getattr(unreal, row["class"], None)
        if cls is None:
            problem("no class %s (not compiled yet?): %s skipped" % (row["class"], row["label"]))
            continue
        actor = spawn(cls, row["loc"], row["yaw"], row["label"])
        if not actor:
            problem("spawn failed: " + row["label"])
            continue
        apply_props(actor, row.get("props", {}))
        if row["class"] in ("DNIBuildPlot", "DNICableCar", "DNIValleyHouse", "DNIRidgeCollector", "DNICollectorControl", "DNIValleyMarker"):
            actor.tags = list(actor.tags) + [unreal.Name("DNIKeepClear")]
        report["placed"][row["class"]] = report["placed"].get(row["class"], 0) + 1

    # ENVART's forest (procedural spruce on the slopes): kept off the cable line, the ridge benches, the plots and the town street.
    if hasattr(unreal, "DNIValleyForest"):
        forest = spawn(unreal.DNIValleyForest, (7950, 4350, 0), 0, "ValleyForest")
        try:
            boxes = [unreal.Box(unreal.Vector(*lo), unreal.Vector(*hi)) for lo, hi in layout.get("keep_clear_cm", [])]
            forest.set_editor_property("keep_clear", boxes)
        except Exception as error:  # noqa: BLE001
            problem("forest keep_clear: %s" % error)
        report["placed"]["DNIValleyForest"] = 1

    # TERRAIN: the river Måna (Art/valley/env/river.py), a world-space mesh on the OSM line: place at the origin, no collision.
    river = unreal.EditorAssetLibrary.load_asset("/Game/Valley/Env/Meshes/SM_V_River") if unreal.EditorAssetLibrary.does_asset_exist("/Game/Valley/Env/Meshes/SM_V_River") else None
    if river:
        actor = spawn(unreal.StaticMeshActor, (0, 0, 0), 0, "River_Mana")
        comp = actor.static_mesh_component
        comp.set_static_mesh(river)
        comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        comp.set_editor_property("cast_shadow", False)
        report["placed"]["River"] = 1
    else:
        problem("no SM_V_River yet (run env_mats.sh meshes)")

    # ENVART's sun/sky authority (one per map). Without it the map has no light: fall back to a plain sun + sky so it is never black.
    if hasattr(unreal, "DNIValleyLook"):
        spawn(unreal.DNIValleyLook, (0, 0, 0), 0, "ValleyLook")
        report["placed"]["DNIValleyLook"] = 1
    else:
        problem("no DNIValleyLook class: placed a plain directional light + sky atmosphere + sky light")
        spawn(unreal.DirectionalLight, (0, 0, 100000), 0, "Sun_Fallback")
        spawn(unreal.SkyAtmosphere, (0, 0, 0), 0, "Sky_Fallback")
        spawn(unreal.SkyLight, (0, 0, 0), 0, "SkyLight_Fallback")

    if not levels.save_current_level():
        problem("save failed")
    note("saved %s in %.0f s" % (MAP, time.time() - t0))


try:
    main()
except Exception:  # noqa: BLE001
    problem(traceback.format_exc())
finally:
    with open(REPORT, "w", encoding="utf-8") as handle:
        json.dump(report, handle, indent=1)
