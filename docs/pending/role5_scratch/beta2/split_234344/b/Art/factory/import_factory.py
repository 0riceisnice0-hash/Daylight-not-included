"""Factory textures, special materials and sounds. Called by tools/build_level.py as import_factory.main(); needs the editor.
Safe to run again: everything is rebuilt in place."""
import os

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
assets = unreal.EditorAssetLibrary
edit = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
P = unreal.MaterialProperty
E = unreal
LOOPS = ("S_Fac_BeltLoop", "S_Fac_LiftLoop")


def bring_in(path, folder):
    name = os.path.splitext(os.path.basename(path))[0]
    task = unreal.AssetImportTask()
    for key, value in (("filename", path), ("destination_path", folder), ("destination_name", name),
                       ("automated", True), ("replace_existing", True), ("save", False)):
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    made = assets.load_asset(f"{folder}/{name}")
    if made is None:
        raise RuntimeError(f"{name} did not import")
    return made


def textures():
    found = {}
    folder = os.path.join(HERE, "textures")
    for file in sorted(os.listdir(folder)):
        if not file.endswith(".png"):
            continue
        texture = bring_in(os.path.join(folder, file), "/Game/Textures")
        kind = file[:-4].rsplit("_", 1)[-1]
        texture.set_editor_property("srgb", kind == "BC")
        texture.set_editor_property("compression_settings", {
            "N": unreal.TextureCompressionSettings.TC_NORMALMAP,
            "ORM": unreal.TextureCompressionSettings.TC_MASKS}.get(kind, unreal.TextureCompressionSettings.TC_DEFAULT))
        assets.save_loaded_asset(texture, False)
        found[kind] = texture
    return found


def sounds():
    folder = os.path.join(HERE, "sounds")
    attenuation_path = "/Game/Sounds/A_Fac_Near"
    if assets.does_asset_exist(attenuation_path):
        near = assets.load_asset(attenuation_path)
    else:
        near = tools.create_asset("A_Fac_Near", "/Game/Sounds", unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
    settings = near.get_editor_property("attenuation")
    settings.set_editor_property("attenuation_shape_extents", unreal.Vector(250, 0, 0))
    settings.set_editor_property("falloff_distance", 2200.0)
    near.set_editor_property("attenuation", settings)
    assets.save_loaded_asset(near, False)
    for file in sorted(os.listdir(folder)):
        if file.endswith(".wav"):
            wave = bring_in(os.path.join(folder, file), "/Game/Sounds")
            wave.set_editor_property("looping", file[:-4] in LOOPS)
            wave.set_editor_property("attenuation_settings", near)
            assets.save_loaded_asset(wave, False)


class Graph:
    """Small wrapper so each material reads as a list of steps."""

    def __init__(self, name):
        path = f"/Game/Materials/{name}"
        if assets.does_asset_exist(path):
            self.m = assets.load_asset(path)
            edit.delete_all_material_expressions(self.m)
        else:
            self.m = tools.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
        self.count = 0

    def node(self, cls, inputs=None, **props):
        self.count += 1
        made = edit.create_material_expression(self.m, cls, -1600 + 220 * (self.count % 7), 150 * (self.count // 7))
        for key, value in props.items():
            made.set_editor_property(key, value)
        for pin, source in (inputs or {}).items():
            a, out = source if isinstance(source, tuple) else (source, "")
            if not edit.connect_material_expressions(a, out, made, pin):
                raise RuntimeError(f"{self.m.get_name()}: {cls.__name__}.{pin} did not connect")
        return made

    def const(self, value):
        return self.node(E.MaterialExpressionConstant, r=value)

    def colour(self, r, g, b):
        return self.node(E.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(r, g, b, 1))

    def data(self, name, index, default=0.0):
        """One float per component, set from C++ with SetCustomPrimitiveDataFloat."""
        return self.node(E.MaterialExpressionScalarParameter, parameter_name=name, default_value=default,
                         use_custom_primitive_data=True, primitive_data_index=index)

    def mul(self, a, b):
        return self.node(E.MaterialExpressionMultiply, {"A": a, "B": b})

    def add(self, a, b):
        return self.node(E.MaterialExpressionAdd, {"A": a, "B": b})

    def mix(self, a, b, alpha):
        return self.node(E.MaterialExpressionLinearInterpolate, {"A": a, "B": b, "Alpha": alpha})

    def out(self, a, target, pin=""):
        if not edit.connect_material_property(a, pin, target):
            raise RuntimeError(f"{self.m.get_name()}: {target} did not connect")

    def done(self):
        edit.recompile_material(self.m)
        assets.save_loaded_asset(self.m, False)


def rubber(found):
    g = Graph("M_Fac_Rubber")
    uv = g.node(E.MaterialExpressionTextureCoordinate)
    # One tile is a metre. Unreal's V runs against the belt, so adding moves the tread forwards.
    # Tread + Speed * Time, see ADNIConveyor::ShowTread: a belt at a steady speed needs no work from the game.
    v = g.add(g.data("Tread", 0), g.mul(g.data("Speed", 1), g.node(E.MaterialExpressionTime)))
    moved = g.add(uv, g.node(E.MaterialExpressionAppendVector, {"A": g.const(0.0), "B": v}))
    kinds = unreal.MaterialSamplerType
    for kind, sampler in (("BC", kinds.SAMPLERTYPE_COLOR), ("N", kinds.SAMPLERTYPE_NORMAL), ("ORM", kinds.SAMPLERTYPE_MASKS)):
        s = g.node(E.MaterialExpressionTextureSample, {"UVs": moved}, texture=found[kind], sampler_type=sampler)
        if kind == "BC":
            g.out(s, P.MP_BASE_COLOR, "RGB")
        elif kind == "N":
            g.out(s, P.MP_NORMAL, "RGB")
        else:
            g.out(s, P.MP_AMBIENT_OCCLUSION, "R")
            g.out(s, P.MP_ROUGHNESS, "G")
            g.out(s, P.MP_METALLIC, "B")
    g.done()


def lamp():
    """State 0 red and dim, 0.5 amber, 1 green."""
    g = Graph("M_Fac_Lamp")
    state = g.data("State", 0)
    blink = g.data("Blink", 1, 1.0)
    low = g.node(E.MaterialExpressionSaturate, {"": g.mul(state, g.const(2.0))})
    high = g.node(E.MaterialExpressionSaturate, {"": g.add(g.mul(state, g.const(2.0)), g.const(-1.0))})
    colour = g.mix(g.mix(g.colour(0.35, 0.02, 0.01), g.colour(1.0, 0.42, 0.03), low), g.colour(0.10, 0.95, 0.28), high)
    g.out(g.mul(colour, g.const(0.5)), P.MP_BASE_COLOR)
    g.out(g.const(0.28), P.MP_ROUGHNESS)
    power = g.mix(g.const(0.12), g.const(3.2), low)
    g.out(g.mul(g.mul(colour, power), blink), P.MP_EMISSIVE_COLOR)
    g.done()


def strip():
    """The cable channel in a foundation: plain copper without power, warm with a slow ripple when it carries some."""
    g = Graph("M_Fac_Strip")
    power = g.data("Power", 0)
    at = g.node(E.MaterialExpressionWorldPosition)
    x = g.node(E.MaterialExpressionComponentMask, {"": at}, r=True, g=False, b=False, a=False)
    y = g.node(E.MaterialExpressionComponentMask, {"": at}, r=False, g=True, b=False, a=False)
    run = g.add(g.mul(g.add(x, y), g.const(0.008)), g.mul(g.node(E.MaterialExpressionTime), g.const(-0.7)))
    wave = g.node(E.MaterialExpressionSine, {"": run}, period=1.0)
    ripple = g.add(g.mul(wave, g.const(0.3)), g.const(0.7))
    g.out(g.mix(g.colour(0.10, 0.055, 0.035), g.colour(0.75, 0.36, 0.08), power), P.MP_BASE_COLOR)
    g.out(g.const(0.45), P.MP_ROUGHNESS)
    g.out(g.mul(g.mul(g.colour(1.0, 0.45, 0.08), ripple), g.mul(power, g.const(1.5))), P.MP_EMISSIVE_COLOR)
    g.done()


def solar():
    """Cells: near black when idle, deep blue and alive when lit. Output comes from the panel, not from the light itself."""
    g = Graph("M_Fac_Solar")
    power = g.data("Output", 0)
    uv = g.node(E.MaterialExpressionTextureCoordinate)
    v = g.node(E.MaterialExpressionComponentMask, {"": uv}, r=False, g=True, b=False, a=False)
    g.out(g.mix(g.colour(0.008, 0.012, 0.03), g.colour(0.02, 0.09, 0.30), power), P.MP_BASE_COLOR)
    g.out(g.const(0.16), P.MP_ROUGHNESS)
    g.out(g.const(0.35), P.MP_METALLIC)
    glow = g.mul(g.mix(g.const(0.45), g.const(1.0), v), g.mul(power, g.const(0.55)))
    g.out(g.mul(g.colour(0.05, 0.30, 1.0), glow), P.MP_EMISSIVE_COLOR)
    g.done()


def ghost():
    """See-through and rimmed, so shape and edges read at once. Blocked adds slanted stripes to the red."""
    g = Graph("M_Fac_Ghost")
    m = g.m
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    colour = g.node(E.MaterialExpressionVectorParameter, parameter_name="Colour", default_value=unreal.LinearColor(0.16, 0.85, 0.62, 1))
    blocked = g.node(E.MaterialExpressionScalarParameter, parameter_name="Blocked", default_value=0.0)
    rim = g.node(E.MaterialExpressionFresnel, exponent=2.2, base_reflect_fraction=0.12)
    at = g.node(E.MaterialExpressionWorldPosition)
    x = g.node(E.MaterialExpressionComponentMask, {"": at}, r=True, g=False, b=False, a=False)
    y = g.node(E.MaterialExpressionComponentMask, {"": at}, r=False, g=True, b=False, a=False)
    z = g.node(E.MaterialExpressionComponentMask, {"": at}, r=False, g=False, b=True, a=False)
    bars = g.node(E.MaterialExpressionSine, {"": g.mul(g.add(g.add(x, y), z), g.const(1.0 / 16.0))}, period=1.0)
    bars = g.node(E.MaterialExpressionSaturate, {"": g.mul(bars, g.const(6.0))})
    striped = g.mix(g.const(1.0), g.mix(g.const(0.25), g.const(1.35), bars), blocked)
    strength = g.add(g.mul(rim, g.const(1.1)), g.const(0.4))
    g.out(g.mul(g.mul(colour, strength), striped), P.MP_EMISSIVE_COLOR)
    g.out(g.node(E.MaterialExpressionSaturate, {"": g.mul(g.add(g.mul(rim, g.const(0.5)), g.const(0.28)), striped)}), P.MP_OPACITY)
    g.done()


def main():
    for folder in ("/Game/Textures", "/Game/Materials", "/Game/Sounds"):
        if not assets.does_directory_exist(folder):
            assets.make_directory(folder)
    rubber(textures())
    lamp()
    strip()
    solar()
    ghost()
    sounds()
    unreal.log("import_factory: done")
