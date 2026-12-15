"""Factory3 editor part: the glass and pot-soil materials that plain textures cannot give. Called by tools/build_level.py (main()).
M_Fac_Rubber / M_Fac_Lamp / M_Fac_Strip / M_Fac_Solar still come from Art/factory/import_factory.py. Safe to re-run."""
import os, sys

import unreal

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "factory"))
import import_factory as F

E, P = unreal, unreal.MaterialProperty
SLOTS = {}


def translucent(g):
    g.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    g.m.set_editor_property("two_sided", True)


def glass():
    g = F.Graph("M_Fac_Glass"); translucent(g)
    rim = g.node(E.MaterialExpressionFresnel, exponent=3.0, base_reflect_fraction=0.04)
    g.out(g.colour(0.62, 0.86, 1.0), P.MP_BASE_COLOR)
    g.out(g.const(0.04), P.MP_ROUGHNESS)
    g.out(g.const(0.9), P.MP_SPECULAR)
    g.out(g.node(E.MaterialExpressionSaturate, {"": g.add(g.const(0.16), g.mul(rim, g.const(0.7)))}), P.MP_OPACITY)
    g.out(g.mul(g.colour(0.35, 0.6, 0.9), g.mul(rim, g.const(0.6))), P.MP_EMISSIVE_COLOR)
    g.done()


def half():
    g = F.Graph("M_Fac_GlassHalf"); translucent(g)
    rim = g.node(E.MaterialExpressionFresnel, exponent=2.0, base_reflect_fraction=0.1)
    g.out(g.colour(0.82, 0.88, 0.95), P.MP_BASE_COLOR)
    g.out(g.const(0.9), P.MP_METALLIC)
    g.out(g.const(0.06), P.MP_ROUGHNESS)
    g.out(g.node(E.MaterialExpressionSaturate, {"": g.add(g.const(0.4), g.mul(rim, g.const(0.4)))}), P.MP_OPACITY)
    g.done()


def frost():
    g = F.Graph("M_Fac_GlassFrost"); translucent(g)
    glow = g.data("Glow", 0, 0.3)
    rim = g.node(E.MaterialExpressionFresnel, exponent=2.5, base_reflect_fraction=0.1)
    g.out(g.colour(0.95, 0.92, 0.82), P.MP_BASE_COLOR)
    g.out(g.const(0.5), P.MP_ROUGHNESS)
    g.out(g.node(E.MaterialExpressionSaturate, {"": g.add(g.const(0.62), g.mul(rim, g.const(0.3)))}), P.MP_OPACITY)
    g.out(g.mul(g.colour(1.0, 0.82, 0.5), g.add(g.mul(glow, g.const(2.4)), g.mul(rim, g.const(0.2)))), P.MP_EMISSIVE_COLOR)
    g.done()


def soil():
    g = F.Graph("M_Fac_Soil")
    g.out(g.colour(0.1, 0.055, 0.035), P.MP_BASE_COLOR)
    g.out(g.const(0.95), P.MP_ROUGHNESS)
    g.done()


def tex(name):
    return unreal.EditorAssetLibrary.load_asset(f"/Game/Textures/{name}")


def calm(name, stem, rough_floor, metal_scale, tint):
    """Painted metal / steel without the hot edge highlights: roughness never below rough_floor, metal scaled down,
    base colour pulled down a little, NO emissive at all (the belts and crates must not glow)."""
    g = F.Graph(name)
    kinds = unreal.MaterialSamplerType
    def sample(kind, sampler):
        t = tex(f"T_{stem}_{kind}")
        return g.node(E.MaterialExpressionTextureSample, texture=t, sampler_type=sampler) if t else None
    bc = sample("BC", kinds.SAMPLERTYPE_COLOR)
    vc = g.node(E.MaterialExpressionVertexColor)                         # R grime multiplier, G edge wear (baked by Art/factory3/f3lib.py)
    if bc:
        grime = g.mix(g.const(0.55), g.const(1.0), (vc, "R"))
        aged = g.mul(g.mul((bc, "RGB"), g.colour(tint, tint, tint)), grime)
        g.out(g.mix(aged, g.colour(0.38, 0.36, 0.34), g.mul((vc, "G"), g.const(0.75))), P.MP_BASE_COLOR)
    else:
        g.out(g.colour(0.5 * tint, 0.5 * tint, 0.5 * tint), P.MP_BASE_COLOR)
    n = sample("N", kinds.SAMPLERTYPE_NORMAL)
    if n:
        g.out(n, P.MP_NORMAL, "RGB")
    orm = sample("ORM", kinds.SAMPLERTYPE_MASKS)
    if orm:
        g.out(orm, P.MP_AMBIENT_OCCLUSION, "R")
        g.out(g.add(g.mul((orm, "G"), g.const(1.0 - rough_floor)), g.const(rough_floor)), P.MP_ROUGHNESS)
        g.out(g.mul((orm, "B"), g.const(metal_scale)), P.MP_METALLIC)
    else:
        g.out(g.const(rough_floor + 0.1), P.MP_ROUGHNESS)
    g.out(g.const(0.3), P.MP_SPECULAR)
    g.out(g.colour(0, 0, 0), P.MP_EMISSIVE_COLOR)
    g.done()


def main():
    calm("M_Fac_Paint", "MetalPainted", 0.72, 0.0, 0.8)
    calm("M_Fac_Steel", "Metal", 0.6, 0.6, 0.8)
    glass(); half(); frost(); soil()
    unreal.log("factory3 ue_import: done")
