"""Wave 2: more buildables and decor in the same toy steel-and-wood style. All origin bottom centre, face +X, 1x1 unless noted."""
from f3lib import *
import f3_decor as D
pb, wb = D.pb, D.wb                                      # hand-made wobble


@part("SM_Decor_CompostBin", "decor", .6, note="Slatted compost bin, 90 x 90 x 70, open top with brown fill. Item id suggestion: CompostBin.", footprint="1x1x1")
def f(m):
    for s in (-1, 1):
        for k in range(4): wb(m, (0, 41 * s, 10 + 15 * k), (84, 4, 13)); wb(m, (41 * s, 0, 10 + 15 * k), (4, 84, 13))
        for t in (-1, 1): pb(m, (43 * s, 43 * t, 36), (8, 8, 72), TEAL)
    lathe(m, [(.02, 52), (28, 50), (38, 46), (40, 40), (.02, 40)], "M_Fac_Soil", 10)
    for a in (30, 150, 270): R = rot(a); pb(m, R[:, 0] * 14 + [0, 0, 55], (12, 3, 2.5), LIME, R @ rot(0, 25))
    pb(m, (44.5, 0, 56), (1.6, 30, 12), CREAM)


@part("SM_Decor_RainBarrel", "decor", .6, note="Rain barrel, 70 dia x 90 with a tap on +X and a funnel lid. Suggested id RainBarrel (a free refill for the can later).", sockets={"tap": [38, 0, 22]}, footprint="1x1x1")
def f(m):
    lathe(m, [(26, 0), (31, 3), (34, 22), (35, 45), (34, 68), (31, 86), (28, 90)], W, 20)
    for z in (12, 45, 78): lathe(m, [(26, z - 2), (34.5, z - 2), (35.4, z), (34.5, z + 2), (26, z + 2)], P, 20, uv=("cell", TEAL)) if False else lathe(m, [(31 + .8 * (z == 45), z - 2), (35.6, z - 1.5), (35.6, z + 1.5), (31, z + 2)], P, 20, uv=("cell", TEAL))
    lathe(m, [(.02, 91), (27, 90), (28, 92), (26, 93), (.02, 93)], P, 20, uv=("cell", CHAR))
    cyl(m, (34, 0, 22), (46, 0, 22), 2.6, M, 8); knob(m, (46, 0, 22), (1, 0, 0), 6, RED, 5, 3); cyl(m, (46, 0, 17), (46, 0, 22), 2.6, M, 8)
    lathe(m, [(3, 93), (14, 100), (14.8, 102), (3, 96)], P, 14, uv=("cell", YELLOW))


@part("SM_Decor_Trellis", "decor", .5, note="Garden trellis 100 wide (Y) x 12 deep x 150 high with a little ivy, on two stakes. Suggested id Trellis.", footprint="1x1x2")
def f(m):
    for s in (-1, 1): wb(m, (0, 46 * s, 70), (7, 7, 140)); pb(m, (0, 46 * s, 2), (14, 14, 4), CHAR)
    for k in range(5): wb(m, (0, 0, 24 + 26 * k), (3.6, 94, 4)); 
    for k in range(6): wb(m, (0, -40 + 16 * k, 78), (3.6, 4, 136))
    for k in range(9):
        y = -40 + 10 * k; z = 25 + 15 * k % 120; lathe(m, [(.02, 0), (4.4, .6), (3.2, 2.2), (.02, 3)], P, 6, (3, y + (k % 3) * 2, z), rot(0, -70), ("cell", GREEN if k % 2 else LIME))
    pb(m, (0, 0, 143), (5, 100, 5), TEAL)


@part("SM_Decor_HangingLantern", "decor", .4, note="Ceiling/pole hanging lantern, origin at the hook (0,0,0) hanging 40 down. Glow core is SM_Decor_HangingLantern_Glow (M_Fac_Lamp State .5). Suggested id HangingLantern.", sockets={"light": [0, 0, -26]}, footprint="part")
def f(m):
    pt(m, arc((0, 0, 4), (1, 0, 0), (0, 0, 1), 4, 0, 360, 10), 1, CHAR, 6, caps=False); pb(m, (0, 0, -3), (2, 2, 7), CHAR)
    pb(m, (0, 0, -12), (18, 18, 3), ORANGE, taper=.55); pb(m, (0, 0, -37.5), (18, 18, 3), ORANGE)
    for sx in (-1, 1):
        for sy in (-1, 1): pb(m, (7.5 * sx, 7.5 * sy, -25), (2.4, 2.4, 25), TEAL)
    pb(m, (0, 0, -41), (6, 6, 4), ORANGE)


@part("SM_Decor_HangingLantern_Glow", "decor", .3, coll="none", note="ACTOR FRAME of the hanging lantern: lit core.", footprint="part")
def f(m): box(m, (0, 0, -25), (10, 10, 20), LAMP)


@part("SM_Decor_Signpost", "decor", .5, note="Wooden signpost with two arrow boards (blank cream panels), 1x1, 130 high.", footprint="1x1x2")
def f(m):
    pb(m, (0, 0, 2), (24, 24, 4), CHAR); wb(m, (0, 0, 64), (9, 9, 124)); pb(m, (0, 0, 126), (12, 12, 4), ORANGE)
    for z, a, ln in ((108, 15, 66), (86, -12, 58)):
        R = rot(a); wb(m, R @ np.array([0, 0, 0]) + [3, 0, z], (4, ln, 15), R); pb(m, np.array([5.2, 0, z]), (1.4, ln - 8, 10), CREAM, R)
        pb(m, np.array([2, ln / 2 * math.sin(math.radians(a)) * 0, z]) + R @ np.array([0, ln / 2, 0]) * [0, 0, 0], (1, 1, 1), CHAR) if False else None
        bolt(m, (5.6, 0, z), (1, 0, 0), 1.7, 1)


@part("SM_Decor_FarmSign", "decor", .6, note="Big arched farm-name sign over two posts, 100 wide x 20 deep x 150 high; cream label board 76 x 22 at x +8 (centre (8.6,0,122)) for the player's text. Suggested id FarmSign.",
      sockets={"label_centre": [8.8, 0, 122], "label_size": [76, 22, 0]}, footprint="1x1x2")
def f(m):
    for s in (-1, 1): wb(m, (0, 44 * s, 70), (10, 10, 140)); pb(m, (0, 44 * s, 2), (18, 18, 4), CHAR); lathe(m, [(.02, 140), (6.4, 141), (5, 146), (.02, 148)], P, 8, (0, 44 * s, 0), uv=("cell", ORANGE))
    for k in range(6):
        a = math.radians(160 - 28 * k); wb(m, (0, 44 * math.cos(a) * 1.0, 134 + 11 * math.sin(a)), (7, 22, 5), rot(0, 0, 0) @ rot(0, 0, math.degrees(a) - 90)) if False else None
    pb(m, (0, 0, 126), (9, 96, 6), W if False else TEAL)
    wb(m, (4, 0, 121), (6, 82, 26)); pb(m, (8, 0, 122), (1.6, 76, 22), CREAM)
    for s in (-1, 1): bolt(m, (9.2, 34 * s, 122), (1, 0, 0), 1.7, 1)
    for k in range(7): lathe(m, [(.02, 0), (3.2, .8), (2.4, 4), (.02, 5)], P, 6, (6, -33 + 11 * k, 134), rot(0, 90), ("cell", [PINK, YELLOW, RED][k % 3]))


@part("SM_Decor_CatBed", "decor", .6, note="Round cushioned cat bed in a wicker rim, 70 dia x 18. Suggested id CatBed.", footprint="1x1x1")
def f(m):
    lathe(m, [(.02, 3), (24, 3), (32, 6), (35, 12), (33, 18), (29, 17)], W, 18)
    lathe(m, [(.02, 7), (26, 7), (29, 11), (.02, 11)], P, 18, uv=("cell", RED)); lathe(m, [(.02, 10.6), (22, 10.6), (24, 12), (.02, 12.4)], P, 18, uv=("cell", PINK))
    lathe(m, [(5, 12), (7, 13), (.02, 13.4)], P, 8, (14, -6, 0), uv=("cell", CREAM)) if False else None
    for a in range(0, 360, 40): R = rot(a); pb(m, R[:, 0] * 34 + [0, 0, 11], (3, 5, 9), W if False else ORANGE, R)


@part("SM_Decor_BeltLamp", "decor", .5, note="Belt-side lamp on a short post, 1x1 (stands beside a belt, e.g. at y 40 of the cell), 70 high. Glow core SM_Decor_BeltLamp_Glow. Suggested id BeltLamp; lights the farm warmly, grows nothing.", footprint="1x1x1")
def f(m):
    pb(m, (0, 38, 2), (16, 16, 4), CHAR); pb(m, (0, 38, 30), (7, 7, 56), YELLOW)
    pt(m, [(0, 38, 56), (0, 38, 66), (0, 30, 72)], 2.4, CHAR, 6)
    lathe(m, [(7, 64), (9, 66), (9, 76), (4, 82), (.02, 84)], P, 12, (0, 24, 0), uv=("cell", ORANGE))


@part("SM_Decor_BeltLamp_Glow", "decor", .3, coll="none", note="ACTOR FRAME: lit bulb of the belt lamp (M_Fac_Lamp).", footprint="part")
def f(m): lathe(m, [(.02, 64), (6.2, 65), (6.6, 70), (3, 76), (.02, 77)], LAMP, 10, (0, 24, 0))


@part("SM_Belt_Sorter", "belt", .7, note="Item sorter: straight belt cell with a filter box on top: in -X, items matching the filter go straight on, the rest leave +Y. Filter dial pivot at (0,0,86) about X. Suggested id BeltSorter.",
      sockets={"in": [-50, 0, 30], "out_match": [50, 0, 30], "out_other": [0, 50, 30], "dial": [0, 0, 86]}, footprint="1x1x1")
def f(m):
    for s in (-1, 1):
        pb(m, (0, 39.5 * s, 22), (100, 9, 28), CHAR if s < 0 else TEAL)
    pb(m, (0, 0, 11), (100, 92, 5), CHAR)
    strip_quad(m, -50, 50, -30, 30, 30, (1, 0)); strip_quad(m, -30, 30, 30, 50, 30, (0, 1))
    pb(m, (0, 0, 58), (46, 74, 6), PURPLE)
    for s in (-1, 1): pb(m, (0, 33 * s, 44), (40, 6, 30), PURPLE)
    pb(m, (0, 0, 72), (30, 40, 24), CREAM); pb(m, (14, 0, 76), (4, 30, 12), NAVY); cyl(m, (15, 0, 86), (19, 0, 86), 5, M, 12)
    for x in (-42, 42):
        for y in (-36, 36): pb(m, (x, y, 4), (12, 11, 8), CHAR)


@part("SM_Mac_MirrorMotor", "machine", .5, note="Mirror-tracking motor: a box with a worm gear that sits beside an optic stand (1x1, 40 high); gear spindle pivot at (0,0,30) spins about Z. Suggested id MirrorMotor (MACHINES / OPTICS to decide what it drives).",
      sockets={"cable": [-30, 0, 12], "spindle": [0, 0, 30]}, footprint="1x1x1")
def f(m):
    pb(m, (0, 0, 4), (70, 70, 8), CHAR); pb(m, (0, 0, 22), (56, 52, 28), TEAL)
    for s in (-1, 1): pb(m, (0, 27 * s, 22), (58, 2, 20), CHAR)
    for k in range(3): pb(m, (-29, 0, 12 + 6 * k), (2, 30, 3), GREY)
    pb(m, (29, 0, 22), (2, 30, 14), CREAM); lathe(m, [(7, 36), (7, 44), (5, 48)], P, 12, (0, 0, 0), uv=("cell", ORANGE))
    for a in range(0, 360, 45): R = rot(a); pb(m, R[:, 0] * 9 + [0, 0, 41], (5, 3, 5), YELLOW, R)
    for sx in (-1, 1):
        for sy in (-1, 1): pb(m, (31 * sx, 31 * sy, 12), (8, 8, 18), ORANGE)
