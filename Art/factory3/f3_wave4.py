"""Wave 4: hut interior props and home upgrades. HOME owns stove/shelves/bed/rug/workbench; these are extras. Origin bottom centre, face -X for furniture like HOME's (wall at +X)."""
from f3lib import *
import f3_decor as D
pb, wb = D.pb, D.wb


@part("SM_Decor_SeedRack", "decor", .6, note="Wall seed rack 100 wide (Y) x 24 deep x 120 high, back to +X wall, faces -X: three slanted wooden shelves of seed packets (coloured cards). Suggested id SeedRack.", footprint="1x1x2")
def f(m):
    for s in (-1, 1): wb(m, (6, 46 * s, 60), (10, 7, 120))
    wb(m, (10, 0, 116), (12, 100, 6)); pb(m, (10.5, 0, 119.5), (3, 100, 2), TEAL)
    for k, z in enumerate((20, 55, 90)):
        wb(m, (-2, 0, z), (22, 90, 4)); wb(m, (-12, 0, z + 5), (3, 90, 8))
        for j in range(6):
            col = (RED, YELLOW, GREEN, ORANGE, PINK, SKY)[(j + k) % 6]; R = rot(0, -10)
            pb(m, (-4, -38 + 15 * j, z + 11), (2.4, 11, 15), col, R); pb(m, (-5.3, -38 + 15 * j, z + 14), (.8, 6, 5), CREAM, R)


@part("SM_Decor_ToolBoard", "decor", .5, note="Wall board with hooks and hung tools (hoe, trowel, watering-can-ish pail, shears), 100 wide (Y) x 10 deep x 100 high. Origin at the board's bottom centre on the +X wall, faces -X. Suggested id ToolBoard.", footprint="1x1x1")
def f(m):
    wb(m, (4, 0, 50), (6, 96, 90))
    for z in (20, 82): wb(m, (0, 0, z), (4, 100, 6))
    for k, y in enumerate((-34, -10, 14, 36)):
        mt(m, [(0, y, 76), (-8, y, 76)], 1.3, 5); knob(m, (-8, y, 76), (-1, 0, 0), 2.4, CHAR, 5, 1.2)
    wb(m, (-3.4, -34, 42), (3, 5, 60)); pb(m, (-3.4, -34, 14), (3, 24, 7), CHAR)                        # hoe
    wb(m, (-3.4, -10, 56), (3, 4, 34)); pb(m, (-3.4, -10, 33), (2.4, 12, 16), GREY)                      # trowel
    lathe(m, [(7, 0), (9, 1), (10, 20), (.02, 20)], P, 12, (-6, 14, 36), None, ("cell", TEAL))             # pail
    mt(m, [(-5, 14, 54), (-9, 22, 50), (-5, 14, 44)], 1, 5) if False else None
    for s in (-1, 1): pb(m, (-3.4, 36 + 4 * s, 50), (2.4, 3.4, 28), RED, rot(0, 0, 16 * s))             # shears
    pb(m, (-3.4, 36, 64), (2.4, 9, 9), CHAR)


@part("SM_Decor_Radio", "decor", .6, note="Chunky tabletop radio 40 x 18 x 26, speaker grille and tuning dial face -X, little antenna. Origin bottom centre. Suggested id Radio.", sockets={"dial": [-9.5, 10, 15], "speaker": [-9.5, -8, 13]}, footprint="part")
def f(m):
    pb(m, (0, 0, 13), (18, 40, 24), ORANGE, taper=.97); pb(m, (0, 0, 1.5), (16, 36, 3), CHAR)
    pb(m, (-9.4, -8, 13), (1.2, 18, 15), CHAR)
    for k in range(5): pb(m, (-10.2, -8, 7 + 3 * k), (.8, 16, 1.2), CREAM)
    lathe(m, [(.02, 0), (6.5, 0), (6.5, 1.4), (.02, 1.4)], P, 14, (-10, 10, 15), rot(0, 90), ("cell", CREAM)); knob(m, (-10.6, 10, 15), (-1, 0, 0), 3, YELLOW, 5, 2)
    knob(m, (-10, 10, 6), (-1, 0, 0), 2.4, TEAL, 5, 1.6); knob(m, (-10, 17, 6), (-1, 0, 0), 2.4, TEAL, 5, 1.6)
    mt(m, [(4, 14, 25), (4, 20, 40), (2, 22, 52)], .8, 5); knob(m, (2, 22, 52.5), (0, 0, 1), 1.8, RED, 5, 1)


@part("SM_Decor_Kettle", "decor", .5, note="Little stove kettle, 24 dia x 22, spout faces -X. Origin bottom centre. Suggested id Kettle.", footprint="part")
def f(m):
    lathe(m, [(.02, 0), (10, 0), (12, 8), (9, 17), (4, 20), (.02, 21)], P, 16, uv=("cell", TEAL)); knob(m, (0, 0, 21), (0, 0, 1), 2.4, ORANGE, 5, 2)
    mt(m, [(-8, 0, 6), (-15, 0, 12), (-16, 0, 17)], 1.8, 6); mt(m, [(0, -9, 18), (0, 0, 32), (0, 9, 18)], 1.1, 6)


@part("SM_Decor_Armchair", "decor", .6, note="Fat cosy armchair 70 x 70 x 70, faces -X. Suggested id Armchair (home upgrade).", footprint="1x1x1")
def f(m):
    for sx in (-1, 1):
        for sy in (-1, 1): wb(m, (28 * sx, 28 * sy, 5), (8, 8, 10))
    pb(m, (-2, 0, 22), (58, 62, 16), RED, taper=.97); pb(m, (-4, 0, 33), (46, 46, 9), PINK, taper=.95)
    pb(m, (27, 0, 46), (14, 64, 44), RED, rot(0, 0, 0), .96)
    for s in (-1, 1): pb(m, (-2, 32 * s, 38), (56, 10, 30), RED, taper=.95)


@part("SM_Decor_WallClock", "decor", .4, note="Round wall clock r 14, 5 deep, back on +X wall, face -X; hands pivot at (-4,0,0) from its origin (centre). Suggested id WallClock.", pivots={"hands": [-4, 0, 0]}, footprint="part")
def f(m):
    cyl(m, (0, 0, 0), (-4, 0, 0), 14, P, 24, ("cell", CREAM))
    cyl(m, (-3.5, 0, 0), (-4.5, 0, 0), 15.4, P, 24, ("cell", ORANGE)) if False else None
    for k in range(12):
        R = rot(0, 0, 30 * k); v = R @ np.array([0, 0, 11.]); pb(m, np.array([-4.4, v[1], v[2]]), (.8, 1.6, 3), CHAR, R)
    pb(m, (-4.6, 0, 4), (.8, 1.2, 9), CHAR); pb(m, (-4.6, 3, 0), (.8, 7, 1.2), CHAR)


@part("SM_Decor_HerbBundle", "decor", .4, note="Bundle of dried herbs hung upside-down from a hook, origin at the hook, 30 long. Suggested id HerbBundle.", footprint="part")
def f(m):
    pb(m, (0, 0, -3), (2, 2, 6), CHAR)
    for k in range(6):
        R = rot(k * 60) @ rot(0, 8); pb(m, R @ np.array([0, 0, -17.]) + [0, 0, 0], (3, 8, 24), GREEN if k % 2 else LIME, R)
    pb(m, (0, 0, -8), (6, 6, 2), RED)


@part("SM_Decor_WindowBox", "decor", .5, note="Window/shelf planter box 70 x 18 x 16 with leafy flowers, face -X. Suggested id WindowBox (home upgrade).", footprint="part")
def f(m):
    wb(m, (0, 0, 8), (18, 70, 16)); pb(m, (-9.2, 0, 12), (1, 66, 3), TEAL)
    for k in range(6):
        y = -28 + 11 * k; cyl(m, (0, y, 16), (0, y, 24), .8, M, 5); knob(m, (0, y, 25), (0, 0, 1), 4.5, (PINK, YELLOW, RED)[k % 3], 6, 2)
        pb(m, (0, y + 4, 18), (6, 2, 7), GREEN, rot(0, 0, 25))
