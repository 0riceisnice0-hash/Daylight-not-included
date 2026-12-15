"""Builds the beam, dust, glow and mirror materials in /Game/Materials/Light, and the cavern's rock, water and glow-worms.

Run inside the Unreal editor (Output Log, Python):  py "<project>/tools/materials_light.py"
Headless:  UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script="<project>/tools/materials_light.py"
Safe to run again: existing materials are rebuilt in place.

Parameter names are read by Source/DNI/Optics/DNIBeamVisuals.cpp. Change both together.
"""

import os
import struct
import tempfile
import zlib

FOLDER = "/Game/Materials/Light"

# Slot name -> material, for the importer. These replace its plain surface material.
ROCK_SLOTS = {
    "M_Cavern": "/Game/Materials/Cave/M_Cavern",
    "M_Water": "/Game/Materials/Cave/M_Water",
    "M_Glow": "/Game/Materials/Cave/M_Glow",
}

# Both shaders share the solver's 64x64 section map: R = where light starts along the beam (cm),
# G = where it stops, B = visible strength (about 1 in an ordinary beam, up to 2 in its core).

SHAFT_HLSL = r"""
// Back faces only, so the shaft is drawn once and still works with the camera inside it.
if (Side > 0) return 0;

float3 ToPixel = WorldPos - CamPos;
float PixelDist = max(length(ToPixel), 0.01);
float3 Dir = ToPixel / PixelDist;
float SceneDist = SceneZ * PixelDist / max(PixelZ, 0.01);

// Beam space: x along the beam, yz across it.
float3 Rel = CamPos - BeamOrigin.xyz;
float3 O = float3(dot(Rel, BeamAxis.xyz), dot(Rel, BeamU.xyz), dot(Rel, BeamV.xyz));
float3 D = float3(dot(Dir, BeamAxis.xyz), dot(Dir, BeamU.xyz), dot(Dir, BeamV.xyz));

float Radius = BeamHalfWidth * max(1.0, 1.0 + BeamSpread * BeamLength);
float DX = abs(D.x) < 1e-4 ? (D.x < 0 ? -1e-4 : 1e-4) : D.x;
float A0 = -O.x / DX;
float A1 = (BeamLength - O.x) / DX;
float T0 = max(0.0, min(A0, A1));
float T1 = min(SceneDist, max(A0, A1));

float QA = dot(D.yz, D.yz);
float QB = dot(O.yz, D.yz);
float QC = dot(O.yz, O.yz) - Radius * Radius;
if (QA > 1e-6)
{
    float Disc = QB * QB - QA * QC;
    if (Disc <= 0) return 0;
    float Root = sqrt(Disc);
    T0 = max(T0, (-QB - Root) / QA);
    T1 = min(T1, (-QB + Root) / QA);
}
else if (QC > 0) return 0;
if (T1 <= T0) return 0;

int Count = (int)clamp(Steps, 6.0, 32.0);
float StepSize = (T1 - T0) / Count;
float Jitter = InterleavedGradientNoise(Parameters.SvPosition.xy, (float)(View.StateFrameIndex % 8));

float Sum = 0;
for (int Index = 0; Index < Count; ++Index)
{
    float T = T0 + (Index + Jitter) * StepSize;
    float3 P = O + D * T;
    float2 UV = P.yz / (BeamHalfWidth * (1.0 + BeamSpread * P.x)) * 0.5 + 0.5;
    float3 Map = BeamMap.SampleLevel(BeamMapSampler, saturate(UV), 0).rgb;

    float Lit = Map.b * smoothstep(Map.r - 2.0, Map.r + 1.0, P.x) * (1.0 - smoothstep(Map.g - 2.0, Map.g + 3.0, P.x));
    Lit *= smoothstep(0.0, max(FadeIn, 1.0), P.x + 1.0);
    // No fogged-up screen when you walk through the light.
    Lit *= smoothstep(5.0, max(NearFade, 10.0), T);

    // The sun shaft thins towards the rim and melts into the air. A reflected beam keeps its edge.
    Lit *= lerp(lerp(0.04, 1.0, Sharpness), 1.0, 1.0 - smoothstep(0.0, 0.85, length(UV * 2.0 - 1.0)));

    // Slow curls of dust, fixed in the cave rather than to the beam.
    float3 W = (CamPos + Dir * T) * 0.024 + float3(0.045, -0.03, 0.02) * Clock;
    W += 0.8 * sin(W.yzx * 1.3 + Clock * 0.07);
    float Big = sin(W.x + sin(W.y * 1.7)) * sin(W.z * 1.3 + sin(W.x * 0.9));
    W = W.zxy * 2.6 + 0.6 * sin(W * 3.1);
    float Small = sin(W.x + sin(W.y * 1.4)) * sin(W.z + W.y * 0.6);
    // Broad thick and thin stretches along the shaft, so it never reads as a solid pole.
    float Drift = sin(P.x * 0.0105 - Clock * 0.11 + 1.4 * sin(P.x * 0.0037 + Clock * 0.05) + P.y * 0.02);
    Lit *= max(0.0, 1.0 + 0.60 * Big + 0.35 * Small + 0.35 * Drift);

    Sum += Lit * StepSize;
}

// Dust throws light forward: the beam is brightest when you look towards where it comes from.
float Phase = 0.75 + 0.6 * pow(saturate(-D.x), 3.0);
// Looking along a beam you are aiming, the dust would pile up in front of the spot it lands on.
Phase *= lerp(1.0, 0.45, smoothstep(0.45, 0.99, D.x));
// Levels off, so looking straight up the beam is bright but never a white-out.
return BeamColour.rgb * (Brightness * Phase * (1.0 - exp(-Sum / (BeamHalfWidth * lerp(3.4, 2.2, Sharpness)))));
"""

LIGHT_HLSL = r"""
// Trims a spot light to exactly what the solver says is lit, at any distance, with or without shadow maps.
float3 Rel = WorldPos - BeamOrigin.xyz;
float S = dot(Rel, BeamAxis.xyz);
float2 UV = float2(dot(Rel, BeamU.xyz), dot(Rel, BeamV.xyz)) / (BeamHalfWidth * max(0.05, 1.0 + BeamSpread * S));
if (any(abs(UV) > 1.0)) return 0;
float3 Map = BeamMap.SampleLevel(BeamMapSampler, UV * 0.5 + 0.5, 0).rgb;
// Some slack past the stop, so a plant is lit all through and not only as far as its hitbox.
float Lit = Map.b * step(Map.r - 6.0, S) * (1.0 - smoothstep(Map.g + 18.0, Map.g + 60.0, S));
// Light functions stop at 1. The light is set twice as strong, so the core can be brighter than the rim.
return saturate(Lit * 0.5).xxx;
"""

# Colour of the cavern. No texture lookups here: they stay graph nodes, so Nanite gets proper derivatives.
CAVERN_HLSL = r"""
float3 W = WorldPos;
float3 N = normalize(Normal);
float3 B = pow(abs(N), 5.0);
B /= B.x + B.y + B.z;

// Broad, slow warps, so no layer is level, even or the same thickness twice.
float WarpA = sin(W.x * 0.0021 + 1.3 * sin(W.y * 0.0013)) + sin(W.y * 0.0026 + 1.1 * sin(W.x * 0.0011) + 2.0);
float WarpB = sin(W.x * 0.0093 + W.y * 0.0041) * sin(W.y * 0.0082 - W.z * 0.003);
float Tone = dot(B, float3(RockX.g, RockY.g, RockZ.g)) * 2.0 - 1.0;
float H = W.z + WarpA * 95.0 + WarpB * 26.0 + W.x * 0.045 + Tone * 24.0;

float3 Slate = float3(0.135, 0.165, 0.212);
float3 Pale = float3(0.225, 0.268, 0.308);
float3 Plum = float3(0.185, 0.120, 0.205);
float3 Clay = float3(0.285, 0.165, 0.130);
float3 Ochre = float3(0.430, 0.255, 0.095);

float L1 = sin(H * 0.0113) + 0.7 * sin(H * 0.0047 + 1.7);
float L2 = sin(H * 0.0079 + 2.4) + 0.6 * sin(H * 0.0191 + 0.6);
float3 C = lerp(Slate, Plum, smoothstep(0.15, 0.55, L1));
C = lerp(C, Pale, smoothstep(0.55, 0.95, L2) * 0.85);
C = lerp(C, Clay, smoothstep(1.15, 1.45, L1 - L2 * 0.4) * 0.7);
// A thin seam of ochre now and then, swelling and pinching out.
float Seam = abs(frac(H / 610.0 + 0.23) - 0.5) * 610.0;
float Thick = 11.0 + 13.0 * sin(W.x * 0.0031 + W.y * 0.0044 + 1.0) + 7.0 * sin(W.y * 0.0103 - W.x * 0.006);
C = lerp(C, Ochre, (1.0 - smoothstep(Thick * 0.75, max(Thick, 1.0), Seam)) * step(1.0, Thick) * 0.85);

// Seen from above a layer is just a blob of colour: floors stay plain grey stone.
C = lerp(C, float3(0.160, 0.158, 0.165), smoothstep(0.75, 0.95, N.z) * 0.9);

C *= 1.0 + Tone * 0.95;

// Dust settles on ledges, earth lies where people walk.
float Edge = Paint.a;
C = lerp(C, float3(0.235, 0.215, 0.205) * (1.0 + Tone * 0.5), smoothstep(0.55, 0.95, N.z) * 0.45 * (1.0 - Paint.g));
float3 Earth = lerp(dot(DirtZ.rgb, float3(0.3, 0.59, 0.11)).xxx, DirtZ.rgb, 0.62) * 0.95;
// Worn paths between the start, pool, bed, lift and water stay earth. Away from them the stone comes through. Same lines as Art/cave/field.py.
float2 Ends[10] = { float2(-900, 250), float2(300, -300), float2(300, -300), float2(830, -250), float2(300, -300), float2(-500, -720),
    float2(-900, 250), float2(-310, 880), float2(300, -300), float2(1830, 300) };
float Path = 1e5;
for (int I = 0; I < 10; I += 2)
{
    float2 Along = Ends[I + 1] - Ends[I], From = W.xy - Ends[I];
    Path = min(Path, length(From - Along * saturate(dot(From, Along) / dot(Along, Along))));
}
float Patch = sin(W.x * 0.0071 + 1.7 * sin(W.y * 0.0049)) * sin(W.y * 0.0083 + 1.4 * sin(W.x * 0.0057 + 1.0)) + 0.4 * sin(W.x * 0.023 + W.y * 0.011) * sin(W.y * 0.027 - W.x * 0.008);
float Worn = 1.0 - smoothstep(45.0, 130.0, Path + Patch * 30.0);
float Ground = smoothstep(0.32, 0.62, Paint.g * lerp(0.55 + 0.6 * smoothstep(-0.75, -0.1, Patch), 1.0, Worn) + Tone * 0.22);
Earth *= lerp(1.0, 1.28, Worn * 0.8);
C = lerp(C, Earth, Ground);

// Worn, lighter arrises: the hand-sculpted read.
C *= 1.0 + 0.55 * smoothstep(0.35, 0.9, Edge) * (1.0 - Ground);
C *= lerp(0.30, 1.0, Paint.r);

// Damp hollows in the floor.
float Damp = smoothstep(0.75, 1.15, Patch * -1.0 + Tone * 0.25 + 0.25) * smoothstep(0.85, 0.97, N.z) * (1.0 - Worn);
float Wet = saturate(Paint.b * 1.25 + Tone * 0.25 * Paint.b);
Wet *= smoothstep(0.25, 0.6, Paint.b + 0.25 * sin(W.x * 0.021 + W.y * 0.026) * sin(W.y * 0.017 + W.z * 0.004));
Wet = max(Wet, Damp * 0.75);
C *= lerp(1.0, 0.48, Wet);
Roughness = lerp(lerp(0.86, 0.95, Ground) - Tone * 0.06, 0.16, Wet);
Occlusion = Paint.r;

// Whiteout blend of the three projections.
float3 TX = NormX * 2.0 - 1.0, TY = NormY * 2.0 - 1.0, TZ = NormZ * 2.0 - 1.0;
float Bump = lerp(0.5, 0.25, max(Ground, Wet * 0.6));
TX.xy *= Bump; TY.xy *= Bump; TZ.xy *= Bump;
TX = float3(TX.xy + N.yz, abs(TX.z) * N.x);
TY = float3(TY.xy + N.xz, abs(TY.z) * N.y);
TZ = float3(TZ.xy + N.xy, abs(TZ.z) * N.z);
WorldNormal = normalize(TX.zxy * B.x + TY.xzy * B.y + TZ.xyz * B.z);
return saturate(C);
"""

DUST_HLSL = r"""
float D = length(UV - 0.5) * 2.0;
float Core = saturate(1.0 - D);
return Colour.rgb * (Strength * Core * Core);
"""

GLOW_HLSL = r"""
float D = length(UV - 0.5) * 2.0;
float Halo = exp(-5.0 * D * D) * 0.7 + exp(-22.0 * D * D) * 0.3;
return Colour.rgb * (Strength * Halo * smoothstep(1.0, 0.6, D));
"""

BEAM_VECTORS = ("BeamOrigin", "BeamAxis", "BeamU", "BeamV")
BEAM_SCALARS = {"BeamHalfWidth": 40.0, "BeamLength": 500.0, "BeamSpread": 0.0}


def _png(path, rgba, size=4):
    row = b"\x00" + bytes(rgba) * size

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n")
        out.write(chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)))
        out.write(chunk(b"IDAT", zlib.compress(row * size)))
        out.write(chunk(b"IEND", b""))


def main():
    import unreal

    edit = unreal.MaterialEditingLibrary
    assets = unreal.EditorAssetLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()

    def open_material(name, folder=FOLDER):
        path = f"{folder}/{name}"
        if assets.does_asset_exist(path):
            material = assets.load_asset(path)
            edit.delete_all_material_expressions(material)
        else:
            material = tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
        if material is None:
            raise RuntimeError(f"could not create {path}")
        return material

    def finish(material):
        edit.recompile_material(material)
        assets.save_loaded_asset(material, False)
        unreal.log(f"materials_light: built {material.get_path_name()}")

    def node(material, cls, x, y, **props):
        made = edit.create_material_expression(material, cls, x, y)
        for key, value in props.items():
            made.set_editor_property(key, value)
        return made

    def link(a, a_out, b, b_in):
        if not edit.connect_material_expressions(a, a_out, b, b_in):
            raise RuntimeError(f"could not connect {a.get_name()}.{a_out} to {b.get_name()}.{b_in}")

    def emit(expression, material, prop=unreal.MaterialProperty.MP_EMISSIVE_COLOR, output=""):
        if not edit.connect_material_property(expression, output, prop):
            raise RuntimeError(f"could not connect {expression.get_name()} to {prop}")

    def custom(material, title, code, inputs, extra=()):
        """inputs: list of (name, expression, output name). extra: list of (name, output type)."""
        made = node(material, unreal.MaterialExpressionCustom, -300, 0,
                    code=code.strip(), description=title,
                    output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        pins = []
        for name, _, _ in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        made.set_editor_property("inputs", pins)
        more = []
        for name, kind in extra:
            out = unreal.CustomOutput()
            out.set_editor_property("output_name", name)
            out.set_editor_property("output_type", kind)
            more.append(out)
        if more:
            made.set_editor_property("additional_outputs", more)
        for name, source, output in inputs:
            link(source, output, made, name)
        return made

    def scalar(material, name, value, y):
        return node(material, unreal.MaterialExpressionScalarParameter, -800, y, parameter_name=name, default_value=value)

    def vector(material, name, value, y):
        return node(material, unreal.MaterialExpressionVectorParameter, -800, y, parameter_name=name,
                    default_value=unreal.LinearColor(*value))

    def near_position(material, cls, y):
        # The cave is metres across, so dropping large-world precision costs nothing and keeps the HLSL plain.
        position = node(material, cls, -1100, y)
        plain = node(material, unreal.MaterialExpressionTruncateLWC, -900, y)
        link(position, "", plain, "")
        return plain

    def additive(material, instanced):
        material.set_editor_property("material_domain", unreal.MaterialDomain.MD_SURFACE)
        material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
        material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        material.set_editor_property("two_sided", True)
        material.set_editor_property("use_translucency_vertex_fog", False)
        if instanced:
            edit.set_base_material_usage(material, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)

    # A placeholder for the section map. Its settings fix the sampler type the real one must match (linear colour).
    def placeholder_map():
        path = f"{FOLDER}/T_DNI_BeamMapDefault"
        if not assets.does_asset_exist(path):
            source = os.path.join(tempfile.gettempdir(), "T_DNI_BeamMapDefault.png")
            _png(source, (0, 255, 255, 255))
            task = unreal.AssetImportTask()
            for key, value in (("filename", source), ("destination_path", FOLDER), ("destination_name", "T_DNI_BeamMapDefault"),
                               ("automated", True), ("replace_existing", True), ("save", False)):
                task.set_editor_property(key, value)
            tools.import_asset_tasks([task])
        texture = assets.load_asset(path)
        if texture is None:
            raise RuntimeError(f"could not import {path}")
        texture.set_editor_property("srgb", False)
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
        texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        assets.save_loaded_asset(texture, False)
        return texture

    def beam_inputs(material, texture):
        world = near_position(material, unreal.MaterialExpressionWorldPosition, -500)
        pins = [("WorldPos", world, "")]
        y = -300
        for name in BEAM_VECTORS:
            pins.append((name, vector(material, name, (1.0, 0.0, 0.0, 0.0), y), ""))
            y += 180
        for name, value in BEAM_SCALARS.items():
            pins.append((name, scalar(material, name, value, y), ""))
            y += 90
        pins.append(("BeamMap", node(material, unreal.MaterialExpressionTextureObjectParameter, -800, y,
                                     parameter_name="BeamMap", texture=texture,
                                     sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), ""))
        return pins, y + 250

    if not assets.does_directory_exist(FOLDER):
        assets.make_directory(FOLDER)
    texture = placeholder_map()

    # Dusty shaft.
    shaft = open_material("M_DNI_BeamShaft")
    additive(shaft, instanced=False)
    shaft.set_editor_property("disable_depth_test", True)
    pins, y = beam_inputs(shaft, texture)
    pins += [
        ("CamPos", near_position(shaft, unreal.MaterialExpressionCameraPositionWS, -650), ""),
        ("SceneZ", node(shaft, unreal.MaterialExpressionSceneDepth, -800, y), ""),
        ("PixelZ", node(shaft, unreal.MaterialExpressionPixelDepth, -800, y + 120), ""),
        ("Clock", node(shaft, unreal.MaterialExpressionTime, -800, y + 220), ""),
        ("Side", node(shaft, unreal.MaterialExpressionTwoSidedSign, -800, y + 320), ""),
        ("BeamColour", vector(shaft, "BeamColour", (1.0, 0.76, 0.42, 1.0), y + 420), ""),
        ("Brightness", scalar(shaft, "Brightness", 0.0, y + 600), ""),
        ("Steps", scalar(shaft, "Steps", 20.0, y + 690), ""),
        ("FadeIn", scalar(shaft, "FadeIn", 1.0, y + 780), ""),
        ("NearFade", scalar(shaft, "NearFade", 70.0, y + 870), ""),
        ("Sharpness", scalar(shaft, "Sharpness", 0.3, y + 960), ""),
    ]
    emit(custom(shaft, "DNI beam shaft", SHAFT_HLSL, pins), shaft)
    finish(shaft)

    # Light function for the beam's spot lights.
    light = open_material("M_DNI_BeamLight")
    light.set_editor_property("material_domain", unreal.MaterialDomain.MD_LIGHT_FUNCTION)
    pins, _ = beam_inputs(light, texture)
    emit(custom(light, "DNI beam light", LIGHT_HLSL, pins), light)
    finish(light)

    # Camera-facing sprites: motes and glow. Brightness arrives per instance.
    for name, code, colour, softness in (
            ("M_DNI_Dust", DUST_HLSL, (1.0, 0.84, 0.58, 1.0), 4.0),
            ("M_DNI_Glow", GLOW_HLSL, (1.0, 0.70, 0.36, 1.0), 45.0)):
        sprite = open_material(name)
        additive(sprite, instanced=True)
        strength = node(sprite, unreal.MaterialExpressionPerInstanceCustomData, -800, 0, data_index=0, const_default_value=0.0)
        fade = node(sprite, unreal.MaterialExpressionDepthFade, -800, 120, fade_distance_default=softness)
        faded = node(sprite, unreal.MaterialExpressionMultiply, -600, 40)
        link(strength, "", faded, "A")
        link(fade, "", faded, "B")
        emit(custom(sprite, name, code, [
            ("UV", node(sprite, unreal.MaterialExpressionTextureCoordinate, -800, 240), ""),
            ("Strength", faded, ""),
            ("Colour", vector(sprite, "Colour", colour, 340), ""),
        ]), sprite)
        finish(sprite)

    cave_materials(locals())

    # Polished sheet metal: slightly cool and slightly soft, so it reads as a cheap mirror and not a hole.
    mirror = open_material("M_DNI_Mirror")
    tint = node(mirror, unreal.MaterialExpressionConstant3Vector, -400, 0, constant=unreal.LinearColor(0.80, 0.85, 0.90, 1.0))
    emit(tint, mirror, unreal.MaterialProperty.MP_BASE_COLOR)
    emit(node(mirror, unreal.MaterialExpressionConstant, -400, 200, r=1.0), mirror, unreal.MaterialProperty.MP_METALLIC)
    emit(node(mirror, unreal.MaterialExpressionConstant, -400, 300, r=0.07), mirror, unreal.MaterialProperty.MP_ROUGHNESS)
    finish(mirror)



def cave_texture(name, kind):
    """Imports a texture itself, so this script does not depend on what ran before it."""
    import unreal

    path = f"/Game/Textures/{name}"
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        task = unreal.AssetImportTask()
        source = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Art", "textures", name + ".png")
        for key, value in (("filename", source), ("destination_path", "/Game/Textures"), ("destination_name", name),
                           ("automated", True), ("replace_existing", True), ("save", False)):
            task.set_editor_property(key, value)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.EditorAssetLibrary.load_asset(path)
    if texture is None:
        raise RuntimeError(f"could not import {path}")
    texture.set_editor_property("srgb", kind == "COLOR")
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if kind == "NORMAL"
                                else unreal.TextureCompressionSettings.TC_DEFAULT)
    unreal.EditorAssetLibrary.save_loaded_asset(texture, False)
    return texture


def cave_materials(kit):
    """Rock and earth in one world-aligned material, dark water, glow-worms."""
    import unreal

    P = unreal.MaterialProperty
    F3, F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT3, unreal.CustomMaterialOutputType.CMOT_FLOAT1
    kinds = unreal.MaterialSamplerType
    node, link, emit, custom, finish = (kit[k] for k in ("node", "link", "emit", "custom", "finish"))
    folder = "/Game/Materials/Cave"
    if not unreal.EditorAssetLibrary.does_directory_exist(folder):
        unreal.EditorAssetLibrary.make_directory(folder)

    def constant(material, value, y):
        return node(material, unreal.MaterialExpressionConstant, -400, y, r=value)

    rock = kit["open_material"]("M_Cavern", folder)
    rock.set_editor_property("tangent_space_normal", False)
    kit["edit"].set_base_material_usage(rock, unreal.MaterialUsage.MATUSAGE_NANITE)
    position = kit["near_position"](rock, unreal.MaterialExpressionWorldPosition, -700)

    def plane(axes, size, y):
        mask = node(rock, unreal.MaterialExpressionComponentMask, -1700, y, r="x" in axes, g="y" in axes, b="z" in axes, a=False)
        scale = node(rock, unreal.MaterialExpressionMultiply, -1550, y, const_b=1.0 / size)
        link(position, "", mask, "")
        link(mask, "", scale, "A")
        return scale

    def sample(texture, where, kind, y):
        made = node(rock, unreal.MaterialExpressionTextureSample, -1300, y, texture=texture, sampler_type=kind,
                    sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
        link(where, "", made, "")
        return made

    base, bump = cave_texture("T_Cavern_M", "LINEAR"), cave_texture("T_Cavern_N", "NORMAL")
    dirt = cave_texture("T_Earth_BC", "COLOR")
    pins = [("WorldPos", position, ""),
            ("Normal", node(rock, unreal.MaterialExpressionVertexNormalWS, -900, -500), "")]
    paint = node(rock, unreal.MaterialExpressionVertexColor, -900, -350)
    joined = node(rock, unreal.MaterialExpressionAppendVector, -700, -350)
    link(paint, "", joined, "A")
    link(paint, "A", joined, "B")
    pins.append(("Paint", joined, ""))
    y = 0
    for axis, axes in (("X", "yz"), ("Y", "xz"), ("Z", "xy")):
        where = plane(axes, 420.0, y)
        pins.append((f"Rock{axis}", sample(base, where, kinds.SAMPLERTYPE_LINEAR_COLOR, y), "RGB"))
        normal = sample(bump, where, kinds.SAMPLERTYPE_NORMAL, y + 200)
        # Normal samples arrive as -1..1. The shader wants 0..1 for all its inputs.
        packed = node(rock, unreal.MaterialExpressionMultiply, -1050, y + 200, const_b=0.5)
        shifted = node(rock, unreal.MaterialExpressionAdd, -950, y + 200, const_b=0.5)
        link(normal, "RGB", packed, "A")
        link(packed, "", shifted, "A")
        pins.append((f"Norm{axis}", shifted, ""))
        y += 450
    pins.append(("DirtZ", sample(dirt, plane("xy", 560.0, y), kinds.SAMPLERTYPE_COLOR, y), "RGB"))
    skin = custom(rock, "DNI cavern", CAVERN_HLSL, pins, [("Roughness", F1), ("Occlusion", F1), ("WorldNormal", F3)])
    emit(skin, rock, P.MP_BASE_COLOR, "return")
    emit(skin, rock, P.MP_ROUGHNESS, "Roughness")
    emit(skin, rock, P.MP_AMBIENT_OCCLUSION, "Occlusion")
    emit(skin, rock, P.MP_NORMAL, "WorldNormal")
    finish(rock)

    # Still, dark and opaque: cheap, and Lumen can mirror the glow in it.
    water = kit["open_material"]("M_Water", folder)
    emit(node(water, unreal.MaterialExpressionConstant3Vector, -400, 0, constant=unreal.LinearColor(0.006, 0.020, 0.026, 1)), water, P.MP_BASE_COLOR)
    emit(constant(water, 0.04, 200), water, P.MP_ROUGHNESS)
    emit(constant(water, 0.6, 300), water, P.MP_SPECULAR)
    finish(water)

    worms = kit["open_material"]("M_Glow", folder)
    worms.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    emit(node(worms, unreal.MaterialExpressionVectorParameter, -400, 0, parameter_name="Colour",
              default_value=unreal.LinearColor(0.10, 0.24, 0.27, 1)), worms)
    finish(worms)


if __name__ == "__main__":
    main()
