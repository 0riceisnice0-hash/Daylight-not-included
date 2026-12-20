"""ENVART (valley, 20 Dec): scanned PBR for the Valley map. Needs the editor; run by Art/valley/env/env_run.py (tools/env_mats.sh).
Everything goes to /Game/Valley/Env (textures in /Game/Valley/Env/Tex as T_V_<id>_<kind>). Nothing the cave uses is touched.

Sources: Poly Haven (CC0) and ambientCG (CC0); each folder under Art/sourced keeps SOURCE.json. Texture budget (user's 8 GB card at
1080p High): 2K only for surfaces that cover a lot of screen (walls, snow, ground, road), 1K for the rest.

The two looks (dni.Look.Style / MPC_DNI_Valley.Calm): 0 = naturalistic scans; 1 = calm: the same colours with quieter surface detail
(weaker normals, less tonal noise, flatter roughness). Shapes are simplified by the mesh variant (ADNIValleyHouse), not here.

Mesh conventions (Art/valley/env/houses.py): 1 UV unit = 1 m, V along each board. Vertex colour R grime (1 clean .. 0 dark),
G edge wear, B per-board random. Paint colour: custom primitive data 0..2 (linear RGB), set by ADNIValleyHouse.

Materials:
  M_V_Paint   painted board cladding, colour from custom data     M_V_Trim   off-white painted trim
  M_V_Roof    black painted metal roof                             M_V_Snow   snow (roofs, caps, drifts)
  M_V_Glass   dark window glass                                    M_V_Stone  granite plinth / walls
  M_V_Brick   chimney brick                                        M_V_Wood   dark weathered boards (doors, sheds, steps)
  M_V_Metal   galvanised steel (gutters, flashing, hardware)       M_V_Rubber black conveyor rubber
  M_V_Ground  auto landscape: snow on the level, rock on the steep, aerial scans far away. World-space, no UVs.
  M_V_Road    ploughed road (asphalt with packed snow)             M_V_Yard   trodden dirty snow (market yard, plots)
"""
import math
import os

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
SRC = os.path.join(ROOT, "Art", "sourced")
FOLDER = "/Game/Valley/Env"
TEX = FOLDER + "/Tex"
MPC = FOLDER + "/MPC_DNI_Valley"

E, P = unreal, unreal.MaterialProperty
assets = unreal.EditorAssetLibrary
edit = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
NOTES = []

PH = "polyhaven"


def ph(aid, nor="nor_dx", arm=True, res="2k"):
    d = {"diff": f"{PH}/{aid}/{aid}_diff_{res}.jpg", "nor": f"{PH}/{aid}/{aid}_{nor}_{res}.jpg"}
    if arm:
        d["arm"] = f"{PH}/{aid}/{aid}_arm_{res}.jpg"
    return d


# id -> ({kind: file}, max size). 2K = big surfaces only.
SETS = {
    "distressed_painted_planks": (ph("distressed_painted_planks"), 2048),
    "black_painted_planks": (ph("black_painted_planks"), 1024),
    "weathered_plank_siding": (ph("weathered_plank_siding"), 1024),
    "box_profile_metal_sheet": (ph("box_profile_metal_sheet"), 1024),
    "snow_02": (ph("snow_02"), 2048),
    "snow_03": (ph("snow_03"), 1024),
    "asphalt_snow": (ph("asphalt_snow"), 2048),
    "snow_field_aerial": (ph("snow_field_aerial"), 2048),
    "aerial_rocks_02": (ph("aerial_rocks_02"), 2048),
    "granite_wall": (ph("granite_wall"), 1024),
    "brick_4": (ph("brick_4"), 1024),
    "rusty_painted_metal": (ph("rusty_painted_metal"), 1024),
    "gravelly_sand": (ph("gravelly_sand"), 1024),
    "aerial_grass_rock": (ph("aerial_grass_rock"), 2048),
    "leafy_grass": (ph("leafy_grass"), 2048),       # summer valley (TERRAIN, siblings brief)
    "asphalt_02": (ph("asphalt_02"), 2048),
    "brushed_concrete": (ph("brushed_concrete"), 1024),
    "fir_twig": ({"diff": f"{PH}/fir_tree_01/textures/fir_tree_01_twig_diff_2k.png", "alpha": f"{PH}/fir_tree_01/textures/fir_tree_01_twig_alpha_2k.png",
                  "norgl": f"{PH}/fir_tree_01/textures/fir_tree_01_twig_nor_gl_2k.png", "rough": f"{PH}/fir_tree_01/textures/fir_tree_01_twig_rough_2k.png"}, 1024),
    "fir_bark": ({"diff": f"{PH}/fir_tree_01/textures/fir_tree_01_bark_diff_2k.png", "norgl": f"{PH}/fir_tree_01/textures/fir_tree_01_bark_nor_gl_2k.png",
                  "rough": f"{PH}/fir_tree_01/textures/fir_tree_01_bark_rough_2k.png"}, 1024),
    "Metal038": ({"diff": "ambientcg/Metal038/Metal038_2K-JPG_Color.jpg", "nor": "ambientcg/Metal038/Metal038_2K-JPG_NormalDX.jpg",
                  "rough": "ambientcg/Metal038/Metal038_2K-JPG_Roughness.jpg"}, 1024),
}


# (TERRAIN, siblings brief) Poly Haven CC0 props for the finished yard and ridge station (docs/valley/ENV_ASSETS.md). One material each,
# M_VP_<id>, straight from the scan (diff, DirectX normal, AO/rough/metal). Their meshes: env_meshes.import_props().
PROPS = ["rusted_spade_01", "watering_can_metal_01", "wooden_crate_01", "wooden_crate_02", "rubber_boots", "wooden_bucket_01", "barrel_03",
         "wooden_ladder", "painted_wooden_bench", "WoodenTable_01", "compost_bags"]
for _aid in PROPS:
    SETS["prop_" + _aid] = ({"diff": f"{PH}/{_aid}/textures/{_aid}_diff_2k.jpg", "nor": f"{PH}/{_aid}/textures/{_aid}_nor_dx_2k.jpg",
                             "arm": f"{PH}/{_aid}/textures/{_aid}_arm_2k.jpg"}, 1024)


def props(t):
    for aid in PROPS:
        key = "prop_" + aid
        if (key, "diff") not in t:
            NOTES.append(f"{aid}: textures missing"); continue
        g = VG("M_VP_" + aid, t["_mpc"])
        c, n, a = (g.sample(t[key, k], None, k) for k in ("diff", "nor", "arm"))
        g.out(g.rgb(c), P.MP_BASE_COLOR)
        g.out(n, P.MP_NORMAL)
        g.out(g.ch(a, "r"), P.MP_AMBIENT_OCCLUSION)
        g.out(g.ch(a, "g"), P.MP_ROUGHNESS)
        g.out(g.ch(a, "b"), P.MP_METALLIC)
        g.finish()


def _import(path, name):
    task = unreal.AssetImportTask()
    for key, value in (("filename", path), ("destination_path", TEX), ("destination_name", name),
                       ("automated", True), ("replace_existing", True), ("save", False)):
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    return assets.load_asset(f"{TEX}/{name}")


def textures():
    for d in (FOLDER, TEX):
        if not assets.does_directory_exist(d):
            assets.make_directory(d)
    again = os.environ.get("DNI_ENV_REIMPORT") == "1"
    found = {}
    for aid, (kinds, cap) in SETS.items():
        for kind, rel in kinds.items():
            name = f"T_V_{aid}_{kind}"
            path = f"{TEX}/{name}"
            tex = assets.load_asset(path) if (not again and assets.does_asset_exist(path)) else None
            if tex is None:
                src = os.path.join(SRC, rel)
                if not os.path.isfile(src):
                    NOTES.append(f"MISSING {rel}")
                    continue
                tex = _import(src, name)
                if tex is None:
                    raise RuntimeError(f"{name}: {rel} did not import")
                tex.set_editor_property("srgb", kind == "diff")
                tex.set_editor_property("compression_settings", {
                    "nor": unreal.TextureCompressionSettings.TC_NORMALMAP, "norgl": unreal.TextureCompressionSettings.TC_NORMALMAP,
                    "diff": unreal.TextureCompressionSettings.TC_DEFAULT}.get(kind, unreal.TextureCompressionSettings.TC_MASKS))
                if kind in ("nor", "norgl"):
                    tex.set_editor_property("flip_green_channel", kind == "norgl")
                NOTES.append(f"imported {name}")
            group = {"nor": unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP, "norgl": unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP, "diff": unreal.TextureGroup.TEXTUREGROUP_WORLD}.get(
                kind, unreal.TextureGroup.TEXTUREGROUP_WORLD_SPECULAR)
            if tex.get_editor_property("max_texture_size") != cap or tex.get_editor_property("lod_group") != group:
                tex.set_editor_property("max_texture_size", cap)
                tex.set_editor_property("lod_group", group)
                assets.save_loaded_asset(tex, False)   # only when changed: a running game holds the package files open
            elif f"imported {name}" in NOTES:
                assets.save_loaded_asset(tex, False)
            found[(aid, kind)] = tex
    return found


def collection():
    if assets.does_asset_exist(MPC):
        mpc = assets.load_asset(MPC)
    else:
        mpc = tools.create_asset("MPC_DNI_Valley", FOLDER, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    have_s = {str(p.get_editor_property("parameter_name")) for p in mpc.get_editor_property("scalar_parameters")}
    have_v = {str(p.get_editor_property("parameter_name")) for p in mpc.get_editor_property("vector_parameters")}
    scalars, vectors = list(mpc.get_editor_property("scalar_parameters")), list(mpc.get_editor_property("vector_parameters"))
    for name, value in {"Calm": 0.0}.items():
        if name not in have_s:
            e = unreal.CollectionScalarParameter(); e.set_editor_property("parameter_name", name); e.set_editor_property("default_value", value)
            scalars.append(e)
    for name, value in {"ToSun": (0.0, 0.97, 0.24, 0.0)}.items():
        if name not in have_v:
            e = unreal.CollectionVectorParameter(); e.set_editor_property("parameter_name", name); e.set_editor_property("default_value", unreal.LinearColor(*value))
            vectors.append(e)
    mpc.set_editor_property("scalar_parameters", scalars)
    mpc.set_editor_property("vector_parameters", vectors)
    assets.save_loaded_asset(mpc, False)
    return mpc


class VG:
    """Material graph in /Game/Valley/Env. Every texture sampler uses the shared world wrap sampler (no 16-sampler limit)."""

    def __init__(self, name, mpc):
        path = f"{FOLDER}/{name}"
        if assets.does_asset_exist(path):
            self.m = assets.load_asset(path)
            edit.delete_all_material_expressions(self.m)
        else:
            self.m = tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
        self.mpc = mpc
        self.count = 0
        self.name = name

    def node(self, cls, inputs=None, **props):
        self.count += 1
        made = edit.create_material_expression(self.m, cls, -2000 + 230 * (self.count % 8), 150 * (self.count // 8))
        for key, value in props.items():
            made.set_editor_property(key, value)
        for pin, source in (inputs or {}).items():
            a, out = source if isinstance(source, tuple) else (source, "")
            if not edit.connect_material_expressions(a, out, made, pin):
                raise RuntimeError(f"{self.name}: {cls.__name__}.{pin} did not connect")
        return made

    def const(self, v):
        return self.node(E.MaterialExpressionConstant, r=v)

    def colour(self, r, g, b):
        return self.node(E.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(r, g, b, 1))

    def mul(self, a, b):
        return self.node(E.MaterialExpressionMultiply, {"A": a, "B": b})

    def add(self, a, b):
        return self.node(E.MaterialExpressionAdd, {"A": a, "B": b})

    def sub(self, a, b):
        return self.node(E.MaterialExpressionSubtract, {"A": a, "B": b})

    def mix(self, a, b, alpha):
        return self.node(E.MaterialExpressionLinearInterpolate, {"A": a, "B": b, "Alpha": alpha})

    def sat(self, a):
        return self.node(E.MaterialExpressionSaturate, {"": a})

    def ch(self, a, c):
        return self.node(E.MaterialExpressionComponentMask, {"": a}, r=c == "r", g=c == "g", b=c == "b", a=c == "a")

    def rgb(self, a):
        return self.node(E.MaterialExpressionComponentMask, {"": a}, r=True, g=True, b=True, a=False)

    def lum(self, a):
        return self.node(E.MaterialExpressionDotProduct, {"A": a, "B": self.colour(0.3, 0.59, 0.11)})

    def calm(self):
        if not hasattr(self, "_calm"):
            self._calm = self.node(E.MaterialExpressionCollectionParameter, collection=self.mpc, parameter_name="Calm")
        return self._calm

    def by_look(self, natural, calm):
        """natural at Calm = 0, calm at Calm = 1."""
        return self.mix(self.const(natural) if isinstance(natural, (int, float)) else natural,
                        self.const(calm) if isinstance(calm, (int, float)) else calm, self.calm())

    def data(self, name, index, default=0.0):
        return self.node(E.MaterialExpressionScalarParameter, parameter_name=name, default_value=default,
                         use_custom_primitive_data=True, primitive_data_index=index)

    def uv(self, metres_per_tile, swap=False):
        """Mesh UV (1 unit = 1 m) scaled so the scan shows at its real size."""
        tc = self.node(E.MaterialExpressionTextureCoordinate)
        if swap:
            tc = self.node(E.MaterialExpressionComponentMask, {"": tc}, r=True, g=True)
            tc = self.node(E.MaterialExpressionAppendVector, {"A": self.ch(tc, "g"), "B": self.ch(tc, "r")})
        s = 1.0 / metres_per_tile
        return self.mul(tc, self.node(E.MaterialExpressionConstant2Vector, r=s, g=s))

    def world_xy(self, metres, offset=0.0):
        wp = self.node(E.MaterialExpressionWorldPosition)
        xy = self.node(E.MaterialExpressionComponentMask, {"": wp}, r=True, g=True)
        uv = self.mul(xy, self.const(1.0 / (metres * 100.0)))
        return self.add(uv, self.const(offset)) if offset else uv

    def sample(self, tex, uv, kind, mip_bias=None):
        k = unreal.MaterialSamplerType
        st = {"diff": k.SAMPLERTYPE_COLOR, "nor": k.SAMPLERTYPE_NORMAL, "norgl": k.SAMPLERTYPE_NORMAL}.get(kind, k.SAMPLERTYPE_MASKS)
        props = dict(texture=tex, sampler_type=st, sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
        if mip_bias is not None:
            props.update(mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_BIAS, const_mip_value=mip_bias)
        return self.node(E.MaterialExpressionTextureSample, {"UVs": uv} if uv is not None else None, **props)

    def flatten(self, normal, amount):
        """Normal map strength: amount 1 = as scanned, 0 = flat."""
        n = self.mix(self.colour(0.0, 0.0, 1.0), self.rgb(normal), amount)
        return self.node(E.MaterialExpressionNormalize, {"VectorInput": n})

    def macro(self, tex, metres, lo, hi):
        """lo..hi from a blurred look at a mask spread over `metres`: soft patches that never line up with the scan's own repeat."""
        s = self.sample(tex, self.world_xy(metres, 0.37), "arm", mip_bias=5)
        v = self.sat(self.mul(self.add(self.ch(s, "g"), self.const(-0.35)), self.const(2.2)))
        return self.mix(self.const(lo), self.const(hi), v)

    def out(self, a, target, pin=""):
        if not edit.connect_material_property(a, pin, target):
            raise RuntimeError(f"{self.name}: {target} did not connect")

    def finish(self, *flags):
        for flag in ("used_with_instanced_static_meshes", "used_with_nanite") + flags:
            self.m.set_editor_property(flag, True)
        edit.recompile_material(self.m)
        assets.save_loaded_asset(self.m, False)
        NOTES.append(f"built {self.name}")


def painted(t, name, paint, detail_n=0.85, detail_c=0.3, board_var=0.10):
    """Paint over vertical boards. paint = a node (custom data) or an RGB tuple. The scan gives the board pattern, grooves and the
    tired paint's tone; its own colour (grey-green, orange chips) is dropped: only its brightness is kept."""
    g = VG(name, t["_mpc"])
    uv = g.uv(1.6)
    bc = g.sample(t["distressed_painted_planks", "diff"], uv, "diff")
    nm = g.sample(t["distressed_painted_planks", "nor"], uv, "nor")
    arm = g.sample(t["distressed_painted_planks", "arm"], uv, "arm")
    base = g.colour(*paint) if isinstance(paint, tuple) else paint
    tone = g.mul(g.lum(g.rgb(bc)), g.const(1.0 / 0.33))            # scan average luminance ~0.33 -> 1
    tone = g.mix(g.const(1.0), tone, g.by_look(detail_n, detail_c))
    col = g.mul(base, tone)
    vc = g.node(E.MaterialExpressionVertexColor)
    board = g.add(g.mul(g.add(g.ch(vc, "b"), g.const(-0.5)), g.by_look(board_var * 2, board_var * 0.6)), g.const(1.0))
    col = g.mul(col, board)
    col = g.mul(col, g.mix(g.const(0.55), g.const(1.0), g.ch(vc, "r")))      # grime at the foot and under the eaves
    col = g.mul(col, g.mix(g.macro(t["distressed_painted_planks", "arm"], 3.1, 0.86, 1.08), g.const(1.0), g.calm()))
    g.out(col, P.MP_BASE_COLOR)
    g.out(g.flatten(nm, g.by_look(1.0, 0.35)), P.MP_NORMAL)
    g.out(g.mix(g.ch(arm, "r"), g.const(1.0), g.calm()), P.MP_AMBIENT_OCCLUSION)
    rough = g.add(g.mul(g.ch(arm, "g"), g.const(0.3)), g.const(0.55))
    g.out(g.sat(g.mix(rough, g.const(0.72), g.calm())), P.MP_ROUGHNESS)
    g.out(g.const(0.4), P.MP_SPECULAR)
    g.finish()


def paint_master(t):
    """M_V_Paint: colour from custom primitive data 0..2 (ADNIValleyHouse sets it; default Falu red)."""
    g = VG("M_V_Paint", t["_mpc"])
    uv = g.uv(1.6)
    bc = g.sample(t["distressed_painted_planks", "diff"], uv, "diff")
    nm = g.sample(t["distressed_painted_planks", "nor"], uv, "nor")
    arm = g.sample(t["distressed_painted_planks", "arm"], uv, "arm")
    r, gg, b = g.data("PaintR", 0, 0.20), g.data("PaintG", 1, 0.035), g.data("PaintB", 2, 0.025)
    base = g.node(E.MaterialExpressionAppendVector, {"A": g.node(E.MaterialExpressionAppendVector, {"A": r, "B": gg}), "B": b})
    tone = g.mul(g.lum(g.rgb(bc)), g.const(1.0 / 0.33))
    tone = g.mix(g.const(1.0), tone, g.by_look(0.85, 0.3))
    col = g.mul(base, tone)
    vc = g.node(E.MaterialExpressionVertexColor)
    col = g.mul(col, g.add(g.mul(g.add(g.ch(vc, "b"), g.const(-0.5)), g.by_look(0.2, 0.06)), g.const(1.0)))
    col = g.mul(col, g.mix(g.const(0.55), g.const(1.0), g.ch(vc, "r")))
    col = g.mul(col, g.mix(g.macro(t["distressed_painted_planks", "arm"], 3.1, 0.86, 1.08), g.const(1.0), g.calm()))
    g.out(col, P.MP_BASE_COLOR)
    g.out(g.flatten(nm, g.by_look(1.0, 0.35)), P.MP_NORMAL)
    g.out(g.mix(g.ch(arm, "r"), g.const(1.0), g.calm()), P.MP_AMBIENT_OCCLUSION)
    rough = g.add(g.mul(g.ch(arm, "g"), g.const(0.3)), g.const(0.55))
    g.out(g.sat(g.mix(rough, g.const(0.72), g.calm())), P.MP_ROUGHNESS)
    g.out(g.const(0.4), P.MP_SPECULAR)
    g.finish()


def scanned(t, name, aid, metres, tint, rough=(0.3, 0.55), swap=False, metallic=None, keep_colour=0.0, n_calm=0.35, use_vc=True,
            spec=0.45, rough_src="arm"):
    """A scan at its real size, tinted: keep_colour 0 = brightness only x tint, 1 = the scan's own colour x tint."""
    g = VG(name, t["_mpc"])
    uv = g.uv(metres, swap)
    bc = g.sample(t[aid, "diff"], uv, "diff")
    nm = g.sample(t[aid, "nor"], uv, "nor")
    mask = g.sample(t[aid, rough_src], uv, "arm")
    own = g.rgb(bc)
    grey = g.mul(g.lum(own), g.colour(1, 1, 1))
    col = g.mul(g.mix(grey, own, g.const(keep_colour)), g.colour(*tint))
    # calm: pull towards the scan's mean so the surface reads as one tone
    col = g.mix(col, g.mul(g.colour(*tint), g.const(0.33 if keep_colour == 0 else 0.33)), g.by_look(0.0, 0.45))
    if use_vc:
        vc = g.node(E.MaterialExpressionVertexColor)
        col = g.mul(col, g.mix(g.const(0.6), g.const(1.0), g.ch(vc, "r")))
    g.out(col, P.MP_BASE_COLOR)
    g.out(g.flatten(nm, g.by_look(1.0, n_calm)), P.MP_NORMAL)
    rchan = g.ch(mask, "g" if rough_src == "arm" else "r")
    r = g.add(g.mul(rchan, g.const(rough[0])), g.const(rough[1]))
    g.out(g.sat(g.mix(r, g.const(rough[1] + rough[0] * 0.5), g.calm())), P.MP_ROUGHNESS)
    if rough_src == "arm":
        g.out(g.mix(g.ch(mask, "r"), g.const(1.0), g.calm()), P.MP_AMBIENT_OCCLUSION)
    if metallic is not None:
        g.out(g.const(metallic), P.MP_METALLIC)
    g.out(g.const(spec), P.MP_SPECULAR)
    g.finish()


def glass(t):
    g = VG("M_V_Glass", t["_mpc"])
    g.out(g.colour(0.012, 0.014, 0.018), P.MP_BASE_COLOR)
    g.out(g.const(0.06), P.MP_ROUGHNESS)
    g.out(g.const(0.8), P.MP_SPECULAR)
    g.finish()


def rubber(t):
    """Conveyor belt rubber: near-black, dull, a faint lengthwise texture from the box-profile scan's roughness."""
    g = VG("M_V_Rubber", t["_mpc"])
    uv = g.uv(0.6)
    rg = g.sample(t["box_profile_metal_sheet", "arm"], uv, "arm")
    g.out(g.colour(0.022, 0.021, 0.020), P.MP_BASE_COLOR)
    g.out(g.sat(g.add(g.mul(g.ch(rg, "g"), g.const(0.15)), g.const(0.72))), P.MP_ROUGHNESS)
    g.out(g.const(0.35), P.MP_SPECULAR)
    g.finish()


def ground(t):
    """M_V_Ground: landscape auto-material in world space. Snow where it is level enough to hold it, rock on the steep, the scans at their
    true size near the player and the aerial scans (50-80 m tiles) further out, so a ridge 2 km away still has rock bands and snow
    patches instead of a smear. Rock is tri-planar (no streaks down cliffs). No paint layers: TERRAIN can add some later."""
    g = VG("M_V_Ground", t["_mpc"])
    depth = g.node(E.MaterialExpressionPixelDepth)
    far = g.sat(g.mul(g.add(depth, g.const(-6000.0)), g.const(1.0 / 30000.0)))      # 60 m .. 360 m
    nws = g.node(E.MaterialExpressionVertexNormalWS)
    an = g.node(E.MaterialExpressionAbs, {"": nws})
    w = g.mul(g.mul(an, an), g.mul(an, an))                                            # ^4: sharp blend between projections
    w = g.node(E.MaterialExpressionDivide, {"A": w, "B": g.add(g.add(g.ch(w, "r"), g.ch(w, "g")), g.ch(w, "b"))})
    wp = g.node(E.MaterialExpressionWorldPosition)

    def plane(a, b, metres, off):
        uv = g.node(E.MaterialExpressionAppendVector, {"A": g.ch(wp, a), "B": g.ch(wp, b)})
        return g.add(g.mul(uv, g.const(1.0 / (metres * 100.0))), g.const(off))

    def tri(aid, metres, off, kinds):
        out = {}
        for k in kinds:
            sx = g.sample(t[aid, k], plane("g", "b", metres, off), k)
            sy = g.sample(t[aid, k], plane("r", "b", metres, off + 0.31), k)
            sz = g.sample(t[aid, k], plane("r", "g", metres, off + 0.57), k)
            v = g.add(g.add(g.mul(sx, g.ch(w, "r")), g.mul(sy, g.ch(w, "g"))), g.mul(sz, g.ch(w, "b")))
            out[k] = v
        return out

    # near snow (level ground only: plain world XY)
    sn_uv = g.world_xy(2.0)
    sn_c, sn_n, sn_a = (g.sample(t["snow_02", k], sn_uv, k) for k in ("diff", "nor", "arm"))
    rk = tri("aerial_rocks_02", 9.0, 0.21, ("diff", "nor", "arm"))
    fr = tri("aerial_rocks_02", 50.0, 0.11, ("diff", "nor"))
    fs_uv = g.world_xy(80.0, 0.53)
    fs_c, fs_n = (g.sample(t["snow_field_aerial", k], fs_uv, k) for k in ("diff", "nor"))

    def wintry(c):
        rgb = g.rgb(c)
        return g.mul(g.mix(g.mul(g.lum(rgb), g.colour(1, 1, 1)), rgb, g.const(0.25)), g.colour(0.95, 0.93, 0.92))
    snow_near = g.mul(g.rgb(sn_c), g.const(1.02))
    # the aerial snow scan has black forest/rock holes: keep a third of its contrast, lifted to snow brightness
    fsl = g.lum(g.rgb(fs_c))
    snow_far = g.mul(g.colour(0.80, 0.82, 0.86), g.add(g.mul(fsl, g.const(0.45)), g.const(0.62)))
    snow = g.mix(snow_near, snow_far, far)
    rock = g.mix(wintry(rk["diff"]), wintry(fr["diff"]), far)
    slope = g.sub(g.const(1.0), g.ch(nws, "b"))
    brk = g.add(g.mul(g.ch(rk["arm"], "g"), g.const(0.25)), g.mul(g.ch(g.sample(t["snow_field_aerial", "arm"], g.world_xy(140.0, 0.7), "arm", 2), "g"), g.const(0.35)))
    rockiness = g.sat(g.mul(g.add(g.add(slope, brk), g.const(-0.62)), g.const(5.0)))   # ~35-45 deg: snow slides off
    col = g.mix(snow, rock, rockiness)
    nrm = g.mix(g.mix(sn_n, fs_n, far), g.mix(rk["nor"], fr["nor"], far), rockiness)
    g.out(col, P.MP_BASE_COLOR)
    g.out(g.flatten(nrm, g.by_look(1.0, 0.5)), P.MP_NORMAL)
    rough = g.mix(g.add(g.mul(g.ch(sn_a, "g"), g.const(0.2)), g.const(0.55)), g.add(g.mul(g.ch(rk["arm"], "g"), g.const(0.2)), g.const(0.7)), rockiness)
    g.out(g.sat(rough), P.MP_ROUGHNESS)
    g.out(g.const(0.5), P.MP_SPECULAR)
    g.finish()


def landscape(t):
    """M_V_Landscape: TERRAIN's weightmapped layers Snow, Rock, Grass, Road, Gravel (weight blend; tools/valley_weights.py).
    Against visible repetition (LEAD/CRITIC): every layer mixes its scan at two unrelated sizes in metres (e.g. 2.3 m and 8.7 m, rotated
    offsets) under a slow 180 m noise, has a 300 m macro brightness field, and swaps to aerial scans (50-80 m tiles) beyond ~100 m.
    Rock is tri-planar at two sizes (no streaks or a grid on cliffs). Snow and grass give way to rock by themselves on very steep ground,
    whatever the weights say. Calm look: weaker normals, less tonal noise."""
    g = VG("M_V_Landscape", t["_mpc"])
    depth = g.node(E.MaterialExpressionPixelDepth)
    far = g.sat(g.mul(g.add(depth, g.const(-9000.0)), g.const(1.0 / 25000.0)))       # 90 m .. 340 m
    nws = g.node(E.MaterialExpressionVertexNormalWS)
    an = g.node(E.MaterialExpressionAbs, {"": nws})
    w = g.mul(g.mul(an, an), g.mul(an, an))
    w = g.node(E.MaterialExpressionDivide, {"A": w, "B": g.add(g.add(g.ch(w, "r"), g.ch(w, "g")), g.ch(w, "b"))})
    wp = g.node(E.MaterialExpressionWorldPosition)

    def plane(a, b, metres, off):
        uv = g.node(E.MaterialExpressionAppendVector, {"A": g.ch(wp, a), "B": g.ch(wp, b)})
        return g.add(g.mul(uv, g.const(1.0 / (metres * 100.0))), g.const(off))

    def xy_rot(metres, off, turn):
        """World XY in tiles of `metres`, turned by `turn` radians so two layers' grids never line up."""
        xy = g.node(E.MaterialExpressionComponentMask, {"": wp}, r=True, g=True)
        c, s_ = math.cos(turn), math.sin(turn)
        u = g.add(g.mul(g.ch(xy, "r"), g.const(c)), g.mul(g.ch(xy, "g"), g.const(-s_)))
        v = g.add(g.mul(g.ch(xy, "r"), g.const(s_)), g.mul(g.ch(xy, "g"), g.const(c)))
        return g.add(g.mul(g.node(E.MaterialExpressionAppendVector, {"A": u, "B": v}), g.const(1.0 / (metres * 100.0))), g.const(off))

    # one slow noise field (from a low mip of the aerial snow scan at 180 m) decides which of the two sizes shows where
    field = g.ch(g.sample(t["snow_field_aerial", "arm"], xy_rot(180.0, 0.13, 0.7), "arm", 3), "g")
    pick = g.sat(g.mul(g.add(field, g.const(-0.45)), g.const(3.0)))
    macro = g.add(g.mul(g.ch(g.sample(t["aerial_rocks_02", "arm"], xy_rot(300.0, 0.41, 1.9), "arm", 4), "g"), g.by_look(0.22, 0.08)), g.by_look(0.89, 0.96))

    def two(aid, m1, m2, kinds=("diff", "nor", "arm")):
        a = {k: g.sample(t[aid, k], xy_rot(m1, 0.0, 0.0), k) for k in kinds}
        b = {k: g.sample(t[aid, k], xy_rot(m2, 0.37, 2.3), k) for k in kinds}
        return {k: g.mix(a[k], b[k], pick) for k in kinds}

    def tri(aid, metres, off, kinds):
        out = {}
        for k in kinds:
            sx = g.sample(t[aid, k], plane("g", "b", metres, off), k)
            sy = g.sample(t[aid, k], plane("r", "b", metres, off + 0.31), k)
            sz = g.sample(t[aid, k], plane("r", "g", metres, off + 0.57), k)
            out[k] = g.add(g.add(g.mul(sx, g.ch(w, "r")), g.mul(sy, g.ch(w, "g"))), g.mul(sz, g.ch(w, "b")))
        return out

    def wintry(c, keep=0.75):
        # (summer) keep most of the scan's own colour; a touch of desaturation so rock sits with the grass
        rgb = g.rgb(c)
        return g.mix(g.mul(g.lum(rgb), g.colour(1, 1, 1)), rgb, g.const(keep))

    # ---- rock: tri-planar at 11 m and 43 m, aerial 60 m far away
    r1, r2 = tri("aerial_rocks_02", 11.0, 0.21, ("diff", "nor")), tri("aerial_rocks_02", 43.0, 0.63, ("diff", "nor"))
    rock_c = g.mix(g.mix(wintry(r1["diff"]), wintry(r2["diff"]), g.mul(pick, g.const(0.6))), wintry(r2["diff"]), far)
    rock_n = g.mix(g.mix(r1["nor"], r2["nor"], g.mul(pick, g.const(0.6))), r2["nor"], far)
    rock_r = g.const(0.78)
    # ---- snow: 2.3 m / 8.7 m near, aerial 80 m far (contrast tamed)
    sn = two("snow_02", 2.3, 8.7)
    fs = g.sample(t["snow_field_aerial", "diff"], xy_rot(80.0, 0.53, 1.1), "diff")
    snow_far = g.mul(g.colour(0.80, 0.82, 0.86), g.add(g.mul(g.lum(g.rgb(fs)), g.const(0.45)), g.const(0.62)))
    snow_c = g.mix(g.rgb(sn["diff"]), snow_far, far)
    snow_n = sn["nor"]
    snow_r = g.add(g.mul(g.ch(sn["arm"], "g"), g.const(0.2)), g.const(0.55))
    # ---- grass (summer): leafy meadow scan near (2.3 m / 8.7 m), the aerial grass-and-rock scan far away (15 m / 37 m)
    gn = two("leafy_grass", 2.3, 8.7)
    gr = two("aerial_grass_rock", 15.0, 37.0)
    near_c = g.mul(g.rgb(gn["diff"]), g.colour(0.85, 1.0, 0.72))          # less autumn red, more green
    far_c = g.mul(g.rgb(gr["diff"]), g.colour(0.80, 0.95, 0.70))
    grass_c = g.mix(near_c, far_c, far)
    grass_n = g.mix(gn["nor"], gr["nor"], far)
    grass_r = g.const(0.85)
    # ---- road: ploughed asphalt with packed snow, 2.0 m / 7.3 m
    rd = two("asphalt_02", 2.0, 7.3)
    road_c, road_n = g.rgb(rd["diff"]), rd["nor"]
    road_r = g.add(g.mul(g.ch(rd["arm"], "g"), g.const(0.25)), g.const(0.55))
    # ---- gravel: frozen gravel paths and yards, 1.6 m / 5.9 m, greyed, frost in the hollows
    gv = two("gravelly_sand", 1.6, 5.9)
    gravel_c = wintry(gv["diff"], 0.8)
    gravel_n, gravel_r = gv["nor"], g.const(0.8)

    # (summer) there is no snow: anything still painted "Snow" draws as grass
    snow_c, snow_n, snow_r = grass_c, grass_n, grass_r
    # steep ground sheds turf: rock shows through whatever the paint says
    slope = g.sub(g.const(1.0), g.ch(nws, "b"))
    steep = g.sat(g.mul(g.add(slope, g.const(-0.42)), g.const(6.0)))   # from ~55 deg
    snow_c, snow_n = g.mix(snow_c, rock_c, steep), g.mix(snow_n, rock_n, steep)
    grass_c, grass_n = g.mix(grass_c, rock_c, steep), g.mix(grass_n, rock_n, steep)

    layers = [("Snow", snow_c, snow_n, snow_r), ("Rock", rock_c, rock_n, rock_r), ("Grass", grass_c, grass_n, grass_r),
              ("Road", road_c, road_n, road_r), ("Gravel", gravel_c, gravel_n, gravel_r)]

    def blend(index):
        inputs = []
        for name, *_ in layers:
            li = unreal.LayerBlendInput()
            li.set_editor_property("layer_name", name)
            li.set_editor_property("blend_type", unreal.LandscapeLayerBlendType.LB_WEIGHT_BLEND)
            inputs.append(li)
        node = g.node(E.MaterialExpressionLandscapeLayerBlend, layers=inputs)
        for name, *vals in layers:
            if not edit.connect_material_expressions(vals[index], "", node, f"Layer {name}"):
                raise RuntimeError(f"M_V_Landscape: Layer {name} pin")
        return node

    # Where nothing is painted yet (weights missing or a hole), fall back to the automatic snow/rock rule instead of black.
    total = None
    for name, *_ in layers:
        sample = g.node(E.MaterialExpressionLandscapeLayerSample, parameter_name=name, preview_weight=0.0)
        total = sample if total is None else g.add(total, sample)
    painted = g.sat(g.mul(total, g.const(4.0)))
    col = g.mul(g.mix(snow_c, blend(0), painted), macro)
    g.out(col, P.MP_BASE_COLOR)
    g.out(g.flatten(g.mix(snow_n, blend(1), painted), g.by_look(1.0, 0.5)), P.MP_NORMAL)
    g.out(g.sat(g.mix(snow_r, blend(2), painted)), P.MP_ROUGHNESS)
    g.out(g.const(0.5), P.MP_SPECULAR)
    g.finish()


def worldscan(t, name, aid, metres, tint=(1, 1, 1), rough=(0.25, 0.6)):
    """Road / yard: a ground scan in world space (works on landscape, splines and plain meshes)."""
    g = VG(name, t["_mpc"])
    uv = g.world_xy(metres)
    c, n, a = (g.sample(t[aid, k], uv, k) for k in ("diff", "nor", "arm"))
    col = g.mul(g.rgb(c), g.colour(*tint))
    col = g.mul(col, g.mix(g.macro(t["snow_02", "arm"], 7.0, 0.85, 1.08), g.const(1.0), g.calm()))
    g.out(col, P.MP_BASE_COLOR)
    g.out(g.flatten(n, g.by_look(1.0, 0.4)), P.MP_NORMAL)
    g.out(g.sat(g.add(g.mul(g.ch(a, "g"), g.const(rough[0])), g.const(rough[1]))), P.MP_ROUGHNESS)
    g.out(g.ch(a, "r"), P.MP_AMBIENT_OCCLUSION)
    g.finish()


def mirror(t):
    """M_V_Mirror: the collector's glass. A real second-surface mirror: very smooth, bright metal, a faint film of dust and drying
    streaks (from the concrete scan's roughness) so it reads as glass outdoors and not a chrome hole. Vertex R (1 clean .. 0 grimy) at the
    facet edges."""
    g = VG("M_V_Mirror", t["_mpc"])
    rg = g.sample(t["brushed_concrete", "arm"], g.uv(1.3), "arm")
    vc = g.node(E.MaterialExpressionVertexColor)
    dust = g.sat(g.add(g.mul(g.ch(rg, "g"), g.const(0.35)), g.mul(g.sub(g.const(1.0), g.ch(vc, "r")), g.const(0.6))))
    g.out(g.mix(g.colour(0.92, 0.93, 0.94), g.colour(0.35, 0.33, 0.30), g.mul(dust, g.const(0.5))), P.MP_BASE_COLOR)
    g.out(g.mix(g.const(1.0), g.const(0.3), dust), P.MP_METALLIC)
    g.out(g.sat(g.add(g.mul(dust, g.const(0.35)), g.const(0.03))), P.MP_ROUGHNESS)
    g.finish()


def bark(t):
    g = VG("M_VT_Bark", t["_mpc"])
    c, n, r = (g.sample(t["fir_bark", k], None, k) for k in ("diff", "norgl", "rough"))
    g.out(g.mul(g.rgb(c), g.const(0.9)), P.MP_BASE_COLOR)
    g.out(n, P.MP_NORMAL)
    g.out(g.sat(g.add(g.mul(g.ch(r, "r"), g.const(0.3)), g.const(0.6))), P.MP_ROUGHNESS)
    g.finish()


def twig(t):
    """M_VT_Twig: spruce needles on cards (masked, two-sided foliage). Winter: snow sits on the up-facing needles (world normal),
    darker, bluer green than the summer scan."""
    g = VG("M_VT_Twig", t["_mpc"])
    m = g.m
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    c, a, n, r = (g.sample(t["fir_twig", k], None, k) for k in ("diff", "alpha", "norgl", "rough"))
    # (summer, TERRAIN) no snow on the needles: the scan's own green, a little darker and less blue for Norwegian spruce
    green = g.mul(g.rgb(c), g.colour(0.70, 0.82, 0.68))
    snow = g.const(0.0)
    green = g.mul(green, g.const(0.8))
    g.out(green, P.MP_BASE_COLOR)
    g.out(n, P.MP_NORMAL)
    # alpha averages away in the small mips and the needles vanish: push it up so cards keep their coverage
    g.out(g.sat(g.mul(g.ch(a, "r"), g.const(1.8))), P.MP_OPACITY_MASK)
    g.out(g.sat(g.add(g.mul(g.ch(r, "r"), g.const(0.3)), g.const(0.55))), P.MP_ROUGHNESS)
    g.out(g.mul(g.mul(green, g.const(0.15)), g.sub(g.const(1.0), snow)), P.MP_SUBSURFACE_COLOR)   # faint: lit needles must not glow
    g.finish()


def water(t):
    """M_V_Water (TERRAIN): the river Måna. Opaque, dark peaty Norwegian river water, near-mirror smooth with a slow ripple normal
    (asphalt scan normal at 9 m, mostly flattened) so the sky reflection breaks up. No glow, no foam."""
    g = VG("M_V_Water", t["_mpc"])
    n = g.sample(t["asphalt_02", "nor"], g.world_xy(9.0), "nor")
    g.out(g.colour(0.018, 0.028, 0.022), P.MP_BASE_COLOR)
    g.out(g.flatten(n, g.const(0.25)), P.MP_NORMAL)
    g.out(g.const(0.06), P.MP_ROUGHNESS)
    g.out(g.const(0.0), P.MP_METALLIC)
    g.finish()


def build_all(only_landscape=False, only=None):
    t = textures()
    t["_mpc"] = collection()
    if only:
        for fn in only:
            globals()[fn](t)
        unreal.log("env_mats: " + "; ".join(NOTES))
        return
    if only_landscape:
        landscape(t)
        unreal.log("env_mats: " + "; ".join(NOTES))
        return
    paint_master(t)
    painted(t, "M_V_Trim", (0.58, 0.58, 0.54), detail_n=0.6, detail_c=0.2, board_var=0.04)
    scanned(t, "M_V_Roof", "box_profile_metal_sheet", 2.0, (0.10, 0.10, 0.11), rough=(0.25, 0.42), metallic=0.0, spec=0.5)
    # (summer) the houses no longer carry snow geometry (houses.py WINTER); anything left in the M_V_Snow slot draws as roof metal
    scanned(t, "M_V_Snow", "box_profile_metal_sheet", 2.0, (0.10, 0.10, 0.11), rough=(0.25, 0.42), metallic=0.0, spec=0.5)
    glass(t)
    scanned(t, "M_V_Stone", "granite_wall", 1.9, (1.0, 1.0, 1.0), rough=(0.25, 0.65), keep_colour=0.6)
    scanned(t, "M_V_Brick", "brick_4", 0.5, (1.0, 0.95, 0.92), rough=(0.25, 0.65), keep_colour=1.0)
    scanned(t, "M_V_Wood", "weathered_plank_siding", 1.57, (0.85, 0.80, 0.76), rough=(0.3, 0.6), swap=True, keep_colour=1.0)
    scanned(t, "M_V_Metal", "Metal038", 1.0, (3.2, 3.2, 3.3), rough=(0.4, 0.38), metallic=1.0, keep_colour=1.0, rough_src="rough")
    rubber(t)
    ground(t)
    landscape(t)
    mirror(t)
    scanned(t, "M_V_RustPaint", "rusty_painted_metal", 1.0, (1.0, 1.0, 1.0), rough=(0.3, 0.5), keep_colour=0.8, metallic=0.0)
    scanned(t, "M_V_Concrete", "brushed_concrete", 2.5, (1.0, 1.0, 1.0), rough=(0.25, 0.65), keep_colour=0.5)
    bark(t)
    twig(t)
    worldscan(t, "M_V_Road", "asphalt_02", 2.0)
    worldscan(t, "M_V_Yard", "gravelly_sand", 2.0, tint=(0.95, 0.93, 0.90), rough=(0.2, 0.65))
    water(t)
    unreal.log("env_mats: " + "; ".join(NOTES))
