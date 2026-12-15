"""Scaffold, platform, stairs. Decks sit exactly at z=100 (the next level's floor)."""
from f3lib import *


def planks(m, x0, x1, y0, y1, z_top, thick, n, along="y"):
    """Wooden deck boards filling the box, n boards across `along`, with 1 cm gaps."""
    if along == "y":
        w = (y1 - y0) / n
        for k in range(n): wb(m, ((x0 + x1) / 2, y0 + w * (k + .5), z_top - thick / 2), (x1 - x0, w - 1, thick))
    else:
        w = (x1 - x0) / n
        for k in range(n): wb(m, (x0 + w * (k + .5), (y0 + y1) / 2, z_top - thick / 2), (w - 1, y1 - y0, thick))


@part("SM_Scaffold", "structure", .7, note="1 x 1 x 1 level. Deck TOP is exactly z=100: stack another Scaffold, or anything else, on it. Corner posts, X braces on all four sides, mid rail.",
      sockets={"deck_top": [0, 0, 100], "ladder_face": [50, 0, 0]}, footprint="1x1x1")
def f(m):
    for sx in (-1, 1):
        for sy in (-1, 1):
            pb(m, (44 * sx, 44 * sy, 47), (8, 8, 94), TEAL); pb(m, (44 * sx, 44 * sy, 1.5), (14, 14, 3), CHAR)
            bolt(m, (48.4 * sx, 44 * sy, 14), (sx, 0, 0), 1.6, 1); bolt(m, (44 * sx, 48.4 * sy, 14), (0, sy, 0), 1.6, 1)
    for s in (-1, 1):
        for ax in (0, 1):
            e = [(-44, 44 * s, 10), (44, 44 * s, 78)] if ax == 0 else [(44 * s, -44, 10), (44 * s, 44, 78)]
            e2 = [(e[0][0], e[0][1], 78), (e[1][0], e[1][1], 10)]
            for pts in (e, e2): pt(m, pts, 2, YELLOW, 8)
            if ax == 0: pb(m, (0, 44 * s, 50), (88, 6, 5), CHAR)
            else: pb(m, (44 * s, 0, 50), (6, 88, 5), CHAR)
            if ax == 0: pb(m, (0, 46 * s, 87), (96, 5, 14), TEAL)
            else: pb(m, (46 * s, 0, 87), (5, 96, 14), TEAL)
    planks(m, -48, 48, -48, 48, 100, 5, 6)
    pb(m, (0, 0, 91.5), (88, 5, 8), CHAR); pb(m, (0, 0, 91.5), (5, 88, 8), CHAR)


@part("SM_Scaffold_Ladder", "structure", .5, note="Ladder against the +X face of a scaffold (rotate by yaw for other faces). Origin = the scaffold's origin; rails at x=52, up to z 112 so you can climb onto the deck.", footprint="part")
def f(m):
    for s in (-1, 1):
        pb(m, (53, 16 * s, 57), (5, 4, 114), YELLOW); pb(m, (49, 16 * s, 3), (10, 6, 6), CHAR)
    for k in range(10): pb(m, (53, 0, 12 + 10.5 * k), (4, 32, 3.4), CREAM)
    for z in (30, 80): pb(m, (50.8, 0, z), (2, 44, 4), CHAR) if False else None
    for s in (-1, 1):
        for z in (30, 90): pb(m, (50.5, 16 * s, z), (2.4, 4.4, 8), CHAR)


def deck_frame(m, hx, hy, planks_n, along):
    pb(m, (0, hy - 6, 89), (2 * hx, 12, 11), TEAL); pb(m, (0, -hy + 6, 89), (2 * hx, 12, 11), TEAL)
    pb(m, (hx - 6, 0, 89), (12, 2 * hy - 24, 11), TEAL); pb(m, (-hx + 6, 0, 89), (12, 2 * hy - 24, 11), TEAL)
    planks(m, -hx + 1, hx - 1, -hy + 1, hy - 1, 100, 5, planks_n, along)


@part("SM_Platform", "structure", .7, note="2 x 2 x 1 level deck on four legs, deck top exactly z=100. Origin = centre of the 2x2 footprint at the floor.",
      sockets={"deck_top": [0, 0, 100]}, footprint="2x2x1")
def f(m):
    deck_frame(m, 100, 100, 10, "x")
    for sx in (-1, 1):
        for sy in (-1, 1):
            pb(m, (88 * sx, 88 * sy, 41), (10, 10, 82), ORANGE); pb(m, (88 * sx, 88 * sy, 1.5), (18, 18, 3), CHAR); pb(m, (88 * sx, 88 * sy, 80), (14, 14, 3), CHAR)
            bolt(m, (93.4 * sx, 88 * sy, 18), (sx, 0, 0), 1.7, 1.1); bolt(m, (88 * sx, 93.4 * sy, 18), (0, sy, 0), 1.7, 1.1)
    for s in (-1, 1):
        pt(m, [(-88, 93 * s, 10), (88, 93 * s, 76)], 2.2, YELLOW, 8); pt(m, [(-88, 93 * s, 76), (88, 93 * s, 10)], 2.2, YELLOW, 8)
        pt(m, [(93 * s, -88, 10), (93 * s, 88, 76)], 2.2, YELLOW, 8); pt(m, [(93 * s, -88, 76), (93 * s, 88, 10)], 2.2, YELLOW, 8)
    pb(m, (0, 0, 40), (4, 150, 4), CHAR); pb(m, (0, 0, 40), (150, 4, 4), CHAR)


@part("SM_Platform_Deck", "structure", .7, note="Only the deck of SM_Platform (no legs), for platforms stacked on scaffolds. Top z=100, underside z=84.", sockets={"deck_top": [0, 0, 100]}, footprint="2x2x1")
def f(m): deck_frame(m, 100, 100, 10, "x")


@part("SM_Stairs", "structure", .7, note="200 (X) x 100 (Y). Low end at x=-100 (first tread top z=20), top tread ends at x=+100 with surface z=100. Climb towards +X. Handrails both sides (rail up to z 160).",
      sockets={"bottom": [-100, 0, 0], "top": [100, 0, 100]}, footprint="2x1x1")
def f(m):
    for s in (-1, 1):                                                                    # stepped solid side walls, so the stairs stand on the ground at any height
        for i in range(5):
            x0 = -100 + 40 * i; z = 20 * (i + 1)
            pb(m, (x0 + 20, 44 * s, (z - 5) / 2 + .5), (40, 8, z - 4), TEAL); pb(m, (x0 + 20, 44 * s, z - 4.6), (40.6, 8.6, 1.6), CHAR)
    for i in range(5):
        x0 = -100 + 40 * i; z = 20 * (i + 1)
        wb(m, (x0 + 21.5, 0, z - 2.5), (43, 90, 5)); pb(m, (x0 + 1, 0, (z - 5) / 2), (2.4, 80, z - 5), CHAR)
        for dy in (-24, 24): bolt(m, (x0 + 22, dy, z), (0, 0, 1), 1.3, .5) if False else None
    rz = lambda x: 20 + .5 * (x + 100) + 62
    for s in (-1, 1):
        for x, top in ((-85, 20), (-5, 60), (55, 80), (92, 100)):
            h = min(rz(x), 160) - top; pb(m, (x, 46.5 * s, top + h / 2), (5, 5, h), YELLOW)
        pt(m, [(-96, 46.5 * s, rz(-96)), (-40, 46.5 * s, rz(-40)), (55, 46.5 * s, rz(55)), (60, 46.5 * s, 160), (96, 46.5 * s, 160)], 3.2, YELLOW, 10)
        for x, z in ((-96, rz(-96)), (96, 160)): lathe(m, [(.02, 0), (3.6, 1), (3.8, 3), (.02, 5)], P, 10, (x, 46.5 * s, z), rot(0, 90 if x < 0 else -90), ("cell", ORANGE))
