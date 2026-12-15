"""Wet soil, poured water, growth glints and the marker colours. Run by tools/build_level.py; safe to run again.

M_DNI_WetSoil's Wetness is set by Source/DNI/Crops/DNICropPlant.cpp.
"""

import os

FOLDER = "/Game/Materials/Tools"

# Slot name -> material, for the importer. These replace its plain surface material.
SLOTS = {
    "M_Marker_Water": f"{FOLDER}/M_DNI_MarkerWater",
    "M_Marker_Sun": f"{FOLDER}/M_DNI_MarkerSun",
    "M_Marker_Ripe": f"{FOLDER}/M_DNI_MarkerRipe",
    "M_Marker_Leaf": f"{FOLDER}/M_DNI_MarkerLeaf",
    "M_Splitter_Glass": f"{FOLDER}/M_DNI_SplitterGlass",
}

WET_HLSL = r"""
// A soft-cornered patch with a ragged edge that creeps inwards as it dries.
float2 P = (UV - 0.5) * 2.0;
float D = pow(pow(abs(P.x), 3.0) + pow(abs(P.y), 3.0), 1.0 / 3.0);
D += 0.05 * sin(P.x * 11.0 + 2.0 * sin(P.y * 7.0)) + 0.04 * sin(P.y * 17.0 + P.x * 5.0);
float Reach = lerp(0.30, 0.96, sqrt(saturate(Wetness)));
return (1.0 - smoothstep(Reach - 0.22, Reach, D)) * smoothstep(0.0, 0.35, Wetness) * 0.86;
"""


def main():
    import unreal

    edit = unreal.MaterialEditingLibrary
    assets = unreal.EditorAssetLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    P = unreal.MaterialProperty
    if not assets.does_directory_exist(FOLDER):
        assets.make_directory(FOLDER)

    def start(name):
        path = f"{FOLDER}/{name}"
        if assets.does_asset_exist(path):
            material = assets.load_asset(path)
            edit.delete_all_material_expressions(material)
            return material
        return tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())

    def node(material, cls, y, **props):
        made = edit.create_material_expression(material, cls, -500, y)
        for key, value in props.items():
            made.set_editor_property(key, value)
        return made

    def emit(material, source, prop):
        if not edit.connect_material_property(source, "", prop):
            raise RuntimeError(f"could not connect {prop} in {material.get_name()}")

    def colour(material, value, prop, y=0):
        emit(material, node(material, unreal.MaterialExpressionConstant3Vector, y, constant=unreal.LinearColor(*value, 1)), prop)

    def number(material, value, prop, y):
        emit(material, node(material, unreal.MaterialExpressionConstant, y, r=value), prop)

    def finish(material):
        edit.recompile_material(material)
        assets.save_loaded_asset(material, False)

    wet = start("M_DNI_WetSoil")
    wet.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    wet.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    colour(wet, (0.012, 0.0075, 0.005), P.MP_BASE_COLOR)
    number(wet, 0.34, P.MP_ROUGHNESS, 100)
    mask = node(wet, unreal.MaterialExpressionCustom, 250, code=WET_HLSL.strip(), description="DNI wet soil",
                output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    pins = []
    for name in ("UV", "Wetness"):
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    mask.set_editor_property("inputs", pins)
    edit.connect_material_expressions(node(wet, unreal.MaterialExpressionTextureCoordinate, 350), "", mask, "UV")
    edit.connect_material_expressions(
        node(wet, unreal.MaterialExpressionScalarParameter, 450, parameter_name="Wetness", default_value=1.0), "", mask, "Wetness")
    emit(wet, mask, P.MP_OPACITY)
    finish(wet)

    # A little of its own light, so falling water can be seen in the dark half of the cave.
    water = start("M_DNI_Water")
    edit.set_base_material_usage(water, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    colour(water, (0.30, 0.52, 0.66), P.MP_BASE_COLOR)
    number(water, 0.08, P.MP_ROUGHNESS, 100)
    colour(water, (0.03, 0.07, 0.10), P.MP_EMISSIVE_COLOR, 200)
    finish(water)

    for name, value, instanced in (("M_DNI_Glint", (3.2, 2.1, 0.65), True),
                                   ("M_DNI_MarkerWater", (0.04, 0.36, 0.95), False),
                                   ("M_DNI_MarkerSun", (1.0, 0.52, 0.04), False),
                                   ("M_DNI_MarkerRipe", (0.95, 0.04, 0.02), False),
                                   ("M_DNI_MarkerLeaf", (0.06, 0.55, 0.08), False)):
        plain = start(name)
        plain.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        if instanced:
            edit.set_base_material_usage(plain, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
        else:
            # Markers are signs, not things: no leaf, tool or rock may hide them.
            plain.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
            plain.set_editor_property("disable_depth_test", True)
            number(plain, 1.0, P.MP_OPACITY, 100)
        colour(plain, value, P.MP_EMISSIVE_COLOR)
        finish(plain)

    crystal = start("M_DNI_SplitterGlass")
    colour(crystal, (0.52, 0.74, 0.86), P.MP_BASE_COLOR)
    number(crystal, 0.55, P.MP_METALLIC, 100)
    number(crystal, 0.05, P.MP_ROUGHNESS, 200)
    colour(crystal, (0.02, 0.05, 0.06), P.MP_EMISSIVE_COLOR, 300)
    finish(crystal)
    sounds(unreal, assets, tools)


def sounds(unreal, assets, tools):
    near_path = "/Game/Sounds/A_Tool_Near"
    if not assets.does_directory_exist("/Game/Sounds"):
        assets.make_directory("/Game/Sounds")
    near = assets.load_asset(near_path) if assets.does_asset_exist(near_path) else tools.create_asset(
        "A_Tool_Near", "/Game/Sounds", unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
    settings = near.get_editor_property("attenuation")
    settings.set_editor_property("attenuation_shape_extents", unreal.Vector(300, 0, 0))
    settings.set_editor_property("falloff_distance", 2600.0)
    near.set_editor_property("attenuation", settings)
    assets.save_loaded_asset(near, False)
    folder = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sounds")
    for file in sorted(os.listdir(folder)):
        if not file.endswith(".wav"):
            continue
        name = file[:-4]
        task = unreal.AssetImportTask()
        for key, value in (("filename", os.path.join(folder, file)), ("destination_path", "/Game/Sounds"),
                           ("destination_name", name), ("automated", True), ("replace_existing", True), ("save", False)):
            task.set_editor_property(key, value)
        tools.import_asset_tasks([task])
        wave = assets.load_asset(f"/Game/Sounds/{name}")
        if wave is None:
            raise RuntimeError(f"{name} did not import")
        wave.set_editor_property("attenuation_settings", near)
        assets.save_loaded_asset(wave, False)


if __name__ == "__main__":
    main()
