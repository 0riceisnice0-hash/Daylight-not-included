"""Mirror, crop bed and cave kit. Painted parts use the 4x4 palette in T_MetalPainted.
usage: blender -b -P props.py [-- NameFilter ...]"""
import os, sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
A = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
ORANGE, YELLOW, TEAL, CREAM, RED, NAVY, GREEN, CHAR, LENS, PINK, SKY, RUBBER, CARD, PURPLE, LIME, GREY = range(16)
P, M, W = "M_MetalPainted", "M_Metal", "M_Wood"
REG = {}


def asset(name, pivot="base centre", collision="simple", bevel=.6, seg=1, kind="prop", note=""):
    def deco(fn): REG[name] = (fn, pivot, collision, bevel, seg, kind, note); return fn
    return deco


def pb(m, c, s, col, R=None, taper=1.): box(m, np.array(c, float), s, P, R, ("cell", col), taper)
def wb(m, c, s, R=None, taper=1.): box(m, np.array(c, float), s, W, R, "grain", taper)
def mbx(m, c, s, R=None): box(m, np.array(c, float), s, M, R)
def pt(m, pts, r, col, n=8, **k): tube(m, pts, r, P, n, ("cell", col), **k)
def mt(m, pts, r, n=8, **k): tube(m, pts, r, M, n, **k)


def bolt(m, c, axis, r=1.5, h=1.2, col=None):
    c = np.array(c, float); a = np.array(axis, float); b = c + a * h
    (cyl(m, c - a * .3, b, r, M, 6) if col is None else pt(m, [c - a * .3, b], r, col, 6))


def arc(c, u, v, r, a0, a1, n):
    t = np.radians(np.linspace(a0, a1, n)); return np.array(c) + r * (np.cos(t)[:, None] * np.array(u, float) + np.sin(t)[:, None] * np.array(v, float))


def knob(m, c, axis, r, col, lobes=5, d=4.5):
    """Chunky star knob on a metal boss."""
    u, v, a = frame(axis); c = np.array(c, float); n = lobes * 4; V = []
    for h, k in ((0, .86), (d * .25, 1.), (d * .8, 1.), (d, .82)):
        for j in range(n):
            q = 2 * np.pi * j / n; R = r * k * (1 + .13 * math.cos(lobes * q)); V.append(c + a * h + R * (u * math.cos(q) + v * math.sin(q)))
    F = [[i * n + j, (i + 1) * n + j, (i + 1) * n + (j + 1) % n, i * n + (j + 1) % n] for i in range(3) for j in range(n)] + [list(range(n)), list(range(3 * n, 4 * n))]
    m.add(V, F, P, [cell(col, len(f)) for f in F], True); cyl(m, c + a * d * .9, c + a * (d + 1), r * .4, M, 10)


def text(m, s, c, h, R, mat_, col, depth=.5):
    """Extruded lettering. Local X of R runs along the line, local Y up the letters, local Z out of the sign (authored frame)."""
    cu = bpy.data.curves.new("t", "FONT"); cu.body = s; cu.align_x = "CENTER"; cu.align_y = "CENTER"; cu.size = 1; cu.resolution_u = 1
    o = bpy.data.objects.new("t", cu); bpy.context.scene.collection.objects.link(o); bpy.context.view_layer.update(); me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    V = np.array([v.co for v in me.vertices]) * h * 1.4; F = [list(p.vertices) for p in me.polygons]; n = len(V)
    from collections import Counter
    E = Counter(); [E.update([(f[i], f[(i + 1) % len(f)])]) for f in F for i in range(len(f))]
    V = np.concatenate([V, V + [0, 0, depth]]); Fs = [f[::-1] for f in F] + [[i + n for i in f] for f in F] + [[a, b, b + n, a + n] for a, b in E if (b, a) not in E]
    if m.late is None: m.late = MB()
    m.late.add(V @ np.array(R).T + c, Fs, mat_, [cell(col, len(f)) for f in Fs]); bpy.data.objects.remove(o)


# text frames: columns = text right, text up, outward normal (authored coordinates, viewer outside)
def tf(right, up=(0, 0, 1)):
    r, u = np.array(right, float), np.array(up, float); return np.column_stack([r, u, -np.cross(r, u)])


# ---------------- mirror ----------------
@asset("SM_Mirror_Base", "floor centre, mirror pivot is 150 above")
def f(m):
    lathe(m, [(38, 0), (42, 2), (42, 6), (39, 8), (20, 9.5), (15, 13)], P, 24, uv=("cell", TEAL))
    for a in (30, 150, 270):
        R = rot(a); d = R[:, 0]
        pb(m, d * 46 + [0, 0, 5], (26, 13, 6), TEAL, R); pt(m, [d * 54 + [0, 0, 0], d * 54 + [0, 0, 3]], 7.5, RUBBER, 12); knob(m, d * 54 + [0, 0, 8], (0, 0, 1), 4.6, YELLOW, d=3)
        V = np.array([[9, -1.6, 9], [34, -1.6, 9], [9, -1.6, 40], [9, 1.6, 9], [34, 1.6, 9], [9, 1.6, 40]]) @ R.T
        m.add(V, [[0, 1, 2], [5, 4, 3], [0, 3, 4, 1], [1, 4, 5, 2], [2, 5, 3, 0]], P, [cell(TEAL, 3)] * 2 + [cell(TEAL, 4)] * 3)
    lathe(m, [(11, 9), (11, 54), (9.5, 56), (9.5, 57)], P, 16, uv=("cell", TEAL)); lathe(m, [(8, 50), (8, 76)], M, 16)
    lathe(m, [(12.5, 50), (13, 51), (13, 58), (12.5, 59)], P, 16, uv=("cell", ORANGE)); cyl(m, (-12, 0, 54.5), (-18, 0, 54.5), 2, M, 8); knob(m, (-18, 0, 54.5), (-1, 0, 0), 6.5, YELLOW)
    lathe(m, [(9, 72), (19, 75), (19.5, 76), (19.5, 80), (18.5, 81)], M, 24)
    for a in range(0, 360, 30):
        R = rot(a); pb(m, R[:, 0] * 19.4 + [0, 0, 78], (1, 1.3 if a % 90 else 2.6, 3.4), CHAR if a % 90 else ORANGE, R)


@asset("SM_Mirror_Yoke", "mirror pivot (0,0,0); yaws about Z")
def f(m):
    lathe(m, [(17.5, -68.6), (18.5, -67.5), (18.5, -63), (14, -60.5)], P, 24, uv=("cell", ORANGE))
    pb(m, (0, 0, -56.5), (15, 134, 8), ORANGE)
    for s in (-1, 1):
        y = 63.2 * s
        pb(m, (0, y, -30), (15, 7.5, 60), ORANGE, taper=.92); lathe(m, [(9, -3.75), (10.5, -3), (10.5, 3), (9, 3.75)], P, 18, (0, y, 0), rot(0, 0, 90), ("cell", ORANGE))
        V = np.array([[-2, 59.6, -52.6], [-2, 59.6, -40], [-2, 47, -52.6], [2, 59.6, -52.6], [2, 59.6, -40], [2, 47, -52.6]]) * [1, s, 1]
        m.add(V, [[0, 1, 2], [5, 4, 3], [0, 3, 4, 1], [1, 4, 5, 2], [2, 5, 3, 0]], P, [cell(ORANGE, 3)] * 2 + [cell(ORANGE, 4)] * 3)
        cyl(m, (0, 66 * s, 0), (0, 71 * s, 0), 6.5, M, 14); knob(m, (0, 71 * s, 0), (0, s, 0), 10, YELLOW, 6, 6)
        for z in (-50, -22): bolt(m, (0, 66.6 * s, z), (0, s, 0), 2.2, 1.4)
    for x in (-30, 30): bolt(m, (7.4, x, -56.5), (1, 0, 0), 2.2, 1.4); bolt(m, (-7.4, x, -56.5), (-1, 0, 0), 2.2, 1.4)
    pt(m, arc((0, 63.2, 0), (0, 0, -1), (-1, 0, 0), 15, 20, 110, 7) + [0, 5, 0], 1.0, CHAR, 6)


@asset("SM_Mirror_Panel", "mirror pivot (0,0,0); pitches about Y, glass surface is the plane x=0 facing +X", note="Glass quad lies exactly on x=0")
def f(m):
    m.add([[0, -51, -41], [0, 51, -41], [0, 51, 41], [0, -51, 41]], [[0, 3, 2, 1]], "M_Glass_Mirror", [[(0, 0), (0, 1), (1, 1), (1, 0)]])
    pb(m, (-2.6, 0, 0), (4, 104, 84), CREAM)
    for s in (-1, 1):
        pb(m, (-1.6, 0, 42.6 * s), (7, 110, 4.8), YELLOW); pb(m, (-1.6, 52.6 * s, 0), (7, 4.8, 80.4), YELLOW)
        pb(m, (-5.6, 24 * s, 0), (4, 6, 80), TEAL); cyl(m, (-1, 54 * s, 0), (-1, 59.2 * s, 0), 5, M, 12)
        for t in (-1, 1):
            mbx(m, (-1.6, 49.4 * s, 39.4 * t), (8, 12.4, 12.4)); bolt(m, (2.3, 49.4 * s, 39.4 * t), (1, 0, 0), 2, 1); bolt(m, (-5.5, 49.4 * s, 39.4 * t), (-1, 0, 0), 2, 1)
        pt(m, [(-6, 24 * s, 14), (-13, 24 * s, 12), (-15, 24 * s, 7), (-15, 24 * s, -7), (-13, 24 * s, -12), (-6, 24 * s, -14)], 2.5, RUBBER, 8)
    pb(m, (-5.2, 0, 0), (3, 44, 7), TEAL); pb(m, (-5.1, 0, 26), (1.2, 26, 14), ORANGE); text(m, "SUN\nTHIS WAY UP", (-5.7, 0, 26), 3.2, tf((0, 1, 0)), P, CREAM, .3)


# ---------------- bed ----------------
@asset("SM_CropBed", "floor centre, soil top z=45, plants at x=0")
def f(m):
    for k, z in enumerate((14.5, 36.6)):
        for s in (-1, 1):
            for y0 in (-1, 1): wb(m, (52 * s, 88.7 * y0, z), (5, 176.4, 21.4))
            wb(m, (0, 176.6 * s, z), (98.6, 5, 21.4))
    for s in (-1, 1): wb(m, (50.2 * s, 0, 49), (9.6, 352, 3.4)); wb(m, (0, 175.2 * s, 49), (90.6, 9.6, 3.4))
    for sx in (-1, 1):
        for sy in (-1, 1):
            c = np.array([sx, sy, 1.])
            mbx(m, c * [46, 179.3, 26], (18, 1.4, 44)); mbx(m, c * [54.3, 171, 26], (1.4, 18, 44)); pb(m, c * [49.6, 174.8, 51.2], (10.8, 10.4, 2.4), ORANGE)
            mbx(m, c * [49, 174, 2], (12, 12, 4)); pb(m, c * [49, 174, .5], (16, 16, 1), CHAR)
            for z in (10, 26, 42): bolt(m, c * [44, 179.9, z], (0, sy, 0), 2); bolt(m, c * [54.9, 169, z], (sx, 0, 0), 2)
    for s in (-1, 1):
        for y in (-88.5, 0, 88.5):
            pb(m, (54.4 * s, y, 25.5), (1.2, 11, 43.5), TEAL)
            for z in (8.5, 20.5, 30.5, 42.5): bolt(m, (54.9 * s, y, z), (s, 0, 0), 1.9)
            mbx(m, (47 * s, y, 23), (5, 8, 44))
    pb(m, (-55.0, -44, 36.5), (.9, 34, 13), CREAM); text(m, "BED 01", (-55.4, -44, 36.5), 6.4, tf((0, 1, 0)), P, NAVY, .25)
    for y in (-58.5, -29.5): bolt(m, (-55.4, y, 36.5), (-1, 0, 0), 1, .5)
    nx, ny = 11, 45; xs, ys = np.linspace(-49.5, 49.5, nx), np.linspace(-174, 174, ny); V = []; r = np.random.default_rng(2)
    for y in ys:
        for x in xs:
            k = min(1, (49.5 - abs(x)) / 12); d = min(abs(y - (i - 2.5) * 55) for i in range(6)); near = math.exp(-(x * x + d * d) / 160)
            V.append([x, y, 43 + 2 * math.exp(-(x / 22) ** 2) + (1 - near) * (r.normal(0, .55) + .5 * math.sin(y / 7)) * k - 1.5 * (1 - k)])
    F = [[j * nx + i, (j + 1) * nx + i, (j + 1) * nx + i + 1, j * nx + i + 1] for j in range(ny - 1) for i in range(nx - 1)]
    m.add(V, F, "M_Soil", [[(V[i][0] / 80, V[i][1] / 80) for i in f] for f in F], True)
    pt(m, [(27 + 1.3 * math.sin(y / 17), y, 46) for y in np.linspace(-168, 168, 34)] , 1.5, RUBBER, 6)
    for i in range(6): pt(m, [(27 + 1.3 * math.sin((i - 2.5) * 55 / 17), (i - 2.5) * 55, 45), (27, (i - 2.5) * 55, 49.5)], 2.2, SKY, 8)
    pt(m, [(27, 168, 46), (27, 173, 48), (27, 178, 53), (27, 184, 52), (27, 185.5, 44), (27, 185.5, 30)], 1.5, RUBBER, 6)


# ---------------- props ----------------
@asset("SM_Prop_Crate")
def f(m):
    for s in (-1, 1):
        for k in range(3):
            wb(m, (0, 32 * s, 13 + k * 18), (66, 3, 16.6)); wb(m, (32 * s, 0, 13 + k * 18), (3, 60.6, 16.6)); wb(m, (0, 21.8 * (k - 1), 60.5), (68, 21, 3)); wb(m, (0, 21.8 * (k - 1), 3), (68, 21, 3))
        for t in (-1, 1): wb(m, (33 * s, 33 * t, 31), (8, 8, 58)); pb(m, (33.4 * s, 33.4 * t, 57.6), (9.4, 9.4, 9.4), ORANGE); pb(m, (33.4 * s, 33.4 * t, 4.8), (9.4, 9.4, 9.4), ORANGE)
        wb(m, (0, 34.6 * s, 31), (4, 78, 6) if False else (74, 2.4, 7), rot(0, 38 * s))
    text(m, "FRAGILE\nCONTAINS HOPE", (-34, 0, 31), 5, tf((0, 1, 0)), P, NAVY, .4)


@asset("SM_Prop_HarvestCrate", note="Open slatted crate")
def f(m):
    for s in (-1, 1):
        for k in range(3): wb(m, (0, 19 * s, 5 + k * 10), (60, 1.8, 8)); wb(m, (29 * s, 0, 5 + k * 10), (1.8, 36, 8))
        for t in (-1, 1): wb(m, (26.5 * s, 16.4 * t, 15), (3.6, 3.6, 29))
        pb(m, (30.2 * s, 0, 25), (1, 14, 5), GREEN)
    for k in range(4): wb(m, (0, -13.5 + 9 * k, 1.6), (56, 7.8, 1.6))


@asset("SM_Prop_WorkLamp", "base centre, lamp heads face +X", note="Lens centres at (9, +-17, 139); add a light there")
def f(m):
    for a in (0, 120, 240):
        d = rot(a + 60)[:, 0]; pt(m, [d * 6 + [0, 0, 62], d * 40 + [0, 0, 2]], 1.9, YELLOW, 8); pt(m, [d * 39 + [0, 0, 3.6], d * 42 + [0, 0, 0]], 2.6, RUBBER, 8); mt(m, [d * 3 + [0, 0, 30], d * 24 + [0, 0, 31]], 1., 6)
    pt(m, [(0, 0, 26), (0, 0, 92)], 3, YELLOW, 10); mt(m, [(0, 0, 90), (0, 0, 128)], 2.1, 10); lathe(m, [(5, 58), (5.5, 59), (5.5, 66), (5, 67)], P, 12, uv=("cell", CHAR)); knob(m, (-4, 0, 88), (-1, 0, 0), 4, ORANGE); lathe(m, [(4.2, 85), (4.2, 92)], P, 12, uv=("cell", CHAR))
    pb(m, (0, 0, 129), (5, 60, 4), CHAR)
    for s in (-1, 1):
        R = rot(0, 8); c = np.array([2, 17 * s, 141.])
        pb(m, c, (9, 28, 20), YELLOW, R); pb(m, c + R @ [4.6, 0, 0], (2, 30, 22), CHAR, R); pb(m, c + R @ [5.6, 0, 0], (1.2, 25, 17), LENS, R)
        for k in range(5): pb(m, c + R @ [-6, -10 + 5 * k, 0], (4, 1.6, 16), YELLOW, R)
        for k in (-8, 0, 8): mt(m, [c + R @ [7, k, -10], c + R @ [8.5, k, 0], c + R @ [7, k, 10]], .5, 5)
    pt(m, [(0, 2, 128), (-5, 5, 110), (-4, 3, 80), (-8, 4, 40), (-16, 8, 4), (-30, 14, 1.3), (-44, 4, 1.3)], 1.1, RUBBER, 6)


@asset("SM_Prop_HangingLamp", "top of hook, hangs to -Z", "none", note="Bulb centre at (0,0,-46)")
def f(m):
    mt(m, arc((0, 0, -3), (1, 0, 0), (0, 0, 1), 3, -90, 180, 9), .7, 6); pt(m, [(0, 0, -5), (.6, 0, -16), (0, 0, -30)], 1., RUBBER, 6)
    lathe(m, [(15, -42), (15.6, -41), (14, -38), (6, -33.5), (4, -32.5), (4, -28), (2, -27)], P, 18, uv=("cell", TEAL)); lathe(m, [(14.4, -41.6), (13, -38.6), (5, -34.6)], P, 18, uv=("cell", CREAM))
    lathe(m, [(0.02, -52), (3.4, -51), (5.4, -47.6), (5.2, -44), (3, -40), (2.6, -36)], P, 12, uv=("cell", LENS))
    for a in range(0, 180, 45): d = rot(a)[:, 0]; mt(m, [d * 11 + [0, 0, -41], d * 10 + [0, 0, -50], d * 4 + [0, 0, -56], -d * 4 + [0, 0, -56], -d * 10 + [0, 0, -50], -d * 11 + [0, 0, -41]], .55, 5)
    mt(m, arc((0, 0, -48), (1, 0, 0), (0, 1, 0), 10.6, 0, 360, 17), .55, 5, caps=False)


@asset("SM_Prop_AcroProp", "floor centre, 270 tall; scale Z to meet the ceiling")
def f(m):
    pb(m, (0, 0, .8), (17, 17, 1.6), RED); pt(m, [(0, 0, 1), (0, 0, 165)], 3.6, RED, 12); mt(m, [(0, 0, 150), (0, 0, 268)], 2.7, 10); mbx(m, (0, 0, 269), (17, 17, 2))
    lathe(m, [(5.4, 148), (6, 149), (6, 160), (5.4, 161)], M, 12); mt(m, [(0, -16, 154), (0, 16, 154)], 1.3, 8); cyl(m, (-6, 0, 170), (6, 0, 170), 1.1, M, 8)
    for z in (182, 196, 210, 224, 238, 252): pt(m, [(-3, 0, z), (3, 0, z)], .9, CHAR, 6)
    for a in (45, 135, 225, 315): bolt(m, rot(a)[:, 0] * 9 + [0, 0, 1.5], (0, 0, 1), 1.5, 1)


@asset("SM_Prop_Frame", "floor centre, spans Y, 250 tall", note="Steel H-posts, timber lintel")
def f(m):
    for s in (-1, 1):
        y = 84 * s
        pb(m, (0, y, 1.2), (30, 26, 2.4), CHAR); pb(m, (0, y, 112), (16, 1.8, 220), ORANGE)
        for t in (-1, 1): pb(m, (8.5 * t, y, 112), (1.8, 15, 220), ORANGE)
        pb(m, (0, y, 222.5), (28, 28, 2.4), CHAR); pb(m, (0, y, 14), (19.4, 15.6, 11), YELLOW); pb(m, (0, y, 30), (19.2, 15.4, 5), CHAR)
        for a in (-1, 1):
            for b in (-1, 1): bolt(m, (12 * a, y + 10 * b, 2.2), (0, 0, 1), 1.9, 1.6)
        mt(m, [(0, y - 6 * s, 170), (0, y - 46 * s, 222)], 3, 8)
    wb(m, (0, 0, 236), (24, 232, 24.5))
    for s in (-1, 1): pb(m, (0, 107 * s, 236), (25, 5, 25.6), TEAL)


@asset("SM_Prop_PipeRun", "floor, middle of the run along Y, 300 long", note="Two pipes on free-standing legs with a valve")
def f(m):
    for y in (-120, 0, 120):
        pb(m, (0, y, 1), (16, 14, 2), CHAR); pb(m, (0, y, 42), (5, 5, 82), YELLOW); pb(m, (9, y, 70), (22, 5, 4), YELLOW); pb(m, (9, y, 48), (22, 5, 4), YELLOW)
        for z in (70, 48): mt(m, arc((12, y, z + 8), (1, 0, 0), (0, 0, 1), 7.6, 0, 180, 8), 1, 5)
    pt(m, [(12, -150, 78), (12, 150, 78)], 6, SKY, 14); pt(m, [(12, -150, 0), (12, -150, 34)] + list(arc((12, -130, 34), (0, -1, 0), (0, 0, 1), 20, 0, 90, 7))[1:] + [(12, 150, 54)], 4.5, ORANGE, 12)
    for y in (-148, -64, 64, 148): cyl(m, (12, y - 2, 78), (12, y + 2, 78), 8.6, M, 12)
    for y in (-60, 60): cyl(m, (12, y - 1.6, 54), (12, y + 1.6, 54), 6.6, M, 12)
    cyl(m, (12, 30, 78), (12, 30, 92), 2.2, M, 8); pb(m, (12, 30, 78), (14, 16, 14), CHAR); ring = arc((12, 30, 93), (1, 0, 0), (0, 1, 0), 11, 0, 360, 17); pt(m, ring, 1.6, RED, 6, caps=False)
    for a in (0, 60, 120): d = rot(a)[:, 0] * 11; pt(m, [np.array([12, 30, 93]) - d, np.array([12, 30, 93]) + d], 1.1, RED, 6)
    lathe(m, [(6.5, -1), (7, 0), (7, 3), (6, 4)], P, 14, (19, 92, 78), rot(0, 90), ("cell", CREAM)); pb(m, (23.2, 92, 79.5), (.5, 1, 5), RED, rot(0, 0, 35))


@asset("SM_Prop_Barrel")
def f(m):
    lathe(m, [(26, 0), (28, 2), (28.6, 14), (30, 16), (30, 19), (28.8, 21), (29, 42), (30.4, 44), (30.4, 47), (29, 49), (28.6, 70), (30, 72), (30, 75), (28.6, 77), (28, 87), (29, 88), (29, 91), (27.4, 91), (27, 88.5), (.02, 88)], P, 28, uv=("cell", SKY))
    cyl(m, (12, 8, 87), (12, 8, 91.5), 4.6, M, 10); cyl(m, (-14, -8, 87), (-14, -8, 90.5), 3, M, 10); cyl(m, (-27, 0, 10), (-35, 0, 10), 2.2, M, 10); mt(m, [(-34, 0, 11), (-34, 0, 4)], 2, 8); pt(m, [(-32, -5, 14), (-32, 5, 14)], 1.4, RED, 6)
    pb(m, (-28.7, 0, 59), (1.2, 26, 15), CREAM, None); text(m, "WATER", (-29.2, 0, 59), 6, tf((0, 1, 0)), P, NAVY, .35)


@asset("SM_Prop_Toolbox")
def f(m):
    pb(m, (0, 0, 9), (48, 24, 18), RED); pb(m, (0, 0, 20.5), (49.4, 25.4, 5.4), RED, taper=.9); pb(m, (0, 0, 17.6), (49, 25, 1.4), CHAR)
    for s in (-1, 1): pb(m, (13 * s, -12.8, 17.5), (5, 1.6, 8), YELLOW); mbx(m, (15 * s, 0, 25), (3, 3.6, 4.5))
    pt(m, [(-15, 0, 27.5), (15, 0, 27.5)], 1.8, RUBBER, 8)


@asset("SM_Prop_Shovel", "blade tip, stands along +Z", "none")
def f(m):
    prof = [(0, 0), (6, 5), (9.5, 13), (10.4, 26), (9.6, 31), (3, 32)]; V = []
    for x0 in (0, -1.1):
        for y, z in prof: V += [[x0 - .020 * y * y, -y, z], [x0 - .020 * y * y, y, z]]
    k = len(prof); F = []
    for i in range(k - 1): a, b, c, d = 2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2; F += [[a, b, c, d], [a + 2 * k, d + 2 * k, c + 2 * k, b + 2 * k]]
    for i in range(k - 1): F += [[2 * i, 2 * i + 2, 2 * i + 2 + 2 * k, 2 * i + 2 * k], [2 * i + 1, 2 * i + 1 + 2 * k, 2 * i + 3 + 2 * k, 2 * i + 3]]
    F += [[2 * k - 2, 2 * k - 1, 4 * k - 1, 4 * k - 2]]
    m.add(V, F, M, None); mt(m, [(-.6, 0, 22), (-1.4, 0, 34), (-1.4, 0, 46)], [1.6, 2.5, 2.5], 10)
    cyl(m, (-1.4, 0, 40), (-1.4, 0, 112), 2.0, W, 10); pt(m, [(-1.4, 0, 109), (-1.4, 0, 114), (-1.4, -7, 119), (-1.4, -7, 126), (-1.4, 7, 126), (-1.4, 7, 119), (-1.4, 0, 114)], 1.7, ORANGE, 8)


@asset("SM_Prop_Rake", "head, stands along +Z", "none")
def f(m):
    cyl(m, (0, 0, 6), (0, 0, 140), 1.9, W, 10); pb(m, (0, 0, 8), (3.4, 40, 3.4), TEAL); mt(m, [(0, 0, 6), (0, 0, 20)], 2.6, 10)
    for k in range(9): pb(m, (4, -18 + 4.5 * k, 7), (7, 1.4, 1.6), TEAL)
    pt(m, [(0, 0, 122), (0, 0, 141)], 2.4, RUBBER, 10)


@asset("SM_Prop_Trowel", "centre, lies flat", "none")
def f(m):
    pb(m, (8, 0, 1.6), (17, 8, 1.1), GREY, rot(0, 4), .85); mt(m, [(0, 0, 1.8), (-4, 0, 4), (-8, 0, 3)], .9, 8); pt(m, [(-7, 0, 3), (-10, 0, 3), (-16, 0, 2.6), (-19, 0, 2.6)], [1.5, 2.1, 1.8, 1.3], ORANGE, 10)


@asset("SM_Prop_WateringCan", "base centre, spout along +X")
def f(m):
    lathe(m, [(12, 0), (13, 1), (13, 3), (12.4, 4), (11.4, 22), (12.2, 23.5), (11.4, 25), (9.4, 24)], P, 20, uv=("cell", TEAL))
    pt(m, [(10, 0, 5), (18, 0, 10), (27, 0, 22), (31, 0, 27)], [3.2, 2.6, 2, 2], TEAL, 10); d = np.array([.62, 0, .78]); c = np.array([31, 0, 27.]); pt(m, [c - d, c + d * 4, c + d * 5], [2.2, 5.4, 5.4], YELLOW, 14)
    pt(m, arc((-11, 0, 15), (0, 0, 1), (-1, 0, 0), 10, -25, 170, 10), 1.5, TEAL, 8); pt(m, arc((0, 0, 24), (1, 0, 0), (0, 0, 1), 10, 5, 175, 10), 1.5, YELLOW, 8)


@asset("SM_Prop_Bucket")
def f(m):
    lathe(m, [(11, 0), (11.6, 1), (15, 26), (16.2, 27), (16.2, 29), (14.6, 29), (11, 4), (.02, 4)], M, 20); mt(m, arc((0, 0, 27), (0, 1, 0), (.35, 0, -.94), 16.8, 0, 180, 12), .7, 6)
    for s in (-1, 1): pb(m, (0, 16.2 * s, 26), (5, 1.6, 5), CHAR)
    pt(m, [(.6, -2.5, -13), (.6, 2.5, -13)], .1, RUBBER, 4) if False else None


@asset("SM_Prop_Pallet")
def f(m):
    for y in (-35, 0, 35):
        wb(m, (0, y, 1), (120, 10, 2)); wb(m, (0, y, 11), (120, 10, 2)) if False else None
        for x in (-53, 0, 53): wb(m, (x, y, 6), (13, 10, 8))
    for k in range(7): wb(m, (-53 + k * 17.67, 0, 11.2), (13, 80, 2.2))


@asset("SM_Prop_ElecBox", "back centre, faces +X, wall or post mounted")
def f(m):
    pb(m, (8, 0, 0), (16, 44, 60), GREY); pb(m, (16.8, 0, 0), (2, 40, 56), CREAM); pb(m, (18, 8, 14), (1.4, 14, 14), YELLOW); V = np.array([[19, 8, 19], [19, 3.4, 10], [19, 12.6, 10]]); pb(m, (18.8, 9.2, 15.4), (.6, 2, 5.6), CHAR, rot(0, 0, 22)); pb(m, (18.8, 6.9, 12.4), (.6, 2, 5.6), CHAR, rot(0, 0, 22))
    pb(m, (18.4, -9, 2), (2, 12, 20), CHAR); pt(m, [(18, -9, 2), (23, -9, 6)], 1.8, RED, 8); pt(m, [(22.4, -9, 5.6), (25, -9, 8)], 2.6, RED, 10)
    for k, c in enumerate((GREEN, ORANGE, RED)): pt(m, [(17.5, 2 + 6 * k, -16), (19.6, 2 + 6 * k, -16)], 1.9, c, 10)
    for y in (-14, 0, 14): mt(m, [(8, y, 28), (8, y, 36)], 3, 10)
    for z in (-20, 20): mbx(m, (17, -20.6, z), (4, 3, 7))
    for s in (-1, 1): mbx(m, (2, 0, 33 * s), (3, 20, 8)); 


@asset("SM_Prop_PowerPost", "floor centre, faces +X", note="Timber post for ElecBox (back of the box at (6,0,125))")
def f(m):
    wb(m, (0, 0, 85), (11, 11, 170)); pb(m, (0, 0, 6), (14, 14, 12), ORANGE); pb(m, (0, 0, 1), (30, 30, 2), CHAR); pb(m, (0, 0, 171), (13, 13, 4), ORANGE)


@asset("SM_Prop_SoilBag", "base centre, lies flat")
def f(m):
    nx, ny = 13, 9; V = []
    for s in (1, -1):
        for i in range(nx):
            for j in range(ny):
                u, v = i / (nx - 1) * 2 - 1, j / (ny - 1) * 2 - 1; e = max(0, (1 - abs(u) ** 3.2)) ** .5 * max(0, (1 - abs(v) ** 3.2)) ** .5
                V.append([u * 34 * (1 - .07 * (1 - e)), v * 20 * (1 - .05 * abs(u) ** 2), 8 + s * e * (8.6 if s > 0 else 7.9) + (math.sin(u * 9 + v * 4) * .6 * e if s > 0 else 0)])
    F, U = [], []
    for o in (0, 1):
        for i in range(nx - 1):
            for j in range(ny - 1):
                q = [o * nx * ny + a * ny + b for a, b in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))]; F.append(q if o == 0 else q[::-1])
                U.append(cell(CREAM if i in (0, nx - 2) else (GREEN if 3 < i < 9 or i in (1, nx - 3) else LIME), 4))
    m.add(V, F, P, U, True); text(m, "SOIL", (0, 0, 16.2), 11, np.column_stack([(0, 1, 0), (1, 0, 0), (0, 0, 1)]), P, CREAM, .9)


@asset("SM_Prop_SoldSign", "floor centre, reads from -X")
def f(m):
    for y in (-38, 38): wb(m, (2, y, 66), (7, 7, 132)); pb(m, (2, y, 132.5), (8.4, 8.4, 3), RED)
    pb(m, (-3, 0, 92), (3, 96, 66), CREAM); pb(m, (-4.4, 0, 117.5), (1.4, 92, 12), NAVY); R = tf((0, 1, 0)); text(m, "CHARMING FARM", (-5, 0, 117.5), 6.2, R, P, CREAM, .4)
    text(m, "quiet - cosy - cheap", (-4.4, 0, 104), 5, R, P, CHAR, .3); text(m, "* daylight not included", (-4.4, 0, 64.5), 3.8, R, P, CHAR, .3)
    q = math.radians(9); r, u = np.array([0, math.cos(q), math.sin(q)]), np.array([0, -math.sin(q), math.cos(q)]); RR = tf(r, u); B = np.column_stack([np.cross(r, u), r, u])
    box(m, np.array([-5.4, 0, 84.]), (1.6, 74, 24), P, B, ("cell", RED)); text(m, "SOLD", (-6.0, 0, 84), 15, RR, P, CREAM, .6)


@asset("SM_Prop_Stool")
def f(m):
    lathe(m, [(16, 40), (17, 41), (17, 44), (16, 45)], W, 18); 
    for a in (45, 135, 225, 315): d = rot(a)[:, 0]; pt(m, [d * 10 + [0, 0, 40], d * 18], 1.7, YELLOW, 8)
    mt(m, arc((0, 0, 16), (1, 0, 0), (0, 1, 0), 14.8, 0, 360, 17), 1, 6, caps=False)


@asset("SM_Prop_Mug", "base centre", "none", .2)
def f(m):
    lathe(m, [(3.6, 0), (4.2, .6), (4.4, 10), (3.8, 10), (3.6, 1.4), (.02, 1.4)], P, 16, uv=("cell", ORANGE)); pt(m, arc((0, 4.2, 5.4), (0, 0, 1), (0, 1, 0), 2.9, 5, 175, 8), .75, ORANGE, 6)


def main():
    reset()
    for n, (fn, piv, colr, bev, seg, kind, note) in REG.items():
        if A and not any(a.lower() in n.lower() for a in A): continue
        m = MB(); fn(m); ob = m.build(n, weighted=False); import bmesh
        bm = bmesh.new(); bm.from_mesh(ob.data); bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=.00005); bmesh.ops.recalc_face_normals(bm, faces=[f for f in bm.faces if not (len(f.verts) == 4 and n == "SM_Mirror_Panel" and all(abs(v.co.x) < 1e-6 for v in f.verts))]); bm.to_mesh(ob.data); bm.free()
        finish(ob, bev, seg)
        if m.late: lt = m.late.build(n + "_text", weighted=False); outward(lt); join(ob, lt)
        export(ob, kind, piv, colr, note)


if __name__ == "__main__":
    main()
