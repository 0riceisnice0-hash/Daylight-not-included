"""Wave 6: the cozy town above the cave. Low-poly, modular. Origin bottom centre, face +X. Cottage shells are open at the back (-X) for kit use."""
from f3lib import *
import f3_decor as D
pb, wb = D.pb, D.wb


def cottage(m, w, d, h, wall, roof, door, windows, chimney=True):
    """w along Y, d along X (front at +X), wall height h."""
    pb(m, (0, 0, 6), (d + 12, w + 12, 12), CHAR)                                                       # stone plinth
    pb(m, (d / 2 - 3, 0, 12 + h / 2), (6, w, h), wall)                                                  # front wall
    for s in (-1, 1): pb(m, (0, (w / 2 - 3) * s, 12 + h / 2), (d, 6, h), wall)                         # side walls
    for z in (24, 12 + h - 4): pb(m, (d / 2, 0, z), (8, w + 6, 4), CHAR) if False else wb(m, (d / 2 - 2, 0, z), (8, w + 8, 5))
    for s in (-1, 1): wb(m, (d / 2, (w / 2 + 1) * s, 12 + h / 2), (9, 9, h))                           # corner posts
    pb(m, (d / 2 + 1.6, door, 12 + 34), (3, 34, 68), ORANGE)                                           # door
    knob(m, (d / 2 + 3.4, door + 11, 46), (1, 0, 0), 2.4, YELLOW, 5, 1.5)
    for y in windows:
        pb(m, (d / 2 + 1.6, y, 12 + h * .6), (3, 30, 30), SKY); pb(m, (d / 2 + 3.2, y, 12 + h * .6), (1.4, 4, 32), CREAM); pb(m, (d / 2 + 3.2, y, 12 + h * .6), (1.4, 32, 4), CREAM)
        pb(m, (d / 2 + 4, y, 12 + h * .6 - 18), (10, 36, 4), CHAR); pb(m, (d / 2 + 6, y, 12 + h * .6 - 23), (7, 32, 6), GREEN)
    top = 12 + h; rise = w * .32                                                                      # gable roof along X, ridge on X
    for s in (-1, 1):
        a = math.degrees(math.atan2(rise, w / 2)); ln = math.hypot(w / 2, rise) + 12
        R = rot(0, 0, 0) @ rot(s * -a if False else 0)
        wb(m, (0, s * (w / 4 + 3), top + rise / 2 + 3), (d + 24, ln, 6), np.eye(3) if False else rot(0, 0, -s * a), 1)
    pb(m, (0, 0, top + rise + 4), (d + 26, 10, 6), roof)
    hw = w / 2 - 3
    V = np.array([[d / 2 - 6, -hw, top], [d / 2 - 6, hw, top], [d / 2 - 6, 0, top + rise], [d / 2, -hw, top], [d / 2, hw, top], [d / 2, 0, top + rise]], float)
    m.add(V, [[0, 2, 1], [3, 4, 5], [0, 1, 4, 3], [1, 2, 5, 4], [2, 0, 3, 5]], P, [cell(wall, 3)] * 5)
    pb(m, (d / 2 + 1.5, 0, top + rise * .45), (3, 22, 22), SKY); pb(m, (d / 2 + 2.6, 0, top + rise * .45), (1.4, 3, 24), CREAM) if False else None
    pb(m, (d / 2 + 4, 0, top + rise / 2), (6, w * .8, rise), wall, None, .5) if False else None
    if chimney: pb(m, (-d / 4, w / 4, top + rise + 18), (18, 18, 44), GREY); pb(m, (-d / 4, w / 4, top + rise + 42), (22, 22, 5), CHAR)
    for s in (-1, 1): pb(m, (0, s * (w / 4 + 3), top + rise / 2 + 6), (d + 22, 3, 3), roof, rot(0, 0, 0), 1) if False else None


@part("SM_Town_CottageA", "town", .6, note="Cottage shell A (2x2 footprint, 180 x 180 x ~260), cream walls, teal-orange door, front +X, open back. Suggested id TownCottageA.", footprint="2x2x2")
def f(m): cottage(m, 170, 150, 110, CREAM, TEAL, 0, (-52, 52))


@part("SM_Town_CottageB", "town", .6, note="Cottage shell B (wider 2x3), pink walls, door right of centre, front +X, open back.", footprint="2x3x2")
def f(m): cottage(m, 250, 150, 100, PINK, ORANGE, 40, (-80, -20, 90), True)


@part("SM_Town_CottageC", "town", .6, note="Cottage shell C (tall narrow 1x2), sky-blue walls with a taller wall, front +X, open back.", footprint="1x2x3")
def f(m): cottage(m, 130, 120, 150, SKY, RED, 0, (-34, 34), True)


@part("SM_Town_Well", "town", .6, note="Village well, 90 dia x 140 with a roof and a bucket, origin bottom centre. Suggested id TownWell.", footprint="1x1x2")
def f(m):
    lathe(m, [(26, 0), (40, 0), (42, 30), (38, 60), (28, 58), (26, 30)], P, 14, uv=("cell", GREY))
    lathe(m, [(.02, 28), (27, 28), (27, 31), (.02, 31)], P, 14, uv=("cell", NAVY))
    for s in (-1, 1): wb(m, (0, 36 * s, 95), (8, 8, 80))
    wb(m, (0, 0, 120), (6, 84, 6)); cyl(m, (0, -28, 100), (0, 28, 100), 2.5, M, 8)
    for s in (-1, 1): wb(m, (0, s * 20, 144), (62, 54, 5), rot(0, 0, -s * 28)); pb(m, (0, 0, 156), (66, 6, 5), TEAL)
    mt(m, [(0, 0, 100), (0, 0, 76)], .9, 5); lathe(m, [(5, 62), (7, 62), (7, 76), (5, 76)], W, 10)


@part("SM_Town_MarketStall", "town", .6, note="Market stall 160 x 90 x 190 with striped awning (cream/red), counter and crates of produce, faces +X. Suggested id TownMarketStall.", footprint="2x1x2")
def f(m):
    for sy in (-1, 1):
        for sx in (-1, 1): wb(m, (40 * sx, 74 * sy, 90), (7, 7, 180) if sx > 0 else (7, 7, 150))
    wb(m, (30, 0, 78), (40, 150, 6)); wb(m, (30, 0, 36), (36, 146, 4)); wb(m, (50, 0, 44), (3, 150, 80)) if False else wb(m, (49, 0, 40), (3, 148, 78))
    for k in range(8):
        y = -70 + 20 * k; R = rot(0, 0, 0) @ rot(0, -16); pb(m, (0, y, 170), (110, 19.5, 4), RED if k % 2 else CREAM, R)
    for k, (y, col) in enumerate(((-45, RED), (0, ORANGE), (45, LIME))):
        pb(m, (30, y, 88), (30, 36, 12), W if False else CHAR); lathe(m, [(.02, 0), (9, 1), (10, 9), (.02, 11)], P, 10, (30, y - 8, 94), None, ("cell", col)); lathe(m, [(.02, 0), (9, 1), (10, 9), (.02, 11)], P, 10, (30, y + 8, 94), None, ("cell", col))


@part("SM_Town_LampPost", "town", .5, note="Village lamp post 220 high with a lantern, glow core is SM_Town_LampPost_Glow (M_Fac_Lamp). Suggested id TownLampPost.", sockets={"light": [0, 0, 200]}, footprint="part")
def f(m):
    pb(m, (0, 0, 4), (22, 22, 8), CHAR); lathe(m, [(7, 8), (4, 40), (3, 180), (5, 184)], P, 10, uv=("cell", NAVY))
    pb(m, (0, 0, 189), (22, 22, 4), NAVY)
    for sx in (-1, 1):
        for sy in (-1, 1): pb(m, (8 * sx, 8 * sy, 202), (2.4, 2.4, 22), NAVY)
    pb(m, (0, 0, 215), (26, 26, 4), NAVY, None, .6); lathe(m, [(.02, 213), (8, 218), (.02, 226)], P, 10, uv=("cell", ORANGE))
    mt(m, [(0, 0, 90), (14, 0, 98), (22, 0, 110)], 1.4, 5)


@part("SM_Town_LampPost_Glow", "town", .3, coll="none", note="ACTOR FRAME: lit core of the lamp post lantern.", footprint="part")
def f(m): box(m, (0, 0, 202), (12, 12, 20), LAMP)


@part("SM_Town_PicketFence", "town", .5, note="Picket fence segment 100 long on Y, 70 high, white-painted pickets with pointed tops; chain along Y (end posts overlap by 0).", sockets={"in": [0, -50, 0], "out": [0, 50, 0]}, footprint="1x1x1")
def f(m):
    for z in (22, 52): wb(m, (0, 0, z), (4, 100, 5))
    for k in range(7):
        y = -45 + 15 * k; pb(m, (3, y, 33), (3, 9, 66), CREAM); pb(m, (3, y, 69), (3, 9, 8), CREAM, rot(0, 0, 0), .15)
    for y in (-50, 50): wb(m, (-1, y, 38), (8, 8, 76))


@part("SM_Town_PicketFenceGate", "town", .5, note="Picket fence gate, 100 wide on Y, a little taller arch of pickets, with latch. Same sockets.", sockets={"in": [0, -50, 0], "out": [0, 50, 0]}, footprint="1x1x1")
def f(m):
    for y in (-48, 48): wb(m, (0, y, 42), (10, 10, 84)); pb(m, (0, y, 86), (13, 13, 5), TEAL)
    for z in (20, 56): wb(m, (2, 0, z), (4, 86, 5))
    for k in range(6):
        y = -35 + 14 * k; h = 54 + 12 * math.sin(math.pi * (k + .5) / 6); pb(m, (4, y, 8 + h / 2), (3, 9, h), CREAM)
    knob(m, (6, 36, 40), (1, 0, 0), 3, YELLOW, 5, 2)


@part("SM_Town_Planter", "town", .5, note="Flower planter box 90 x 30 x 55 on legs with bright flowers, faces +X. Suggested id TownPlanter.", footprint="1x1x1")
def f(m):
    for sy in (-1, 1): wb(m, (0, 38 * sy, 14), (22, 8, 28))
    wb(m, (0, 0, 38), (28, 90, 22)); pb(m, (14.2, 0, 38), (1, 80, 4), TEAL)
    for k in range(7):
        y = -36 + 12 * k; cyl(m, (0, y, 46), (0, y, 58 + 4 * (k % 2)), .9, M, 5); knob(m, (0, y, 60 + 4 * (k % 2)), (0, 0, 1), 5, (PINK, YELLOW, RED, SKY)[k % 4], 6, 2)
        pb(m, (0, y + 5, 50), (7, 2, 9), GREEN, rot(0, 0, 30))


@part("SM_Town_Bench", "town", .5, note="Park bench 150 x 45 x 85, backrest +X side? faces +X (sit looking +X). Suggested id TownBench.", footprint="2x1x1")
def f(m):
    for sy in (-1, 1): pb(m, (0, 64 * sy, 22), (36, 6, 44), CHAR); pb(m, (-16, 64 * sy, 56), (5, 6, 52), CHAR)
    for k in range(3): wb(m, (0, 0, 46) + np.array([4 - 12 * k, 0, 0]) * [1, 0, 0], (11, 150, 4))
    for k in range(3): wb(m, (-18, 0, 58 + 11 * k), (4, 150, 9))


@part("SM_Town_NoticeBoard", "town", .6, note="Village notice board on two posts, 120 wide x 16 deep x 170 high, little roof, pinned notes, faces +X. Suggested id TownNoticeBoard.", footprint="1x1x2")
def f(m):
    for s in (-1, 1): wb(m, (0, 54 * s, 70), (9, 9, 140)); pb(m, (0, 54 * s, 2), (18, 18, 4), CHAR)
    wb(m, (3, 0, 108), (4, 110, 70)); pb(m, (5.4, 0, 108), (1, 104, 64), CARD)
    for k, (y, z, c) in enumerate(((-36, 124, CREAM), (-4, 100, YELLOW), (30, 122, PINK), (36, 92, SKY), (-34, 92, CREAM))):
        pb(m, (6.2, y, z), (.8, 24, 18), c, rot(0, 0, 5 * (k - 2))); bolt(m, (6.8, y, z + 6), (1, 0, 0), 1.2, .8, RED)
    for s in (-1, 1): wb(m, (0, 23 * s, 160), (26, 60, 4), rot(0, 0, -s * 24))
    pb(m, (0, 0, 169), (28, 6, 4), TEAL)


@part("SM_Town_Cart", "town", .6, note="Hand cart 130 x 70 x 80 (long axis X, handles to -X), two spoked wheels, slatted bed with hay. Suggested id TownCart.", footprint="2x1x1")
def f(m):
    for s in (-1, 1):
        cyl(m, (6, 40 * s, 24), (6, 46 * s, 24), 24, W, 16)
        for k in range(4): a = k * 45; R = rot(0, a); pb(m, (6, 47 * s, 24), (3, 2, 46), CHAR, R @ np.eye(3))
        knob(m, (6, 47.6 * s, 24), (0, s, 0), 4, YELLOW, 5, 1.5)
    cyl(m, (6, -44, 24), (6, 44, 24), 2.5, M, 8)
    wb(m, (6, 0, 40), (100, 64, 4))
    for s in (-1, 1): wb(m, (6, 32 * s, 52), (100, 4, 24)); wb(m, (-44, 0, 52), (4, 64, 24)) if s > 0 else wb(m, (56, 0, 52), (4, 64, 24))
    for s in (-1, 1): wb(m, (-55, 24 * s, 30), (80, 4, 4), rot(0, -8))
    lathe(m, [(.02, 44), (28, 46), (36, 52), (.02, 62)], P, 8, (6, 0, 0), None, ("cell", YELLOW))


@part("SM_Town_Bridge", "town", .6, note="Arched stone footbridge, 200 long on X (crossing), 76 wide on Y, humped deck (ends z~36, crown z~64), round arch underneath (r 48), stone parapets with cap stones. Suggested id TownBridge.", sockets={"in": [-100, 0, 36], "out": [100, 0, 36]}, footprint="2x1x1")
def f(m):
    def zt(x): return 36 + 28 * (1 - (x / 100) ** 2)
    def arch(x): return math.sqrt(max(0, 48 ** 2 - x ** 2)) + 4 if abs(x) < 48 else 0
    N = 16; dx = 200 / N
    for k in range(N):
        x = -100 + dx * (k + .5); z = zt(x); slope = -math.degrees(math.atan(-56 * x / 100 ** 2)); R = rot(0, slope)
        for s_ in (-1, 1):
            lo = arch(x); pb(m, (x, 30 * s_, (lo + z - 4) / 2), (dx + .5, 16, max(2, z - 4 - lo)), GREY if k % 2 else CHAR)
            pb(m, (x, 33 * s_, z + 8), (dx + .5, 9, 10), CREAM if k % 3 else GREY, R)
        pb(m, (x, 0, z - 3), (dx + 1, 76, 6), CHAR if k % 2 else GREY, R)
    for k in range(13):
        a = -90 + 180 * (k + .5) / 13; r = 48; c = np.array([r * math.sin(math.radians(a)), 0, r * math.cos(math.radians(a))]) * [1, 0, 1]
        for s_ in (-1, 1): pb(m, c + [0, 30 * s_, 0], (12, 16, 8), CHAR if k % 2 else GREY, rot(0, -a))
    for s_ in (-1, 1):
        for x in (-100, 100): pb(m, (x, 33 * s_, 28), (14, 14, 56), CHAR)
