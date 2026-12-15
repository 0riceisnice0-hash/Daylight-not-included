"""Crops for Daylight Not Included: bed pieces, plants in four stages, fruit and belt items for Carrot, Strawberry, Chili,
Pumpkin and Glowcap (Tomato reuses the day-1 meshes), plus the shade marker.
All in Unreal cm, +X forward, soil level z = 0 for plants.  Fruit meshes: origin at the stem tip / base (see FRUIT_NOTES), belt meshes:
origin at the underside centre.  Skin colour is in vertex colour: RGB = ripe colour, A = 1 where the unripe tint applies (M_Crop).
usage: blender -b -P crops.py [-- NameFilter ...]      writes Art/export/crops/
"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(os.path.dirname(HERE), "scripts"))
import common
common.EXPORT = os.path.join(common.ART, "export", "crops")
common.FALLBACK.update({"M_Crop": (.8, .3, .05), "M_Marker_Water": (.05, .45, 1)})
from common import *
from plants import leaflet, leaf
FILTER = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
W, CROP, LEAF, STEM, SOIL = "M_Wood", "M_Crop", "M_Leaf", "M_Stem", "M_Soil"
Z = np.array([0, 0, 1.])


class CB(MB):
    """MB with a vertex colour per face. Set .col before calling a helper that adds faces."""

    def __init__(self):
        super().__init__(); self.fc = []; self.col = (1, 1, 1, 0)

    def add(self, verts, faces, material, uvs=None, smooth=False, colour=None):
        c = colour or self.col
        super().add(verts, faces, material, uvs, smooth); self.fc += [c] * len(faces); return self

    def build(self, name, **k):
        ob = super().build(name, **k)
        ca = ob.data.color_attributes.new("Col", "BYTE_COLOR", "CORNER")
        for p in ob.data.polygons:
            for li in p.loop_indices: ca.data[li].color = self.fc[p.index]
        return ob


def lin(r, g, b, a=1): return (r, g, b, a)


RED, ORANGE_, GREEN_, CREAM_ = lin(.62, .02, .015), lin(.9, .26, .02), lin(.12, .35, .04, 0), lin(.8, .72, .5, 0)


def flat_flower(m, c, nrm, r, petal=(1, .97, .9, 0), centre=(.9, .65, .05, 0)):
    """Five petal flower facing nrm, white with a yellow eye. Both sides drawn."""
    u, w, nn = frame(nrm)
    for k in range(5):
        a = 2 * np.pi * k / 5; d = u * math.cos(a) + w * math.sin(a); s = np.cross(nn, d)
        V = [c, c + d * r * .55 + s * r * .32 + nn * .3, c + d * r * 1.05, c + d * r * .55 - s * r * .32 + nn * .3]; F = [[0, 1, 2, 3]]
        m.add(V, F + [f[::-1] for f in F], CROP, None, False, petal)
    m.col = centre; cyl(m, c - nn * .2, c + nn * 1.2, r * .24, CROP, 7); m.col = (1, 1, 1, 0)


def stem_curve(m, pts, r0, r1, n=6, mat_=STEM):
    tube(m, pts, np.linspace(r0, r1, len(pts)), mat_, n, vscale=12)


def roundleaf(m, base, d, L, curl, rng, lobes=5, lobe=.2, up=.45):
    """Big rounded, lobed leaf (pumpkin). base = petiole end, d = horizontal direction of the blade centre."""
    d = np.array([d[0], d[1], 0.]); d /= np.linalg.norm(d); s = np.cross(Z, d)
    ctr = base + d * L * .85; n_r, n_a = 5, 20; V, UV = [], []
    for i in range(n_r + 1):
        for j in range(n_a):
            a = 2 * np.pi * j / n_a; rr = i / n_r
            edge = 1 + lobe * math.cos(lobes * a) - .14 * abs(math.cos(a / 2)) * 0
            ex, ey = math.cos(a) * L * edge * rr, math.sin(a) * L * .92 * edge * rr
            z = -curl * (rr * L) ** 2 / L * (1 if i else 0) + up * (L * rr) * (1 - rr) * .5 + .8 * math.sin(rr * 7 + a) * .35
            V.append(ctr + d * ex + s * ey + Z * z); UV.append((.5 + .5 * math.cos(a) * rr, .5 + .5 * math.sin(a) * rr))
    F, U = [], []
    for i in range(n_r):
        for j in range(n_a):
            j2 = (j + 1) % n_a; q = [i * n_a + j, (i + 1) * n_a + j, (i + 1) * n_a + j2, i * n_a + j2]; F.append(q); U.append([UV[k] for k in q])
    m.add(V, F, LEAF, U, True); m.add(np.array(V) - Z * .25, [f[::-1] for f in F], LEAF, [u[::-1] for u in U], True)
    stem_curve(m, [base, base + d * L * .4 + Z * 1.2, ctr], .8, .55, 5)


def mushroom(m, c, h, rcap, rng, stem_col=(.82, .86, .78, 0), cap_col=(.1, .85, .65, 1), bend=0., spots=True, n=18):
    """Standing mushroom, base at c. Stem is a slim lathe, the cap a flattened dome with a rim, lighter spots."""
    c = np.array(c, float); b = np.array([bend, 0, 0.])
    sp = [(rcap * .16, 0), (rcap * .2, h * .3), (rcap * .17, h * .75), (rcap * .2, h)]
    pts = [c + b * (z / max(h, 1)) ** 2 + [0, 0, z] for _, z in sp]
    m.col = stem_col; tube(m, pts, [r for r, _ in sp], CROP, 9, caps=True, smooth=True, vscale=30)
    top = c + b + [0, 0, h]
    prof = [(rcap * 1.0, 0), (rcap * .98, h * .1), (rcap * .88, h * .28), (rcap * .62, h * .5), (rcap * .3, h * .66), (.01, h * .72)]
    prof = [(r, z * 0 + zz) for (r, z), zz in zip(prof, [0, .06 * rcap, .22 * rcap, .42 * rcap, .58 * rcap, .64 * rcap])]
    m.col = cap_col; lathe(m, prof, CROP, n, c=top - Z * .8)
    m.col = (cap_col[0] * .55, cap_col[1] * .55, cap_col[2] * .55, 1)   # darker gills
    ring_ = [(rcap * .02, 0), (rcap * .95, 0)]
    lathe(m, [(rcap * .96, -.6), (rcap * .3, -.4), (.01, -.2)], CROP, n, c=top - Z * .8)
    if spots:
        m.col = (min(1, cap_col[0] + .5), min(1, cap_col[1] + .12), min(1, cap_col[2] + .25), 1)
        for k in range(5):
            a = rng.uniform(0, 2 * np.pi); rr = rcap * rng.uniform(.18, .6); zz = top[2] - .8 + (.64 - (.64 * (rr / rcap) ** 2)) * rcap * .9 + .3
            lathe(m, [(0.01, 0), (rcap * .1, .2), (rcap * .07, .5), (.01, .6)], CROP, 8, c=(top[0] + rr * math.cos(a), top[1] + rr * math.sin(a), zz - rcap * .1))
    m.col = (1, 1, 1, 0)


# ------------------------------------------------------------------------------------------------ bed
def bed_soil(m, rng):
    n = 17; xs = np.linspace(-50, 50, n); V = []
    for y in xs:
        for x in xs:
            e = min(1, (50 - max(abs(x), abs(y))) / 12); r = math.hypot(x, y)
            V.append([x, y, 32 + 2.4 * math.exp(-(r / 30) ** 2) + e * (.7 * math.sin(x / 6.5 + 1.3 * math.sin(y / 9)) + rng.normal(0, .32))])
    F = [[j * n + i, (j + 1) * n + i, (j + 1) * n + i + 1, j * n + i + 1] for j in range(n - 1) for i in range(n - 1)]
    m.add(V, F, SOIL, [[(V[i][0] / 80, V[i][1] / 80) for i in f] for f in F], True)
    # skirt: closed below so no light slips through a seam
    for k in range(4):
        R = rot(yaw=90 * k); bot = []; top = []
        edge = [R @ np.array([50, y, 0]) for y in xs]
        topv = [R @ np.array([50, y, 32 + 0]) for y in xs]
        Vs = [*[np.array([e[0], e[1], 0.]) for e in edge], *[np.array([t[0], t[1], 32 + 0.]) for t in topv]]
        Fs = [[i, i + 1, n + i + 1, n + i] for i in range(n - 1)]
        m.add(Vs, Fs, SOIL, [[(Vs[i][0] / 80, Vs[i][2] / 80) for i in f] for f in Fs], False)
    m.add([[-50, -50, 0], [50, -50, 0], [50, 50, 0], [-50, 50, 0]], [[0, 3, 2, 1]], SOIL, [[(0, 0)] * 4], False)


def bed_wall(m, rng):
    """Plank wall on the +X side of the cell, 100 cm along Y, 8 cm thick, 38 cm tall plus a cap rail."""
    box(m, np.array([46, 0, 9.6]), (6.4, 100, 18.6), W, None, "grain")
    box(m, np.array([46, 0, 29.2]), (6.4, 100, 18.6), W, None, "grain")
    box(m, np.array([47.6, 0, 39.6]), (9.4, 100, 3.6), W, None, "grain")
    box(m, np.array([42.4, 0, 19.2]), (1.2, 100, 3.0), W, None, "grain")        # inner batten hides the gap between planks


def bed_post(m, rng):
    box(m, np.array([45, 45, 22]), (10.4, 10.4, 44), W, None, "grain")
    box(m, np.array([45, 45, 45.6]), (12.4, 12.4, 3.2), W, None, "grain")
    box(m, np.array([45, 45, 1.2]), (11.6, 11.6, 2.4), W, None, "grain")


# ------------------------------------------------------------------------------------------------ carrot
def carrot_tuft(m, rng, n, H, spread=1.):
    for i in range(n):
        az = 2.4 * i + rng.uniform(-.2, .2); L = H * rng.uniform(.8, 1.05)
        leaf(m, np.array([0, 0, 1.5]) + [1.2 * math.cos(az), 1.2 * math.sin(az), 0], az, L * spread, 3.0 + H * .08, .95, .32, 4, rng, .38)


def carrot_s0(m, rng): carrot_tuft(m, rng, 3, 10, .7)
def carrot_s1(m, rng): carrot_tuft(m, rng, 6, 18, .85)
def carrot_s2(m, rng): carrot_tuft(m, rng, 9, 25, .95)
def carrot_s3(m, rng): carrot_tuft(m, rng, 13, 31, 1.)


def carrot_body(m, L, R0, col, c=(0, 0, 0), rot_=None):
    prof = [(.01, -L), (R0 * .12, -L + .6), (R0 * .38, -L * .75), (R0 * .75, -L * .4), (R0 * .98, -L * .15), (R0, -L * .04), (R0 * .85, 0)]
    m.col = col; lathe(m, prof, CROP, 14, c=c, R=rot_)
    m.col = (1, 1, 1, 0)


def carrot_fruit(m, rng):
    carrot_body(m, 15, 3.1, lin(.9, .27, .02, 1))
    for k in range(4):
        a = 2 * np.pi * k / 4 + .5; stem_curve(m, [np.array([0, 0, -.3]), np.array([math.cos(a) * 1.5, math.sin(a) * 1.5, 2.2]), np.array([math.cos(a) * 3, math.sin(a) * 3, 5.5])], .75, .5, 5)
    for az in (.4, 2.5, 4.4): leaf(m, np.array([0, 0, 1.]), az, 9, 2.6, .8, .4, 3, rng, .35)


def carrot_belt(m, rng):
    carrot_body(m, 16, 2.6, lin(.9, .27, .02, 1), c=(8, 0, 2.6), rot_=rot(pitch=90))
    m.col = (.2, .5, .08, 0)
    stem_curve(m, [np.array([8, 0, 2.6]), np.array([10.5, .5, 3.2]), np.array([13, 1.2, 4.2])], .9, .6, 5)
    for k in range(3): stem_curve(m, [np.array([10.5, 0, 3]), np.array([13 + k, 1.5 * (k - 1), 4 + k * .5]), np.array([16 + k, 3 * (k - 1), 3.2 + k * .8])], .5, .3, 4)


# ------------------------------------------------------------------------------------------------ strawberry
def berry_leaf(m, base, az, L, size, rise, droop, rng):
    h = np.array([math.cos(az), math.sin(az), 0.])
    pts = [base + L * (h * t + Z * (rise * t - droop * t * t)) for t in np.linspace(0, 1, 5)]
    stem_curve(m, pts, .65, .4, 5); tip = pts[-1]; d = (pts[-1] - pts[-2]); d /= np.linalg.norm(d)
    s = np.cross(d, Z); s /= np.linalg.norm(s); up = np.cross(s, d)
    for a, sc in ((0, 1.05), (.9, .85), (-.9, .85)):
        q = d * math.cos(a) + s * math.sin(a); q = q / np.linalg.norm(q)
        leaflet(m, tip - d * .4, q + Z * .06, up if a == 0 else np.cross(np.cross(q, Z), q) + up * .4, size * sc, rng.uniform(.25, .5), .45, .8)


def berry_plant(m, rng, nl, size, reach, flowers=0, runner=False, berries=0):
    m.col = (.08, .3, .05, 0); stem_curve(m, [np.array([0, 0, -2.]), np.array([0, 0, 2.5])], 1.8, 1.4, 7)
    for i in range(nl):
        az = 2.4 * i + .3; k = .7 + .3 * ((i * 7) % 5) / 4
        berry_leaf(m, np.array([0, 0, 2.]), az, reach * k, size * (.8 + .2 * k), .45 + .5 * k, .35, rng)
    for i in range(flowers):
        az = 2.4 * i + 1.2; r0 = 8 + 3 * i
        a0 = np.array([0, 0, 2.]); b0 = np.array([r0 * math.cos(az), r0 * math.sin(az), 14 + 3 * (i % 3)])
        stem_curve(m, [a0, (a0 + b0) / 2 + Z * 5, b0], .45, .35, 5)
        flat_flower(m, b0, Z, 3.3)
    if runner:
        pts = [np.array([3, 0, 2.]), np.array([12, 6, 3.5]), np.array([20, 12, 2.2]), np.array([26, 15, 1.5])]
        stem_curve(m, pts, .35, .25, 4)


def straw_s0(m, rng): berry_plant(m, rng, 2, 5, 6)
def straw_s1(m, rng): berry_plant(m, rng, 4, 7.5, 11)
def straw_s2(m, rng): berry_plant(m, rng, 7, 9.5, 16, flowers=3)
def straw_s3(m, rng): berry_plant(m, rng, 9, 11, 20, flowers=2, runner=True)


def straw_fruit(m, rng):
    prof = [(.01, -6.8), (1.0, -6.4), (2.2, -5.2), (3.3, -3.6), (3.9, -2.0), (3.8, -.8), (3.2, -.1), (.01, 0)]
    m.col = lin(.72, .03, .05, 1); lathe(m, prof, CROP, 14)
    m.col = lin(.95, .85, .4, 0)
    for k in range(20):
        zz = -1.2 - 4.8 * ((k * .6180339) % 1); rr = np.interp(zz, [p[1] for p in prof[:-1]], [p[0] for p in prof[:-1]]); a = k * 2.399
        p = np.array([rr * math.cos(a), rr * math.sin(a), zz]); lathe(m, [(.01, 0), (.5, .2), (.01, .55)], CROP, 5, c=p * 1.0 - [0, 0, .1], R=rot(pitch=0))
    m.col = lin(.1, .4, .05, 0)
    for k in range(6):
        a = 2 * np.pi * k / 6 + .2; d = np.array([math.cos(a), math.sin(a), 0]); s = np.array([-math.sin(a), math.cos(a), 0])
        Q = [d * 0 + [0, 0, .5], d * 1.5 + s * .9 + [0, 0, .3], d * 4.4 + [0, 0, -.9], d * 1.5 - s * .9 + [0, 0, .3]]
        m.add(Q, [[0, 1, 2, 3], [3, 2, 1, 0]], LEAF, [[(.5, 0), (0, .4), (.5, 1), (1, .4)]] * 2, False)
    stem_curve(m, [np.array([0, 0, 0.]), np.array([0, 0, 1.5]), np.array([0, 0, 2.8])], .5, .4, 5)


def straw_belt(m, rng):
    s = 1.7
    prof = [(.01, -6.8), (1.0, -6.4), (2.2, -5.2), (3.3, -3.6), (3.9, -2.0), (3.8, -.8), (3.2, -.1), (.01, 0)]
    prof = [(r * s, z * s) for r, z in prof]
    R = rot(pitch=90); c = np.array([3.4 * s, 0, 3.9 * s])
    m.col = lin(.72, .03, .05, 1); lathe(m, prof, CROP, 14, c=c, R=R)
    m.col = lin(.1, .4, .05, 0)
    lathe(m, [(.01, -.1), (3.6 * s, .1), (3.2 * s, .6 * s), (.01, 1.0 * s)], CROP, 8, c=c + [0, 0, 0], R=R)


# ------------------------------------------------------------------------------------------------ chili
def chili_stem(m, H, rng, nbranch):
    pts = [np.array([.9 * math.sin(z / 14), .7 * math.cos(z / 18), z]) for z in np.linspace(-2, H, 9)]
    m.col = (.2, .35, .08, 0); stem_curve(m, pts, 1.15, .45, 7)
    return pts


def chili_leaf(m, base, az, L, size, rng):
    h = np.array([math.cos(az), math.sin(az), 0.]); pts = [base + L * (h * t + Z * (.35 * t - .45 * t * t)) for t in np.linspace(0, 1, 4)]
    stem_curve(m, pts, .35, .25, 4); tip = pts[-1]; d = pts[-1] - pts[-2]; d /= np.linalg.norm(d); s = np.cross(d, Z); s /= np.linalg.norm(s)
    leaflet(m, tip - d * 1.0, d + Z * .05, np.cross(s, d), size, rng.uniform(.25, .45), .35, .6)


def chili_plant(m, rng, H, nleaf, lsize, lreach, flowers=0):
    pts = chili_stem(m, H, rng, 0)
    for i in range(nleaf):
        t = .15 + .85 * i / max(1, nleaf - 1); z = H * t; k = 1 - .45 * t
        chili_leaf(m, pts[min(len(pts) - 1, int(t * (len(pts) - 1)))] * 0 + [0, 0, z], 2.4 * i + .5, lreach * k, lsize * (.45 + .55 * k), rng)
    if H > 40:
        for az in (.8, 3.9):    # side branches
            b0 = np.array([0, 0, H * .45]); b1 = b0 + [9 * math.cos(az), 9 * math.sin(az), H * .22]; stem_curve(m, [b0, (b0 + b1) / 2 + Z * 3, b1], .6, .35, 5)
            chili_leaf(m, b1, az + .8, lreach * .7, lsize * .6, rng); chili_leaf(m, b1, az - .8, lreach * .7, lsize * .6, rng)
    for i in range(flowers):
        az = 2.1 * i + 1.0; c = np.array([6 * math.cos(az), 6 * math.sin(az), H * (.55 + .12 * i)])
        stem_curve(m, [np.array([0, 0, c[2] - 2]), c], .3, .25, 4); flat_flower(m, c + [0, 0, .5], Z, 2.2)


def chili_s0(m, rng):
    m.col = (.25, .45, .1, 0); stem_curve(m, [np.array([0, 0, -2.]), np.array([0, 0, 5.5])], .8, .6, 6)
    for a in (.4, .4 + math.pi): leaflet(m, np.array([0, 0, 5.]), np.array([math.cos(a), math.sin(a), .35]), Z, 5.5, .2, .2, .55)


def chili_s1(m, rng): chili_plant(m, rng, 24, 7, 10, 6)
def chili_s2(m, rng): chili_plant(m, rng, 46, 14, 12, 9, flowers=3)
def chili_s3(m, rng): chili_plant(m, rng, 64, 20, 13.5, 11, flowers=2)


def chili_body(m, L, R0, c=(0, 0, 0), rot_=None, curve=3.):
    """Curved pod: hangs -Z from c (calyx at the top)."""
    pts = []; rad = []
    for t in np.linspace(0, 1, 9):
        pts.append(np.array([curve * t * t, 0, -L * t])); rad.append(R0 * (math.sin(math.pi * min(1, .12 + t * .9)) ** .6 * (1 - t) ** .55 + .05) if t < 1 else .05)
    rad[0] = R0 * .75; rad[-1] = .05
    pts = [c + (rot_ @ p if rot_ is not None else p) for p in pts] if rot_ is not None else [np.array(c) + p for p in pts]
    m.col = lin(.72, .02, .01, 1); tube(m, pts, rad, CROP, 9, caps=True, smooth=True, vscale=30)
    return pts


def chili_cap(m, c, r, rot_=None):
    m.col = lin(.1, .4, .05, 0)
    prof = [(r * .5, -.2), (r * 1.05, .5), (r * .9, 1.4), (r * .35, 1.8), (.01, 1.9)]
    lathe(m, prof, CROP, 8, c=c, R=rot_)
    stem_curve(m, [np.array(c) + [0, 0, 1.6], np.array(c) + [.5, 0, 3.0], np.array(c) + [1.8, 0, 4.2]] if rot_ is None else [np.array(c) + rot_ @ np.array(q) for q in ([0, 0, 1.6], [.5, 0, 3.0], [1.8, 0, 4.2])], .5, .4, 5)


def chili_fruit(m, rng):
    chili_body(m, 12.5, 1.9); chili_cap(m, (0, 0, 0), 2.1)


def chili_belt(m, rng):
    R = rot(pitch=90)
    pts = []; rad = []
    for t in np.linspace(0, 1, 9):
        pts.append(np.array([-6.5 + 13 * t, 0, 2.0 + .9 * math.sin(math.pi * t) * 0 + 2.2 * t * t * .2])); rad.append(2.0 * (math.sin(math.pi * min(1, .12 + t * .9)) ** .6 * (1 - t) ** .55 + .05))
    rad[-1] = .06; rad[0] = 1.5
    m.col = lin(.72, .02, .01, 1); tube(m, pts, rad, CROP, 9, caps=True, smooth=True, vscale=30)
    m.col = lin(.1, .4, .05, 0); lathe(m, [(1.5, -.2), (2.3, .5), (1.8, 1.4), (.7, 1.8), (.01, 1.9)], CROP, 8, c=(-6.5 - 1.8 + 1.0, 0, 2.0), R=R)
    stem_curve(m, [np.array([-8.7, 0, 2.0]), np.array([-10.2, .3, 2.4]), np.array([-12., 1.2, 3.2])], .5, .35, 5)


# ------------------------------------------------------------------------------------------------ pumpkin
def pump_vine(m, rng, n_leaf, reach, size, flower=False, tendrils=False, extent=1.):
    m.col = (.2, .32, .08, 0)
    vine = [np.array([0, 0, -2.]), np.array([0, 0, 6.]), np.array([-4, 1, 11]), np.array([-12 * extent, 4, 6])]
    stem_curve(m, vine, 1.5, 1.1, 7)
    for i in range(n_leaf):
        az = 2.4 * i + .6; r = reach * (.55 + .45 * ((i * 5) % 7) / 6); h0 = 14 + 11 * ((i * 3) % 4) / 3
        b0 = np.array([0, 0, 3 + 2 * (i % 3)]); b1 = np.array([r * .5 * math.cos(az), r * .5 * math.sin(az), h0 * .8 + 3]); b2 = np.array([r * math.cos(az), r * math.sin(az), h0])
        stem_curve(m, [b0, b1, b2], 1.0, .7, 5)
        roundleaf(m, b2, (math.cos(az), math.sin(az)), size * (.7 + .3 * ((i * 3) % 5) / 4), .35, rng)
    if flower:
        c = np.array([-6, -9, 16.]); stem_curve(m, [np.array([-1, -2, 4.]), np.array([-3, -6, 11]), c], .7, .6, 5)
        for k in range(5):
            a = 2 * np.pi * k / 5; d = np.array([math.cos(a), math.sin(a), .55]); s = np.cross(d, Z); s /= np.linalg.norm(s)
            V = [c, c + d * 3 + s * 1.8, c + d * 7 + Z * 1.5, c + d * 3 - s * 1.8]
            m.add(V, [[0, 1, 2, 3], [3, 2, 1, 0]], CROP, None, False, (1, .65, .05, 0))
    if tendrils:
        for az in (1.1, 3.6):
            pts = [np.array([2 * math.cos(az), 2 * math.sin(az), 6.]) + np.array([math.cos(az + .4 * t) * t * 3, math.sin(az + .4 * t) * t * 3, 8 + 2 * math.sin(t * 2)]) for t in np.linspace(0, 6, 14)]
            stem_curve(m, pts, .3, .15, 4)


def pump_s0(m, rng):
    m.col = (.25, .5, .1, 0); stem_curve(m, [np.array([0, 0, -2.]), np.array([0, 0, 5.])], .9, .7, 6)
    for a in (.4, .4 + math.pi): leaflet(m, np.array([0, 0, 4.5]), np.array([math.cos(a), math.sin(a), .25]), Z, 6.5, .2, .2, .8)


def pump_s1(m, rng): pump_vine(m, rng, 3, 12, 10, extent=.7)
def pump_s2(m, rng): pump_vine(m, rng, 6, 21, 15, flower=True, extent=1.)
def pump_s3(m, rng): pump_vine(m, rng, 9, 27, 18, tendrils=True, extent=1.2)


def pump_body(m, R, Hh, c=(0, 0, 0), ribs=10, col=lin(.88, .3, .03, 1), top=True):
    n = 40; prof = []
    for t in np.linspace(0, 1, 13):
        z = -Hh * t * 1.0; r = R * math.sin(math.pi * (.06 + .88 * (1 - t))) ** .55 if 0 < t < 1 else .01
        prof.append((max(.01, r), z - 0))
    prof = prof[::-1]       # bottom to top
    V = []; k = len(prof)
    for r, z in prof:
        for j in range(n):
            a = 2 * np.pi * j / n; rr = r * (1 + .075 * math.cos(ribs * a) * min(1, r / max(R, 1) * 1.5))
            V.append([rr * math.cos(a), rr * math.sin(a), z])
    V = np.array(V) + np.array(c)
    F = [[i * n + j, (i + 1) * n + j, (i + 1) * n + (j + 1) % n, i * n + (j + 1) % n] for i in range(k - 1) for j in range(n)]
    F += [list(range(n))[::-1], list(range((k - 1) * n, k * n))]
    m.add(V, F, CROP, None, True, col)


def pump_fruit(m, rng):
    pump_body(m, 17, 26)
    m.col = lin(.35, .3, .1, 0)
    pts = [np.array([0, 0, -1.]), np.array([.3, 0, 2.0]), np.array([1.8, .2, 4.5]), np.array([4.2, .5, 6.2])]
    tube(m, pts, [2.6, 2.0, 1.7, 1.5], CROP, 6, caps=True, smooth=False, vscale=10); m.col = (1, 1, 1, 0)


def pump_belt(m, rng):
    pump_body(m, 10.5, 15, c=(0, 0, 15.2))
    m.col = lin(.35, .3, .1, 0)
    pts = [np.array([0, 0, 14.]), np.array([.2, 0, 16.5]), np.array([1.2, .2, 18.2]), np.array([2.8, .4, 19.4])]
    tube(m, pts, [1.7, 1.3, 1.1, 1.0], CROP, 6, caps=True, smooth=False, vscale=10)


# ------------------------------------------------------------------------------------------------ glowcap
def glow_cluster(m, rng, specs):
    """specs: list of (x, y, height, cap radius, bend). Stage clusters of small mushrooms."""
    for x, y, h, r, b in specs:
        mushroom(m, (x, y, 0), h, r, rng, bend=b, spots=r > 4)


def glow_s0(m, rng): glow_cluster(m, rng, [(0, 0, 3.5, 1.4, .4), (3, 2, 2.6, 1.1, -.2), (-2, 3, 2.2, 1.0, .1), (-3, -2, 3.0, 1.2, 0)])
def glow_s1(m, rng): glow_cluster(m, rng, [(0, 0, 9, 3.6, 1), (6, 3, 6, 2.6, -1), (-5, 5, 7, 2.8, .5), (-6, -4, 5, 2.2, 0), (4, -6, 6.5, 2.5, 1)])
def glow_s2(m, rng): glow_cluster(m, rng, [(0, 0, 15, 5.5, 1.5), (9, 4, 10, 4, -1), (-8, 7, 12, 4.4, 1), (-9, -6, 8, 3.4, 0), (6, -9, 10, 3.8, 1.5), (12, -4, 6, 2.6, 0), (-2, 12, 7, 3, .5)])
def glow_s3(m, rng): glow_cluster(m, rng, [(0, 0, 21, 7, 2), (11, 6, 14, 5, -1.5), (-10, 9, 17, 5.6, 1), (-13, -7, 11, 4.2, 0), (8, -12, 14, 5, 2), (16, -4, 8, 3.2, 0), (-3, 15, 10, 3.8, 1), (-15, 2, 8, 3, 0), (3, -4, 7, 2.6, 0)])


def glow_fruit(m, rng):
    mushroom(m, (0, 0, 0), 15, 10, rng, bend=2.5, cap_col=(.14, .95, .72, 1), n=22)


def glow_belt(m, rng):
    mushroom(m, (0, 0, 0), 13, 8.2, rng, bend=1.5, cap_col=(.14, .95, .72, 1), n=18)


# ------------------------------------------------------------------------------------------------ tomato belt and marker
def tomato_belt(m, rng):
    s = 1.55; n = 24; prof = [(.02, 0), (1.8, .12), (3.6, .9), (4.9, 2.5), (5.35, 4.4), (5.1, 6.2), (4.1, 7.7), (2.6, 8.35), (1.2, 8.2), (.02, 7.7)]
    prof = [(r * s, z * s) for r, z in prof]
    m.col = lin(.72, .025, .012, 1); lathe(m, prof, CROP, n)
    m.col = lin(.1, .4, .05, 0)
    for k in range(6):
        a = 2 * np.pi * k / 6 + .2; d = np.array([math.cos(a), math.sin(a), 0]); sd = np.array([-math.sin(a), math.cos(a), 0]); zt = 7.9 * s
        Q = [d * 0 + [0, 0, zt], d * 1.5 * s + sd * 1. * s + [0, 0, zt + .4], d * 4.4 * s + [0, 0, zt - .3 * s], d * 1.5 * s - sd * 1. * s + [0, 0, zt + .4]]
        m.add(Q, [[0, 1, 2, 3], [3, 2, 1, 0]], LEAF, [[(.5, 0), (0, .4), (.5, 1), (1, .4)]] * 2, False)
    stem_curve(m, [np.array([0, 0, 7.8 * s]), np.array([0, 0, 8.9 * s]), np.array([.6, 0, 9.8 * s])], .6, .45, 5)


def marker_shade(m, rng):
    """Crescent moon facing both ways along X, in the plane of the other markers."""
    n = 22; outer = []; inner = []
    for k in range(n + 1):
        t = math.radians(-120 + 240 * k / n); outer.append((3.8 * math.cos(t), 3.8 * math.sin(t)))
    for k in range(n + 1):
        t = math.radians(120 - 240 * k / n); inner.append((2.2 + 1.9 * math.cos(t), 2.6 * math.sin(t) * 1.0))
    ring = outer + inner; N = len(ring)
    V = [[x, y, z] for x in (-.7, .7) for (y, z) in ring]
    F = [list(range(N))[::-1], list(range(N, 2 * N))] + [[i, (i + 1) % N, (i + 1) % N + N, i + N] for i in range(N)]
    m.add(V, F, "M_Marker_Water", None, False)


# ------------------------------------------------------------------------------------------------ table
ASSETS = []   # (name, fn, kind, pivot, seed)


def reg(name, fn, pivot, kind="prop", note=""):
    ASSETS.append((name, fn, kind, pivot, note))


reg("SM_Bed_Soil", bed_soil, "cell centre, floor of the bed at z=0, soil top about z=34", note="Merges with its neighbours: edges all meet at z=32")
reg("SM_Bed_Wall", bed_wall, "cell centre; the wall of the +X side (yaw 90 degrees per side)")
reg("SM_Bed_Post", bed_post, "cell centre; the post at the +X +Y corner (yaw 90 degrees per corner)")
for name, stages, fruit, belt, pv in (
        ("Carrot", (carrot_s0, carrot_s1, carrot_s2, carrot_s3), carrot_fruit, carrot_belt, "soil level"),
        ("Strawberry", (straw_s0, straw_s1, straw_s2, straw_s3), straw_fruit, straw_belt, "soil level"),
        ("Chili", (chili_s0, chili_s1, chili_s2, chili_s3), chili_fruit, chili_belt, "soil level"),
        ("Pumpkin", (pump_s0, pump_s1, pump_s2, pump_s3), pump_fruit, pump_belt, "soil level"),
        ("Glowcap", (glow_s0, glow_s1, glow_s2, glow_s3), glow_fruit, glow_belt, "soil level")):
    for i, fn in enumerate(stages): reg(f"SM_{name}_S{i}", fn, "soil level at the main stem", "plant")
    reg(f"SM_{name}_Fruit", fruit, "attach point (stem tip or base); see FRUIT_NOTES", "plant")
    reg(f"SM_{name}_Belt", belt, "underside centre, lies on a belt")
reg("SM_Tomato_Belt", tomato_belt, "underside centre, sits on a belt")
reg("SM_Marker_Shade", marker_shade, "centre, faces both ways along X", "prop")


def main():
    for i, (name, fn, kind, pivot, note) in enumerate(ASSETS):
        if FILTER and not any(f in name for f in FILTER):
            continue
        reset()
        m = CB(); rng = np.random.default_rng(100 + i)
        fn(m, rng)
        ob = m.build(name, weighted=False)
        import bmesh
        export(ob, kind, pivot, "none", note)


if __name__ == "__main__":
    main()
