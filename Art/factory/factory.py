"""Factory meshes: foundations, belts, hopper, crate, solar panel, produce lift, footbridge, ghost arrow.
Positions that the C++ also knows are marked "code:". All in Unreal cm, +X forward, floor at z = 0 unless noted.
usage: blender -b -P factory.py [-- NameFilter ...]      writes Art/export/factory/"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(os.path.dirname(HERE), "scripts"))
import common
common.EXPORT = os.path.join(common.ART, "export", "factory")
common.FALLBACK.update({"M_Fac_Rubber": (.035, .035, .04), "M_Fac_Lamp": (.1, .9, .3), "M_Fac_Strip": (1., .55, .12), "M_Fac_Solar": (.03, .07, .22)})
from props import *
RUB, LAMP, STRIP, SOLAR = "M_Fac_Rubber", "M_Fac_Lamp", "M_Fac_Strip", "M_Fac_Solar"
PARTS = {}


def part(name, bevel=.6, seg=1, note="", collision="simple"):
    def deco(fn): PARTS[name] = (fn, bevel, seg, note, collision); return fn
    return deco


def hexa(m, lo, hi, col, flip=False):
    """Solid between two matching quads (lists of 4 points, same order)."""
    V = np.array(list(lo) + list(hi), float)
    m.add(V, [[0, 1, 2, 3], [7, 6, 5, 4]] + [[i, i + 4, (i + 1) % 4 + 4, (i + 1) % 4] for i in range(4)], P, [cell(col, 4)] * 6)


def ring(m, c, r0, r1, z0, z1, a0, a1, n, mat_, uv):
    """Solid part of a flat ring about the vertical through c. uv: function (r, share of the way) or a palette cell."""
    A = np.radians(np.linspace(a0, a1, n + 1)); V = []
    for a in A:
        d = np.array([math.cos(a), math.sin(a)])
        for r, z in ((r0, z0), (r1, z0), (r1, z1), (r0, z1)): V.append([c[0] + d[0] * r, c[1] + d[1] * r, z])
    F, U = [], []
    for i in range(n):
        for j in range(4):
            q = [4 * i + j, 4 * i + (j + 1) % 4, 4 * i + 4 + (j + 1) % 4, 4 * i + 4 + j]; F.append(q)
            if callable(uv):
                rr = [(r0, r1, r1, r0)[k % 4] for k in q]; U.append([uv(r, (k // 4) / n) for r, k in zip(rr, q)])
            else: U.append(cell(uv, 4))
    F += [[0, 1, 2, 3], [4 * n + k for k in (3, 2, 1, 0)]]; U += [[(0, 0)] * 4 if callable(uv) else cell(uv, 4)] * 2
    m.add(V, F, mat_, U, False)


# ---------------------------------------------------------------- foundation
@part("SM_Fac_Deck", note="origin is the middle of the top; 200 x 200 x 14")
def f(m):
    for x in (-52, 52):
        for y in (-52, 52):
            mbx(m, (x, y, -2), (93.5, 93.5, 4))
            s = 1 if x * y > 0 else -1
            for i in range(4):                                                    # raised tread, two ways
                for j in range(4):
                    a = 45 if (i + j) % 2 else -45
                    mbx(m, (x - 33 + 22 * i, y - 33 + 22 * j, .05), (14, 3, 1.1), rot(a))
            for dx in (-41, 41):
                for dy in (-41, 41): bolt(m, (x + dx, y + dy, -.2), (0, 0, 1), 2.1, .7)
    for s in (-1, 1):
        pb(m, (97.4 * s, 0, -8), (4.8, 199.2, 11.6), TEAL); pb(m, (0, 97.4 * s, -8), (190, 4.8, 11.6), TEAL)
        pb(m, (49 * s, 0, -9), (8, 190, 9), CHAR); pb(m, (0, 49 * s, -9), (190, 8, 9), CHAR)
        for t in (-1, 1):
            pb(m, (92.6 * s, 92.6 * t, -7.2), (14.2, 14.2, 13.8), ORANGE)
    pb(m, (0, 0, -6.5), (9.6, 190, 5), CHAR); pb(m, (0, 0, -6.5), (190, 9.6, 5), CHAR)      # channel for the strip


@part("SM_Fac_DeckStrip", 0, note="cable channel glow, runs to the deck edges so joined decks read as one line", collision="none")
def f(m):
    for R in (rot(0), rot(90)):
        for k in range(8):                                                        # short bars, like a lit cable tray
            c = R @ np.array([-87.5 + 25 * k, 0, -2.6]); s = (21, 4.2, 2.4) if R[0, 0] > .5 else (4.2, 21, 2.4)
            u = [(0, 0), (1, 0), (1, 1), (0, 1)]
            box(m, c, s, STRIP)


@part("SM_Fac_Leg", .5, note="origin at the top, hangs 100 down; scaled in Z to reach the floor")
def f(m):
    pb(m, (0, 0, -50), (9, 9, 100), CHAR)
    for s in (-1, 1): pb(m, (5 * s, 0, -50), (2, 5, 100), ORANGE)


@part("SM_Fac_Foot", .5, note="origin on the ground")
def f(m):
    lathe(m, [(15, -3), (15.5, 0), (15.5, 2), (13, 3.5), (8, 5), (7.5, 8)], P, 16, uv=("cell", CHAR))
    for a in (0, 120, 240): bolt(m, rot(a)[:, 0] * 11.5 + [0, 0, 3], (0, 0, 1), 1.7, 1.6)


# ---------------------------------------------------------------- belts. code: rubber top 34, rollers r 8 at x +-42, z 26
def legs(m, spots):
    for x, y in spots:
        pb(m, (x, y, 7), (7, 6, 14), CHAR); pb(m, (x, y, 1), (13, 11, 2), CHAR); bolt(m, (x + 4, y, 1.8), (0, 0, 1), 1.2, .8); bolt(m, (x - 4, y, 1.8), (0, 0, 1), 1.2, .8)


@part("SM_Fac_BeltFrame", .7)
def f(m):
    for s in (-1, 1):
        pb(m, (0, 34.5 * s, 23.5), (99.4, 6, 17), YELLOW); pb(m, (0, 35.4 * s, 13.6), (99.4, 7.6, 3.2), CHAR)
        for x in (-22, 0, 22):                                                    # chevrons point the way it runs
            for t in (-1, 1): pb(m, (x, 37.7 * s, 24.5 + 2.7 * t), (9.5, .7, 3), CHAR, rot(0, 38 * t))
        for x in (-42, 42): cyl(m, (x, 37 * s, 26), (x, 38.6 * s, 26), 6.4, M, 14)
        for x in (-33, 33): bolt(m, (x, 37.5 * s, 18), (0, s, 0), 1.6, 1)
    for x in (-18, 18): pb(m, (x, 0, 17), (7, 64, 5), CHAR)
    legs(m, [(x, y) for x in (-28, 28) for y in (-33, 33)])
    pb(m, (14, 0, 11), (24, 26, 13), TEAL); cyl(m, (14, 13, 11), (14, 17, 11), 4, M, 12)      # the little motor underneath


def beltloop(m, x1, w, r, zc, inner):
    """Endless belt round two rollers, u across, v along in metres of travel."""
    path = [(x, r) for x in np.linspace(-x1, x1, 9)]
    path += [(x1 + r * math.sin(a), r * math.cos(a)) for a in np.linspace(0, math.pi, 9)[1:]]
    path += [(x, -r) for x in np.linspace(x1, -x1, 5)[1:]]
    path += [(-x1 - r * math.sin(a), -r * math.cos(a)) for a in np.linspace(0, math.pi, 9)[1:-1]]
    path = np.array(path); n = len(path); k = np.array([(p[0] + x1, 0) for p in path])
    mid = np.clip(path[:, 0], -x1, x1); d = np.column_stack([path[:, 0] - mid, path[:, 1]]); d = d / np.linalg.norm(d, axis=1)[:, None]
    ins = path - d * 2.4; V = []
    for (x, z), (xi, zi) in zip(path, ins): V += [[x, -w, zc + z], [x, w, zc + z], [xi, w, zc + zi], [xi, -w, zc + zi]]
    L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(np.vstack([path, path[:1]]), axis=0), axis=1))]) / 100 + (50 - x1) / 100
    F, U = [], []
    for i in range(n):
        a, b = 4 * i, 4 * ((i + 1) % n); v0, v1 = L[i], L[i + 1]
        F += [[a, a + 1, b + 1, b], [a + 1, a + 2, b + 2, b + 1], [a + 3, a, b, b + 3]]
        U += [[(0, v0), (1, v0), (1, v1), (0, v1)], [(.96, v0), (.99, v0), (.99, v1), (.96, v1)], [(.01, v0), (.04, v0), (.04, v1), (.01, v1)]]
    m.add(V, F, RUB, U, True)


@part("SM_Fac_BeltRubber", 0, note="UV v = metres along the belt; the material scrolls it")
def f(m): beltloop(m, 42, 29.5, 8, 26, 0)


@part("SM_Fac_BeltCornerFrame", .7, note="fed from -Y, leaves at +X; mirrored in code for the other hand")
def f(m):
    c = (50, -50)                                                                 # authored y: the inside corner of the turn
    ring(m, c, 81.5, 87.5, 15, 32, 90.2, 179.8, 14, P, YELLOW); ring(m, c, 81, 89, 12, 15.2, 90.2, 179.8, 14, P, CHAR)
    ring(m, c, 12.5, 18.5, 15, 32, 90.5, 179.5, 6, P, YELLOW); ring(m, c, 12, 19, 12, 15.2, 90.5, 179.5, 6, P, CHAR)
    for a in (112, 135, 158):
        d = np.array([math.cos(math.radians(a)), math.sin(math.radians(a)), 0]); along = np.array([d[1], -d[0], 0])
        p = np.array([50, -50, 24.5]) + d * 87.9; yaw = math.degrees(math.atan2(along[1], along[0]))
        for t in (-1, 1): pb(m, p + [0, 0, 2.7 * t], (9.5, .9, 3), CHAR, rot(yaw) @ rot(0, 38 * t))
    for a in (100, 170): d = np.array([math.cos(math.radians(a)), math.sin(math.radians(a))]); legs(m, [(50 + 84.5 * d[0], -50 + 84.5 * d[1])])
    legs(m, [(38.5, -38.5)])
    for a in (110, 135, 160): R = rot(a); pb(m, np.array([50, -50, 17]) + R[:, 0] * 50, (66, 6, 5), CHAR, R)
    for y in (34.5, -34.5): cyl(m, (42, y - 4, 26), (42, y + 4, 26), 6.4, M, 14)
    for x in (34.5, -34.5): cyl(m, (x - 4, -42, 26), (x + 4, -42, 26), 6.4, M, 14)
    pb(m, (38, -34.5, 30), (8, 6, 7), CHAR)                                       # seat for the inner lamp


@part("SM_Fac_BeltCornerRubber", 0, note="flat fan of plates; v = metres along the middle of the belt")
def f(m):
    c = (50, -50); n = 9; E = math.pi / 2 * .5                                    # 0.785 m along the middle
    u = lambda r: (r - 20.5) / 59.
    for i in range(n):                                                            # overlapping plates, as turning belts have
        a0, a1 = 180 - 90 * i / n, 180 - 90 * (i + 1) / n
        ring(m, c, 20.5, 79.5, 31, 34, a1, a0, 3, RUB, lambda r, t, i=i: (1 - u(r), E * (i + 1 - t) / n))


@part("SM_Fac_Roller", .3, note="axle along Y through the origin; hubs show outside the frame", collision="none")
def f(m):
    cyl(m, (0, -31, 0), (0, 31, 0), 5.5, M, 16)
    for s in (-1, 1):
        cyl(m, (0, 38 * s, 0), (0, 40.5 * s, 0), 5.6, P, 14, ("cell", RED)); cyl(m, (0, 40.4 * s, 0), (0, 42 * s, 0), 1.9, M, 8)
        for a in (0, 90): pb(m, (0, 40.8 * s, 0), (9.6, .8, 1.8), CREAM, rot(0, a))


@part("SM_Fac_BeltLamp", .2, note="one lamp each side, near the end the belt runs to", collision="none")
def f(m):
    for s in (-1, 1):
        cyl(m, (38, 34.5 * s, 31), (38, 34.5 * s, 33.2), 3.4, M, 12); lathe(m, [(2.6, 33), (2.8, 34.4), (2.1, 36.2), (.9, 37), (.02, 37.1)], LAMP, 12, (38, 34.5 * s, 0))


# ---------------------------------------------------------------- hopper. code: funnel floor z 62, spout over x 50..62, above z 52
@part("SM_Fac_Hopper", .7)
def f(m):
    for x in (-34, 34):
        for y in (-34, 34): pb(m, (x, y, 30), (8, 8, 60), ORANGE); pb(m, (x, y, 1), (13, 13, 2), CHAR); bolt(m, (x, y + (4.2 if y > 0 else -4.2), 40), (0, 1 if y > 0 else -1, 0), 1.7, 1.2)
    for s in (-1, 1): pb(m, (34 * s, 0, 22), (5, 60, 5), ORANGE); pb(m, (0, 34 * s, 22), (60, 5, 5), ORANGE)
    def q(h, z): return [(-h, -h, z), (h, -h, z), (h, h, z), (-h, h, z)]
    lo, hi, li, hi2 = q(24, 56), q(47, 100), q(21.6, 58), q(44.6, 100)
    for i in range(4):
        j = (i + 1) % 4; hexa(m, [lo[i], lo[j], li[j], li[i]], [hi[i], hi[j], hi2[j], hi2[i]], TEAL)
    for s in (-1, 1): pb(m, (46.5 * s, 0, 100.5), (5.5, 98.5, 6), YELLOW); pb(m, (0, 46.5 * s, 100.5), (87.5, 5.5, 6), YELLOW)
    pb(m, (0, 0, 57), (50, 50, 4), CHAR); pb(m, (4, 0, 46), (40, 34, 20), TEAL)
    for s in (-1, 1): hexa(m, [(33, 13 * s, 54), (33, 16 * s, 54), (61, 16 * s, 53), (61, 13 * s, 53)], [(36, 13 * s, 76), (36, 16 * s, 76), (61, 16 * s, 70), (61, 13 * s, 70)], YELLOW)
    hexa(m, [(36, -16, 74), (36, 16, 74), (61, 16, 69), (61, -16, 69)], [(38, -16, 77), (38, 16, 77), (61, 16, 72), (61, -16, 72)], YELLOW)
    for k in range(5): pb(m, (59.5, -10.4 + 5.2 * k, 63), (1.2, 4.6, 13), RUBBER)             # flaps the fruit pushes through
    for x in (-20, 20): pb(m, (x, -44.5, 92), (3, 1.2, 9), YELLOW)
    pb(m, (-37.2, 0, 80), (1.4, 46, 13), CREAM, rot(0, -27.6)); text(m, "TIP HERE", np.array([-37.9, 0, 79.6]), 6, rot(0, -27.6) @ tf((0, 1, 0)), P, NAVY, .4)


# ---------------------------------------------------------------- crate. code: pile on z 7, within +-36
@part("SM_Fac_Crate", .7)
def f(m):
    for k in range(5): wb(m, (0, -33 + 16.5 * k, 4), (80, 15, 3))
    for s in (-1, 1):
        for z in (14, 31): wb(m, (0, 42 * s, z), (78, 3, 13)); wb(m, (42 * s, 0, z), (3, 78, 13))
        pb(m, (0, 42 * s, 41.5), (90, 6, 5), TEAL); pb(m, (42 * s, 0, 41.5), (6, 78, 5), TEAL)
        for t in (-1, 1):
            pb(m, (42 * s, 42 * t, 21), (9, 9, 42), ORANGE); pb(m, (42 * s, 42 * t, 44), (10.5, 10.5, 4), CHAR); bolt(m, (46.4 * s, 42 * t, 14), (s, 0, 0), 1.6, 1); bolt(m, (46.4 * s, 42 * t, 31), (s, 0, 0), 1.6, 1)
        pt(m, [(-12, 46 * s, 33), (-12, 50 * s, 33), (12, 50 * s, 33), (12, 46 * s, 33)], 1.6, RUBBER, 8)


# ---------------------------------------------------------------- solar. code: dial centre (30,-22,40), lamp part, whole face
@part("SM_Fac_SolarStand", .7)
def f(m):
    pb(m, (0, 0, 2), (70, 76, 4), CHAR)
    for x in (-29, 29):
        for y in (-32, 32): bolt(m, (x, y, 3.6), (0, 0, 1), 2.2, 1.6)
    pb(m, (6, 0, 38), (44, 78, 66), ORANGE); pb(m, (6, 0, 72.5), (47, 81, 5), CHAR); pb(m, (6, 0, 8), (47, 81, 5), CHAR)
    lathe(m, [(15, -1.5), (16, 0), (16, 1.6), (14, 2.2)], P, 24, (28, -22, 40), rot(0, 90), ("cell", CHAR)); cyl(m, (29, -22, 40), (29.8, -22, 40), 13.6, P, 24, ("cell", CREAM))
    for k in range(11):                                                           # dial: red, amber, then green from three quarters
        a = math.radians(120 - 24 * k); col = RED if k < 3 else YELLOW if k < 8 else GREEN
        pb(m, (30, -22 + 10.8 * math.sin(a), 40 + 10.8 * math.cos(a)), (.6, 1.6 if k % 5 else 2.6, 3.2), col, rot(0, 0, -math.degrees(a)))
    pb(m, (28.6, 20, 48), (1.6, 28, 16), CHAR)                                    # vents
    for k in range(4): pb(m, (29.6, 20, 42.5 + 3.8 * k), (1.4, 25, 1.6), GREY)
    pb(m, (28.6, 20, 27), (1.2, 30, 11), CREAM); text(m, "SOLAR\n12 BELTS", (29.4, 20, 27), 3.2, tf((0, -1, 0)), P, NAVY, .3)
    pb(m, (-15, 0, 92), (14, 24, 40), CHAR); pb(m, (-16, 0, 112), (12, 66, 7), YELLOW)
    for s in (-1, 1): knob(m, (-16, 33 * s, 112), (0, s, 0), 7, YELLOW, 6, 5)
    pt(m, [(-12, 20, 72), (-20, 26, 76), (-24, 20, 92), (-12, 10, 104)], 2, RUBBER, 8)


@part("SM_Fac_SolarFace", .5, note="130 x 104, leans back 30 degrees, faces +X; cells in M_Fac_Solar")
def f(m):
    R = rot(0, -30); c = np.array([0, 0, 116.])
    L = lambda x, y, z: c + R @ np.array([x, y, z], float)
    box(m, L(0, 0, 0), (5, 124, 98), P, R, ("cell", CHAR))
    for s in (-1, 1):
        box(m, L(1, 62.6 * s, 0), (8, 5, 104), P, R, ("cell", YELLOW)); box(m, L(1, 0, 49.6 * s), (8, 120.4, 5), P, R, ("cell", YELLOW))
        for t in (-1, 1): box(m, L(1, 60 * s, 47 * t), (9.4, 13, 13), P, R, ("cell", ORANGE)); bolt(m, L(5.6, 60 * s, 47 * t), R[:, 0], 2, 1)
        box(m, L(-4, 30 * s, 0), (5, 6, 94), P, R, ("cell", TEAL))
    for i in range(5):
        for j in range(4):
            q = [(3.1, -58 + 23.2 * i + .9 + a * 21.4, -46.4 + 23.2 * j + .9 + b * 21.4) for a, b in ((0, 0), (1, 0), (1, 1), (0, 1))]
            m.add([L(*p) for p in q], [[3, 2, 1, 0]], SOLAR, [[(0, 1), (1, 1), (1, 0), (0, 0)]])
            for k in (-5.3, 5.3): box(m, L(3.2, -46.4 + 23.2 * i + k, -34.8 + 23.2 * j), (.3, .5, 21.4), M, R)


@part("SM_Fac_Needle", .1, note="turns about X; points up at zero", collision="none")
def f(m):
    pb(m, (1.2, 0, 3.6), (.8, 1.8, 13), RED, taper=.35); cyl(m, (.4, 0, 0), (2.2, 0, 0), 2.4, P, 12, ("cell", CHAR))


@part("SM_Fac_SolarLamp", .2, note="in the panel's own frame", collision="none")
def f(m):
    b = np.array([-27, 54, 163.]); cyl(m, b, b + [0, 0, 5], 7.5, P, 16, ("cell", CHAR)); lathe(m, [(6.4, 4.6), (7, 8), (6.2, 13), (3.6, 16.4), (.02, 17.4)], LAMP, 16, b)
    for a in (0, 90): d = rot(a)[:, 0]; mt(m, [b + d * 7.6 + [0, 0, 5], b + d * 8 + [0, 0, 12], b + d * 4 + [0, 0, 18.6], b - d * 4 + [0, 0, 18.6], b - d * 8 + [0, 0, 12], b - d * 7.6 + [0, 0, 5]], .6, 5)


# ---------------------------------------------------------------- lift. code: faces +Y, cage floor rests at z 46
def yf(up=(0, 0, 1)): return tf((1, 0, 0), up)       # lettering on a face that looks towards +Y


@part("SM_Fac_LiftBase", .8)
def f(m):
    pb(m, (0, 0, 2), (199, 199, 4), CHAR); pb(m, (0, -12, 20), (150, 140, 34), CHAR)
    for k in range(9): pb(m, (-72 + 18 * k, 58.6, 33), (8, 1.4, 11), YELLOW, rot(0, 28))
    for x in (-91, 91):
        for y in (-91, 91):
            pb(m, (x, y, 166), (14, 14, 328), ORANGE); pb(m, (x, y, 5), (22, 22, 10), CHAR)
            for z in (24, 150, 300): bolt(m, (x, y + (7 if y > 0 else -7), z), (0, 1 if y > 0 else -1, 0), 2.2, 1.4)
    for s in (-1, 1):
        pb(m, (91 * s, 0, 316), (14, 168, 16), YELLOW); pb(m, (0, 91 * s, 316), (168, 14, 16), YELLOW)
        mt(m, [(91 * s, -84, 130), (91 * s, 84, 300)], 2.6, 8); mt(m, [(91 * s, 84, 130), (91 * s, -84, 300)], 2.6, 8)
        pb(m, (78 * s, -14, 190), (6, 16, 280), CHAR); pb(m, (74 * s, -14, 190), (3, 7, 280), GREY)     # guide rails
    mt(m, [(-84, -91, 60), (84, -91, 230)], 2.6, 8); mt(m, [(84, -91, 60), (-84, -91, 230)], 2.6, 8)
    # counter
    pb(m, (0, 82, 41), (168, 26, 74), TEAL); wb(m, (0, 82, 81), (182, 37, 6)); pb(m, (0, 82, 6), (170, 30, 8), CHAR)
    for x in (-56, 0, 56): pb(m, (x, 95.6, 43), (48, 1.6, 54), CREAM if x == 0 else TEAL); [bolt(m, (x + dx, 96, 43 + dz), (0, 1, 0), 1.3, .8) for dx in (-20, 20) for dz in (-23, 23)]
    text(m, "WE BUY\nTOMATOES", (0, 96.4, 49), 5.6, yf(), P, RED, .5); text(m, "fair prices, mostly", (0, 96.4, 27), 2.7, yf(), P, NAVY, .3)
    # sign
    pb(m, (0, 99, 290), (150, 4, 34), NAVY); pb(m, (0, 99.6, 290), (156, 2, 40), YELLOW); text(m, "PRODUCE LIFT", (0, 101, 294), 13, yf(), P, CREAM, .7); text(m, "to the village", (0, 101, 278.5), 5.4, yf(), P, YELLOW, .4)
    # winch motor at the back
    pb(m, (44, -80, 275), (40, 26, 36), RED); cyl(m, (24, -92, 285), (-24, -92, 285), 4, M, 12); pb(m, (44, -80, 254), (48, 34, 6), CHAR)


@part("SM_Fac_LiftWheel", .4, note="turns about Y", collision="none")
def f(m):
    prof = [(22, -5), (27, -5), (27, -3.6), (23.5, -1.5), (23.5, 1.5), (27, 3.6), (27, 5), (22, 5)]
    R = rot(0, 0, 90); lathe(m, prof + [prof[0]], P, 28, (0, 0, 0), R, ("cell", RED))
    for a in range(0, 180, 45): pb(m, (0, 0, 0), (46, 4, 5), RED, rot(0, a))
    cyl(m, (0, -7, 0), (0, 7, 0), 6, M, 14); pb(m, (0, 5.2, 17), (5, 1, 8), CREAM)


@part("SM_Fac_LiftCage", .6, note="origin is the middle of the floor's top; cable reaches far up")
def f(m):
    for k in range(6): wb(m, (0, -45 + 18 * k, -2.5), (128, 16.5, 5))
    for s in (-1, 1):
        pb(m, (0, 53.5 * s, -5), (132, 5, 8), TEAL); pb(m, (64 * s, 0, -5), (5, 112, 8), TEAL)
        for t in (-1, 1): pb(m, (63 * s, 52 * t, 74), (6, 6, 154), TEAL)
        pb(m, (63 * s, 0, 150), (7, 110, 8), TEAL); pb(m, (0, 52 * s, 150), (132, 7, 8), TEAL)
        for z in (14, 30): mt(m, [(63 * s, -50, z), (63 * s, 50, z)], 1.6, 8)
        pb(m, (69.5 * s, 0, 40), (6, 15, 14), CHAR); pb(m, (69.5 * s, 0, 130), (6, 15, 14), CHAR)
    for z in (14, 30): mt(m, [(-62, -52, z), (62, -52, z)], 1.6, 8)
    mt(m, [(-62, 52, 14), (62, 52, 14)], 1.6, 8)
    mt(m, [(-60, -50, 153), (0, 0, 176), (60, 50, 153)], 2.6, 8); mt(m, [(60, -50, 153), (0, 0, 176), (-60, 50, 153)], 2.6, 8)
    lathe(m, [(5, 170), (7, 172), (7, 182), (4, 186)], P, 14, uv=("cell", YELLOW)); mt(m, [(0, 0, 182), (0, 0, 3700)], 1.3, 6)
    cyl(m, (0, 0, 150), (0, 0, 172), .8, P, 6, ("cell", CHAR)); lathe(m, [(9, 138), (9.6, 139), (8, 142), (3, 149)], P, 14, uv=("cell", RED)); lathe(m, [(.02, 132), (3.4, 134), (4, 138), (3, 141)], P, 10, uv=("cell", LENS))


@part("SM_Fac_LiftRail", .4, note="400 of guide rail, repeated up to the roof", collision="none")
def f(m):
    for s in (-1, 1): pb(m, (78 * s, -14, 200), (6, 16, 400), CHAR); pb(m, (74 * s, -14, 200), (3, 7, 400), GREY)
    for z in (40, 240): pb(m, (0, -24, z), (160, 5, 9), ORANGE)
    mt(m, [(-76, -26, 44), (76, -26, 236)], 1.8, 6); mt(m, [(-76, -26, 244), (76, -26, 396)], 1.8, 6)


@part("SM_Fac_LiftGate", .4, note="slides up once the cage is down", collision="none")
def f(m):
    for z in (18, 40):
        pt(m, [(-72, 0, z), (72, 0, z)], 2.4, YELLOW, 10)
        for k in range(5): pt(m, [(-60 + 30 * k - 5, 0, z), (-60 + 30 * k + 5, 0, z)], 2.6, CHAR, 10)
    for x in (-60, 0, 60): pb(m, (x, 0, 29), (3, 3, 24), YELLOW)


@part("SM_Fac_LiftTray", .4)
def f(m):
    pb(m, (0, 0, 2.5), (34, 24, 5), CHAR); pb(m, (0, 0, 6.5), (66, 32, 2), CREAM)
    for s in (-1, 1): mbx(m, (0, 15.6 * s, 9.5), (66, 1.6, 6)); mbx(m, (32.6 * s, 0, 9.5), (1.6, 30, 6))
    pb(m, (0, 17, 9.5), (26, 1.4, 8), RED); text(m, "SELL", (0, 17.9, 9.5), 5, yf(), P, CREAM, .4)


@part("SM_Fac_LiftBell", .2)
def f(m):
    lathe(m, [(9, 0), (9.6, .6), (9.6, 2.4), (8, 3)], P, 20, uv=("cell", CHAR)); lathe(m, [(8.6, 3.4), (9, 4), (8.2, 8), (5.6, 11.4), (2, 13), (.02, 13.2)], P, 22, uv=("cell", YELLOW)); lathe(m, [(1.4, 13), (1.4, 15), (2.4, 16), (2.4, 17.4), (.02, 18)], M, 10)


@part("SM_Fac_LiftChute", .6, note="on the lift's +X side, takes a belt end in either half")
def f(m):
    for y in (-82, 0, 82): pb(m, (92, y, 62), (17, 8 if y else 10, 84), TEAL)
    pb(m, (92, 0, 22), (18, 172, 6), CHAR); pb(m, (92, 0, 109), (20, 176, 12), YELLOW)
    hexa(m, [(84, -78, 25), (84, 78, 25), (100, 78, 25), (100, -78, 25)], [(84, -78, 30), (84, 78, 30), (99, 78, 46), (99, -78, 46)], GREY)
    for s in (-1, 1):
        for k in range(6): pb(m, (95 + .3 * (k % 2), s * (11 + 12.4 * k + 1), 86), (1.4, 11.6, 36), RUBBER)
    text(m, "TOMATOES IN", (102.2, 0, 109), 7, tf((0, -1, 0)), P, NAVY, .4)


@part("SM_Fac_Parcel", .5, note="what a purchase travels in")
def f(m):
    pb(m, (0, 0, 14), (34, 28, 28), CARD); pb(m, (0, 0, 14.1), (34.6, 5, 28.6), CREAM); pb(m, (0, 0, 14), (5, 28.6, 28.4), CREAM)
    pb(m, (17.4, 7, 19), (.8, 9, 7), RED); text(m, "FARM\nBELOW", (17.6, -7, 12), 3, tf((0, 1, 0)) @ np.diag([-1, 1, 1]) if False else tf((0, -1, 0)), P, NAVY, .3)


@part("SM_Fac_SeedSack", .5)
def f(m):
    lathe(m, [(8, 0), (10.5, 1.5), (11.4, 8), (10.4, 15), (6, 19.6), (3.4, 21), (4.4, 23), (6.6, 26), (6, 26.4), (.02, 24.6)], P, 14, uv=("cell", CREAM)); pt(m, arc((0, 0, 21), (1, 0, 0), (0, 1, 0), 3.9, 0, 360, 11), 1, RED, 6, caps=False)
    lathe(m, [(.02, 8.4), (3.6, 8.8), (4, 10), (3, 11.6), (.02, 12.4)], P, 12, (0, 0, 0), rot(0, 0), ("cell", RED)) if False else lathe(m, [(4.4, 10.4), (4.4, 11.8), (.02, 12.2)], P, 14, (0, 0, 10), rot(0, 90), ("cell", RED))
    pb(m, (11.9, 0, 15.4), (.8, 4, 1.6), GREEN)


# ---------------------------------------------------------------- footbridge. code: 100 long from the origin, walkway at z 0
@part("SM_Fac_BridgeSection", .7)
def f(m):
    for k in range(5): wb(m, (10 + 20 * k, 0, -2.5), (18.4, 146, 5))
    for s in (-1, 1):
        pb(m, (50, 76 * s, -7), (99.4, 8, 18), TEAL); pb(m, (50, 40 * s, -9), (98, 7, 8), CHAR)
        pb(m, (50, 76 * s, 46), (6, 5, 90), ORANGE); pb(m, (50, 76 * s, 4), (12, 11, 5), CHAR)
        pt(m, [(0, 76 * s, 92), (100, 76 * s, 92)], 3, YELLOW, 10); mt(m, [(0, 76 * s, 52), (100, 76 * s, 52)], 1.5, 8)
        for x in (8, 92): bolt(m, (x, 80 * s, -7), (0, s, 0), 2.2, 1.4)


@part("SM_Fac_BridgeBarrier", .7, note="stands across the near end until the bridge is bought; read from -X")
def f(m):
    for y in (-92, 92):
        pb(m, (0, y, 48), (9, 9, 96), ORANGE); pb(m, (0, y, 2), (34, 14, 4), CHAR); lathe(m, [(5, 96), (6, 99), (4.6, 104), (.02, 106)], P, 12, (0, y, 0), uv=("cell", RED))
    for z in (36, 76):
        pb(m, (0, 0, z), (5, 178, 15), CREAM)
        for k in range(7): pb(m, (0, -78 + 26 * k, z), (5.6, 10, 15.6), RED)
    pb(m, (-4.6, 0, 57), (2.4, 104, 34), YELLOW); text(m, "NO BRIDGE YET", (-6, 0, 64), 8, tf((0, 1, 0)), P, NAVY, .5); text(m, "see the lift. mind the drop.", (-6, 0, 50), 4.2, tf((0, 1, 0)), P, CHAR, .3)


@part("SM_Fac_GhostArrow", .4, note="placement ghost only", collision="none")
def f(m):
    for t in (-1, 1): pb(m, (4, 11.5 * t, 0), (40, 9, 4), YELLOW, rot(-38 * t))
    pb(m, (-18, 0, 0), (26, 9, 4), YELLOW)


# ---------------------------------------------------------------- pictures of whole things, for the shop's icons (not imported)
ICONS = {"Foundation": ["SM_Fac_Deck", "SM_Fac_DeckStrip", ("SM_Fac_Leg", (84, 84, -14), .4), ("SM_Fac_Leg", (-84, 84, -14), .4), ("SM_Fac_Leg", (84, -84, -14), .4), ("SM_Fac_Leg", (-84, -84, -14), .4)],
         "Conveyor": ["SM_Fac_BeltFrame", "SM_Fac_BeltRubber", "SM_Fac_BeltLamp", ("SM_Fac_Roller", (42, 0, 26), 1), ("SM_Fac_Roller", (-42, 0, 26), 1)],
         "SolarPanel": ["SM_Fac_SolarStand", "SM_Fac_SolarFace", "SM_Fac_SolarLamp", ("SM_Fac_Needle", (30, -22, 40), 1)],
         "Hopper": ["SM_Fac_Hopper"], "Crate": ["SM_Fac_Crate"],
         "Footbridge": [("SM_Fac_BridgeSection", (-150 + 100 * k, 0, 0), 1) for k in range(3)]}


def make(name):
    import bmesh
    fn, bev, seg, note, coll = PARTS[name]
    m = MB(); fn(m); ob = m.build(name, weighted=False)
    bm = bmesh.new(); bm.from_mesh(ob.data); bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=.00005)
    solar = [k for k, s in enumerate(m.slots) if s == SOLAR]                      # open quads already face the right way
    bmesh.ops.recalc_face_normals(bm, faces=[f for f in bm.faces if f.material_index not in solar]); bm.to_mesh(ob.data); bm.free()
    finish(ob, bev, seg)
    if m.late: lt = m.late.build(name + "_text", weighted=False); outward(lt); join(ob, lt)
    return ob


def main():
    reset()
    for n, (fn, bev, seg, note, coll) in PARTS.items():
        if A and not any(a.lower() in n.lower() for a in A): continue
        e = export(make(n), "factory", "see note", coll, note); e["nanite"] = False; update_manifest([e])
    home = common.EXPORT; common.EXPORT = os.path.join(home, "icons")
    for item, what in ICONS.items():
        if A and not any(a.lower() in item.lower() for a in A): continue
        reset(); whole = None
        for w in what:
            n, at, sz = (w, (0, 0, 0), 1) if isinstance(w, str) else w
            o = make(n)
            for v in o.data.vertices: v.co.z *= sz; v.co += Vector((at[0], -at[1], at[2])) / 100
            if whole: join(whole, o)
            else: whole = o
        whole.name = whole.data.name = "SM_Fac_Icon_" + item; export(whole, "icon", "base", "none", "for rendering icons only, do not import")
    common.EXPORT = home


if __name__ == "__main__":
    main()
