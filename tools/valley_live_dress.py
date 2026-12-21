"""TERRAIN: push layout changes into the LIVE editor (docs/PROCESS_V5.md 'LIVE EDITOR') instead of a full rebuild.
  python tools/live.py run tools/valley_live_dress.py actors    re-place the dressing (StaticMesh rows), the river, and move markers/plots
                                                                  to their valley_layout.json spots (only TERRAIN's actors; nothing else)
  python tools/live.py run tools/valley_live_dress.py paint     re-import the weightmaps (summer layers) on both landscapes (~30-60 s)
Then `python tools/live.py save`. Reads Art/valley/terrain/valley_layout.json (python -I tools/valley_layout.py writes it).
"""
import json
import os
import sys

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TERRAIN = os.path.join(ROOT, "Art", "valley", "terrain")
assets = unreal.EditorAssetLibrary
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
layout = json.load(open(os.path.join(TERRAIN, "valley_layout.json"), encoding="utf-8"))
mode = sys.argv[1] if len(sys.argv) > 1 else "actors"
out = []


def by_label():
    return {a.get_actor_label(): a for a in actors.get_all_level_actors()}


if mode == "actors":
    have = by_label()
    wanted = set()
    for row in layout["actors"]:
        label = row["label"]
        loc = unreal.Vector(*[float(v) for v in row["loc"]])
        if row["class"] == "StaticMesh":
            pr = row["props"]
            wanted.add(label)
            mesh = assets.load_asset(pr["Mesh"]) if assets.does_asset_exist(pr["Mesh"]) else None
            if mesh is None:
                out.append("no mesh " + pr["Mesh"]); continue
            rot = unreal.Rotator(float(pr.get("Roll", 0.0)), float(pr.get("Pitch", 0.0)), float(row["yaw"]))
            actor = have.get(label)
            if actor is None:
                actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot)
                actor.set_actor_label(label)
                actor.tags = [unreal.Name("DNIKeepClear")]
            else:
                actor.set_actor_location_and_rotation(loc, rot, False, True)
            actor.static_mesh_component.set_static_mesh(mesh)
        elif row["class"] in ("DNIValleyMarker", "PlayerStart") and label in have:
            actor = have[label]
            if (actor.get_actor_location() - loc).length() > 1.0:
                actor.set_actor_location_and_rotation(loc, unreal.Rotator(0.0, 0.0, float(row["yaw"])), False, True)
                out.append("moved " + label)
    # dressing that is no longer in the layout
    for label, actor in have.items():
        if (label.startswith(("Fence_", "Yard_", "Ridge_")) and isinstance(actor, unreal.StaticMeshActor) and label not in wanted):
            actors.destroy_actor(actor)
            out.append("removed " + label)
    river = "/Game/Valley/Env/Meshes/SM_V_River"
    if "River_Mana" not in have and assets.does_asset_exist(river):
        actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
        actor.set_actor_label("River_Mana")
        comp = actor.static_mesh_component
        comp.set_static_mesh(assets.load_asset(river))
        comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        comp.set_editor_property("cast_shadow", False)
        out.append("river placed")
    out.append("dressing actors: %d" % len(wanted))
elif mode == "paint":
    land = unreal.get_editor_subsystem(unreal.LandscapeEditorSubsystem)
    which = sys.argv[2] if len(sys.argv) > 2 else "both"
    for label, prefix in (("Valley_FarMountains_Kartverket_DTM10", "far_weight_"), ("Valley_Terrain_Kartverket_DTM", "weight_")):
        if which != "both" and which not in label:
            continue
        landscape = by_label().get(label)
        if landscape is None:
            out.append("no " + label); continue
        done = []
        for name in [str(n) for n in landscape.get_target_layer_names()]:
            path = os.path.join(TERRAIN, "%s%s.png" % (prefix, name))
            if os.path.exists(path):
                info_path = "/Game/Valley/Terrain/Layers/%s_LayerInfo" % name
                info = assets.load_asset(info_path) if assets.does_asset_exist(info_path) else None
                if info is None:   # the first build's layer infos lived only in the map: make real assets once
                    info = land.create_target_layer_info(unreal.Name(name), "/Game/Valley/Terrain/Layers")
                    if info is None:
                        out.append("could not make " + info_path); continue
                    assets.save_loaded_asset(info, False)
                landscape.set_target_layer_info(unreal.Name(name), info)
                land.import_weightmap_from_file(landscape, unreal.Name("Layer"), unreal.Name(name), path.replace("\\", "/"))
                done.append(name)
        if hasattr(unreal, "DNITerrainTools"):
            unreal.DNITerrainTools.flush_landscape(landscape)
        out.append("%s repainted %s" % (label, done))
print("valley_live_dress: " + "; ".join(out))
