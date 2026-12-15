"""Decor. Cheap and cozy. All 1 x 1 unless noted, origin bottom centre, facing +X."""
from f3lib import *

_pb0, _wb0, _J = pb, wb, np.random.default_rng(11)


def _jit(R, mag=.9):
    """A few tenths of a degree of hand-made wobble about each box's own centre."""
    j = rot(_J.normal(0, mag), _J.normal(0, mag), _J.normal(0, mag)); return j if R is None else R @ j


def pb(m, c, s, col, R=None, taper=1.): _pb0(m, c, s, col, _jit(R), taper)
def wb(m, c, s, R=None, taper=1.): _wb0(m, c, s, _jit(R, 1.2), taper)


@part("SM_Decor_Lantern", "decor", .5, note="Standing lantern on a post, 1x1, 98 tall. Glow bulb is SM_Decor_Lantern_Glow (M_Fac_Lamp State 0.5 = warm amber). Warm light socket (0,0,76). Decor light does not grow plants.",
      sockets={"light": [0, 0, 76]}, footprint="1x1x1")
def f(m):
    lathe(m, [(20, 0), (22, 2), (22, 5), (16, 7), (6, 10)], P, 16, uv=("cell", TEAL))
    cyl(m, (0, 0, 8), (0, 0, 70), 3.6, W, 10); lathe(m, [(5.4, 26), (5.4, 30)], M, 10)
    pb(m, (0, 0, 4), (4, 4, 4), CHAR) if False else None
    pt(m, [(0, 0, 70), (0, 0, 76), (8, 0, 82), (14, 0, 84)], 2.2, CHAR, 6)                     # bracket
    pb(m, (14, 0, 68.5), (3, 3, 3), CHAR) if False else None
    c = np.array([14, 0, 0.])
    pb(m, c + [0, 0, 62.5], (22, 22, 4), ORANGE); pb(m, c + [0, 0, 63], (16, 16, 6), CHAR)
    for sx in (-1, 1):
        for sy in (-1, 1): pb(m, c + [9 * sx, 9 * sy, 74], (3, 3, 22), TEAL)
    lathe(m, [(14, 85), (10, 89), (4, 92)], P, 4, c, rot(45), ("cell", ORANGE)) if False else pb(m, c + [0, 0, 87], (24, 24, 3), ORANGE, taper=.7)
    pb(m, c + [0, 0, 90], (12, 12, 3), ORANGE); pt(m, arc(c + [0, 0, 94], (1, 0, 0), (0, 0, 1), 4.6, 0, 360, 10), 1, CHAR, 6)
    pt(m, [c + [0, 0, 84], c + [0, 0, 86]], 1, CHAR, 5)


@part("SM_Decor_Lantern_Glow", "decor", .3, coll="none", note="ACTOR FRAME: the lit core inside the lantern, M_Fac_Lamp (State 0.5).", footprint="part")
def f(m): box(m, (14, 0, 75), (11, 11, 18), LAMP)


@part("SM_Decor_Sign", "decor", .5, note="Post and board, 1x1, 92 tall. Board faces +X; cream paint panel is a flat 56 x 24 quad area at x=+3.6 (z 62..86) for a label.",
      sockets={"label_centre": [3.8, 0, 74], "label_size": [56, 24, 0]}, footprint="1x1x1")
def f(m):
    pb(m, (0, 0, 2), (22, 22, 4), CHAR); wb(m, (0, 0, 40), (7, 7, 76)); pb(m, (0, 0, 78), (8, 8, 2), CHAR)
    wb(m, (1, 0, 74), (4, 72, 34)); pb(m, (3.4, 0, 74), (1.6, 62, 26), CREAM)
    for s in (-1, 1):
        wb(m, (-3, 27 * s, 74), (3, 6, 34)); bolt(m, (4.4, 29 * s, 83), (1, 0, 0), 1.6, 1); bolt(m, (4.4, 29 * s, 65), (1, 0, 0), 1.6, 1)
    pb(m, (3.6, 0, 74), (1, 64, 1.4), RED) if False else None
    pb(m, (3.4, 0, 90.4), (2, 74, 2.8), ORANGE) if False else None


@part("SM_Decor_FlowerPot", "decor", .5, note="Clay pot with flowers, 1x1 (footprint 56 wide), 62 tall.", footprint="1x1x1")
def f(m):
    lathe(m, [(14, 0), (16, 1.5), (22, 20), (24, 24), (24.6, 28), (22, 29)], P, 20, uv=("cell", ORANGE)); lathe(m, [(22, 28), (22, 25), (.02, 25)], "M_Fac_Soil", 20)
    lathe(m, [(22.4, 12), (22.6, 14), (23.6, 17), (23.8, 21), (22, 21.4)], P, 20, uv=("cell", YELLOW))
    for k, (a, d, h, col) in enumerate(((10, 8, 52, PINK), (130, 10, 44, YELLOW), (250, 9, 56, CREAM), (60, 14, 36, RED), (190, 14, 40, PINK), (320, 6, 46, YELLOW))):
        p0 = np.array([d * math.cos(math.radians(a)), d * math.sin(math.radians(a)), 26.])
        top = p0 + [d * .2 * math.cos(math.radians(a)), d * .2 * math.sin(math.radians(a)), h - 26]
        tube(m, [p0, (p0 + top) / 2 + [1.5, 0, 0], top], 1, P, 6, ("cell", GREEN), caps=False)
        for q in range(5):
            R = rot(a + 72 * q); lathe(m, [(.02, 0), (3.4, 1.2), (2.4, 4), (.02, 4.6)], P, 6, top + R[:, 0] * 4.6 + [0, 0, .6], R @ rot(0, 70), ("cell", col))
        lathe(m, [(.02, -1.2), (2.6, -.6), (2.6, 1.2), (.02, 1.8)], P, 8, top + [0, 0, 1.2], uv=("cell", YELLOW if col != YELLOW else ORANGE))
    for a in (40, 160, 280):
        R = rot(a); pb(m, R[:, 0] * 11 + [0, 0, 31], (14, 3, 6), LIME, R @ rot(0, -35))


@part("SM_Decor_Bench", "decor", .6, note="Park bench, 1 cell wide (along Y: 100) and 44 deep (X); sit facing +X; seat height 44, back to 84.", footprint="1x1x1")
def f(m):
    for k in range(3): wb(m, (2 + (k - 1) * 13, 0, 44), (11.4, 96, 4))
    for k in range(3): wb(m, (-18, 0, 60 + 12 * k), (3.5, 96, 9), rot(0, 8))
    for s in (-1, 1):
        pb(m, (0, 42 * s, 22), (38, 6, 44), TEAL, taper=.96); pb(m, (-17, 42 * s, 64), (6, 6, 40), TEAL, rot(0, 8)); pb(m, (0, 42 * s, 2), (40, 9, 4), CHAR)
        pb(m, (1, 42 * s, 55), (38, 7, 3), YELLOW); bolt(m, (0, 45.6 * s, 36), (0, s, 0), 1.7, 1.1)
    pb(m, (-6, 0, 30), (4, 80, 4), CHAR)
    pb(m, (-2, 18, 49), (26, 30, 7), RED, rot(4)); pb(m, (-2, 18, 52.6), (22, 26, 1.4), PINK, rot(4))                  # a squashy cushion


def fence_rails(m, dirs):
    for d in dirs:
        R = rot(90 * d)
        for z in (38, 62): pb(m, R @ np.array([25, 0, z]), (50, 4.4, 8), W if False else YELLOW, R) if False else wb(m, R @ np.array([25, 0, z]), (50, 4.4, 8), R)
        bolt(m, R @ np.array([20, 2.4, 62]), R @ np.array([0, 1, 0]), 1.3, 1)


def fence_post(m):
    pb(m, (0, 0, 40), (9, 9, 80), TEAL); pb(m, (0, 0, 81), (11, 11, 3), ORANGE); pb(m, (0, 0, 2), (14, 14, 4), CHAR)
    lathe(m, [(.02, 83), (4.2, 83.5), (3, 87), (.02, 88)], P, 10, uv=("cell", ORANGE))


@part("SM_Decor_FenceStraight", "decor", .5, note="Fence run along X: rails full cell length so neighbours join, post at the cell centre. Rotate 90 for Y.", footprint="1x1x1")
def f(m): fence_post(m); fence_rails(m, (0, 2))


@part("SM_Decor_FenceCorner", "decor", .5, note="Corner: rails to +X and +Y.", footprint="1x1x1")
def f(m): fence_post(m); fence_rails(m, (0, 1))


@part("SM_Decor_FencePost", "decor", .5, note="Post only (ends, T junctions use Straight + Corner overlap).", footprint="1x1x1")
def f(m): fence_post(m)


@part("SM_Decor_PathTile", "decor", .5, note="Flagstone tile, 100 x 100 x 4 (top z 4), walkable. Tiles join in any direction.", footprint="1x1x0")
def f(m):
    pb(m, (0, 0, 1), (100, 100, 2), CHAR)
    xs = (-50, -16, 16, 50)
    for i in range(3):
        for j in range(3):
            x0 = [-50, -18, 20][i] + (3 if j == 1 else 0); x1 = [-22, 16, 50][i] + (3 if j == 1 else 0) if False else [-22, 16, 50][i]
            y0, y1 = [-50, -20, 17][j], [-23, 14, 50][j]
            col = (CARD, GREY, CREAM, CARD, CREAM, GREY, CREAM, CARD, GREY)[3 * i + j]
            pb(m, ((x0 + x1) / 2, (y0 + y1) / 2, 2.4), (x1 - x0 - 3, y1 - y0 - 3, 4), col, rot(_J.normal(0, 2.5)))
    for k in range(5): lathe(m, [(.02, 3.8), (3.2, 4.1), (2.4, 5.4), (.02, 5.9)], P, 6, (-44 + 22 * k + _J.normal(0, 3), -20 + 20 * (k % 3) + _J.normal(0, 4), 0), uv=("cell", LIME if k % 2 else GREEN))


@part("SM_Decor_Rug", "decor", .5, note="Woven rug, 92 x 92 x 1.6 (fits one cell, walkable), border stripes and a diamond, fringe on two sides. Rotate in 90 degree steps.", footprint="1x1x0")
def f(m):
    _pb0(m, (0, 0, .8), (92, 92, 1.6), CREAM)
    _pb0(m, (0, 0, 1.5), (82, 82, 1.2), RED); _pb0(m, (0, 0, 1.9), (74, 74, 1.2), CREAM); _pb0(m, (0, 0, 2.3), (68, 68, 1.2), NAVY)
    _pb0(m, (0, 0, 2.7), (62, 62, 1.2), TEAL); _pb0(m, (0, 0, 3.1), (36, 36, 1.2), YELLOW, rot(45)); _pb0(m, (0, 0, 3.5), (22, 22, 1.2), ORANGE, rot(45)); _pb0(m, (0, 0, 3.9), (9, 9, 1.2), CREAM, rot(45))
    for s in (-1, 1):
        for k in range(15): pt(m, [(-42 + 6 * k, 46 * s, 1), (-42 + 6 * k + _J.normal(0, 1), 50 * s, .8)], .7, CREAM, 5)


@part("SM_Decor_Moss", "decor", .3, coll="none", note="ACTOR FRAME tuft of moss for path tiles and fence feet (optional).", footprint="part")
def f(m):
    for k in range(7):
        a = _J.random() * 6.28; r = 3 + 7 * _J.random(); lathe(m, [(.02, 0), (2.6, .6), (2.2, 2.4), (.02, 3.2)], P, 6, (r * math.cos(a), r * math.sin(a), 0), uv=("cell", LIME if k % 2 else GREEN))
