"""HOME / CRAFT editor part (run by tools/build_level.py): M_HutWood, the hut's timber.
Reads the hut's vertex colour (Art/home/hut.py): R damp (1 dry .. 0 soaked), G wear, B stock (grey shingle .. dark stained frame ..
light pine), A end grain. One texture set (T_Wood_*) carries the grain; the stock tints, a broad world-space variation, damp and
wear make light wood read apart from dark wood and dry from damp with every fancy effect off. Safe to re-run."""
import os, sys

import unreal

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "factory"))
import import_factory as F

E, P = unreal, unreal.MaterialProperty
SLOTS = {"M_HutWood": "/Game/Materials/M_HutWood"}


def tex(name):
    return unreal.EditorAssetLibrary.load_asset(f"/Game/Textures/{name}")


def hut_wood():
    g = F.Graph("M_HutWood")
    kinds = unreal.MaterialSamplerType
    bc = g.node(E.MaterialExpressionTextureSample, texture=tex("T_Wood_BC"), sampler_type=kinds.SAMPLERTYPE_COLOR)
    nm = g.node(E.MaterialExpressionTextureSample, texture=tex("T_Wood_N"), sampler_type=kinds.SAMPLERTYPE_NORMAL)
    orm = g.node(E.MaterialExpressionTextureSample, texture=tex("T_Wood_ORM"), sampler_type=kinds.SAMPLERTYPE_MASKS)
    vc = g.node(E.MaterialExpressionVertexColor)
    sat = lambda a: g.node(E.MaterialExpressionSaturate, {"": a})

    # Stock: weathered shingles lose their colour, the frame is stained dark, the boards are light pine.
    lum = g.node(E.MaterialExpressionDotProduct, {"A": (bc, "RGB"), "B": g.colour(0.3, 0.59, 0.11)})
    grey_amt = sat(g.add(g.const(1.0), g.mul((vc, "B"), g.const(-3.0))))
    wood = g.mix((bc, "RGB"), lum, g.mul(grey_amt, g.const(0.7)))
    low = g.mix(g.colour(0.50, 0.47, 0.43), g.colour(0.50, 0.33, 0.21), sat(g.mul((vc, "B"), g.const(2.8))))
    tint = g.mix(low, g.colour(1.12, 0.99, 0.80), sat(g.mul(g.add((vc, "B"), g.const(-0.36)), g.const(2.3))))
    col = g.mul(wood, tint)

    # Broad variation over metres, so a wall never looks like one flat print.
    at = g.node(E.MaterialExpressionWorldPosition)
    macro = g.node(E.MaterialExpressionNoise, {"Position": at}, scale=0.006, levels=2, output_min=0.82, output_max=1.12, quality=1)
    col = g.mul(col, macro)

    # End grain: darker, with rings round the middle of the cut (hut.py centres the end UVs on 50,50).
    rings = g.node(E.MaterialExpressionSine, {"": g.mul(g.node(E.MaterialExpressionDistance, {"A": g.node(E.MaterialExpressionTextureCoordinate),
                                                                                           "B": g.node(E.MaterialExpressionConstant2Vector, r=50.0, g=50.0)}), g.const(6.0))})
    endcol = g.mul(col, g.add(g.const(0.5), g.mul(rings, g.const(0.08))))
    col = g.mix(col, g.mul(endcol, g.colour(1.0, 0.86, 0.74)), (vc, "A"))

    # Damp low down: darker and a little glossier.
    col = g.mul(col, g.mix(g.const(0.36), g.const(1.0), (vc, "R")))
    # Worn edges and the threshold: lighter and smoother, a strip that catches the light.
    col = g.mix(col, g.add(g.mul(col, g.const(1.35)), g.colour(0.035, 0.028, 0.02)), g.mul((vc, "G"), g.const(0.75)))
    g.out(col, P.MP_BASE_COLOR)
    g.out(nm, P.MP_NORMAL, "RGB")
    g.out(orm, P.MP_AMBIENT_OCCLUSION, "R")
    rough = g.mix(g.const(0.46), g.add(g.mul((orm, "G"), g.const(0.25)), g.const(0.66)), (vc, "R"))
    g.out(sat(g.add(rough, g.mul((vc, "G"), g.const(-0.26)))), P.MP_ROUGHNESS)
    g.out(g.const(0.35), P.MP_SPECULAR)
    g.out(g.const(0.0), P.MP_METALLIC)
    g.done()


def main():
    hut_wood()
    unreal.log("home ue_import: M_HutWood done")
