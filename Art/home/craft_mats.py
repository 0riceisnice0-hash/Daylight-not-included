"""CRAFT (Beta 3, PROCESS_V5): scanned PBR for the hut and the hardware. Needs the editor.
Sources (CC0, see each folder's SOURCE.json): Poly Haven rough_wood (0.5 m), green_metal_rust (1 m); ambientCG Metal038 (spangled
galvanised steel). Textures go to /Game/Textures/Sourced as T_SRC_<id>_<kind>.

Materials (all new names, so nothing C++ holds at start is touched) and the mesh slots they take over (SLOTS):
  M_HutTimber      <- M_HutWood    the hut. Vertex colour from Art/home/hut.py: R damp (1 dry .. 0 soaked), G wear, B stock
                                   (0 grey shingle, .36 dark frame, .8 light pine), A end grain. UV: U = across / 60 cm, V = along / 120 cm.
  M_Craft_Galv     <- M_Fac_Steel  galvanised steel. Factory3 vertex colour (Art/factory3/f3lib.bake_wear): R grime, G edge wear.
  M_Craft_Paint    <- M_Fac_Paint  ONE muted paint (worn green-grey); worn edges (G) go through to galvanised steel.
  M_Craft_Wood     <- M_Wood       weathered timber, no vertex colour (home props have none).
  M_Craft_Iron     <- M_Metal      dark iron for fixings, hinges, lamp frames (no vertex colour).
  M_Craft_PaintPlain <- M_MetalPainted  the same paint for props without wear colours (rust spots from the scan only).
Box-projected meshes (factory3, home props) have 1 UV unit per metre. Each material breaks its tiling with a slow world-space variation."""
import os, sys

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "factory"))
import import_factory as F

E, P = unreal, unreal.MaterialProperty
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
SRC = os.path.join(ROOT, "Art", "sourced")
DEST = "/Game/Textures/Sourced"

SLOTS = {"M_HutWood": "/Game/Materials/M_HutTimber", "M_Fac_Steel": "/Game/Materials/M_Craft_Galv",
         "M_Fac_Paint": "/Game/Materials/M_Craft_Paint", "M_Wood": "/Game/Materials/M_Craft_Wood",
         "M_Metal": "/Game/Materials/M_Craft_Iron", "M_MetalPainted": "/Game/Materials/M_Craft_PaintPlain",
         "M_Fac_Solar": "/Game/Materials/M_Craft_Solar"}

# id -> {kind: file under Art/sourced}. kind: diff (sRGB colour), nor (DirectX normal), arm (AO/Rough/Metal), rough, metal (grey masks)
SETS = {
    "rough_wood": {"diff": "polyhaven/rough_wood/rough_wood_diff_2k.jpg", "nor": "polyhaven/rough_wood/rough_wood_nor_dx_2k.jpg",
                   "arm": "polyhaven/rough_wood/rough_wood_arm_2k.jpg"},
    "green_metal_rust": {"diff": "polyhaven/green_metal_rust/green_metal_rust_diff_2k.jpg",
                         "nor": "polyhaven/green_metal_rust/green_metal_rust_nor_dx_2k.jpg",
                         "arm": "polyhaven/green_metal_rust/green_metal_rust_arm_2k.jpg"},
    "Metal038": {"diff": "ambientcg/Metal038/Metal038_2K-JPG_Color.jpg", "nor": "ambientcg/Metal038/Metal038_2K-JPG_NormalDX.jpg",
                 "rough": "ambientcg/Metal038/Metal038_2K-JPG_Roughness.jpg"},
}
NOTES = []


def _import(path, name):
    task = unreal.AssetImportTask()
    for key, value in (("filename", path), ("destination_path", DEST), ("destination_name", name),
                       ("automated", True), ("replace_existing", True), ("save", False)):
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    return assets.load_asset(f"{DEST}/{name}")


def textures():
    """Imports each set once (DNI_CRAFT_REIMPORT=1 forces). Returns {(id, kind): Texture2D}."""
    if not assets.does_directory_exist(DEST):
        assets.make_directory(DEST)
    again = os.environ.get("DNI_CRAFT_REIMPORT") == "1"
    found = {}
    for aid, kinds in SETS.items():
        for kind, rel in kinds.items():
            name = f"T_SRC_{aid}_{kind}"
            tex = None if again else assets.load_asset(f"{DEST}/{name}") if assets.does_asset_exist(f"{DEST}/{name}") else None
            if tex is None:
                tex = _import(os.path.join(SRC, rel), name)
                if tex is None:
                    raise RuntimeError(f"{name}: {rel} did not import")
                tex.set_editor_property("srgb", kind == "diff")
                tex.set_editor_property("compression_settings", {
                    "nor": unreal.TextureCompressionSettings.TC_NORMALMAP,
                    "diff": unreal.TextureCompressionSettings.TC_DEFAULT}.get(kind, unreal.TextureCompressionSettings.TC_MASKS))
                if kind == "nor":
                    tex.set_editor_property("flip_green_channel", False)
                assets.save_loaded_asset(tex, False)
                NOTES.append(f"imported {name}")
            # VRAM (CRITIC 039, user's 8 GB card): 2K only where it covers big surfaces (the hut), 1K for tiling hardware.
            cap = 2048 if aid == "rough_wood" else 1024
            group = {"nor": unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP, "diff": unreal.TextureGroup.TEXTUREGROUP_WORLD}.get(
                kind, unreal.TextureGroup.TEXTUREGROUP_WORLD_SPECULAR)
            if tex.get_editor_property("max_texture_size") != cap or tex.get_editor_property("lod_group") != group:
                tex.set_editor_property("max_texture_size", cap)
                tex.set_editor_property("lod_group", group)
                assets.save_loaded_asset(tex, False)
                NOTES.append(f"capped {name} at {cap}")
            found[(aid, kind)] = tex
    return found


class G(F.Graph):
    """Graph plus samplers, masks and the world-space helpers."""

    def sample(self, tex, uv, kind):
        k = unreal.MaterialSamplerType
        st = {"diff": k.SAMPLERTYPE_COLOR, "nor": k.SAMPLERTYPE_NORMAL}.get(kind, k.SAMPLERTYPE_MASKS)
        return self.node(E.MaterialExpressionTextureSample, {"UVs": uv} if uv is not None else None, texture=tex, sampler_type=st)

    def uv(self, su, sv=None):
        tc = self.node(E.MaterialExpressionTextureCoordinate)
        return self.mul(tc, self.node(E.MaterialExpressionConstant2Vector, r=su, g=su if sv is None else sv))

    def ch(self, a, c):
        return self.node(E.MaterialExpressionComponentMask, {"": a}, r=c == "r", g=c == "g", b=c == "b", a=c == "a")

    def sat(self, a):
        return self.node(E.MaterialExpressionSaturate, {"": a})

    def lum(self, a):
        return self.node(E.MaterialExpressionDotProduct, {"A": a, "B": self.colour(0.3, 0.59, 0.11)})

    def world_uv(self, metres):
        """World XY + a little Z, in tiles of `metres`, for broad variation that never lines up with the texture's own repeat."""
        wp = self.node(E.MaterialExpressionWorldPosition)
        xy = self.node(E.MaterialExpressionComponentMask, {"": wp}, r=True, g=True, b=False, a=False)
        z = self.ch(wp, "b")
        return self.mul(self.add(xy, self.mul(z, self.const(0.37))), self.const(1.0 / (metres * 100.0)))

    def macro(self, tex, metres, lo, hi):
        """lo..hi from a blurred (low-mip) look at a texture spread over `metres`: big soft patches, not a print."""
        s = self.node(E.MaterialExpressionTextureSample, {"UVs": self.world_uv(metres)}, texture=tex,
                      sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_BIAS,
                      const_mip_value=4)
        v = self.sat(self.mul(self.add(self.ch(s, "g"), self.const(-0.35)), self.const(2.2)))
        return self.mix(self.const(lo), self.const(hi), v)

    def finish(self):
        for flag in ("used_with_instanced_static_meshes", "used_with_nanite"):
            self.m.set_editor_property(flag, True)
        self.done()


def hut_timber(t):
    """Rough-sawn timber (scan) on every board, tinted by stock; damp at the foot, wear on bevels, rings on cut ends."""
    g = G("M_HutTimber")
    uv = g.uv(1.2, 2.4)  # 60 cm across, 120 cm along -> the scan's 50 cm tile at true size, grain along the board
    bc = g.sample(t["rough_wood", "diff"], uv, "diff")
    nm = g.sample(t["rough_wood", "nor"], uv, "nor")
    arm = g.sample(t["rough_wood", "arm"], uv, "arm")
    vc = g.node(E.MaterialExpressionVertexColor)
    stock = (vc, "B")
    # Stock tints over the scan's own colour (scan average ~0.145/0.122/0.095 linear). Shingle: silver-grey; frame: dark stain; boards: warm pine.
    shingle, frame, pine = g.colour(0.80, 0.84, 0.92), g.colour(0.62, 0.43, 0.30), g.colour(1.60, 1.24, 0.90)
    low = g.mix(shingle, frame, g.sat(g.mul(stock, g.const(2.8))))
    tint = g.mix(low, pine, g.sat(g.mul(g.add(stock, g.const(-0.40)), g.const(2.6))))
    col = g.mul(g.node(E.MaterialExpressionComponentMask, {"": bc}, r=True, g=True, b=True, a=False), tint)
    col = g.mul(col, g.macro(t["rough_wood", "arm"], 2.7, 0.80, 1.12))
    # End grain: darker, warmer, faint rings round the cut's centre (hut.py centres end UVs on 50,50).
    rings = g.node(E.MaterialExpressionSine, {"": g.mul(g.node(E.MaterialExpressionDistance, {
        "A": g.node(E.MaterialExpressionTextureCoordinate), "B": g.node(E.MaterialExpressionConstant2Vector, r=50.0, g=50.0)}), g.const(7.0))})
    endcol = g.mul(g.mul(col, g.colour(0.62, 0.50, 0.40)), g.add(g.const(0.9), g.mul(rings, g.const(0.12))))
    end = (vc, "A")
    col = g.mix(col, endcol, end)
    damp = (vc, "R")  # 1 dry .. 0 soaked
    col = g.mul(col, g.mix(g.const(0.42), g.const(1.0), damp))
    wear = (vc, "G")
    col = g.mix(col, g.add(g.mul(col, g.const(1.32)), g.colour(0.03, 0.022, 0.014)), g.mul(wear, g.const(0.7)))
    g.out(col, P.MP_BASE_COLOR)
    g.out(nm, P.MP_NORMAL, "RGB")
    g.out(g.ch(arm, "r"), P.MP_AMBIENT_OCCLUSION)
    rough = g.add(g.mul(g.ch(arm, "g"), g.const(0.3)), g.const(0.62))
    rough = g.mix(g.const(0.40), rough, damp)          # damp wood is a little glossy
    g.out(g.sat(g.add(rough, g.mul(wear, g.const(-0.22)))), P.MP_ROUGHNESS)
    g.out(g.const(0.4), P.MP_SPECULAR)
    g.finish()


def galv_parts(g, t, scale):
    uv = g.uv(scale)
    bc = g.sample(t["Metal038", "diff"], uv, "diff")
    nm = g.sample(t["Metal038", "nor"], uv, "nor")
    rg = g.sample(t["Metal038", "rough"], uv, "rough")
    rgb = g.node(E.MaterialExpressionComponentMask, {"": bc}, r=True, g=True, b=True, a=False)
    col = g.mul(rgb, g.const(3.4))                     # scan average ~0.12 -> zinc ~0.4
    rough = g.add(g.mul(g.ch(rg, "r"), g.const(0.40)), g.const(0.42))   # dull, so it catches the cave's soft light instead of mirroring black
    return col, nm, rough


def galv(t, name="M_Craft_Galv", dark=1.0, wear_colours=True):
    g = G(name)
    col, nm, rough = galv_parts(g, t, 1.3)
    col = g.mul(col, g.macro(t["rough_wood", "arm"], 1.9, 0.72, 1.08))
    if dark != 1.0:
        col = g.mul(col, g.const(dark))
    if wear_colours:
        vc = g.node(E.MaterialExpressionVertexColor)
        col = g.mul(col, g.add(g.mul((vc, "R"), g.const(0.6)), g.const(0.4)))      # grime low down
        wear = (vc, "G")
        col = g.mix(col, g.mul(col, g.const(1.45)), wear)                                  # rubbed edges: brighter, polished
        rough = g.mix(rough, g.mul(rough, g.const(0.55)), wear)
    g.out(col, P.MP_BASE_COLOR)
    g.out(nm, P.MP_NORMAL, "RGB")
    g.out(g.const(1.0), P.MP_METALLIC)
    g.out(g.sat(rough), P.MP_ROUGHNESS)
    g.finish()


def paint(t, name="M_Craft_Paint", wear_colours=True):
    """One muted paint: the scan's worn green, pulled toward grey. Where wear (G) is, the paint is gone and galvanised steel shows."""
    g = G(name)
    uv = g.uv(1.0)
    bc = g.sample(t["green_metal_rust", "diff"], uv, "diff")
    nm = g.sample(t["green_metal_rust", "nor"], uv, "nor")
    arm = g.sample(t["green_metal_rust", "arm"], uv, "arm")
    rgb = g.node(E.MaterialExpressionComponentMask, {"": bc}, r=True, g=True, b=True, a=False)
    grey = g.lum(rgb)
    col = g.mul(g.mix(rgb, grey, g.const(0.38)), g.const(2.3))       # muted, lighter so it reads in the cave
    col = g.mul(col, g.macro(t["rough_wood", "arm"], 1.7, 0.80, 1.10))
    rough = g.add(g.mul(g.ch(arm, "g"), g.const(0.35)), g.const(0.45))
    metal = g.ch(arm, "b")
    normal = nm
    if wear_colours:
        vc = g.node(E.MaterialExpressionVertexColor)
        col = g.mul(col, g.add(g.mul((vc, "R"), g.const(0.55)), g.const(0.45)))
        scol, snm, srough = galv_parts(g, t, 1.3)
        # Paint goes where the edge wear is strong; break the edge up with the scan's own rust/height so it is ragged, not a stripe.
        chip = g.sat(g.mul(g.add((vc, "G"), g.mul(g.add(g.ch(arm, "g"), g.const(-0.5)), g.const(0.8))), g.const(2.2)))
        col = g.mix(col, g.mul(scol, g.const(1.2)), chip)
        rough = g.mix(rough, g.mul(srough, g.const(0.6)), chip)
        metal = g.mix(metal, g.const(1.0), chip)
    g.out(col, P.MP_BASE_COLOR)
    g.out(normal, P.MP_NORMAL, "RGB")
    g.out(g.ch(arm, "r"), P.MP_AMBIENT_OCCLUSION)
    g.out(g.sat(rough), P.MP_ROUGHNESS)
    g.out(metal, P.MP_METALLIC)
    g.finish()


def wood(t):
    """Weathered timber for props (crates, decks, stands): the same scan, warm-grey, 1 UV unit = 1 m."""
    g = G("M_Craft_Wood")
    uv = g.uv(2.0)
    bc = g.sample(t["rough_wood", "diff"], uv, "diff")
    nm = g.sample(t["rough_wood", "nor"], uv, "nor")
    arm = g.sample(t["rough_wood", "arm"], uv, "arm")
    rgb = g.node(E.MaterialExpressionComponentMask, {"": bc}, r=True, g=True, b=True, a=False)
    col = g.mul(g.mul(rgb, g.colour(1.30, 1.05, 0.80)), g.macro(t["rough_wood", "arm"], 2.3, 0.75, 1.10))
    g.out(col, P.MP_BASE_COLOR)
    g.out(nm, P.MP_NORMAL, "RGB")
    g.out(g.ch(arm, "r"), P.MP_AMBIENT_OCCLUSION)
    g.out(g.sat(g.add(g.mul(g.ch(arm, "g"), g.const(0.3)), g.const(0.6))), P.MP_ROUGHNESS)
    g.out(g.const(0.4), P.MP_SPECULAR)
    g.finish()


def cable():
    """M_Mac_Cable (ADNIPowerCables prefers it over M_Fac_Strip): dark rubber sheath, not orange tape (CRITIC 037).
    Custom data 0 = Power (dead 0, live 0.45): a faint warm pulse running along a live cable, readable but not neon."""
    g = G("M_Mac_Cable")
    power = g.data("Power", 0)
    wp = g.node(E.MaterialExpressionWorldPosition)
    run = g.add(g.mul(g.add(g.ch(wp, "r"), g.ch(wp, "g")), g.const(0.01)), g.mul(g.node(E.MaterialExpressionTime), g.const(-0.9)))
    wave = g.sat(g.mul(g.add(g.node(E.MaterialExpressionSine, {"": run}, period=1.0), g.const(-0.6)), g.const(2.5)))
    g.out(g.colour(0.028, 0.026, 0.024), P.MP_BASE_COLOR)
    g.out(g.const(0.62), P.MP_ROUGHNESS)
    g.out(g.mul(g.colour(1.0, 0.48, 0.12), g.mul(g.add(g.mul(wave, g.const(0.9)), g.const(0.1)), g.mul(power, g.const(0.9)))), P.MP_EMISSIVE_COLOR)
    g.finish()


def solar():
    """M_Craft_Solar (slot M_Fac_Solar): blue-black cells behind glass with thin silver busbars; custom data 0 = Output.
    Lit: a deep sheen and a faint glow, not Lego blue (CRITIC 037)."""
    g = G("M_Craft_Solar")
    out = g.data("Output", 0)
    uv = g.node(E.MaterialExpressionTextureCoordinate)
    cells = g.node(E.MaterialExpressionFrac, {"": g.mul(uv, g.const(6.5))})
    lines = g.sat(g.mul(g.add(g.node(E.MaterialExpressionMax, {"A": g.add(g.const(0.06), g.mul(g.ch(cells, "r"), g.const(-1.0))),
                                                               "B": g.add(g.const(0.06), g.mul(g.ch(cells, "g"), g.const(-1.0)))}), g.const(0.0)), g.const(40.0)))
    base = g.mix(g.colour(0.006, 0.008, 0.016), g.colour(0.010, 0.020, 0.050), out)
    g.out(g.mix(base, g.colour(0.35, 0.36, 0.38), lines), P.MP_BASE_COLOR)
    g.out(g.mix(g.const(0.10), g.const(0.45), lines), P.MP_ROUGHNESS)
    g.out(g.mix(g.const(0.2), g.const(1.0), lines), P.MP_METALLIC)
    g.out(g.const(0.7), P.MP_SPECULAR)
    g.out(g.mul(g.colour(0.08, 0.22, 0.7), g.mul(out, g.const(0.12))), P.MP_EMISSIVE_COLOR)
    g.finish()


# ---------------------------------------------------------------- scanned models (Poly Haven, CC0) -> /Game/Meshes/SM_PH_<id>
# Placed from C++ (DNIArt::Mesh("SM_PH_<id>")): ADNIHome hangs the industrial lamp at the hut; a missing mesh is simply skipped.
MODELS = ["hanging_industrial_lamp", "metal_toolbox", "metal_jerrycan", "wooden_crate_01", "wooden_stool_02", "Barrel_01"]


def _model_material(aid, glass=False):
    """diff / nor_dx / arm from the model's own textures; the glass slot is a warm glowing bulb glass (the lamp is the hut's practical)."""
    folder = os.path.join(SRC, "polyhaven", aid, "textures")
    name = f"M_PH_{aid}{'_glass' if glass else ''}"
    g = G(name)
    if glass:
        g.out(g.colour(1.0, 0.86, 0.62), P.MP_BASE_COLOR)
        g.out(g.const(0.15), P.MP_ROUGHNESS)
        g.out(g.colour(9.0, 5.4, 2.2), P.MP_EMISSIVE_COLOR)
        g.finish()
        return g.m
    t = {}
    for kind, file in (("diff", f"{aid}_diff_1k.jpg"), ("nor", f"{aid}_nor_dx_1k.jpg"), ("arm", f"{aid}_arm_1k.jpg")):
        tname = f"T_PH_{aid}_{kind}"
        tex = assets.load_asset(f"{DEST}/{tname}") if assets.does_asset_exist(f"{DEST}/{tname}") and os.environ.get("DNI_CRAFT_REIMPORT") != "1" else None
        if tex is None and os.path.isfile(os.path.join(folder, file)):
            tex = _import(os.path.join(folder, file), tname)
            tex.set_editor_property("srgb", kind == "diff")
            tex.set_editor_property("compression_settings", {"nor": unreal.TextureCompressionSettings.TC_NORMALMAP,
                                                             "diff": unreal.TextureCompressionSettings.TC_DEFAULT}.get(kind, unreal.TextureCompressionSettings.TC_MASKS))
            assets.save_loaded_asset(tex, False)
        if tex is not None and tex.get_editor_property("max_texture_size") != 1024:
            tex.set_editor_property("max_texture_size", 1024); assets.save_loaded_asset(tex, False)
        t[kind] = tex
    if t.get("diff"):
        g.out(g.sample(t["diff"], None, "diff"), P.MP_BASE_COLOR, "RGB")
    if t.get("nor"):
        g.out(g.sample(t["nor"], None, "nor"), P.MP_NORMAL, "RGB")
    if t.get("arm"):
        a = g.sample(t["arm"], None, "arm")
        g.out(a, P.MP_AMBIENT_OCCLUSION, "R"); g.out(a, P.MP_ROUGHNESS, "G"); g.out(a, P.MP_METALLIC, "B")
    if aid == "hanging_industrial_lamp" and os.path.isfile(os.path.join(folder, f"{aid}_emissive_1k.png")):
        tname = f"T_PH_{aid}_emissive"
        tex = assets.load_asset(f"{DEST}/{tname}") if assets.does_asset_exist(f"{DEST}/{tname}") else _import(os.path.join(folder, f"{aid}_emissive_1k.png"), tname)
        if tex is None:
            NOTES.append(f"{tname}: emissive PNG did not import"); g.finish(); return g.m
        e = g.sample(tex, None, "diff")
        g.out(g.mul(g.node(E.MaterialExpressionComponentMask, {"": e}, r=True, g=True, b=True, a=False), g.colour(12.0, 7.0, 3.0)), P.MP_EMISSIVE_COLOR)
    g.finish()
    return g.m


def models():
    opts = unreal.FbxImportUI()
    for key, value in (("import_mesh", True), ("import_as_skeletal", False), ("import_materials", False), ("import_textures", False),
                       ("import_animations", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        opts.set_editor_property(key, value)
    opts.static_mesh_import_data.set_editor_property("combine_meshes", True)
    opts.static_mesh_import_data.set_editor_property("auto_generate_collision", False)
    for aid in MODELS:
        name = f"SM_PH_{aid}"
        fbx = os.path.join(SRC, "polyhaven", aid, f"{aid}.fbx")
        mesh = assets.load_asset(f"/Game/Meshes/{name}") if assets.does_asset_exist(f"/Game/Meshes/{name}") else None
        if mesh is None or os.environ.get("DNI_CRAFT_REIMPORT") == "1":
            task = unreal.AssetImportTask()
            for key, value in (("filename", fbx), ("destination_path", "/Game/Meshes"), ("destination_name", name), ("automated", True),
                               ("replace_existing", True), ("save", False), ("options", opts)):
                task.set_editor_property(key, value)
            tools.import_asset_tasks([task])
            mesh = assets.load_asset(f"/Game/Meshes/{name}")
            if not isinstance(mesh, unreal.StaticMesh):
                NOTES.append(f"{name}: FBX did not import"); continue
        body, glass = _model_material(aid), None
        for i, slot in enumerate(mesh.static_materials):
            if "glass" in str(slot.material_slot_name).lower():
                glass = glass or _model_material(aid, glass=True)
                mesh.set_material(i, glass)
            else:
                mesh.set_material(i, body)
        box = mesh.get_bounding_box()
        NOTES.append(f"{name}: {len(mesh.static_materials)} slots, bounds z {box.min.z:.0f}..{box.max.z:.0f} x {box.min.x:.0f}..{box.max.x:.0f}")
        assets.save_loaded_asset(mesh, False)


def build_all():
    t = textures()
    hut_timber(t)
    galv(t)
    paint(t)
    wood(t)
    galv(t, "M_Craft_Iron", dark=0.45, wear_colours=False)
    paint(t, "M_Craft_PaintPlain", wear_colours=False)
    cable()
    solar()
    try:
        models()
    except Exception as error:  # props are optional: the materials must still land
        NOTES.append(f"models failed: {error}")
    unreal.log("craft_mats: " + "; ".join(NOTES + ["materials built: " + ", ".join(v.rsplit("/", 1)[-1] for v in SLOTS.values())]))
