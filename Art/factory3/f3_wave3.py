"""Wave 3: upgrade tiers (mirrors, belt, harvester, generator) and the dark-end biome set (glowcaps, crystals, mine cart, rails, shoring, pool rim)."""
from f3lib import *
import f3_decor as D
import f3_optics as O, f3_belts, f3_machines
pb, wb = D.pb, D.wb
RNG = np.random.default_rng(7)


# ---------- mirror frame tiers (same pivot/axes/size as SM_Opt_MirrorFrame; glass part is shared) ----------
@part("SM_Opt_MirrorFrame_Tin", "optic", .5, note="Mirror tier 1 TIN (0.80): dull grey tin frame with rows of rivets, no trim. Same pivot/axes as SM_Opt_MirrorFrame; use SM_Opt_MirrorGlass.", pivots={"trunnion": [0, 0, 0]}, footprint="part")
def f(m):
    O.panel_frame(m, GREY, GREY, GREY)
    for s in (-1, 1):
        for k in range(-3, 4): bolt(m, (2.8, 33.4 * s, 9 * k), (1, 0, 0), 1.3, .9); bolt(m, (2.8, 9 * k, 33.4 * s), (1, 0, 0), 1.3, .9)


@part("SM_Opt_MirrorFrame_Silvered", "optic", .5, note="Mirror tier 2 SILVERED (0.88): bright clean silver-white frame with a thin brass trim line. Same pivot as SM_Opt_MirrorFrame.", pivots={"trunnion": [0, 0, 0]}, footprint="part")
def f(m):
    O.panel_frame(m, CREAM, YELLOW, CREAM)
    for s in (-1, 1): pb(m, (1.7, 0, 30.6 * s), (1, 62, 1), YELLOW); pb(m, (1.7, 30.6 * s, 0), (1, 1, 62), YELLOW)


@part("SM_Opt_MirrorFrame_Polished", "optic", .5, note="Mirror tier 3 POLISHED (0.94): bright polished-silver frame, navy trim, corner studs. Same pivot as SM_Opt_MirrorFrame.", pivots={"trunnion": [0, 0, 0]}, footprint="part")
def f(m):
    O.panel_frame(m, SKY, NAVY, CARD)
    for s in (-1, 1):
        pb(m, (1.8, 0, 33.4 * s), (1.8, 66, 2), CREAM); pb(m, (1.8, 33.4 * s, 0), (1.8, 2, 58), CREAM)


@part("SM_Opt_MirrorFrame_Sunglass", "optic", .5, note="Mirror tier 4 SUNGLASS (0.98): gold frame with orange corner crowns, ruby gems and a sun crest on the back. Same pivot as SM_Opt_MirrorFrame.", pivots={"trunnion": [0, 0, 0]}, footprint="part")
def f(m):
    O.panel_frame(m, ORANGE, YELLOW, YELLOW)
    for s in (-1, 1):
        pb(m, (1.8, 0, 33.4 * s), (2, 66, 2.4), YELLOW); pb(m, (1.8, 33.4 * s, 0), (2, 2.4, 58), YELLOW)
        for t in (-1, 1):
            c = np.array([4, 33.4 * s, 33.4 * t]); pb(m, c, (4, 11, 11), YELLOW, rot(0, 0, 45)); pb(m, c + [2.6, 0, 0], (2, 6, 6), RED, rot(0, 0, 45))
    lathe(m, [(.02, -17), (9, -17), (10, -18), (9, -19), (.02, -19)], P, 16, (0, 0, 0), rot(0, 90), ("cell", YELLOW))
    for a in range(0, 360, 45):
        v = rot(0, 0, a) @ np.array([0, 0, 17.]); pb(m, np.array([-16.5, v[1], v[2]]), (2, 3, 12), YELLOW)


# ---------- belt, harvester, generator upgrade tiers ----------
@part("SM_Belt_Straight_T2", "belt", .7, note="Belt tier 2 (upgraded): same sockets as SM_Belt_Straight (rubber top z30). Extra orange rail caps, side motor can and a brass drive roller cover. Item id suggestion BeltStraightT2.",
      sockets={"in": [-50, 0, 30], "out": [50, 0, 30], "item_surface": [0, 0, 30]}, footprint="1x1x1")
def f(m):
    PARTS["SM_Belt_Straight"]["fn"](m)
    for s in (-1, 1):
        pb(m, (0, 33 * s, 37.2), (96, 7, 1.8), ORANGE)
        for x in (-36, 0, 36): pb(m, (x, 40.6 * s, 22), (6, 1.6, 20), TEAL)
    cyl(m, (-14, 36, 14), (-14, 52, 14), 9, P, 14, ("cell", ORANGE)); cyl(m, (-14, 52, 14), (-14, 54, 14), 6, M, 10)
    for k in range(3): pb(m, (-14, 44, 14 + 5 * (k - 1) * 1.6), (14, 1.4, 1.6), CHAR)


@part("SM_Mac_HarvBase_T2", "machine", .7, note="Harvester tier 2 base: same size/sockets as SM_Mac_HarvBase, adds a second plinth step, orange strips, brass collar. Use the same arm parts (HarvHousing_T2 optional).", sockets={"turret": [0, 0, 26], "cable": [-34, 0, 14], "drop_cell_centre": [100, 0, 30]}, footprint="1x1x1")
def f(m):
    PARTS["SM_Mac_HarvBase"]["fn"](m)
    for s in (-1, 1): pb(m, (0, 31 * s, 19), (50, 2.4, 4), ORANGE); pb(m, (31 * s, 0, 19), (2.4, 50, 4), ORANGE)
    lathe(m, [(24.4, 21), (27, 22), (27, 25), (24.4, 26)], P, 20, uv=("cell", YELLOW))


@part("SM_Mac_HarvHousing_T2", "machine", .6, note="Harvester tier 2 housing: same origin/shoulder socket as SM_Mac_HarvHousing, plus a brass motor drum and a little antenna with a red tip.", sockets={"shoulder": [0, 0, 44]}, footprint="part")
def f(m):
    PARTS["SM_Mac_HarvHousing"]["fn"](m)
    cyl(m, (-6, -15, 24), (-6, 15, 24), 6, P, 14, ("cell", YELLOW)); mt(m, [(-12, 0, 44), (-14, 0, 62)], 1.1, 6); knob(m, (-14, 0, 63), (0, 0, 1), 3.2, RED, 5, 2)


@part("SM_Mac_GenBase_T2", "machine", .7, note="Generator tier 2 base: same size/sockets as SM_Mac_GenBase, with brass corner caps, a heat-sink fin block and a second gauge pod.",
      sockets={"panel_hinge": [0, 0, 70], "cable": [0, 0, 45], "dial_centre": [101.5, 60, 55], "lamp": [98, -60, 55]}, footprint="2x2x1")
def f(m):
    PARTS["SM_Mac_GenBase"]["fn"](m)
    for sx in (-1, 1):
        for sy in (-1, 1): lathe(m, [(.02, 46), (11, 46), (11, 49), (.02, 49)], P, 12, (92 * sx, 92 * sy, 0), None, ("cell", YELLOW))
    for k in range(7): pb(m, (-60 + 4 * k, 0, 52), (2, 36, 10 + 4 * (k % 2)), GREY) if False else pb(m, (-70 + 6 * k, -92, 53), (2.4, 8, 12), GREY)
    pb(m, (0, 94.5, 40), (40, 2, 6), YELLOW)


@part("SM_Mac_GenPanel_T2", "machine", .5, note="Generator tier 2 panel: same pivot/size/solar slot as SM_Mac_GenPanel plus gold bus-bar lines and corner caps.", pivots={"hinge": [0, 0, 0]}, footprint="2x2")
def f(m):
    PARTS["SM_Mac_GenPanel"]["fn"](m)
    for s in (-1, 1): pb(m, (0, 0, 4.7), (170, 1.6, .8), YELLOW) if False else pb(m, (s * 41.5, 0, 4.6), (1.4, 166, .8), YELLOW)
    pb(m, (0, 0, 4.7), (166, 1.4, .8), YELLOW)
    for sx in (-1, 1):
        for sy in (-1, 1): pb(m, (88 * sx, 88 * sy, 5), (10, 10, 2), YELLOW)


# ---------- far-end biome set ----------
def mush(m, c, h, r, col, tilt=0.):
    R = rot(0, tilt); c = np.array(c, float)
    lathe(m, [(.02, 0), (r * .22, 0), (r * .2, h * .55), (r * .14, h)], P, 10, c, R, ("cell", CREAM))
    lathe(m, [(r, h * .95), (r * .85, h * 1.15), (r * .5, h * 1.38), (.02, h * 1.45)], P, 14, c, R, ("cell", col))
    lathe(m, [(r * .16, h * .9), (r, h * .95)], P, 14, c, R, ("cell", CHAR)) if False else None


@part("SM_Biome_GlowcapGrove", "biome", .5, note="Cluster of 9 glowcap mushrooms on a mossy mound, 1x1 (100 x 100 x ~70). Light-pink/teal caps. Glow cores are SM_Biome_GlowcapGrove_Glow (M_Fac_Lamp). Suggested id GlowcapGrove.", footprint="1x1x1")
def f(m):
    lathe(m, [(46, 0), (44, 5), (34, 9), (.02, 10)], P, 14, uv=("cell", GREEN))
    for i, (x, y, h, r, col, t) in enumerate([(0, 0, 42, 17, TEAL, 0), (26, 12, 26, 12, PINK, 6), (-22, 16, 30, 13, SKY, -8), (10, -26, 22, 10, PINK, 8), (-26, -16, 18, 8, TEAL, -5), (30, -22, 14, 7, SKY, 0), (-6, 30, 16, 8, PINK, 4), (-38, 0, 10, 6, TEAL, 0), (38, 10, 8, 5, SKY, 0)]):
        mush(m, (x, y, 8), h, r, col, t)


@part("SM_Biome_GlowcapGrove_Glow", "biome", .3, coll="none", note="ACTOR FRAME of the grove: soft emissive undersides (M_Fac_Lamp). Same origin as the grove.", footprint="1x1x1")
def f(m):
    for x, y, h, r in [(0, 0, 42, 17), (26, 12, 26, 12), (-22, 16, 30, 13), (10, -26, 22, 10), (-26, -16, 18, 8)]:
        lathe(m, [(.02, 8 + h * 1.02), (r * .8, 8 + h * .97), (r * .35, 8 + h * .95), (.02, 8 + h * .95)], LAMP, 10, (x, y, 0))


def crystal(m, c, h, r, tilt, yaw, mat):
    R = rot(yaw) @ rot(0, tilt)
    lathe(m, [(.02, 0), (r, 0), (r * 1.0, h * .7), (.02, h)], mat, 6, c, R)


@part("SM_Biome_CrystalCluster", "biome", .3, note="Cluster of 7 tall blue-violet crystals on a dark rock base, 1x1, up to 90 tall. Crystals use M_Fac_Glass; suggested id CrystalCluster. Pair with a point light at (0,0,45).", footprint="1x1x1")
def f(m):
    lathe(m, [(44, 0), (40, 12), (30, 18), (.02, 20)], P, 9, uv=("cell", CHAR))
    for x, y, h, r, tl, yw in [(0, 0, 90, 10, 0, 0), (18, 8, 62, 8, 14, 20), (-16, 10, 58, 8, -16, 110), (6, -20, 50, 7, 18, -80), (-20, -14, 40, 6, -18, 200), (26, -12, 34, 5, 20, 60), (-4, 24, 30, 5, -12, 160)]:
        crystal(m, (x, y, 12), h, r, tl, yw, GLASS)


@part("SM_Biome_CrystalCluster_Glow", "biome", .3, coll="none", note="ACTOR FRAME: bright inner cores of the crystals (M_Fac_Lamp).", footprint="1x1x1")
def f(m):
    for x, y, h, r, tl, yw in [(0, 0, 90, 10, 0, 0), (18, 8, 62, 8, 14, 20), (-16, 10, 58, 8, -16, 110), (6, -20, 50, 7, 18, -80)]:
        crystal(m, (x, y, 12), h * .7, r * .45, tl, yw, LAMP)


@part("SM_Biome_Rails", "biome", .5, note="Mine rail segment, 100 long on X, gauge 60 (rails at y +/-30), wooden sleepers every 25. Chain them. Suggested id MineRails (decor).", sockets={"in": [-50, 0, 7], "out": [50, 0, 7]}, footprint="1x1x1")
def f(m):
    for k in range(4): wb(m, (-37.5 + 25 * k, 0, 3), (11, 78, 6))
    for s in (-1, 1): pb(m, (0, 30 * s, 8), (100, 4.5, 4), GREY); pb(m, (0, 30 * s, 5), (100, 7, 2), CHAR)
    for k in range(4):
        for s in (-1, 1): pb(m, (-37.5 + 25 * k, 30 * s, 6.4), (6, 8, 1.4), CHAR)


@part("SM_Biome_MineCart", "biome", .6, note="Old mine cart, origin bottom centre on rails (wheels touch z 0 on rails of gauge 60), 80 long X x 64 wide x 56 high, face +X. Suggested id MineCart (decor).", footprint="1x1x1")
def f(m):
    for sx in (-1, 1):
        for sy in (-1, 1):
            cyl(m, (24 * sx, 27 * sy, 11), (24 * sx, 33 * sy, 11), 11, M, 14); knob(m, (24 * sx, 33.4 * sy, 11), (0, sy, 0), 5, YELLOW, 5, 1.5)
    cyl(m, (24, -34, 11), (24, 34, 11), 2.4, M, 8); cyl(m, (-24, -34, 11), (-24, 34, 11), 2.4, M, 8)
    pb(m, (0, 0, 24), (72, 52, 4), CHAR)
    for s in (-1, 1):
        wb(m, (0, 26 * s, 38), (72, 4, 28), rot(0, 0, 0) @ rot(s * 8)) if False else wb(m, (0, 27 * s, 38), (74, 4, 30), taper=1.)
        pb(m, (36 * s, 0, 38), (4, 54, 30), ORANGE)
        pb(m, (0, 29 * s, 54), (78, 4, 4), CHAR)
    for k in range(3): pb(m, (-24 + 24 * k, 0, 53), (4, 54, 3), CHAR)
    lathe(m, [(.02, 28), (22, 28), (26, 40), (14, 48), (.02, 50)], P, 9, (0, 0, 0), None, ("cell", GREY))          # a heap of old ore


@part("SM_Biome_Shoring", "biome", .5, note="Collapsed timber shoring: two uprights, a cracked cross beam fallen to one side and loose planks, 1x1 footprint, 120 high. Suggested id CollapsedShoring.", footprint="1x1x2")
def f(m):
    wb(m, (0, -42, 55), (12, 12, 110), rot(0, 0, 0))
    wb(m, (0, 40, 40), (12, 12, 86), rot(0, 0, 14) if False else rot(0, 0, 18))
    wb(m, (2, 0, 96), (12, 84, 10), rot(0, 0, 0) @ rot(0, 0, 0))
    wb(m, (-4, 22, 62), (10, 60, 8), rot(0, 0, 0) @ rot(0, 34))
    for k in range(3): wb(m, (30 + 6 * k, -20 + 22 * k, 4 + 3 * k), (60, 9, 4), rot(12 * k - 10))
    pb(m, (0, -42, 3), (22, 22, 6), CHAR)
    for k in range(4): bolt(m, (6.4, -42, 30 + 20 * k), (1, 0, 0), 2, 1)


@part("SM_Biome_PoolRim", "biome", .5, note="Underground pool rim, 200 x 200 (2x2), stone ring r 80..100 and 12 tall, centre open; place SM_Biome_PoolWater inside at z 4. Suggested id PoolRim.", footprint="2x2x1")
def f(m):
    for k in range(18):
        a = k * 20; R = rot(a); h = 10 + 4 * RNG.random(); w = 28 + 6 * RNG.random()
        pb(m, R[:, 0] * 91 + [0, 0, h / 2], (16 + 6 * RNG.random(), w, h), GREY if k % 3 else CHAR, R @ rot(0, 0, 0))
    ring(m, (0, 0), 76, 88, 0, 4, 0, 360, 36, P, CHAR)


@part("SM_Biome_PoolWater", "biome", 0, coll="none", note="Pool water disc, r 78, surface at z 4 relative to the rim origin. Material M_Fac_GlassHalf (translucent).", footprint="2x2x1")
def f(m):
    box(m, (0, 0, 2), (152, 152, 4), HALF)
