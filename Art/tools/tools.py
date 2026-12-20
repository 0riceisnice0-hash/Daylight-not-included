"""Hand tools, mounted mirror, splitter, planting markers. Exports to Art/export/tools with its own manifest.
usage: blender -b -P Art/tools/tools.py [-- NameFilter ...]"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(os.path.dirname(HERE), "scripts"))
import common, props
from common import *
from props import *
common.EXPORT = os.path.join(common.ART, "export", "tools")
common.FALLBACK.update(M_Marker_Water=(.05, .45, 1), M_Marker_Sun=(1, .6, .05), M_Marker_Ripe=(.95, .05, .03), M_Marker_Leaf=(.1, .7, .12), M_Splitter_Glass=(.75, .9, 1))
props.REG.clear()
Y = rot(0, 90, 0)                      # lathe axis Z -> X


def oval(a, b, n): t = np.arange(n) * 2 * np.pi / n; return np.column_stack([a * np.cos(t), b * np.sin(t)])


def oval_loft(m, prof, n, material, uv):
    """Rings of (x, half width, half height), glass side first; closed with a flat back."""
    V = np.concatenate([np.column_stack([np.full(n, x), oval(a, b, n)]) for x, a, b in prof]); k = len(prof)
    F = [[i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j] for i in range(k - 1) for j in range(n)]
    m.add(V, F + [list(range((k - 1) * n, k * n))], material, [cell(uv, 4)] * len(F) + [cell(uv, n)], True)


def oval_rim(m, a, b, x, r, col, n=40, s=10):
    P_ = oval(a, b, n); N = np.column_stack([P_[:, 0] / a ** 2, P_[:, 1] / b ** 2]); N /= np.linalg.norm(N, axis=1)[:, None]; V = []
    for i in range(n):
        for j in range(s):
            q = 2 * np.pi * j / s; V.append([x + r * math.sin(q), *(P_[i] + N[i] * r * math.cos(q))])
    F = [[i * s + j, i * s + (j + 1) % s, ((i + 1) % n) * s + (j + 1) % s, ((i + 1) % n) * s + j] for i in range(n) for j in range(s)]
    m.add(V, F, P, [cell(col, 4)] * len(F), True)


@asset("SM_Tool_HandMirror", "centre of the glass, which is the plane x=0 facing +X", "none", .25)
def f(m):
    g = oval(27.4, 35.4, 48); m.add(np.column_stack([np.zeros(48), g]), [list(range(48))], "M_Glass_Mirror", [((g / [56, 72]) + .5).tolist()], False)
    oval_rim(m, 28.4, 36.4, -.9, 1.9, TEAL)
    oval_loft(m, [(-1.2, 28, 36), (-2.6, 26.5, 34.5), (-3.2, 22, 30)], 40, P, CREAM)
    pb(m, (-3.75, 4, -4), (1.6, 5, 48), TEAL); pb(m, (-4, 0, 17), (1.6, 42, 5), TEAL); pb(m, (-4, 0, -17), (1.6, 42, 5), TEAL)
    for y, z in ((-18, 17), (18, 17), (-18, -17), (18, -17)): bolt(m, (-4.7, y, z), (-1, 0, 0), 1.3, .8)
    # the bar your hand goes round
    for z in (-15, 11): lathe(m, [(2.6, 0), (2.8, .6), (2.4, 2)], P, 12, (-4.6, -13, z), rot(0, -90, 0), ("cell", ORANGE))
    mt(m, [(-5, -13, 11), (-8.4, -13, 10.6), (-9.6, -13, 8.6), (-9.6, -13, -12.6), (-8.4, -13, -14.6), (-5, -13, -15)], 1.0, 8)
    pt(m, [(-9.6, -13, 7.4), (-9.6, -13, 6.6), (-9.6, -13, -10.6), (-9.6, -13, -11.4)], [1.5, 1.75, 1.75, 1.5], RUBBER, 12)
    pb(m, (-3.5, 4, 27.4), (.8, 15, 5), ORANGE); text(m, "SUN", (-3.95, 4, 27.4), 3.1, tf((0, 1, 0)), P, CREAM, .25)


@asset("SM_Tool_WateringCan", "base centre, spout along +X, top handle at z=35, rose at (34,0,31)", "none", .35)
def f(m):
    lathe(m, [(12, 0), (13, .8), (13, 2.6), (12.3, 3.4), (11.9, 11), (12.5, 11.6), (12.5, 12.8), (11.8, 13.4), (11.3, 22), (12.2, 23), (12.2, 24.4), (11.2, 25), (9.6, 25.2), (9.4, 24)], P, 28, uv=("cell", TEAL))
    V = [[11.2 * math.cos(a), 11.2 * math.sin(a), 25 + k] for k in (0, 2.4) for a in np.radians(np.linspace(-90, 90, 13))]
    m.add(V, [[i, i + 1, i + 14, i + 13] for i in range(12)] + [list(range(13, 26)), list(range(13))[::-1], [0, 13, 25, 12]], P, [cell(TEAL, 4)] * 12 + [cell(TEAL, 13)] * 2 + [cell(TEAL, 4)], True)
    pt(m, [(9, 0, 6), (13, 0, 7), (19, 0, 12), (26, 0, 21.5), (30.4, 0, 27)], [3.8, 3.4, 2.7, 2.1, 1.9], TEAL, 12)
    d = np.array([.62, 0, .785]); c = np.array([30.4, 0, 26.6]); pt(m, [c - d, c + d * .6, c + d * 4.4, c + d * 5.2], [2.4, 2.5, 5.2, 5.2], YELLOW, 18)
    for k in range(6): a = k * math.pi / 3; q = c + d * 5.2 + 3.1 * (math.cos(a) * np.array([0, 1, 0]) + math.sin(a) * np.array([-.785, 0, .62])); pt(m, [q - d * .1, q + d * .25], .55, CHAR, 6)
    mt(m, [(11, 0, 20), (21.8, 0, 16.6)], .7, 6)
    pt(m, arc((0, 0, 24), (1, 0, 0), (0, 0, 1), 10.6, 6, 174, 13), 1.0, YELLOW, 10); pt(m, arc((0, 0, 24), (1, 0, 0), (0, 0, 1), 10.6, 62, 118, 7), 1.65, RUBBER, 12)
    pt(m, arc((-11, 0, 14.5), (0, 0, 1), (-1, 0, 0), 8.8, -15, 170, 11), 1.2, YELLOW, 10)
    for z in (6, 23): bolt(m, (-12, 0, z), (-1, 0, 0), 1.4, .8)
    pb(m, (0, -12.2, 18), (9, .5, 4.6), CREAM); text(m, "FULL-ISH", (0, -12.5, 18), 1.5, tf((-1, 0, 0)), P, NAVY, .12)


@asset("SM_Tool_SeedPacket", "bottom centre, front reads from -X", "none", .12)
def f(m):
    pb(m, (0, 0, 6), (.9, 8.2, 11.4), CREAM); pb(m, (0, 0, 11.9), (1.1, 8.4, 1.3), RED); pb(m, (0, 0, .5), (1.0, 8.3, .9), RED)
    lathe(m, [(.02, 0), (1.5, 0), (2.4, .35), (2.3, .8), (1.4, 1.2), (.02, 1.3)], P, 18, (-.4, 0, 5), rot(0, -90, 0), ("cell", RED))
    for a in range(5): q = np.radians(90 + a * 72); box(m, np.array([-1.8, .9 * math.cos(q), 6.2 + .9 * math.sin(q)]), (.3, 1.7, .55), P, rot(0, 0, 90 + a * 72), ("cell", GREEN))
    text(m, "TOMATO", (-.5, 0, 9.7), 1.25, tf((0, 1, 0)), P, NAVY, .12); text(m, "needs sun", (-.5, 0, 1.7), .75, tf((0, 1, 0)), P, NAVY, .1)


# ---------------- mounted mirror: pivot 150 above the floor, glass on x=3, 116 x 132 ----------------
@asset("SM_Mount_Base", "floor centre, mirror pivot is 150 above")
def f(m):
    lathe(m, [(30, 0), (33, 2), (33, 6), (30, 8), (18, 9.5), (14, 13)], P, 28, uv=("cell", TEAL))
    for a in (45, 135, 225, 315):
        R = rot(a); d = R[:, 0]
        pb(m, d * 36 + [0, 0, 5], (24, 13, 6), TEAL, R); pt(m, [d * 44, d * 44 + [0, 0, 3]], 7, RUBBER, 12); knob(m, d * 44 + [0, 0, 8], (0, 0, 1), 4.2, YELLOW, d=3)
        V = np.array([[8, -1.6, 9], [28, -1.6, 9], [8, -1.6, 30], [8, 1.6, 9], [28, 1.6, 9], [8, 1.6, 30]]) @ R.T
        m.add(V, [[0, 1, 2], [5, 4, 3], [0, 3, 4, 1], [1, 4, 5, 2], [2, 5, 3, 0]], P, [cell(TEAL, 3)] * 2 + [cell(TEAL, 4)] * 3)
    lathe(m, [(11, 9), (11, 33), (9.5, 35), (9.5, 36)], P, 18, uv=("cell", TEAL)); lathe(m, [(8, 30), (8, 50)], M, 18)
    lathe(m, [(12.5, 29), (13, 30), (13, 37), (12.5, 38)], P, 18, uv=("cell", ORANGE)); cyl(m, (-12, 0, 33.5), (-18, 0, 33.5), 2, M, 8); knob(m, (-18, 0, 33.5), (-1, 0, 0), 6, YELLOW)
    lathe(m, [(9, 45), (20, 48), (20.5, 49), (20.5, 53), (19.5, 54)], M, 28)
    for a in range(0, 360, 30): R = rot(a); pb(m, R[:, 0] * 20.4 + [0, 0, 51], (1, 1.3 if a % 90 else 2.6, 3.4), CHAR if a % 90 else ORANGE, R)


@asset("SM_Mount_Yoke", "mirror pivot (0,0,0); yaws about Z")
def f(m):
    lathe(m, [(18.5, -95.6), (19.5, -94.5), (19.5, -90), (15, -87.5)], P, 28, uv=("cell", ORANGE)); pb(m, (0, 0, -83), (16, 154, 9), ORANGE)
    for s in (-1, 1):
        y = 73 * s
        pb(m, (0, y, -42), (16, 8, 84), ORANGE, taper=.9); lathe(m, [(10, -4), (11.5, -3.2), (11.5, 3.2), (10, 4)], P, 20, (0, y, 0), rot(0, 0, 90), ("cell", ORANGE))
        V = np.array([[-2, 69, -78.6], [-2, 69, -62], [-2, 52, -78.6], [2, 69, -78.6], [2, 69, -62], [2, 52, -78.6]]) * [1, s, 1]
        m.add(V, [[0, 1, 2], [5, 4, 3], [0, 3, 4, 1], [1, 4, 5, 2], [2, 5, 3, 0]], P, [cell(ORANGE, 3)] * 2 + [cell(ORANGE, 4)] * 3)
        cyl(m, (0, 76.5 * s, 0), (0, 82 * s, 0), 7, M, 16); knob(m, (0, 82 * s, 0), (0, s, 0), 11, YELLOW, 6, 6)
        for z in (-76, -40): bolt(m, (0, 76.8 * s, z), (0, s, 0), 2.2, 1.4)
    for x in (-34, 34): bolt(m, (8, x, -83), (1, 0, 0), 2.2, 1.4); bolt(m, (-8, x, -83), (-1, 0, 0), 2.2, 1.4)


@asset("SM_Mount_Panel", "mirror pivot (0,0,0); pitches about Y, glass surface is the plane x=3 facing +X", note="Glass quad lies exactly on x=3")
def f(m):
    m.add([[3, -59, -67], [3, 59, -67], [3, 59, 67], [3, -59, 67]], [[0, 3, 2, 1]], "M_Glass_Mirror", [[(0, 0), (0, 1), (1, 1), (1, 0)]])
    pb(m, (.4, 0, 0), (4, 118, 134), CREAM)
    for s in (-1, 1):
        pb(m, (1.4, 0, 68.8 * s), (7, 128, 5.6), YELLOW); pb(m, (1.4, 61 * s, 0), (7, 5.6, 132.2), YELLOW)
        pb(m, (-2.8, 26 * s, 0), (4.4, 7, 130), TEAL); cyl(m, (0, 62 * s, 0), (0, 69.6 * s, 0), 5.5, M, 14)
        for t in (-1, 1):
            mbx(m, (1.4, 57 * s, 64.8 * t), (8, 14, 14)); bolt(m, (5.3, 57 * s, 64.8 * t), (1, 0, 0), 2.1, 1); bolt(m, (-2.5, 57 * s, 64.8 * t), (-1, 0, 0), 2.1, 1)
        pt(m, [(-3.4, 26 * s, 16), (-10.5, 26 * s, 14), (-12.6, 26 * s, 8), (-12.6, 26 * s, -8), (-10.5, 26 * s, -14), (-3.4, 26 * s, -16)], 2.6, RUBBER, 10)
    pb(m, (-2.4, 0, 0), (3.4, 48, 8), TEAL); pb(m, (-2.2, 0, 36), (1.2, 32, 17), ORANGE); text(m, "SUN\nTHIS WAY UP", (-2.8, 0, 36), 3.9, tf((0, 1, 0)), P, CREAM, .3)


# ---------------- splitter: pivot 150 above the floor, crystal radius 48, heads at (0, +-64, 30) ----------------
@asset("SM_Splitter_Base", "floor centre, pivot is 150 above")
def f(m):
    lathe(m, [(30, 0), (33, 2), (33, 6), (30, 8), (18, 9.5), (14, 13)], P, 28, uv=("cell", ORANGE))
    for a in (45, 135, 225, 315):
        R = rot(a); d = R[:, 0]; pb(m, d * 36 + [0, 0, 5], (24, 13, 6), ORANGE, R); pt(m, [d * 44, d * 44 + [0, 0, 3]], 7, RUBBER, 12); knob(m, d * 44 + [0, 0, 8], (0, 0, 1), 4.2, YELLOW, d=3)
    lathe(m, [(11, 9), (11, 58), (9.5, 60), (9.5, 61)], P, 18, uv=("cell", ORANGE)); lathe(m, [(8, 55), (8, 90)], M, 18); lathe(m, [(12.5, 54), (13, 55), (13, 62), (12.5, 63)], P, 18, uv=("cell", TEAL))
    lathe(m, [(9, 86), (24, 92), (31, 104), (32.5, 106), (30.5, 107), (22, 95), (.02, 92)], P, 28, uv=("cell", TEAL))


@asset("SM_Splitter_Body", "pivot (0,0,0); crystal radius 48")
def f(m):
    n, k = 12, 7; ph = np.radians(np.linspace(-78, 78, k)); V, F = [], []          # cut crystal: flat facets, staggered rows
    for i, p in enumerate(ph):
        for j in range(n): a = 2 * math.pi * (j + .5 * (i % 2)) / n; V.append([46 * math.cos(p) * math.cos(a), 46 * math.cos(p) * math.sin(a), 46 * math.sin(p)])
    for i in range(k - 1):
        for j in range(n):
            a, b, c, d = i * n + j, i * n + (j + 1) % n, (i + 1) * n + j, (i + 1) * n + (j + 1) % n
            F += [[a, b, c], [b, d, c]] if i % 2 == 0 else [[a, b, d], [a, d, c]]
    F += [list(range(n))[::-1], list(range((k - 1) * n, k * n))]; m.add(V, F, "M_Splitter_Glass", [[(.5, .5)] * len(f) for f in F])
    mt(m, arc((0, 0, 0), (1, 0, 0), (0, 1, 0), 49, 0, 360, 41), 1.6, 8, caps=False)
    for s in (-1, 1): pt(m, arc((0, 0, 0), (0, 0, -1), (0, s, 0), 50, 34, 116, 12), 2.6, TEAL, 10); pt(m, [(0, 45 * s, 22), (0, 52 * s, 26)], [4, 4], TEAL, 12); lathe(m, [(5, -4), (6, -3), (6, 3), (5, 4)], P, 16, (0, 52 * s, 27), rot(0, 0, 90), ("cell", ORANGE))
    lathe(m, [(12, 45.5), (13, 46.5), (9, 50), (3, 52), (.02, 52)], P, 20, uv=("cell", TEAL))


@asset("SM_Splitter_Head", "head pivot (0,0,0); beam leaves along +X")
def f(m):
    lathe(m, [(8, -15), (11, -13), (12.5, -8), (12.5, 6), (14.5, 14), (14.5, 16.5), (12.8, 16.5), (11.2, 12)], P, 24, R=Y, uv=("cell", TEAL))
    lathe(m, [(15, 9.5), (15.6, 10.2), (15.6, 13), (15, 13.7)], P, 24, R=Y, uv=("cell", YELLOW)); lathe(m, [(12, 11.4), (9, 13.4), (5, 14.4), (.02, 14.8)], "M_Splitter_Glass", 20, R=Y)
    pb(m, (0, 0, 14), (14, 3, 4), YELLOW); pt(m, [(-14, 0, 0), (-22, 0, 0)], 2.2, RUBBER, 10); knob(m, (-21, 0, 0), (-1, 0, 0), 4.5, YELLOW)


# ---------------- planting ----------------
@asset("SM_SeedHole", "soil level", "none", 0)
def f(m):
    n = 18; V, F = [], []; pr = [(15, -1.5), (12.5, 1.8), (9.2, 4.6), (6.6, 3.6), (3.6, .8), (.6, .2)]
    for i, (r, z) in enumerate(pr):
        for j in range(n): a = 2 * np.pi * j / n; w = 1 + .07 * math.sin(3 * a + i) + .05 * math.sin(7 * a + 2 * i); V.append([r * w * math.cos(a), r * w * math.sin(a), z + .35 * math.sin(5 * a + i * 2) * (i < 4)])
    for i in range(len(pr) - 1): F += [[i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j] for j in range(n)]
    F.append(list(range((len(pr) - 1) * n, len(pr) * n))); m.add(V, F, "M_Soil", [[(V[k][0] / 60, V[k][1] / 60) for k in f] for f in F], True)
    # a blank plant tag, so an empty spot can be told from bare soil across the bed
    R = rot(8, -8, 4); wb(m, (9.4, 5, 4), (.7, 2.4, 14), R); pb(m, np.array([7.9, 5, 13.5]), (.9, 6.4, 5), CREAM, R); pb(m, np.array([7.8, 5, 16.2]), (1.1, 6.6, .9), ORANGE, R)


@asset("SM_Marker_Drop", "centre, faces both ways along X", "none", .35)
def f(m):
    t = np.radians(np.linspace(50, -230, 19)); o = [[3.2 * math.cos(a), 3.2 * math.sin(a) - 1.4] for a in t] + [[-.5, 4.7], [.5, 4.7]]; n = len(o)
    V = [[x, *p] for x in (-.7, .7) for p in o]; m.add(V, [list(range(n))[::-1], list(range(n, 2 * n))] + [[i, (i + 1) % n, (i + 1) % n + n, i + n] for i in range(n)], "M_Marker_Water")


@asset("SM_Marker_Sun", "centre, faces both ways along X", "none", .3)
def f(m):
    cyl(m, (-.7, 0, 0), (.7, 0, 0), 2.5, "M_Marker_Sun", 20)
    for k in range(8): R = rot(0, 0, 45 * k); box(m, R @ np.array([0, 0, 4.3]), (1.2, .95, 1.9), "M_Marker_Sun", R)


@asset("SM_Marker_Ripe", "centre, faces both ways along X", "none", .35)
def f(m):
    # Fruit and leaves must not overlap: the marker materials ignore depth.
    def slab(o, material):
        n = len(o); V = [[x, *p] for x in (-.7, .7) for p in o]
        m.add(V, [list(range(n))[::-1], list(range(n, 2 * n))] + [[i, (i + 1) % n, (i + 1) % n + n, i + n] for i in range(n)], material)
    t = np.radians(np.linspace(0, -360, 28, endpoint=False)); slab([[4.3 * math.cos(a), 3.5 * math.sin(a) - 1.5] for a in t], "M_Marker_Ripe")
    for a in (-58, 0, 58):
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); slab([[c * y + s * z, 2.25 - s * y + c * z] for y, z in ((-.75, .3), (-.6, 1.5), (0, 2.9), (.6, 1.5), (.75, .3))], "M_Marker_Leaf")


@asset("SM_Marker_Grow", "centre, faces both ways along X", "none", .35)
def f(m):
    for z in (-2.6, 1.7):
        o = [(-3.9, z - 1.1), (0, z + 2.4), (3.9, z - 1.1), (3.9, z - 3.1 + .6), (0, z + .4), (-3.9, z - 2.5)]; n = 6; V = [[x, *p] for x in (-.7, .7) for p in o]
        # Two quads a side: a chevron is not convex.
        m.add(V, [[0, 1, 4, 5], [1, 2, 3, 4], [11, 10, 7, 6], [10, 9, 8, 7]] + [[(i + 1) % n, i, i + n, (i + 1) % n + n] for i in range(n)], "M_Marker_Leaf")


# ---------------- build hammer (BODY, Beta 3 style gate: weathered timber, dark steel; no kit colours) ----------------
@asset("SM_Tool_Hammer", "middle of the head; handle runs down -Z, striking face towards +X", "none", .2)
def f(m):
    # ash handle: oval, slim at the neck, swelling to the grip, a knob at the end; grain runs along it
    prof = [(1.05, -34.5), (1.45, -33.8), (1.55, -32.5), (1.45, -29), (1.35, -22), (1.15, -12), (1.0, -5), (1.05, -2.2), (.9, 1.4)]
    V, F, U = [], [], []; n = 14
    for i, (r, z) in enumerate(prof):
        for j in range(n):
            a = 2 * math.pi * j / n; V.append([r * 1.18 * math.cos(a), r * .86 * math.sin(a), z])
    for i in range(len(prof) - 1):
        for j in range(n):
            F.append([i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j])
            U.append([(j / n * .3, prof[i][1] / 60), ((j + 1) / n * .3, prof[i][1] / 60), ((j + 1) / n * .3, prof[i + 1][1] / 60), (j / n * .3, prof[i + 1][1] / 60)])
    F += [list(range(n))[::-1], list(range((len(prof) - 1) * n, len(prof) * n))]; U += [[(.5 + .02 * math.cos(2 * math.pi * j / n), .5 + .02 * math.sin(2 * math.pi * j / n)) for j in range(n)]] * 2
    m.add(V, F, W, U, True)
    # head: octagonal neck, round striking face with a chamfer, cheek block with the eye, split claw curving down behind
    lathe(m, [(1.25, 0), (1.45, 1.0), (1.75, 2.4), (1.75, 3.25), (1.5, 3.6), (.02, 3.62)], M, 16, (3.0, 0, 0), Y)
    box(m, np.array([.6, 0, 0]), (5.2, 2.5, 2.7), M, None, None, .96)
    for s in (-1, 1):
        pts = [(-1.8, .55 * s, .5), (-4.2, .62 * s, .2), (-6.6, .75 * s, -.9), (-8.4, .85 * s, -2.6), (-9.3, .9 * s, -4.1)]
        tube(m, pts, [1.05, .9, .72, .5, .22], M, 8)
    # wedge in the top of the eye, end grain showing, and a dark steel pin across it
    box(m, np.array([.6, 0, 1.45]), (2.2, .35, .5), W, None, "grain")
    cyl(m, (.6, -1.0, 1.5), (.6, 1.0, 1.5), .18, M, 6)


_up = common.update_manifest


def main_tools():
    reset(); import bmesh
    for n, (fn, piv, colr, bev, seg, kind, note) in props.REG.items():
        if A and not any(a.lower() in n.lower() for a in A): continue
        m = MB(); fn(m); ob = m.build(n, weighted=False)
        glass = {i for i, s in enumerate(m.slots) if s == "M_Glass_Mirror"}
        bm = bmesh.new(); bm.from_mesh(ob.data); bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=.00003)
        closed = [f for f in bm.faces if f.material_index not in glass]
        soil = {i for i, s in enumerate(m.slots) if s == "M_Soil"}
        bmesh.ops.recalc_face_normals(bm, faces=[f for f in closed if f.material_index not in soil])
        for f in bm.faces:
            if f.material_index in glass and f.normal.x < 0 or f.material_index in soil and f.normal.z < 0: f.normal_flip()
        bm.to_mesh(ob.data); bm.free(); finish(ob, bev, seg)
        if m.late: lt = m.late.build(n + "_text", weighted=False); outward(lt); join(ob, lt)
        export(ob, kind, piv, colr, note, nanite=False)


if __name__ == "__main__":
    main_tools()
