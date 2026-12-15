"""Brings the farmer, the notice board and the screen art into Unreal. Run by tools/build_level.py; safe to run again.

/Game/Character/Farmer  Astra's farmer: SM_F_* parts, one textured material, an instance per atlas and slot.
/Game/Character  the notice board, papers and marble, their clay materials and textures. /Game/UI  plates and icons.
Earlier farmer sculpts left in /Game/Character are deleted.
Only changed files are imported (Saved/character_import.json remembers). Raises if anything failed.
"""
import hashlib
import json
import os

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SOURCE = os.path.join(ROOT, "Art", "export", "character")
CACHE = os.path.join(ROOT, "Saved", "character_import.json")
CHARACTER, UI = "/Game/Character", "/Game/UI"
FARMER, FARMER_SOURCE = "/Game/Character/Farmer", os.path.join(SOURCE, "farmer")
VERSION = "1"       # raise to bring everything in again

assets = unreal.EditorAssetLibrary
edit = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
failed = []

# slot: (colour as in an image editor, relief, options). The game sets Tint on the ones the player can choose.
CLAY = {
    "Skin": ("DDA27A", "Clay", {"Flush": 1.0, "Rough": .62}), "Nail": ("E9BC9C", "Clay", {"Rough": .42}), "Hair": ("4A2F22", "Clay", {"Rough": .72}),
    "Shirt": ("C9912E", "Cloth", {}), "Patch": ("8A4F2C", "Cloth", {}), "Cloth": ("3E5A56", "Cloth", {}), "Sacking": ("A58A62", "Cloth", {}), "Tweed": ("6E5B43", "Cloth", {}),
    "Wool": ("A22F28", "Wool", {"Rough": .95}), "Stitch": ("C9AE7E", "Cloth", {}), "Lace": ("A8392B", "Wool", {}),
    "Boot": ("5C4231", "Clay", {"Rough": .60}), "Sole": ("3A2A20", "Clay", {}), "Leather": ("5A3622", "Clay", {"Rough": .55}),
    "Brass": ("B08D4A", "Clay", {"Metal": .9, "Rough": .36, "Relief": .25}), "Enamel": ("D69A22", "Clay", {"Rough": .30, "Relief": .35}), "Glass": ("C9D6DA", "Clay", {"Metal": .9, "Rough": .12, "Relief": 0.}),
    "White": ("EFE9DC", "Clay", {"Rough": .22, "Relief": 0.}), "Iris": ("5A3517", "Clay", {"Rough": .18, "Relief": 0.}), "Dark": ("1C1410", "Clay", {"Rough": .30, "Relief": .15}),
    "Lamp": ("FFF0C0", "Clay", {"Glow": 2.5, "Relief": 0.}),
    "Plank": ("7A5A3A", "Clay", {"Rough": .82}), "Post": ("4A3626", "Clay", {"Rough": .80}), "Tin": ("8E3B2A", "Clay", {"Rough": .48, "Metal": .2}), "Marble": ("1F9A4C", "Clay", {"Rough": .08, "Relief": 0., "Glow": .12}), "Pin": ("B5402E", "Clay", {"Rough": .30, "Relief": .2}),
}

COLOUR_HLSL = """
// VC.r shade in the creases, VC.g mud, VC.b warm flush on skin or worn edges elsewhere
float3 C = Tint * (0.66 + 0.68 * D.r);
C = lerp(C, C * float3(1.0, 0.50, 0.42), VC.b * Flush);
C = lerp(C, C * 1.25 + 0.07, 0.6 * VC.b * (1.0 - Flush));
float Mud = saturate((VC.g + D.b - 1.0) * 3.5) * (0.6 + 0.4 * VC.g);
C = lerp(C, float3(0.16, 0.085, 0.036), Mud * 0.85);
return C * lerp(0.25, 1.0, VC.r);
"""
ROUGH_HLSL = "return saturate(Rough + (D.g - 0.5) * 0.25);"

# Astra's recipe. M: R neutral, G occlusion, B roughness, A grime (Art/character/farmer_carved.py packs them).
FARMER_HLSL = """
float3 C = Tint * M.r * lerp(1.0, M.g, 0.62);
return lerp(C, float3(0.16, 0.085, 0.036), M.a * Grime);
"""
# Farmer slots that shine or glow; every other slot is plain. Colours come from Astra's manifest; the game tints the ones the player picks.
FINISH = {"Brass": {"Metal": .6}, "Glass": {"Metal": .85}, "Lamp": {"Glow": 2.5}}


def log(text):
    unreal.log(f"[character] {text}")


def fail(text):
    failed.append(text)
    unreal.log_error(f"[character] {text}")


def linear(code):
    values = [int(code[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return unreal.LinearColor(*[v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4 for v in values], 1)


def digest(*parts):
    h = hashlib.sha1(VERSION.encode())
    for part in parts:
        if isinstance(part, str) and os.path.isfile(part):
            with open(part, "rb") as handle:
                h.update(handle.read())
        else:
            h.update(repr(part).encode())
    return h.hexdigest()


class Memory:
    def __init__(self):
        try:
            with open(CACHE, encoding="utf-8") as handle:
                self.known = json.load(handle)
        except (OSError, ValueError):
            self.known = {}

    def fresh(self, path, stamp):
        return self.known.get(path) == stamp and assets.does_asset_exist(path)

    def keep(self, path, stamp):
        self.known[path] = stamp
        os.makedirs(os.path.dirname(CACHE), exist_ok=True)
        with open(CACHE, "w", encoding="utf-8") as handle:
            json.dump(self.known, handle, indent=1, sort_keys=True)


def bring(source, folder, name, options=None):
    task = unreal.AssetImportTask()
    for key, value in (("filename", source), ("destination_path", folder), ("destination_name", name), ("automated", True), ("replace_existing", True), ("save", False)):
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    return assets.load_asset(f"{folder}/{name}")


def texture(memory, source, folder, kind):
    """kind: colour, normal, data or ui."""
    name = os.path.splitext(os.path.basename(source))[0]
    path = f"{folder}/{name}"
    stamp = digest(source, kind)
    if memory.fresh(path, stamp):
        return assets.load_asset(path)
    made = bring(source, folder, name)
    if not isinstance(made, unreal.Texture2D):
        fail(f"texture {source} did not import")
        return None
    C = unreal.TextureCompressionSettings
    made.set_editor_property("srgb", kind in ("colour", "ui"))
    made.set_editor_property("compression_settings", {"normal": C.TC_NORMALMAP, "data": C.TC_MASKS, "ui": C.TC_EDITOR_ICON, "packed": C.TC_BC7}.get(kind, C.TC_DEFAULT))
    if kind == "packed" or folder == FARMER:
        made.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
    if kind == "ui":
        made.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        # Drawn small at 1080p and large at 4K, so mips keep it from shimmering.
        made.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
        made.set_editor_property("never_stream", True)
    assets.save_loaded_asset(made, False)
    memory.keep(path, stamp)
    log(f"texture {name}")
    return made


def material(name, folder=CHARACTER):
    path = f"{folder}/{name}"
    if assets.does_asset_exist(path):
        made = assets.load_asset(path)
        edit.delete_all_material_expressions(made)
        return made
    return tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())


def node(made, cls, x, y, **props):
    expression = edit.create_material_expression(made, cls, x, y)
    for key, value in props.items():
        expression.set_editor_property(key, value)
    return expression


def wire(a, out, b, pin):
    if not edit.connect_material_expressions(a, out, b, pin):
        raise RuntimeError(f"could not connect {a.get_name()}.{out} to {b.get_name()}.{pin}")


def give(a, out, target):
    if not edit.connect_material_property(a, out, target):
        raise RuntimeError(f"could not connect {a.get_name()} to {target}")


def custom(made, code, y, output, pins):
    expression = node(made, unreal.MaterialExpressionCustom, -350, y, code=code.strip(), output_type=output, description="DNI clay" if made.get_name() == "M_Clay" else "DNI farmer")
    inputs = []
    for name in pins:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        inputs.append(pin)
    expression.set_editor_property("inputs", inputs)
    for name, (source, out) in pins.items():
        wire(source, out, expression, name)
    return expression


def masters(memory, relief, sheet):
    E, P, S, O = unreal, unreal.MaterialProperty, unreal.MaterialSamplerType, unreal.CustomMaterialOutputType
    clay_path, paper_path = f"{CHARACTER}/M_Clay", f"{CHARACTER}/M_Paper"
    stamp = digest(COLOUR_HLSL, ROUGH_HLSL, "masters 1")
    if memory.fresh(clay_path, stamp) and memory.fresh(paper_path, stamp):
        return assets.load_asset(clay_path), assets.load_asset(paper_path), False
    m = material("M_Clay")
    scalar = lambda name, value, y: node(m, E.MaterialExpressionScalarParameter, -900, y, parameter_name=name, default_value=value)
    tint = node(m, E.MaterialExpressionVectorParameter, -900, -300, parameter_name="Tint", default_value=E.LinearColor(.5, .5, .5, 1))
    vc = node(m, E.MaterialExpressionVertexColor, -900, -100)
    data = node(m, E.MaterialExpressionTextureSampleParameter2D, -900, 100, parameter_name="Data", texture=relief["Clay"][1], sampler_type=S.SAMPLERTYPE_MASKS)
    bump = node(m, E.MaterialExpressionTextureSampleParameter2D, -900, 400, parameter_name="Bump", texture=relief["Clay"][0], sampler_type=S.SAMPLERTYPE_NORMAL)
    rough, metal, flush = scalar("Rough", .78, 650), scalar("Metal", 0., 750), scalar("Flush", 0., 850)
    amount, glow = scalar("Relief", .8, 950), scalar("Glow", 0., 1050)
    colour = custom(m, COLOUR_HLSL, -200, O.CMOT_FLOAT3, {"Tint": (tint, ""), "VC": (vc, ""), "D": (data, "RGB"), "Flush": (flush, "")})
    give(colour, "", P.MP_BASE_COLOR)
    give(custom(m, ROUGH_HLSL, 100, O.CMOT_FLOAT1, {"Rough": (rough, ""), "D": (data, "RGB"), "VC": (vc, "")}), "", P.MP_ROUGHNESS)
    give(custom(m, "return normalize(float3(N.xy * Relief, N.z));", 400, O.CMOT_FLOAT3, {"N": (bump, "RGB"), "Relief": (amount, "")}), "", P.MP_NORMAL)
    give(metal, "", P.MP_METALLIC)
    give(vc, "R", P.MP_AMBIENT_OCCLUSION)
    shine = node(m, E.MaterialExpressionMultiply, -350, 900)
    wire(colour, "", shine, "A")
    wire(glow, "", shine, "B")
    give(shine, "", P.MP_EMISSIVE_COLOR)
    edit.recompile_material(m)
    assets.save_loaded_asset(m, False)

    p = material("M_Paper")
    give(node(p, E.MaterialExpressionTextureSampleParameter2D, -500, 0, parameter_name="Sheet", texture=sheet, sampler_type=S.SAMPLERTYPE_COLOR), "RGB", P.MP_BASE_COLOR)
    give(node(p, E.MaterialExpressionScalarParameter, -500, 300, parameter_name="Rough", default_value=.86), "", P.MP_ROUGHNESS)
    edit.recompile_material(p)
    assets.save_loaded_asset(p, False)
    memory.keep(clay_path, stamp)
    memory.keep(paper_path, stamp)
    log("master materials")
    return m, p, True


def instance(memory, name, parent, stamp, setup, folder=CHARACTER):
    path = f"{folder}/{name}"
    if memory.fresh(path, stamp):
        return assets.load_asset(path)
    made = assets.load_asset(path) if assets.does_asset_exist(path) else \
        tools.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    edit.set_material_instance_parent(made, parent)
    setup(made)
    edit.update_material_instance(made)
    assets.save_loaded_asset(made, False)
    memory.keep(path, stamp)
    return made


def mesh_options():
    ui = unreal.FbxImportUI()
    for key, value in (("import_mesh", True), ("import_as_skeletal", False), ("import_materials", False), ("import_textures", False), ("import_animations", False),
                       ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        ui.set_editor_property(key, value)
    data = ui.static_mesh_import_data
    for key, value in (("combine_meshes", True), ("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE), ("auto_generate_collision", False),
                       ("generate_lightmap_u_vs", False), ("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)):
        data.set_editor_property(key, value)
    return ui


def mesh(memory, entry, materials, folder=CHARACTER, source_folder=SOURCE):
    name = entry["name"]
    path = f"{folder}/{name}"
    source = os.path.join(source_folder, entry["file"])
    stamp = digest(source, "mesh 1" if folder == CHARACTER else "farmer mesh 1")
    made = assets.load_asset(path) if memory.fresh(path, stamp) else None
    changed = made is None
    if changed:
        made = bring(source, folder, name, mesh_options())
        if not isinstance(made, unreal.StaticMesh):
            fail(f"{name} did not import as a static mesh")
            return
        box = made.get_bounding_box()
        got = [box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z]
        off = max(abs(a - b) for a, b in zip(got, entry["bounds_min"] + entry["bounds_max"]))
        if off > 1.0:
            fail(f"{name} bounds off by {off:.1f} cm: got {[round(v, 1) for v in got]}")
        nanite = made.get_editor_property("nanite_settings")
        nanite.set_editor_property("enabled", False)
        made.set_editor_property("nanite_settings", nanite)
        if name == "SM_F_NoticeBoard":      # the only part anybody can walk into or point at
            made.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    if sorted(str(slot.material_slot_name).split(".")[0] for slot in made.static_materials) != sorted(entry["materials"]):
        fail(f"{name}: slots {[str(slot.material_slot_name) for slot in made.static_materials]}, wanted {entry['materials']}")
    for index, slot in enumerate(made.static_materials):
        wanted = str(slot.material_slot_name).split(".")[0]
        if wanted not in materials:
            fail(f"{name}: no material for slot {wanted}")
        elif slot.material_interface != materials[wanted]:
            made.set_material(index, materials[wanted])
            changed = True
    if changed:
        assets.save_loaded_asset(made, False)
        memory.keep(path, stamp)
        log(f"mesh {name}")


def farmer_master(memory, maps, bump):
    E, P, S, O = unreal, unreal.MaterialProperty, unreal.MaterialSamplerType, unreal.CustomMaterialOutputType
    path = f"{FARMER}/M_Farmer"
    stamp = digest(FARMER_HLSL, "farmer master 1")
    if memory.fresh(path, stamp):
        return assets.load_asset(path)
    m = material("M_Farmer", FARMER)
    # Masked only so the body can dither away when the camera comes too close to it in a mirror.
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    scalar = lambda name, value, y: node(m, E.MaterialExpressionScalarParameter, -900, y, parameter_name=name, default_value=value)
    tint = node(m, E.MaterialExpressionVectorParameter, -900, -300, parameter_name="Tint", default_value=E.LinearColor(.5, .5, .5, 1))
    packed = node(m, E.MaterialExpressionTextureSampleParameter2D, -900, 0, parameter_name="Maps", texture=maps, sampler_type=S.SAMPLERTYPE_LINEAR_COLOR)
    normal = node(m, E.MaterialExpressionTextureSampleParameter2D, -900, 300, parameter_name="Bump", texture=bump, sampler_type=S.SAMPLERTYPE_NORMAL)
    grime, metal, glow, fade = scalar("Grime", .45, 600), scalar("Metal", 0., 700), scalar("Glow", 0., 800), scalar("Fade", 1., 900)
    colour = custom(m, FARMER_HLSL, -200, O.CMOT_FLOAT3, {"Tint": (tint, ""), "M": (packed, "RGBA"), "Grime": (grime, "")})
    give(colour, "", P.MP_BASE_COLOR)
    give(packed, "B", P.MP_ROUGHNESS)
    give(normal, "RGB", P.MP_NORMAL)
    give(metal, "", P.MP_METALLIC)
    shine = node(m, E.MaterialExpressionMultiply, -350, 800)
    wire(colour, "", shine, "A")
    wire(glow, "", shine, "B")
    give(shine, "", P.MP_EMISSIVE_COLOR)
    dither = assets.load_asset("/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA")
    if dither:
        solid = node(m, E.MaterialExpressionMaterialFunctionCall, -350, 1000)
        solid.set_material_function(dither)
        pins = [str(n) for n in edit.get_material_expression_input_names(solid)]
        wire(fade, "", solid, next((n for n in pins if "alpha" in n.lower()), pins[0]))
        give(solid, "", P.MP_OPACITY_MASK)
    else:
        unreal.log_warning("[character] no DitherTemporalAA: the farmer cannot fade")
    edit.recompile_material(m)
    assets.save_loaded_asset(m, False)
    memory.keep(path, stamp)
    log("farmer material")
    return m


def farmer(memory):
    """Astra's farmer from Art/export/character/farmer. Returns the part names."""
    with open(os.path.join(FARMER_SOURCE, "manifest.json"), encoding="utf-8") as handle:
        manifest = json.load(handle)
    if not assets.does_directory_exist(FARMER):
        assets.make_directory(FARMER)
    atlases = {}
    for atlas in sorted({entry["atlas"] for entry in manifest["assets"]}):
        atlases[atlas] = (texture(memory, os.path.join(FARMER_SOURCE, f"T_F_{atlas}_Maps.png"), FARMER, "packed"),
                          texture(memory, os.path.join(FARMER_SOURCE, f"T_F_{atlas}_N.png"), FARMER, "normal"))
    if failed:
        raise RuntimeError("; ".join(failed))
    parent = farmer_master(memory, *atlases["Workwear"])
    skins = {}
    for entry in manifest["assets"]:
        atlas = entry["atlas"]
        materials = {}
        for slot in entry["materials"]:
            short = slot[len("M_Clay_"):]
            colour = manifest["colours_sRGB"].get(short) or CLAY.get(short, ("FF00FF",))[0]
            options = FINISH.get(short, {})
            name = f"MI_F_{atlas}_{short}"
            if name not in skins:
                def setup(made, colour=colour, options=options, atlas=atlas):
                    edit.set_material_instance_vector_parameter_value(made, "Tint", linear(colour))
                    edit.set_material_instance_texture_parameter_value(made, "Maps", atlases[atlas][0])
                    edit.set_material_instance_texture_parameter_value(made, "Bump", atlases[atlas][1])
                    for key, value in options.items():
                        edit.set_material_instance_scalar_parameter_value(made, key, value)
                skins[name] = instance(memory, name, parent, digest(colour, atlas, sorted(options.items()), "farmer 1"), setup, FARMER)
            materials[slot] = skins[name]
        mesh(memory, entry, materials, FARMER, FARMER_SOURCE)
    log(f"farmer: {len(manifest['assets'])} parts, {len(atlases)} atlases, {len(skins)} materials")
    return {entry["name"] for entry in manifest["assets"]}


def main():
    failed.clear()
    for folder in (CHARACTER, UI):
        if not assets.does_directory_exist(folder):
            assets.make_directory(folder)
    memory = Memory()
    for file in sorted(os.listdir(os.path.join(SOURCE, "ui"))):
        if file.startswith("T_") and file.endswith(".png"):
            texture(memory, os.path.join(SOURCE, "ui", file), UI, "ui")
    relief = {kind: [texture(memory, os.path.join(SOURCE, "relief", f"T_{kind}_{end}.png"), CHARACTER, use) for end, use in (("N", "normal"), ("D", "data"))] for kind in ("Clay", "Cloth", "Wool")}
    papers = {f[2:-4]: texture(memory, os.path.join(SOURCE, "papers", f), CHARACTER, "colour") for f in sorted(os.listdir(os.path.join(SOURCE, "papers"))) if f.endswith(".png")}
    if failed:
        raise RuntimeError("; ".join(failed))
    clay, paper, _ = masters(memory, relief, papers["Paper_Order"])

    materials = {}
    for slot, (code, kind, options) in CLAY.items():
        def setup(made, code=code, kind=kind, options=options):
            edit.set_material_instance_vector_parameter_value(made, "Tint", linear(code))
            edit.set_material_instance_texture_parameter_value(made, "Bump", relief[kind][0])
            edit.set_material_instance_texture_parameter_value(made, "Data", relief[kind][1])
            for key, value in options.items():
                edit.set_material_instance_scalar_parameter_value(made, key, value)
        materials[f"M_Clay_{slot}"] = instance(memory, f"M_Clay_{slot}", clay, digest(code, kind, sorted(options.items())), setup)
    for name, sheet in papers.items():
        materials[f"M_{name}"] = instance(memory, f"M_{name}", paper, digest("paper", name),
                                          lambda made, sheet=sheet: edit.set_material_instance_texture_parameter_value(made, "Sheet", sheet))

    with open(os.path.join(SOURCE, "manifest.json"), encoding="utf-8") as handle:
        entries = json.load(handle)["assets"]
    for entry in entries:
        mesh(memory, entry, materials)
    farmer(memory)
    # The sculpts that came before Astra's: nothing may load them again.
    keep = {entry["name"] for entry in entries}
    for path in assets.list_assets(CHARACTER, recursive=False):
        name = path.rsplit("/", 1)[-1].split(".")[0]
        if name.startswith("SM_F_") and name not in keep:
            if assets.delete_asset(path.split(".")[0]):
                memory.known.pop(path.split(".")[0], None)
                log(f"deleted old {name}")
            else:
                fail(f"could not delete old {name}")
    if failed:
        raise RuntimeError("; ".join(failed))
    log(f"ready: {len(entries)} meshes, {len(materials)} materials")


if __name__ == "__main__":
    main()
