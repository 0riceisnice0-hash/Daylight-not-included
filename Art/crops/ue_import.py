"""Editor side of the crops: the M_Crop material (skin colour from vertex colour, ripeness blend, glow). Run by tools/build_level.py.

Vertex colour RGB is the ripe colour, A is 1 where the unripe tint applies (fruit skin) and 0 elsewhere (stems, calyx, spots).
Parameters (set per fruit by Source/DNI/Crops/DNICropPlant.cpp): Ripeness 0..1, Unripe (colour), Glow (emissive strength).
"""
FOLDER = "/Game/Materials/Crops"
SLOTS = {"M_Crop": f"{FOLDER}/M_DNI_Crop"}


def main():
    import unreal

    edit = unreal.MaterialEditingLibrary
    assets = unreal.EditorAssetLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    P = unreal.MaterialProperty
    if not assets.does_directory_exist(FOLDER):
        assets.make_directory(FOLDER)
    name = "M_DNI_Crop"
    path = f"{FOLDER}/{name}"
    if assets.does_asset_exist(path):
        # Rebuilding a material that C++ or the map has already loaded crashes the editor: leave a held one alone.
        if unreal.find_object(None, f"{path}.{name}") is not None:
            unreal.log(f"crops: {name} is already loaded, left as it is")
            return
        material = assets.load_asset(path)
        edit.delete_all_material_expressions(material)
    else:
        material = tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())

    def node(cls, x, y, **props):
        made = edit.create_material_expression(material, cls, x, y)
        for key, value in props.items():
            made.set_editor_property(key, value)
        return made

    def link(a, out, b, pin):
        if not edit.connect_material_expressions(a, out, b, pin):
            raise RuntimeError(f"crop material link failed {a.get_name()}.{out} -> {b.get_name()}.{pin}")

    def prop(a, out, target):
        if not edit.connect_material_property(a, out, target):
            raise RuntimeError(f"crop material property failed {a.get_name()} -> {target}")

    vc = node(unreal.MaterialExpressionVertexColor, -1200, 0)
    ripeness = node(unreal.MaterialExpressionScalarParameter, -1200, 250, parameter_name="Ripeness", default_value=1.0)
    unripe = node(unreal.MaterialExpressionVectorParameter, -1200, 400, parameter_name="Unripe", default_value=unreal.LinearColor(0.16, 0.36, 0.04, 1))
    glow = node(unreal.MaterialExpressionScalarParameter, -1200, 600, parameter_name="Glow", default_value=0.0)
    # Vertex colours arrive a little dark: lift them as a power, the same for ripe and unripe.
    lift = node(unreal.MaterialExpressionConstant, -1000, -150, r=1.0)

    ripe_unripe = node(unreal.MaterialExpressionLinearInterpolate, -800, 250)
    link(unripe, "", ripe_unripe, "A")
    link(vc, "RGB", ripe_unripe, "B")
    link(ripeness, "", ripe_unripe, "Alpha")

    base = node(unreal.MaterialExpressionLinearInterpolate, -500, 100)
    link(vc, "RGB", base, "A")
    link(ripe_unripe, "", base, "B")
    link(vc, "A", base, "Alpha")
    prop(base, "", P.MP_BASE_COLOR)

    # Emissive: the ripe colour where the skin is, scaled by Glow.
    skin = node(unreal.MaterialExpressionMultiply, -500, 450)
    link(vc, "RGB", skin, "A")
    link(vc, "A", skin, "B")
    emit = node(unreal.MaterialExpressionMultiply, -250, 450)
    link(skin, "", emit, "A")
    link(glow, "", emit, "B")
    prop(emit, "", P.MP_EMISSIVE_COLOR)

    rough = node(unreal.MaterialExpressionConstant, -500, 700, r=0.5)
    prop(rough, "", P.MP_ROUGHNESS)
    edit.recompile_material(material)
    assets.save_loaded_asset(material, False)
    unreal.log(f"crops: built {path}")
