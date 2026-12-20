"""Imports Art/ and assembles /Game/Maps/Cavern. Safe to run again: the level is rebuilt, assets only when their source changed.

Run with tools/build_level.bat. Role 5 owns it; needs a compiled DNI module. Anchors mirror Core/DNILayout2.h.
"""

import hashlib
import importlib.util
import json
import math
import os
import sys
import traceback

import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
ART = os.path.join(ROOT, "Art")
EXPORT = os.path.join(ART, "export")
TEXTURES = os.path.join(ART, "textures")
CACHE = os.path.join(ROOT, "Saved", "import_cache.json")
MAP = "/Game/Maps/Cavern"
BOX = "/Engine/BasicShapes/Cube"

# Bump when this script would build the same source differently.
MESH_VERSION = 1
MATERIAL_VERSION = 1

PLAYER_START = (-900, 250, 0)
CRACK = (1400, -1300, 2600)
LIGHT_POOL = (300, -300, 0)
BED = (1000, -250, 0)
LIFT = (-500, -900, 0)
DRIP_POOL = (-250, 1050, 0)
LOOKOUT = (1500, 1150, 320)
BRIDGE_FROM = (1950, 300, 0)
BRIDGE_TO = (2650, 300, 60)
SHAFT_RADIUS = 60
NOTICE_BOARD = (-780, -930, 0)

assets = unreal.EditorAssetLibrary
edit = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

problems = []
notes = []


def problem(text):
    problems.append(text)
    unreal.log_error("build_level: " + text)


def note(text):
    notes.append(text)
    unreal.log("build_level: " + text)


def read(path):
    with open(path, encoding="utf-8") as handle:
        return json.load(handle)


def vec(v):
    return unreal.Vector(float(v[0]), float(v[1]), float(v[2]))


def digest(*parts):
    h = hashlib.md5()
    for part in parts:
        if isinstance(part, str) and os.path.isfile(part):
            with open(part, "rb") as handle:
                h.update(handle.read())
        else:
            h.update(repr(part).encode())
    return h.hexdigest()


# Areas whose files are being rewritten right now: what is already imported is used as it is. E.g. DNI_HOLD=cave
# An IMPORT_HOLD file in Art/export/<area> does the same.
HOLD = [a for a in os.environ.get("DNI_HOLD", "").split(",") if a]
HOLD += [a for a in os.listdir(EXPORT) if os.path.exists(os.path.join(EXPORT, a, "IMPORT_HOLD"))]


class Cache:
    def __init__(self):
        try:
            self.known = read(CACHE)
        except (OSError, ValueError):
            self.known = {}

    def fresh(self, asset, stamp):
        return self.known.get(asset) == stamp and assets.does_asset_exist(asset)

    def done(self, asset, stamp):
        self.known[asset] = stamp
        os.makedirs(os.path.dirname(CACHE), exist_ok=True)
        with open(CACHE, "w", encoding="utf-8") as handle:
            json.dump(self.known, handle, indent=1, sort_keys=True)


cache = Cache()


def import_file(source, folder, name, options=None):
    task = unreal.AssetImportTask()
    for key, value in (("filename", source), ("destination_path", folder), ("destination_name", name),
                       ("automated", True), ("replace_existing", True), ("save", False)):
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    return assets.load_asset(f"{folder}/{name}")


# ---------------------------------------------------------------- textures and materials

def texture_files():
    """T_*.png in Art/textures and in any area's own textures folder."""
    found = {}
    for folder in [TEXTURES] + [os.path.join(EXPORT, area, "textures") for area in areas()]:
        for file in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
            stem, ext = os.path.splitext(file)
            if ext.lower() == ".png" and stem.startswith("T_"):
                found[stem] = os.path.join(folder, file)
    return found


def import_textures():
    found = {}
    for stem, path in texture_files().items():
        asset = f"/Game/Textures/{stem}"
        stamp = digest(path)
        if cache.fresh(asset, stamp):
            found[stem] = assets.load_asset(asset)
            continue
        texture = import_file(path, "/Game/Textures", stem)
        if texture is None:
            problem(f"texture {path} did not import")
            continue
        kind = stem.rsplit("_", 1)[-1]
        texture.set_editor_property("srgb", kind not in ("N", "ORM", "H", "M"))
        compression = {"N": unreal.TextureCompressionSettings.TC_NORMALMAP,
                       "ORM": unreal.TextureCompressionSettings.TC_MASKS}.get(kind, unreal.TextureCompressionSettings.TC_DEFAULT)
        texture.set_editor_property("compression_settings", compression)
        assets.save_loaded_asset(texture, False)
        cache.done(asset, stamp)
        note(f"imported texture {stem}")
        found[stem] = texture
    return found


def import_icons():
    """Build-menu icons for UI: Art/export/<area>/icons/T_Icon_<ItemId>.png -> /Game/UI/T_Icon_<ItemId> (no mips, UI compression)."""
    count = 0
    for area in areas():
        folder = os.path.join(EXPORT, area, "icons")
        for file in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
            stem, ext = os.path.splitext(file)
            if ext.lower() != ".png" or not stem.startswith("T_Icon_"):
                continue
            path, asset = os.path.join(folder, file), f"/Game/UI/{stem}"
            stamp = digest(path)
            if cache.fresh(asset, stamp):
                continue
            texture = import_file(path, "/Game/UI", stem)
            if texture is None:
                problem(f"icon {path} did not import")
                continue
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
            texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
            texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
            assets.save_loaded_asset(texture, False)
            cache.done(asset, stamp)
            count += 1
    if count:
        note(f"imported {count} icons into /Game/UI")


HELD = []  # materials C++ loaded at module start (class defaults): cannot be rebuilt in this run


def new_material(name):
    """A fresh, empty material to fill in. If C++ already holds it (loaded while the DNI module started), it cannot be emptied
    (the editor asserts !IsRooted): returns None and the existing asset is kept as it is."""
    path = f"/Game/Materials/{name}"
    if assets.does_asset_exist(path):
        if unreal.find_object(None, f"{path}.{name}") is not None:
            HELD.append(name)
            note(f"{name} kept as it is: C++ loaded it at start (a class default), so it cannot be rebuilt here")
            return None
        material = assets.load_asset(path)
        edit.delete_all_material_expressions(material)
    else:
        material = tools.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    return material


def node(material, cls, x, y, **props):
    made = edit.create_material_expression(material, cls, x, y)
    for key, value in props.items():
        made.set_editor_property(key, value)
    return made


def link(a, out, b, pin):
    if not edit.connect_material_expressions(a, out, b, pin):
        problem(f"material link failed: {a.get_name()}.{out} -> {b.get_name()}.{pin}")


def prop(a, out, target):
    if not edit.connect_material_property(a, out, target):
        problem(f"material property link failed: {a.get_name()}.{out} -> {target}")


def surface_material(slot, textures, rock_from_role1=False):
    """One plain material per slot: few shaders, easy to read, cheap on low settings."""
    material = new_material(slot)
    if material is None:
        return False
    short = slot[2:]
    P = unreal.MaterialProperty
    sampler = unreal.MaterialSamplerType
    base = textures.get(f"T_{short}_BC")
    normal = textures.get(f"T_{short}_N")
    orm = textures.get(f"T_{short}_ORM")

    if base:
        colour = node(material, unreal.MaterialExpressionTextureSample, -900, 0, texture=base, sampler_type=sampler.SAMPLERTYPE_COLOR)
        colour_out = "RGB"
    else:
        problem(f"{slot}: no base colour texture")
        colour = node(material, unreal.MaterialExpressionConstant3Vector, -900, 0, constant=unreal.LinearColor(0.4, 0.4, 0.4, 1))
        colour_out = ""

    if slot == "M_Tomato":
        # The texture is the ripe fruit; blend from green through orange as Ripeness rises.
        ripe = node(material, unreal.MaterialExpressionScalarParameter, -900, -300, parameter_name="Ripeness", default_value=0.0)
        green = node(material, unreal.MaterialExpressionConstant3Vector, -900, -200, constant=unreal.LinearColor(0.16, 0.36, 0.04, 1))
        blend = node(material, unreal.MaterialExpressionLinearInterpolate, -500, -100)
        link(green, "", blend, "A")
        link(colour, colour_out, blend, "B")
        link(ripe, "", blend, "Alpha")
        colour, colour_out = blend, ""

    if slot in ("M_Rock", "M_Dirt") and not rock_from_role1:
        # The cave skin carries baked occlusion in vertex red: darker crevices at no cost.
        baked = node(material, unreal.MaterialExpressionVertexColor, -900, -200)
        shaded = node(material, unreal.MaterialExpressionMultiply, -500, 0)
        link(colour, colour_out, shaded, "A")
        link(baked, "R", shaded, "B")
        colour, colour_out = shaded, ""

    prop(colour, colour_out, P.MP_BASE_COLOR)

    if normal:
        n = node(material, unreal.MaterialExpressionTextureSample, -900, 350, texture=normal, sampler_type=sampler.SAMPLERTYPE_NORMAL)
        prop(n, "RGB", P.MP_NORMAL)
    if orm:
        o = node(material, unreal.MaterialExpressionTextureSample, -900, 650, texture=orm, sampler_type=sampler.SAMPLERTYPE_MASKS)
        prop(o, "R", P.MP_AMBIENT_OCCLUSION)
        prop(o, "G", P.MP_ROUGHNESS)
        prop(o, "B", P.MP_METALLIC)

    if slot == "M_Leaf":
        # Leaves glow warm-green when the beam comes through them.
        material.set_editor_property("two_sided", True)
        material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
        tint = node(material, unreal.MaterialExpressionConstant3Vector, -700, 900, constant=unreal.LinearColor(0.55, 0.75, 0.12, 1))
        through = node(material, unreal.MaterialExpressionMultiply, -450, 850)
        link(colour, colour_out, through, "A")
        link(tint, "", through, "B")
        prop(through, "", P.MP_SUBSURFACE_COLOR)

    edit.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def import_materials(slots, textures, given):
    files = texture_files()
    made = {}
    for slot in slots:
        if slot in given:
            made[slot] = assets.load_asset(given[slot])
            if made[slot] is None:
                problem(f"{slot}: {given[slot]} does not exist")
            else:
                continue
        asset = f"/Game/Materials/{slot}"
        sources = [files.get(f"T_{slot[2:]}_{kind}", "") for kind in ("BC", "N", "ORM")]
        stamp = digest(MATERIAL_VERSION, *sources)
        if not cache.fresh(asset, stamp) and surface_material(slot, textures) is not False:
            cache.done(asset, stamp)
        made[slot] = assets.load_asset(asset)
    for material in made.values():
        if material is None or material.get_name() in HELD:
            continue
        # The editor sets these by itself when needed; a packaged game cannot, and shows the grey default instead.
        missing = [f for f in ("used_with_instanced_static_meshes", "used_with_nanite")
                   if isinstance(material, unreal.Material) and not material.get_editor_property(f)]
        for flag in missing:
            material.set_editor_property(flag, True)
        if missing:
            edit.recompile_material(material)
            assets.save_loaded_asset(material, False)
    return made


# ---------------------------------------------------------------- meshes

# Exported but not yet in the game: never imported until it goes live (then it replaces "cave" and leaves this list).
NOT_LIVE = [a for a in os.environ.get("DNI_NOT_LIVE", "cave_beta2").split(",") if a]

# ---------------------------------------------------------------- Beta 2 world (INTEGRATOR, 15 Dec)
# The Hollow (WORLD's cave3) goes live when Art/export/cave3/LIVE exists, or for one run with DNI_CAVE3=1 (DNI_CAVE3=0 forces the old cave).
# Once live: the old caves are never imported, the old anchors (crack, bed, drip pool, footbridge, ...) are not placed, and WORLD's
# tools/level_world.py places everything with place(ctx) (see docs/design/INTEGRATOR.md for ctx).
# New Beta 2 areas need nothing here to import meshes: Art/export/<area>/manifest.json (+ optional placements.json) is enough.
# An area that needs its own editor code (sounds, Niagara, materials) puts it in Art/<area>/ue_import.py with main() and optional SLOTS.
BETA2_AREAS = ("cave3", "factory3", "home", "crops", "audio", "fx")
OLD_CAVES = ("cave", "cave_beta2", "cave2")
WORLD_SCRIPT = os.path.join(ROOT, "tools", "level_world.py")
_cave3_env = os.environ.get("DNI_CAVE3", "")
CAVE3_LIVE = _cave3_env == "1" or (_cave3_env != "0" and os.path.isfile(os.path.join(EXPORT, "cave3", "LIVE")))
if CAVE3_LIVE:
    NOT_LIVE += [a for a in OLD_CAVES if a not in NOT_LIVE]
else:
    NOT_LIVE += [] if "cave3" in NOT_LIVE else ["cave3"]
MAP = os.environ.get("DNI_MAP", MAP)
MAP = MAP[MAP.find("/Game/"):] if "/Game/" in MAP else MAP  # Git Bash turns /Game/... into C:/Program Files/Git/Game/...  # e.g. DNI_MAP=/Game/Maps/Hollow_Try to try cave3 without touching the shipped map


def areas():
    return sorted(d for d in os.listdir(EXPORT) if not d.startswith(".") and d not in NOT_LIVE
                  and os.path.isfile(os.path.join(EXPORT, d, "manifest.json")))


def read_manifests():
    """Every mesh of every area, as name -> entry. The v1 room is not part of v2."""
    found = {}
    folders = [("v1", EXPORT)] + [(area, os.path.join(EXPORT, area)) for area in areas()]
    for area, folder in folders:
        path = os.path.join(folder, "manifest.json")
        if area == "character" or not os.path.isfile(path):
            continue  # role 4 imports its own
        for entry in read(path)["assets"]:
            if area == "v1" and entry["kind"] == "room":
                continue
            entry["area"] = area
            entry["path"] = os.path.join(folder, entry["file"])
            if entry["name"] in found and area != "v1" and found[entry["name"]]["area"] != "v1":
                problem(f"{entry['name']} is exported by both {found[entry['name']]['area']} and {area}")
            found[entry["name"]] = entry
    return found


def mesh_options():
    ui = unreal.FbxImportUI()
    for key, value in (("import_mesh", True), ("import_as_skeletal", False), ("import_materials", False),
                       ("import_textures", False), ("import_animations", False),
                       ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        ui.set_editor_property(key, value)
    data = ui.static_mesh_import_data
    data.set_editor_property("combine_meshes", True)
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    data.set_editor_property("auto_generate_collision", False)
    data.set_editor_property("generate_lightmap_u_vs", False)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    return ui


def check_bounds(mesh, entry):
    """Catches axis, mirror and scale mistakes between Blender and Unreal."""
    if "bounds_min" not in entry:
        return
    box = mesh.get_bounding_box()
    got = [box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z]
    want = list(entry["bounds_min"]) + list(entry["bounds_max"])
    worst = max(abs(a - b) for a, b in zip(got, want))
    if worst > 3.0:
        problem(f"{entry['name']} bounds off by {worst:.1f} cm: got {[round(v) for v in got]}, want {[round(v) for v in want]}")


SOFT_SLOTS = ("M_Leaf", "M_Glass", "M_Grass", "M_Water")


def wants_nanite(entry):
    if "nanite" in entry:
        return bool(entry["nanite"])
    if any(slot.startswith(SOFT_SLOTS) for slot in entry["materials"]):
        return False
    return entry["kind"] == "room" or entry.get("tris", 0) > 5000 and entry["kind"] == "prop"


def import_mesh(entry, materials):
    name = entry["name"]
    asset = f"/Game/Meshes/{name}"
    if not os.path.isfile(entry["path"]):
        problem(f"{name}: {entry['path']} is missing")
        return None
    stamp = digest(MESH_VERSION, entry["path"], sorted((k, repr(v)) for k, v in entry.items() if k not in ("note", "path")))
    held = entry["area"] in HOLD
    mesh = assets.load_asset(asset) if held or cache.fresh(asset, stamp) else None
    if mesh is None and held:
        note(f"{name} left out: {entry['area']} is on hold")
        return None
    if mesh is None:
        mesh = import_file(entry["path"], "/Game/Meshes", name, mesh_options())
        if not isinstance(mesh, unreal.StaticMesh):
            problem(f"{name} did not import as a static mesh")
            return None
        check_bounds(mesh, entry)
        # Per-triangle collision everywhere: the beam must stop on what the player sees.
        mesh.get_editor_property("body_setup").set_editor_property(
            "collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        settings = mesh.get_editor_property("nanite_settings")  # the mesh editor subsystem does not exist in a commandlet
        settings.set_editor_property("enabled", wants_nanite(entry))
        # Collision and the light solver use the fallback, so it keeps its shape.
        settings.set_editor_property("fallback_target", unreal.NaniteFallbackTarget.PERCENT_TRIANGLES)
        settings.set_editor_property("fallback_percent_triangles", float(entry.get("fallback_percent", 25 if entry["kind"] == "room" else 50)) / 100)
        mesh.set_editor_property("nanite_settings", settings)
        note(f"imported {name}{' (Nanite)' if wants_nanite(entry) else ''}")
        changed = True
    else:
        changed = False
    for index, slot in enumerate(mesh.static_materials):
        wanted = str(slot.material_slot_name)
        match = next((m for key, m in materials.items() if wanted == key or wanted.startswith(key + ".")), None)
        if match is None:
            problem(f"{name}: slot {index} '{wanted}' has no material")
        elif slot.material_interface != match:
            mesh.set_material(index, match)
            changed = True
    if changed:
        assets.save_loaded_asset(mesh, False)
        cache.done(asset, stamp)
    return mesh


# ---------------------------------------------------------------- level

def spawn(cls, location, rotation=None, label=None):
    actor = actors.spawn_actor_from_class(cls, vec(location), rotation or unreal.Rotator(0, 0, 0))
    if actor is None:
        raise RuntimeError(f"could not spawn {cls}")
    if label:
        actor.set_actor_label(label)
    return actor


def turn(yaw=0.0, pitch=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


def place_mesh(mesh, entry, location, rotation=None, scale=1.0, label=None):
    actor = spawn(unreal.StaticMeshActor, location, rotation, label or mesh.get_name())
    component = actor.static_mesh_component
    component.set_static_mesh(mesh)
    actor.set_actor_scale3d(unreal.Vector(scale, scale, scale) if isinstance(scale, (int, float)) else vec(scale))
    component.set_collision_profile_name("NoCollision" if entry.get("collision") == "none" else "BlockAll")
    if "cast_shadow" in entry:
        component.set_editor_property("cast_shadow", bool(entry["cast_shadow"]))
    if entry.get("two_sided_shadow"):
        component.set_editor_property("cast_shadow_as_two_sided", True)
    if entry["name"].endswith("_Backing"):
        component.set_editor_property("affect_dynamic_indirect_lighting", False)
        component.set_editor_property("affect_distance_field_lighting", False)
    if "lighting_channels" in entry:
        on = entry["lighting_channels"]
        component.set_editor_property("lighting_channels", unreal.LightingChannels(*(on if any(isinstance(v, bool) for v in on) else [i in on for i in range(3)])))
    return actor


def box(label, low, high, pitch=0.0, yaw=0.0):
    """A grey box between two corners, or centred there and tilted."""
    size = [h - l for l, h in zip(low, high)]
    centre = [(h + l) / 2 for l, h in zip(low, high)]
    actor = spawn(unreal.StaticMeshActor, centre, turn(yaw, pitch), "Grey_" + label)
    actor.static_mesh_component.set_static_mesh(assets.load_asset(BOX))
    actor.set_actor_scale3d(unreal.Vector(*(s / 100 for s in size)))
    actor.static_mesh_component.set_collision_profile_name("BlockAll")
    return actor


def greybox_cavern():
    """Stands in for role 1's rock: right size, right drop, crack open. Boxes only."""
    x0, x1, y0, y1 = -1500, 8500, -4500, 4500
    top = 2600
    box("Terrace", (x0, y0, -200), (BRIDGE_FROM[0], y1, 0))
    box("Ledge", (BRIDGE_TO[0], y0, -800), (x1, y1, BRIDGE_TO[2]))
    for label, low, high in (("WallBack", (x0 - 200, y0, -800), (x0, y1, top)), ("WallFar", (x1, y0, -800), (x1 + 200, y1, top)),
                             ("WallLeft", (x0, y0 - 200, -800), (x1, y0, top)), ("WallRight", (x0, y1, -800), (x1, y1 + 200, top))):
        box(label, low, high)
    hole = 130
    cx, cy = CRACK[0], CRACK[1]
    for label, low, high in (("RoofA", (x0, y0, top), (x1, cy - hole, top + 200)), ("RoofB", (x0, cy + hole, top), (x1, y1, top + 200)),
                             ("RoofC", (x0, cy - hole, top), (cx - hole, cy + hole, top + 200)), ("RoofD", (cx + hole, cy - hole, top), (x1, cy + hole, top + 200))):
        box(label, low, high)
    box("Lookout", (LOOKOUT[0] - 200, LOOKOUT[1] - 250, 0), (LOOKOUT[0] + 200, LOOKOUT[1] + 250, LOOKOUT[2]))
    run, rise = 800, LOOKOUT[2]
    length = math.hypot(run, rise)
    pitch = math.degrees(math.atan2(rise, run))
    mid = (LOOKOUT[0] - 200 - run / 2, LOOKOUT[1], rise / 2 - 10 / math.cos(math.radians(pitch)))
    box("Ramp", (mid[0] - length / 2, mid[1] - 100, mid[2] - 10), (mid[0] + length / 2, mid[1] + 100, mid[2] + 10), pitch)


def place_class(name, location, rotation=None, stand_in=(60, 60, 60)):
    """The named C++ actor if it exists yet, else a grey box of roughly its size."""
    cls = getattr(unreal, name, None)
    if cls is not None:
        return spawn(cls, location, rotation, name)
    note(f"{name} does not exist yet; a grey box stands in")
    half = [s / 2 for s in stand_in]
    box(name, (location[0] - half[0], location[1] - half[1], location[2]), (location[0] + half[0], location[1] + half[1], location[2] + stand_in[2]))
    return None


class WorldContext:
    """What tools/level_world.py gets in place(ctx). Add to it through INTEGRATOR, so WORLD never needs to edit this file."""

    def __init__(self, entries, meshes):
        self.unreal, self.assets, self.actors = unreal, assets, actors
        self.root, self.art, self.export = ROOT, ART, EXPORT
        self.entries, self.meshes = entries, meshes  # mesh name -> manifest entry / imported StaticMesh (None if it failed)
        self.spawn, self.place_class, self.box = spawn, place_class, box
        self.turn, self.vec, self.note, self.problem = turn, vec, note, problem
        self.lighting_rig_placed = False  # set True if level_world spawns DNILightingRig itself

    def place_mesh(self, name, location, rotation=None, scale=1.0, label=None):
        """Places an imported mesh by name. Returns the actor, or None (with a problem) if the mesh is missing."""
        if not self.meshes.get(name):
            problem(f"level_world wants missing mesh {name}")
            return None
        return place_mesh(self.meshes[name], self.entries[name], location, rotation, scale, label)


def place_world(entries, meshes):
    """Beta 2: WORLD's level_world.place(ctx) places the sun source, anchors, home, spring, lift, chute and the PlayerStart."""
    ctx = WorldContext(entries, meshes)
    module = None
    if os.path.isfile(WORLD_SCRIPT):
        sys.path.insert(0, os.path.dirname(WORLD_SCRIPT))
        try:
            spec = importlib.util.spec_from_file_location("level_world", WORLD_SCRIPT)
            module = importlib.util.module_from_spec(spec)
            sys.modules["level_world"] = module
            spec.loader.exec_module(module)
            module.place(ctx)
            note("level_world placed the Hollow")
        except Exception:
            problem(f"{WORLD_SCRIPT} failed:\n{traceback.format_exc()}")
    else:
        problem("cave3 is live but tools/level_world.py is missing")
    if not ctx.lighting_rig_placed:
        spawn(unreal.DNILightingRig, (0, 0, 0), label="LightingRig")
    if not any(isinstance(a, unreal.PlayerStart) for a in actors.get_all_level_actors()):
        problem("level_world placed no PlayerStart: a stand-in goes at (0, 0, 100)")
        spawn(unreal.PlayerStart, (0, 0, 100), label="PlayerStart")


def build_map(entries, meshes):
    if assets.does_asset_exist(MAP):
        levels.load_level(MAP)
        for actor in actors.get_all_level_actors():
            if not isinstance(actor, (unreal.WorldSettings, unreal.Brush)):
                actors.destroy_actor(actor)
    else:
        levels.new_level(MAP)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("kill_z", -3000.0)

    rooms = [e for e in entries.values() if e["kind"] == "room" and meshes.get(e["name"])]
    for entry in rooms:
        place_mesh(meshes[entry["name"]], entry, (0, 0, 0))
    note(f"{len(rooms)} cave tiles" if rooms else "no cave tiles yet: box cavern")
    if not rooms:
        greybox_cavern()

    count = 0
    for area in areas():
        path = os.path.join(EXPORT, area, "placements.json")
        if not os.path.isfile(path):
            continue
        for index, item in enumerate(read(path)["props"]):
            mesh = meshes.get(item["asset"])
            if mesh is None:
                problem(f"{area}/placements.json wants missing mesh {item['asset']}")
                continue
            r = item.get("rotation", {})
            place_mesh(mesh, entries[item["asset"]], item["location"], turn(r.get("yaw", 0), r.get("pitch", 0), r.get("roll", 0)),
                       item.get("scale", 1), f"{item['asset']}_{index}")
            count += 1
    note(f"{count} props")

    if CAVE3_LIVE:
        place_world(entries, meshes)
        if not levels.save_current_level():
            problem("the map did not save")
        return

    sun = spawn(unreal.DNISunSource, CRACK, label="SunSource")
    sun.set_editor_property("aim_point", vec(LIGHT_POOL))
    sun.set_editor_property("beam_radius", float(SHAFT_RADIUS))
    spawn(unreal.DNILightingRig, (0, 0, 0), label="LightingRig")

    if place_class("DNICropBed", BED, stand_in=(110, 360, 45)) is None and meshes.get("SM_CropBed"):
        place_mesh(meshes["SM_CropBed"], entries["SM_CropBed"], BED)
    place_class("DNIDripPool", DRIP_POOL, stand_in=(200, 200, 20))
    place_class("DNIProduceLift", LIFT, stand_in=(160, 160, 220))
    place_class("DNIFootbridge", BRIDGE_FROM, turn(math.degrees(math.atan2(BRIDGE_TO[1] - BRIDGE_FROM[1], BRIDGE_TO[0] - BRIDGE_FROM[0]))), stand_in=(20, 160, 100))
    place_class("DNINoticeBoard", NOTICE_BOARD, turn(90), stand_in=(20, 120, 160))

    spawn(unreal.PlayerStart, (PLAYER_START[0], PLAYER_START[1], PLAYER_START[2] + 100), label="PlayerStart")
    if not levels.save_current_level():
        problem("the map did not save")


# ---------------------------------------------------------------- others' scripts

def run_script(path, call_main=True):
    """Imports a role's own editor script and calls main() (unless call_main is False). Returns the module, or None."""
    if not os.path.isfile(path):
        return None
    name = os.path.splitext(os.path.basename(path))[0]
    sys.path.insert(0, os.path.dirname(path))
    try:
        spec = importlib.util.spec_from_file_location(name, path)
        module = importlib.util.module_from_spec(spec)
        sys.modules[name] = module
        spec.loader.exec_module(module)
        if call_main:
            module.main()
        return module
    except Exception:
        problem(f"{path} failed:\n{traceback.format_exc()}")
        return None


def guard_held_materials():
    """Materials C++ loaded while the DNI module started (class defaults) cannot be emptied: the editor asserts !IsRooted and dies,
    taking every area's import with it. Before any script runs, note which are in memory, and make
    MaterialEditingLibrary.delete_all_material_expressions raise a Python error for those instead (the calling script then fails
    with a problem in build_level.json, and the build goes on)."""
    held = set()
    for path in assets.list_assets("/Game/Materials", recursive=True):
        package = path.split(".")[0]
        name = package.rsplit("/", 1)[-1]
        if unreal.find_object(None, f"{package}.{name}") is not None:
            held.add(f"{package}.{name}")
    if held:
        note("held by C++ at start (not rebuilt this run): " + ", ".join(sorted(h.rsplit(".", 1)[-1] for h in held)))
    original = unreal.MaterialEditingLibrary.delete_all_material_expressions

    def guarded(material):
        if material is not None and material.get_path_name() in held:
            raise RuntimeError(f"{material.get_name()} is held by C++ (loaded at module start): not emptied, would crash the editor")
        return original(material)
    try:
        unreal.MaterialEditingLibrary.delete_all_material_expressions = staticmethod(guarded)
    except (TypeError, AttributeError) as error:
        note(f"could not guard delete_all_material_expressions: {error}")


def main():
    guard_held_materials()
    for folder in ("/Game/Textures", "/Game/Materials", "/Game/Meshes", "/Game/Maps", "/Game/UI"):
        if not assets.does_directory_exist(folder):
            assets.make_directory(folder)

    # DNI_SKIP_LIGHT=1: keep the light materials already in Content (LOOK's script is loaded for its slot table only).
    skip_light = os.environ.get("DNI_SKIP_LIGHT") == "1"
    if skip_light:
        note("materials_light.py main() skipped (DNI_SKIP_LIGHT=1): existing light materials kept")
    # (lead, 20 Dec) Rebuilding every light material took ~90 s of every level build. Skip it when the script, the textures it
    # reads and this script's MATERIAL_VERSION are unchanged since the last clean run. DNI_FORCE_LIGHT=1 rebuilds anyway.
    light_path = os.path.join(ROOT, "tools", "materials_light.py")
    light_inputs = [light_path]
    for folder in (TEXTURES, os.path.join(EXPORT, "home", "textures")):
        if os.path.isdir(folder):
            light_inputs += sorted(os.path.join(folder, f) for f in os.listdir(folder) if f.lower().endswith(".png"))
    light_stamp = digest(MATERIAL_VERSION, *light_inputs)
    if not skip_light and os.environ.get("DNI_FORCE_LIGHT") != "1" and cache.known.get("__materials_light__") == light_stamp \
            and assets.does_asset_exist("/Game/Materials/Light/M_DNI_Mirror"):
        skip_light = True
        note("materials_light.py main() skipped: unchanged since the last clean run (DNI_FORCE_LIGHT=1 to rebuild)")
    light = run_script(light_path, call_main=not skip_light)
    light_failures = (getattr(light, "FAILURES", None) or []) if light else []
    for failure in light_failures:
        problem(f"materials_light: {failure}")
    if light and not skip_light and not light_failures:
        cache.done("__materials_light__", light_stamp)
    given = {"M_Glass_Mirror": "/Game/Materials/Light/M_DNI_Mirror"}
    given.update(getattr(light, "ROCK_SLOTS", {}))
    for script in (("character", "ue_character.py"), ("tools", "materials_tools.py"), ("factory", "import_factory.py")):
        given.update(getattr(run_script(os.path.join(ART, *script)), "SLOTS", {}))
    for area in BETA2_AREAS:  # each owner's own editor code (sounds, Niagara, special materials); skipped while the area is not live
        if area not in NOT_LIVE:
            given.update(getattr(run_script(os.path.join(ART, area, "ue_import.py")), "SLOTS", {}) or {})

    entries = read_manifests()
    slots = sorted({slot for entry in entries.values() for slot in entry["materials"]})
    textures = import_textures()
    try:
        import_icons()
    except Exception:
        problem(f"icons failed:\n{traceback.format_exc()}")
    # Role 3's script makes these itself where a plain surface will not do.
    given.update({s: f"/Game/Materials/{s}" for s in slots if s.startswith("M_Fac_") and assets.does_asset_exist(f"/Game/Materials/{s}")
                  and not cache.known.get(f"/Game/Materials/{s}")})
    materials = import_materials(slots, textures, given)
    meshes = {name: import_mesh(entry, materials) for name, entry in entries.items()}
    build_map(entries, meshes)
    for path in assets.list_assets("/Game/Meshes", recursive=False):
        name = path.rsplit("/", 1)[-1].split(".")[0]
        # A trial (DNI_MAP or DNI_CAVE3=1) must leave the shipped map's meshes alone.
        trial = bool(os.environ.get("DNI_MAP")) or _cave3_env == "1"
        if not trial and not any(a.startswith("cave") for a in HOLD) and name.startswith(("SM_Cave_", "SM_Cavern_", "SM_Outside")) and name not in entries:
            assets.delete_asset(path.split(".")[0])
            cache.known.pop(path.split(".")[0], None)
            note(f"deleted {name}: no longer exported")


status = "ok"
try:
    main()
except Exception:
    status = "crashed"
    problem(traceback.format_exc())

os.makedirs(os.path.join(ROOT, "Saved"), exist_ok=True)
with open(os.path.join(ROOT, "Saved", "build_level.json"), "w", encoding="utf-8") as handle:
    json.dump({"status": status if status != "ok" or not problems else "problems", "problems": problems, "notes": notes}, handle, indent=1)
unreal.log(f"build_level: {status}, {len(problems)} problem(s)")
