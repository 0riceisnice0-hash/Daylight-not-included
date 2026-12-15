"""The farmer, as separate sculpts on a chain of joints. Run: blender -b --python farmer.py [-- part names to rebuild]

Proportions follow ref/farmer_concept_1.png. Joint positions match the constants at the top of Story/DNIFarmer.cpp:
hips 62, chest +14, neck +30, shoulder (17, +24), elbow -18, wrist -17, hip joint (9, -2), knee -19, ankle -27.
Right-hand parts are sculpted; the left ones are mirrored in the game.
"""
import sys
# Rejected by the user. Astra's farmer (Art/character_astra, brought in by farmer_carved.py) replaced these sculpts; running this would put them back.
if "--rejected-anyway" not in sys.argv:
    sys.exit("farmer.py: these sculpts were rejected. Use farmer_carved.py.")
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from clay import *

SKIN, SHIRT, PATCH, CLOTH, STITCH, BOOT, LACE, HAIR = ("M_Clay_" + n for n in ("Skin", "Shirt", "Patch", "Cloth", "Stitch", "Boot", "Lace", "Hair"))
LEATHER, BRASS, WHITE, IRIS, DARK, WOOL, ENAMEL, TWEED, GLASS, SOLE, LAMP = ("M_Clay_" + n for n in ("Leather", "Brass", "White", "Iris", "Dark", "Wool", "Enamel", "Tweed", "Glass", "Sole", "Lamp"))
MAKERS = {}


def part(f):
    MAKERS[f.__name__] = f
    return f


def ring_fold(g, r, z, h, R_flat=(1, 1)):
    """A rolled cuff: a fat soft band."""
    q = np.sqrt((g.X / R_flat[0]) ** 2 + (g.Y / R_flat[1]) ** 2) - r
    return np.sqrt((q / 1.0) ** 2 + (np.maximum(np.abs(g.Z - z) - h * .5, 0)) ** 2) - 1.5


# ---------------------------------------------------------------- trunk

def trunk(g):
    """Shirted body, chest joint at the origin."""
    b = rbox(g, (0, 0, 9), (25, 35, 33), 11.5)
    b = smin(b, capsule(g, (-.5, -13.5, 22), (-.5, 13.5, 22), 6.6), 7)
    return smin(b, ell(g, (2.5, 0, 4), (12.5, 16.5, 11)), 6)


def bib_region(g, front=True):
    """Where the dungarees cover the trunk: waist all round, bib in front, straps crossing at the back."""
    F = g.X > 0
    waist = g.Z - (3.5 + 2.0 * np.clip(np.abs(g.X) / 12, 0, 1))
    bib = np.maximum(np.abs(g.Y) - 10.2, g.Z - 16.5)
    fs = np.minimum(seg2(g.Y, g.Z, (-8.2, 14), (-11.2, 31)), seg2(g.Y, g.Z, (8.2, 14), (11.2, 31))) - 2.1
    bs = np.minimum(seg2(g.Y, g.Z, (-11.2, 31), (7.5, 1)), seg2(g.Y, g.Z, (11.2, 31), (-7.5, 1))) - 2.1
    return np.minimum(waist, np.where(F, smin(bib, fs, 1.5), bs))


@part
def Torso():
    mud = lambda V: np.clip((6 - V[:, 2]) / 14, 0, .35)
    p = Part("Torso", (-17, -23, -9), (19, 23, 37), dirt=lambda V: .16 + mud(V))
    p.clay(SHIRT, lambda g: cut(both(trunk(g), -1.5 - g.Z, 1), cylinder(View(g, (3.2, 0, 27), (1, 0, 0), (.45, 0, 1)), 7.4, -2, 14, 1), 1.5), h=.75, wobble=.35, period=5)
    # neck, with a little hollow at the throat
    p.clay(SKIN, lambda g: union(capsule(g, (-1, 0, 20), (-.4, 0, 27.5), 6.2, 5.2), ell(g, (3, 0, 24.5), (6.5, 8, 4)), k=2), h=.6, lo=(-9, -11, 16), hi=(12, 11, 37))
    # collar: two soft flaps that do not quite match
    def flap(s):
        def f(g):
            q = chain(g, [(-6.5, s * 4.5, 31), (-1.5, s * 8.4, 31.2), (4.6, s * 8.2, 28.4), (9.6, s * 4.4, 24.2 - (s > 0) * .6)], [1.5, 1.9, 2.0, 1.2], 1.2)
            return q
        return f
    p.clay(SHIRT, lambda g: union(flap(1)(g), flap(-1)(g), capsule(g, (-6.8, -5, 31), (-6.8, 5, 31), 1.7), k=1), h=.5, lo=(-11, -12, 20), hi=(13, 12, 35), wobble=.15)
    shell = lambda g: both(both(trunk(g) - 1.15, bib_region(g), 1.0), -3.2 - g.Z, .6)
    p.clay(CLOTH, lambda g: both(shell(g), -(trunk(g) + 1.2)), h=.6, wobble=.2, lo=(-17, -21, -9), hi=(18, 21, 33))
    pocket = lambda g: np.maximum(both(trunk(g) - 1.85, rbox(g, (12, 0, 7.6), (18, 11.5, 9.5), 2.0), .7), -(trunk(g) - .3))
    p.clay(CLOTH, pocket, h=.4, lo=(8, -7, 1), hi=(19, 7, 14), wobble=.1)
    for s in (1, -1):
        at = p.surface((26, s * 8.3, 14.2), (-1, 0, 0))
        p.clay(BRASS, lambda g, at=at: ell(g, at + [.25, 0, 0], (1.0, 1.9, 1.9)), h=.28, lo=at - 2.6, hi=at + 2.6, wobble=0)
    for z in (19.5, 23.2):
        at = p.surface((26, .3, z), (-1, 0, -.15)); p.clay(LEATHER, lambda g, at=at: ell(g, at, (.6, .95, .95)), h=.22, lo=at - 1.6, hi=at + 1.6, wobble=0)
    inw = (-1, 0, 0)
    p.stitches([(26, -5, 11.6), (26, 5, 11.6)], inw); p.stitches([(26, -5, 11), (26, -4.6, 3.8), (26, 4.6, 3.8), (26, 5, 11)], inw)
    p.stitches([(26, -9.2, 15.4), (26, 9.2, 15.4)], inw); p.stitches([(26, -9.2, 14.5), (26, -9.4, 6.5)], inw); p.stitches([(26, 9.2, 14.5), (26, 9.4, 6.5)], inw)
    for s in (1, -1):
        p.stitches([(-26, s * 9.6, 27), (-26, -s * 5.6, 3.5)], (1, 0, 0), gap=2.2)
    return p


@part
def Hips():
    """Seat of the trousers, the belt and the mirror in its pouch."""
    seat = lambda g: smin(rbox(g, (0, 0, 5.5), (25, 35.5, 22), 9), union(ell(g, (0, 9, -3), (10.5, 9.6, 8)), ell(g, (0, -9, -3), (10.5, 9.6, 8))), 5)
    p = Part("Hips", (-17, -23, -13), (19, 23, 20), dirt=lambda V: .2 + np.clip((4 - V[:, 2]) / 22, 0, .35))
    p.clay(CLOTH, seat, h=.7, wobble=.4)
    p.clay(LEATHER, lambda g: np.maximum(both(seat(g) - 2.7, np.abs(g.Z - 12.4 - .02 * g.Y) - 2.4, .9), -(seat(g) + 1)), h=.5, wobble=.15, lo=(-16, -22, 8), hi=(17, 22, 17))
    def buckle(g):
        v = View(g, at, (0, 1, 0), (1, 0, 0)); o = rbox(v, (0, 0, 0), (6.4, 5.6, 1.5), .7)
        return np.minimum(cut(o, rbox(v, (0, 0, 0), (4.0, 3.2, 4), .5), .3), capsule(v, (-2.8, 0, .5), (2.6, 0, .6), .45))
    at = p.surface((26, 0, 12.2), (-1, 0, 0)) + [.3, 0, 0]
    p.clay(BRASS, buckle, h=.3, lo=at - 4, hi=at + 4, wobble=.05)
    for y in (-11.5, 9.5):      # belt loops
        q = p.surface((26, y, 12.2), (-1, 0, 0)); p.clay(CLOTH, lambda g, q=q: rbox(g, q, (1.6, 2.3, 6.6), .7), h=.35, lo=q - 4, hi=q + 4, wobble=.08)
    # pouch: hangs from the belt on his left, a hand mirror looking out of it
    d = np.array([.62, -.78, 0]); at2 = p.surface((d * 40 + [0, 0, 3.2]).tolist(), -d) + d * 1.2
    ax = dict(at=at2, x=d, z=(0, 0, 1))
    p.clay(LEATHER, lambda g: union(cut(ell(View(g, **ax), (0, 0, 0), (2.2, 5.6, 6.6)), ell(View(g, **ax), (2.6, 0, .2), (1.6, 3.9, 4.8)), .5),
                                    rbox(View(g, **ax), (-.5, 0, 8.2), (2.0, 3.6, 7), .9), k=1.5), h=.4, lo=at2 - 11, hi=at2 + 12.5, wobble=.1)
    p.clay(GLASS, lambda g: ell(View(g, **ax), (1.05, 0, .2), (.7, 4.0, 4.9)), h=.35, lo=at2 - 7, hi=at2 + 7, wobble=0)
    stud = at2 + d * 1.0 + [0, 0, 9.2]
    p.clay(BRASS, lambda g: ell(g, stud, (1.1, 1.1, 1.1)), h=.25, lo=stud - 2, hi=stud + 2, wobble=0)
    # back pockets
    for s in (1, -1):
        p.clay(CLOTH, lambda g, s=s: np.maximum(both(seat(g) - .8, rbox(g, (-12, s * 8.3, 2.2), (20, 10, 9.5), 2), .6), -(seat(g) - .1)), h=.45, lo=(-18, s * 8.3 - 7, -4), hi=(-4, s * 8.3 + 7, 9), wobble=.08)
        p.stitches([(-26, s * 8.3 - 4, 5.8), (-26, s * 8.3 - 3.8, -1.6), (-26, s * 8.3 + 3.8, -1.6), (-26, s * 8.3 + 4, 5.8)], (1, 0, 0))
    return p


# ---------------------------------------------------------------- arms

def sleeve(g):
    return union(capsule(g, (-.3, -1.5, 1), (0, 0, -9), 7.2, 7.6), capsule(g, (0, 0, -9), (0, .3, -17), 7.6, 7.7), k=3)


@part
def UpperArm():
    p = Part("UpperArm", (-11, -11, -24), (11, 11, 10))
    p.tone = lambda V: .9 * np.clip((-12.5 - V[:, 2]) / 1.5, 0, 1)      # the rolled cuff shows the paler inside of the cloth
    def creased(g):
        a = np.arctan2(g.Y, g.X)
        return sleeve(g) + .35 * np.sin(g.Z * 1.1 + 2.2 * np.sin(a)) * np.clip((-g.Z) / 9, 0, 1)
    p.clay(SHIRT, creased, h=.55, wobble=.35, period=4)
    p.clay(PATCH, lambda g: np.maximum(both(sleeve(g) - .55, rbox(View(g, (0, 8, -5.2), (1, 0, .18)), (0, 0, 0), (7, 12, 7.2), 1.2), .5), -(sleeve(g) - -.6)), h=.35, lo=(-6, 2, -11), hi=(6, 11, 1), wobble=.12)
    for a, b in (((-3, 26, -2.2), (3, 26, -1.2)), ((3.2, 26, -1.8), (3.2, 26, -8)), ((2.8, 26, -8.6), (-3, 26, -9.2)), ((-3.4, 26, -8.6), (-3.4, 26, -2.6))):
        p.stitches([a, b], (0, -1, 0), gap=1.7, length=1.2, r=.24)
    return p


def forearm(g):
    return union(capsule(g, (0, 0, 2), (.4, 0, -7), 5.5, 6.0), capsule(g, (.4, 0, -7), (0, 0, -17), 6.0, 4.5), k=3)


@part
def Forearm():
    """Bare below the elbow; the rolled sleeve hides the joint."""
    p = Part("Forearm", (-11, -11, -22), (11, 11, 8))
    p.clay(SKIN, forearm, h=.5, wobble=.3, period=3.5)
    p.tone = lambda V: np.clip((V[:, 2] + 7) / 12, 0, .35)
    def cuff(g):
        z = g.Z - .06 * g.X
        q = np.sqrt(g.X ** 2 + g.Y ** 2); out = None
        for r, zz, t in ((6.6, 2.6, 2.1), (6.9, -.4, 2.3), (6.5, -3.2, 1.9)):
            f = np.sqrt((q - r) ** 2 + (z - zz) ** 2) - t; out = f if out is None else smin(out, f, 1.1)
        return out
    p.clay(SHIRT, cuff, h=.45, wobble=.28, period=3.5)
    return p


# Finger curls in degrees per joint, from the knuckle: relaxed, closed round a 3.2 cm bar, flat, pinching, pointing.
POSES = {
    "Relaxed": dict(f=[(22, 30, 22), (26, 34, 24), (30, 36, 26), (34, 38, 26)], t=((-.15, -.80, -.42), (.55, -.48, -.5), (.80, -.10, -.35))),
    "Grip": dict(f=[(62, 88, 52), (64, 90, 54), (66, 90, 54), (68, 88, 52)], t=((.25, -.72, -.62), (.82, -.05, -.62), (.75, .55, -.30))),
    "Flat": dict(f=[(3, 5, 4), (2, 5, 4), (3, 6, 4), (5, 8, 6)], t=((.45, -.88, -.10), (.75, -.62, -.08), (.90, -.35, -.05))),
    "Pinch": dict(f=[(48, 40, 18), (40, 46, 30), (34, 52, 40), (34, 56, 42)], t=((.55, -.55, -.62), (.86, -.14, -.42), (.95, .02, -.22))),
    "Point": dict(f=[(2, 6, 4), (66, 88, 50), (68, 88, 50), (70, 86, 50)], t=((.35, -.60, -.70), (.80, .10, -.55), (.60, .70, -.25))),
}


def hand(pose):
    spec = POSES[pose]
    p = Part("Hand_" + pose, (-5, -11, -11), (21, 8.5, 5.5), dirt=lambda V: np.clip((V[:, 0] - 9) / 30, 0, .18) + np.clip((-V[:, 2] - 1) / 20, 0, .12))
    nails = []
    def flesh(g):
        palm = smin(ell(g, (5.0, .2, .1), (6.2, 5.2, 2.9)), capsule(g, (-1.5, 0, 0), (4, 0, 0), 4.3, 3.6), 2.5)
        palm = smin(palm, ell(g, (3.4, -3.4, -1.2), (4.2, 2.8, 2.6)), 1.6)     # ball of the thumb
        palm = smin(palm, ell(g, (3.0, 3.4, -1.1), (4.0, 2.2, 2.3)), 1.6)
        del nails[:]
        out = palm
        for i, (y, L, r) in enumerate(((-3.6, 1.0, 1.62), (-1.15, 1.10, 1.68), (1.35, 1.03, 1.62), (3.75, .84, 1.48))):
            a = 0; q = np.array([9.4 - .25 * abs(i - 1.3) ** 2, y, .35]); pts = [q]; spread = (i - 1.4) * .045
            for c, l in zip(spec["f"][i], (3.5, 2.7, 1.9)):
                a += math.radians(c); q = q + l * L * np.array([math.cos(a), spread * math.cos(a), -math.sin(a)]); pts.append(q)
            fing = chain(g, pts, [r * 1.06, r * 1.04, r, r * .93], .5)
            knuck = ell(g, pts[0] + [.1, 0, .55], (1.5, 1.35, 1.2))
            out = smin(out, smin(fing, knuck, .8), .55 if i else .7)
            t = (pts[-1] - pts[-2]) / np.linalg.norm(pts[-1] - pts[-2]); up = np.array([math.sin(a), 0, math.cos(a)])
            nails.append((pts[-1] + t * .35 + up * r * .74, t, up, r * .62))
        q = np.array([2.2, -3.6, -1.3]); pts = [q]
        for d, l in zip(spec["t"], (3.6, 2.9, 2.2)):
            d = np.array(d, float); q = q + d / np.linalg.norm(d) * l; pts.append(q)
        out = smin(out, chain(g, pts, [2.5, 2.05, 1.9, 1.75], .6), 1.1)
        t = (pts[-1] - pts[-2]) / np.linalg.norm(pts[-1] - pts[-2]); side = np.array([0, 0, 1.]) if pose in ("Flat", "Relaxed") else np.array([0, -1., .25])
        up = side - t * (side @ t); up /= np.linalg.norm(up)
        nails.append((pts[-1] + t * .3 + up * 1.35, t, up, 1.15))
        return out
    p.clay(SKIN, flesh, h=.32, wobble=.16, period=2.2)
    tips = [n[0] for n in nails]
    p.tone = lambda V: np.clip(sum(np.clip(1 - np.linalg.norm(V - q, axis=1) / 3.4, 0, 1) for q in tips) + .8 * np.clip(1 - np.abs(V[:, 0] - 9.4) / 2.2, 0, 1) * (V[:, 2] > .6), 0, .8)
    for at, t, up, w in list(nails):
        p.clay("M_Clay_Nail", lambda g, at=at, t=t, up=up, w=w: ell(View(g, at, t, up), (0, 0, 0), (w * 1.25, w, .34)), h=.2, lo=at - 2, hi=at + 2, wobble=0)
    return p


for _n in POSES:
    MAKERS["Hand_" + _n] = (lambda n: lambda: hand(n))(_n)


# ---------------------------------------------------------------- legs

def leg(top, bottom):
    def f(g):
        b = capsule(g, (0, 0, top), (0, 0, bottom), 9.0, 8.7)
        a = np.arctan2(g.Y, g.X)
        return b + .45 * np.sin(g.Z * .8 + 2.4 * np.sin(a + .6)) * np.clip(1 - np.abs(g.Z + 12) / 22, 0, 1)
    return f


def thigh(patched):
    p = Part("ThighPatch" if patched else "Thigh", (-12, -12, -30), (13, 12, 9), dirt=lambda V: .24 + np.clip((-V[:, 2] - 2) / 34, 0, .45))
    p.clay(CLOTH, leg(-1, -19), h=.65, wobble=.4, period=5)
    if patched:
        body = leg(-1, -19)
        p.clay("M_Clay_Sacking", lambda g: np.maximum(both(body(g) - .6, rbox(View(g, (9, .5, -15.5), (1, 0, 0), (0, .1, 1)), (0, 0, 0), (12, 9.6, 10.4), 1.3), .5), -(body(g) + .6)), h=.4, lo=(1, -7, -23), hi=(12, 8, -8), wobble=.15)
        y0, y1, z0, z1 = -4.2, 5.2, -20.2, -10.8
        for a, b in (((y0, z1), (y1, z1)), ((y1, z1), (y1, z0)), ((y1, z0), (y0, z0)), ((y0, z0), (y0, z1))):
            n = 5
            for i in range(n):      # whip stitches across the edge, not along it
                t = (i + .5) / n; y = a[0] + (b[0] - a[0]) * t; z = a[1] + (b[1] - a[1]) * t
                dy, dz = (0, 1) if a[1] == b[1] else (1, 0)
                p.stitches([(26, y - dy, z - dz), (26, y + dy, z + dz)], (-1, 0, 0), gap=2, length=1.9, r=.24)
    return p


@part
def Thigh(): return thigh(False)


@part
def ThighPatch(): return thigh(True)


@part
def Shin():
    p = Part("Shin", (-13, -13, -18), (13, 13, 10), dirt=lambda V: .3 + np.clip((6 - V[:, 2]) / 26, 0, .6))
    p.clay(CLOTH, leg(0, -7), h=.65, wobble=.4, period=5)
    def cuff(g):
        q = np.sqrt(g.X ** 2 + g.Y ** 2); z = g.Z + .05 * g.Y; out = None
        for r, zz, t in ((8.4, -5.2, 2.2), (8.9, -8.2, 2.3), (8.5, -11.0, 1.9)):
            f = np.sqrt((q - r) ** 2 + (z - zz) ** 2) - t; out = f if out is None else smin(out, f, 1.4)
        return out
    p.clay(CLOTH, cuff, h=.5, wobble=.32, period=3.8)
    p.clay(DARK, lambda g: cylinder(g, 8.2, -12.2, -8, .5), h=.6, wobble=0)
    return p


@part
def Boot():
    """Far too big, as it should be. Ankle at the origin, ground at -14."""
    mud = lambda V: .30 + np.clip((3 - V[:, 2]) / 12, 0, 1) * .85 + np.clip((V[:, 0] - 10) / 30, 0, .3)
    p = Part("Boot", (-14, -13, -14.4), (25, 13, 20), dirt=mud)
    shape = lambda g, e=0: union(ell(g, (11.5, .6, -6.2), (12.2 + e, 10.4 + e, 8.8 + e)), ell(g, (-3.5, 0, -7), (9.6 + e, 8.6 + e, 8 + e)), capsule(g, (-2.5, 0, -6), (-1.2, 0, 13), 8.4 + e, 8.2 + e), k=5)
    top = lambda g: g.Z - (16.2 - .12 * g.X)
    upper = lambda g: both(np.maximum(shape(g), -12.2 - g.Z), top(g), 1.2)
    p.clay(BOOT, lambda g: cut(upper(g) + .25 * np.sin(g.Z * 1.5 + g.X * .25) * np.clip((g.Z - 1) / 7, 0, 1) * np.clip((11 - g.Z) / 5, 0, 1), capsule(g, (-1.5, 0, 10), (-1, 0, 26), 6.9), 1.0), h=.6, wobble=.3, period=4.5)
    p.clay(LEATHER, lambda g: np.sqrt((np.sqrt((g.X + 1.3) ** 2 + g.Y ** 2) - 7.9) ** 2 + (g.Z - 16.0 + .12 * g.X) ** 2) - 1.25, h=.45, lo=(-12, -11, 12), hi=(10, 11, 20), wobble=.12)
    p.clay(DARK, lambda g: ell(g, (-1.3, 0, 8.6), (7.4, 7.4, 3)), h=.7, wobble=0)
    outline = lambda g, e: union(np.sqrt(((g.X - 11.5) / 1.16) ** 2 + ((g.Y - .6)) ** 2) - (9.8 + e), np.sqrt((g.X + 4) ** 2 + g.Y ** 2) - (8.5 + e), seg2(g.X, g.Y, (-4, 0), (11.5, .4)) - (7.6 + e), k=5)
    slab = lambda g, e, z0, z1, r: np.sqrt(np.maximum(outline(g, e) + r, 0) ** 2 + np.maximum(np.abs(g.Z - (z0 + z1) / 2) - (z1 - z0) / 2 + r, 0) ** 2) + np.minimum(np.maximum(outline(g, e) + r, np.abs(g.Z - (z0 + z1) / 2) - (z1 - z0) / 2 + r), 0) - r
    p.clay(SOLE, lambda g: cut(slab(g, .7, -14, -10.6, .8), both(rbox(g, (2.4, 0, -14.2), (4.2, 40, 2.6), .6), g.Z + 12.6), .3), h=.5, wobble=.15)
    # welt stitches
    V, Q = [], []
    for a in np.radians(np.arange(-100, 101, 8)):
        d = np.array([math.cos(a) * 1.16, math.sin(a), 0]); c = np.array([11.5, .6, -10.45]); q = c + d * 9.9; e = np.array([-math.sin(a) * 1.16, math.cos(a), 0]) * .75
        pebble(V, Q, q - e, q + e, .26)
    p.layers.append((STITCH, np.concatenate(V), np.concatenate(Q)))
    # laces: three crosses up the front and a floppy bow
    rows = [(8.5, 3.2, 2.9), (6.8, 3.6, 5.4), (6.3, 3.6, 8.2), (6.1, 3.5, 11.0)]
    rail = [[p.surface((30, s * y, z + (30 - x) * .28), (-1, 0, -.28)) for x, y, z in rows] for s in (1, -1)]
    def lace(g):
        out = None
        for i in range(3):
            for a, b in ((rail[0][i], rail[1][i + 1]), (rail[1][i], rail[0][i + 1])):
                m = p.surface(((a + b) / 2 + [20, 0, 4]).tolist(), (-1, 0, -.2), only=p.solids[:1]) + [.35, 0, 0]
                c = chain(g, [a, m, b], [.62, .66, .62], .3); out = c if out is None else np.minimum(out, c)
        k = (rail[0][3] + rail[1][3]) / 2 + [1.6, 0, .4]
        for s in (1, -1):
            out = np.minimum(out, chain(g, [k, k + [1.2, s * 2.6, 2.0], k + [1.5, s * 4.9, 1.6], k + [1.6, s * 4.9, -.5], k + [1.2, s * 2.4, -.6], k], [.6] * 6, .25))
            out = np.minimum(out, chain(g, [k, k + [1.3, s * 1.7, -2.2], k + [2.4, s * 2.4, -4.6]], [.58, .58, .55], .25))
        return np.minimum(out, ell(g, k, (1.2, 1.2, 1.1)))
    p.clay(LACE, lace, h=.34, lo=(2, -9, -2), hi=(22, 9, 19), wobble=.06, period=2)
    eyel = [q for r in rail for q in r]
    for q in eyel:
        p.clay(BRASS, lambda g, q=q: ell(g, q, (.85, .85, .85)), h=.3, lo=q - 1.6, hi=q + 1.6, wobble=0)
    return p


# ---------------------------------------------------------------- head. Neck joint at the origin

def skull(g, kind="Round"):
    jaw = {"Round": ((3.2, 0, 11.6), (9.2, 10.6, 7.2)), "Square": ((3.2, 0, 11.4), (9.6, 11.6, 7.8)), "Long": ((3.6, 0, 9.6), (8.8, 9.2, 7.6))}[kind]
    b = ell(g, (0, 0, 22.5), (12.2, 11.9, 14.2))
    if kind == "Square":
        b = smin(b, rbox(g, (2.6, 0, 11.6), (18.5, 21.5, 14), 5), 4)
    b = smin(b, ell(g, *jaw), 6)
    return smin(b, capsule(g, (-.3, 0, -3.5), (0, 0, 8), 5.9, 6.3), 3)


def head(kind):
    """Big nose, big ears, kind eyes."""
    nose = {"Round": ((15.8, 0, 17.3), (4.9, 4.5, 4.0)), "Square": ((15.2, 0, 17.0), (4.6, 5.3, 3.9)), "Long": ((16.6, 0, 16.0), (5.2, 3.9, 4.3))}[kind]
    stubble = lambda V: .30 * np.clip((12.5 - V[:, 2]) / 3, 0, 1) * np.clip((V[:, 2] - 1) / 3, 0, 1) * np.clip((V[:, 0] + 1) / 4, 0, 1)
    p = Part("Head_" + kind, (-15, -23, -10), (23, 23, 39), dirt=stubble)
    def flesh(g):
        b = skull(g, kind)
        for s in (1, -1):
            b = cut(b, ell(g, (12.0, s * 4.9, 21.6), (4.2, 4.3, 4.0)), 2.0)                       # sockets
            b = smin(b, ell(g, (9.4, s * 6.6, 14.4), (3.8, 4.2, 3.6)), 2.5)                        # cheeks
            b = smin(b, chain(g, [(11.1, s * 2.2, 18.5), (12.6, s * 4.9, 17.8), (10.8, s * 8.0, 19.0)], [.8, 1.0, .7], .6), 1.0)   # bags under the eyes
            b = smin(b, chain(g, [(11.2, s * 2.0, 25.9), (11.6, s * 5.0, 26.4), (9.6, s * 8.4, 25.2)], [1.2, 1.5, 1.1], .8), 1.6)  # brow ridge
            e = View(g, (-1.5, s * 12.6, 17.5), (.45, s * .9, 0), (-.12, 0, 1))                    # ears: +X looks outwards and forwards
            o = ell(e, (1.6, 0, .2), (2.1, 5.0, 6.5)); o = cut(o, ell(e, (3.6, .2, .7), (1.9, 3.2, 4.5)), .8)
            o = smin(o, ell(e, (1.8, .4, -1.9), (1.4, 1.6, 2.0)), .8)
            b = smin(b, smin(o, ell(e, (-1.0, 0, -.4), (2.2, 2.4, 3.6)), 1.2), 1.4)
        b = smin(b, capsule(g, (11.4, 0, 23.6), (14.8, 0, 18.6), 1.9, 2.6), 2.2)
        b = smin(b, ell(g, *nose), 1.3)
        for s in (1, -1):
            b = smin(b, ell(g, (nose[0][0] - 1.9, s * (nose[1][1] - .7), nose[0][2] - .7), (2.2, 1.7, 1.8)), .9)
            b = cut(b, ell(g, (nose[0][0] + .6, s * 1.9, nose[0][2] - 3.9), (1.1, .9, 1.0)), .4)
        b = smin(b, ell(g, (11.0, 0, 8.0 if kind != "Long" else 6.6), (3.0, 3.6, 2.4)), 2.2)       # chin
        b = smin(b, chain(g, [(10.6, -2.8, 9.6), (11.9, 0, 9.0), (10.6, 2.8, 9.6)], [.7, .9, .7], .6), 1.0)   # lower lip
        for z, r in ((29.0, .3), (30.8, .25)):                                                     # forehead lines
            b = smax(b, -(chain(g, [(11.4, -4.5, z - .6), (12.2, 0, z), (11.4, 4.5, z - .4)], [r] * 3, .3)), .5)
        return b
    p.clay(SKIN, flesh, h=.42, wobble=.2, period=3.4)
    near = lambda V, c, r: np.clip(1 - np.linalg.norm((V - c) / r, axis=1), 0, 1)
    p.tone = lambda V: np.clip(1.5 * near(V, [nose[0][0] + 1.5, 0, nose[0][2]], [6, 7, 6]) + sum(1.1 * near(V, [10, s * 7, 14.5], [6, 5.5, 5]) + 1.0 * near(V, [-1, s * 15, 17], [5, 5, 8]) for s in (1, -1)), 0, 1)
    return p


for _n in ("Round", "Square", "Long"):
    MAKERS["Head_" + _n] = (lambda n: lambda: head(n))(_n)


@part
def Eye():
    """Ball with a painted iris, looking along +X."""
    p = Part("Eye", (-4, -4, -4), (4.4, 4, 4))
    p.clay(WHITE, lambda g: ell(g, (0, 0, 0), (3.3, 3.3, 3.3)), h=.3, wobble=0)
    p.clay(IRIS, lambda g: both(ell(g, (0, 0, 0), (3.42, 3.42, 3.42)), np.sqrt(g.Y ** 2 + g.Z ** 2) - 1.75, .15), h=.16, lo=(1.8, -2.4, -2.4), hi=(3.8, 2.4, 2.4), wobble=0)
    p.clay(DARK, lambda g: both(ell(g, (0, 0, 0), (3.5, 3.5, 3.5)), np.sqrt(g.Y ** 2 + g.Z ** 2) - .95, .15), h=.14, lo=(2.4, -1.6, -1.6), hi=(3.9, 1.6, 1.6), wobble=0)
    p.clay(WHITE, lambda g: ell(g, (3.45, -.75, .85), (.28, .38, .38)), h=.1, lo=(2.9, -1.4, .2), hi=(3.9, -.2, 1.5), wobble=0)
    return p


@part
def Lid():
    p = Part("Lid", (-4.8, -4.8, -2), (4.8, 4.8, 4.8))
    p.tone = lambda V: np.full(len(V), .12)
    ball = lambda g, r: np.sqrt(g.X ** 2 + g.Y ** 2 + g.Z ** 2) - r
    p.clay(SKIN, lambda g: both(cut(ball(g, 3.85), ball(g, 3.45), .1), -.35 - g.Z, .35), h=.24, wobble=.06, period=2)
    return p


@part
def Brow():
    p = Part("Brow", (-3, -5.5, -3), (5, 6, 3.5))
    def f(g):
        b = chain(g, [(1.8, -3.3, .55), (2.2, -.8, .75), (1.4, 2.4, .1), (-.2, 4.5, -1.5)], [.95, 1.15, 1.0, .55], .6)
        return b + .16 * np.sin((g.Y * .9 + g.Z * 1.7) * 3.1)
    p.clay(HAIR, f, h=.26, wobble=.12, period=1.6)
    return p


def smile_points(p, w, z0, up, n=9):
    face = lambda g: skull(g)
    pts = []
    for y in np.linspace(-w, w, n):
        q = p.surface((30, y, z0 + up * (y / w) ** 2), (-1, 0, 0), only=[HEAD_FLESH[0]]); pts.append(q)
    return pts


HEAD_FLESH = [lambda g: head_field(g)]


def head_field(g):
    """The round head's field, so mouths and whiskers sit on the real surface."""
    if not hasattr(head_field, "fn"):
        head_field.fn = head("Round").solids[0]
    return head_field.fn(g)


def mouth(kind):
    p = Part("Mouth_" + kind, (6, -8, 6), (16, 8, 16))
    if kind == "Smile":
        pts = smile_points(p, 6.4, 10.6, 3.0)
        p.clay(DARK, lambda g: chain(g, [q - [.12, 0, 0] for q in pts], [.34] + [.42] * (len(pts) - 2) + [.34], .2), h=.2, wobble=.04, period=2)
    else:
        top = smile_points(p, 5.2, 11.4, 1.3); bot = smile_points(p, 4.4, 9.0, 2.6)
        mid = [(a + b) / 2 - [.25, 0, 0] for a, b in zip(top, bot)]
        p.clay(DARK, lambda g: union(*[ell(g, q, (.75, .95, .25 + abs(a[2] - b[2]) / 2)) for q, a, b in zip(mid, top, bot)], k=.6), h=.22, wobble=0)
        p.clay(WHITE, lambda g: chain(g, [q + [-.05, 0, -.45] for q in top[1:-1]], [.72] * (len(top) - 2), .5), h=.2, wobble=.03)
    return p


MAKERS["Mouth_Smile"] = lambda: mouth("Smile")
MAKERS["Mouth_Grin"] = lambda: mouth("Grin")


# ---------------------------------------------------------------- hair. Two sculpts each: bare-headed and under a hat

def hairline(g):
    """Negative where hair grows."""
    return 1.5 + 17.4 + 1.12 * g.X - .02 * np.abs(g.Y) * np.maximum(g.X, 0) - g.Z


def under_hat(g):
    return g.Z - (28.2 + .28 * g.X)


def curl_blobs(hat, seed=4, n=170):
    """Curls scattered evenly over the scalp, each a short hook."""
    rng = np.random.default_rng(seed); out = []
    ga = np.pi * (3 - np.sqrt(5))
    for i in range(n):
        z = 1 - 2 * (i + .5) / n; r = math.sqrt(1 - z * z); a = i * ga
        d = np.array([r * math.cos(a), r * math.sin(a), z]); q = np.array([0, 0, 22.5]) + d * [12.8, 12.6, 14.8]
        v = Grid(q, q + 1e-3, 1.); v.X, v.Y, v.Z = (np.full((1, 1, 1), t) for t in q)
        if hairline(v)[0, 0, 0] > .5 or (hat and under_hat(v)[0, 0, 0] > 0) or q[2] < 6.5: continue
        if abs(q[1]) > 9 and -5 < q[0] < 5 and 9 < q[2] < 25: continue       # room for the ears
        side = np.cross(d, rng.normal(size=3)); side /= np.linalg.norm(side); drop = np.array([0, 0, -1.]) - d * -d[2]
        s = rng.uniform(1.7, 2.7) * (1.22 if hat else 1.0)
        a0 = q - d * .6; a1 = q + d * s * .9 + side * s * .8 + drop * .5; a2 = q + d * s * 1.3 - side * s * .2 + drop * s * .9; a3 = q + d * s * .7 - side * s * .9 + drop * s * 1.3
        out.append(([a0, a1, a2, a3], [s * .85, s * .8, s * .68, s * .45]))
    return out


def hair(kind, hat):
    p = Part(f"Hair_{kind}" + ("_Hat" if hat else ""), (-20, -21, -6 if kind == "Plaits" else 2), (18, 21, 46))
    lid = (lambda f: lambda g: both(f(g), under_hat(g), 1.0)) if hat else (lambda f: f)
    cap = lambda off: lambda g: both(skull(g) - off, hairline(g), 1.2)
    ears = lambda g: union(*[ell(g, (-.4, s * 13.5, 17.2), (4.2, 5.2, 6.8)) for s in (1, -1)])
    if kind == "Curls":
        blobs = curl_blobs(hat)
        def f(g):
            F = np.array(np.broadcast_to(cap(.9)(g), tuple(g.n)), np.float32) if isinstance(g, Grid) else cap(.9)(g)
            for pts, r in blobs:
                if isinstance(g, Grid):
                    w = g.window(np.mean(pts, 0), 6.5)
                    if w is None: continue
                    sub = Grid.__new__(Grid); sub.X, sub.Y, sub.Z = g.X[w[0]], g.Y[:, w[1]], g.Z[:, :, w[2]]
                    F[w] = smin(F[w], chain(sub, pts, r, .3), .35)
                else:
                    F = smin(F, chain(g, pts, r, .3), .35)
            return F
        p.clay(HAIR, f, h=.5, wobble=.15, period=2)
    elif kind == "Crop":
        def f(g):
            a = np.arctan2(g.Y, g.X + 2)
            return both(cut(skull(g) - 1.5, ears(g), .8), hairline(g) + .5 * np.sin(g.Y * 2.1), .8) + .22 * np.sin(a * 26 + g.Z * .5) * np.clip((38 - g.Z) / 8, 0, 1)
        tuft = lambda g: union(*[chain(g, [(10.0 - abs(i) * .8, i * 1.9, 33.2 - abs(i) * .35), (13.4 - abs(i), i * 2.1 + .8, 34.4), (14.6 - abs(i), i * 2.1 + 1.8, 33.0)], [1.7, 1.4, .6], .5) for i in range(-3, 4)], k=.5)
        p.clay(HAIR, lid((lambda g: smin(f(g), tuft(g), .8)) if not hat else f), h=.45, wobble=.18, period=2.4)
    else:
        def combed(g):
            a = np.arctan2(g.Y, g.X + 4)
            return cut(both(skull(g) - 1.7, hairline(g), 1.2), ears(g), .8) + .2 * np.sin(a * 22)
        p.clay(HAIR, lid(combed), h=.45, wobble=.15, period=2.6)
        if kind == "Bun":
            c = np.array((-14.5, 0, 17.0) if hat else (-8.5, 0, 38.5))
            swirl = lambda g: ell(g, c, (5.4, 5.6, 5.0)) + .3 * np.sin(np.arctan2(g.Z - c[2], g.Y) * 3 + np.sqrt((g.Y) ** 2 + (g.Z - c[2]) ** 2) * 1.7)
            p.clay(HAIR, swirl, h=.4, lo=c - 7, hi=c + 7, wobble=.12, period=2)
            p.clay(LACE, lambda g: torus(View(g, c + ([3.6, 0, 0] if hat else [1.6, 0, -4.0]), (0, 1, 0), (1, 0, 0) if hat else (.4, 0, 1)), 3.7, .8), h=.3, lo=c - 8, hi=c + 8, wobble=.05)
        if kind == "Plaits":
            def plait(g):
                out = None
                for s in (1, -1):
                    for i in range(7):
                        t = i / 6; q = np.array([-3.5 + 3.5 * t, s * (12.6 + 2.6 * math.sin(t * 2.2)), 12.5 - 15 * t]); w = 1 if i % 2 else -1
                        b = ell(View(g, q, (.35 * w, s * .15, 1), (0, s, 0)), (0, 0, 0), (2.9 - t * .6, 2.3 - t * .5, 2.1 - t * .4)); out = b if out is None else smin(out, b, .45)
                return out
            p.clay(HAIR, plait, h=.4, wobble=.1, period=2)
            p.clay(LACE, lambda g: union(*[torus(View(g, (0, s * 14.6, -3.6), (1, 0, 0), (0, 0, 1)), 1.4, .7) for s in (1, -1)]), h=.28, lo=(-4, -18, -6), hi=(4, 18, -1), wobble=.04)
    return p


for _n in ("Crop", "Curls", "Bun", "Plaits"):
    MAKERS["Hair_" + _n] = (lambda n: lambda: hair(n, False))(_n)
    MAKERS["Hair_" + _n + "_Hat"] = (lambda n: lambda: hair(n, True))(_n)


@part
def Whiskers_Moustache():
    p = Part("Whiskers_Moustache", (8, -9, 8), (20, 9, 17))
    def f(g):
        b = union(*[chain(g, [(14.4, s * .7, 13.4), (14.2, s * 3.4, 12.8), (12.4, s * 6.2, 12.0), (11.0, s * 7.6, 12.9)], [1.5, 1.7, 1.15, .5], .5) for s in (1, -1)], k=.4)
        return b + .16 * np.sin(g.Y * 3.2 + g.Z * 1.2)
    p.clay(HAIR, f, h=.28, wobble=.1, period=1.8)
    return p


@part
def Whiskers_Beard():
    p = Part("Whiskers_Beard", (-6, -15, -3), (20, 15, 20))
    def f(g):
        edge = g.Z - (13.4 + .035 * g.Y ** 2 - np.clip(6 - g.X, 0, 9) * -.25)
        b = both(head_field(g) - 1.9 - .8 * np.clip((9 - g.Z) / 6, 0, 1), np.maximum(edge, 1.5 - g.X - .25 * (g.Z - 8)), 1.2)
        b = np.maximum(b, 2.0 - g.Z - .3 * np.abs(g.Y) * 0)
        b = cut(b, ell(g, (14, 0, 11.0), (6, 5.6, 1.55)), .8)
        b = smin(b, union(*[chain(g, [(14.4, s * .7, 13.6), (13.8, s * 3.6, 13.2), (11.6, s * 6.6, 11.6)], [1.3, 1.5, 1.1], .5) for s in (1, -1)], k=.4), .7)
        return b + .22 * np.sin(g.Y * 2.4 + 1.5 * np.sin(g.Z * .9))
    p.clay(HAIR, f, h=.42, wobble=.2, period=2.2)
    return p


# ---------------------------------------------------------------- hats

@part
def Hat_Beanie():
    """Knitted, rolled brim, pushed back on the head."""
    p = Part("Hat_Beanie", (-21, -19, 18), (19, 19, 50))
    ax = dict(at=(-1.2, 0, 29.5), x=(1, 0, .20), z=(-.20, 0, 1))
    def crown(g):
        v = View(g, **ax); a = np.arctan2(v.Y, v.X); q = np.sqrt(v.X ** 2 + v.Y ** 2)
        b = both(ell(v, (-.8, 0, 0), (14.4, 14.0, 14.6)), -1.0 - v.Z, 1.0)
        return b - .34 * np.abs(np.sin(a * 17)) * np.clip(q / 7, 0, 1) - .10 * np.sin(v.Z * 4.2)
    def brim(g):
        v = View(g, **ax); a = np.arctan2(v.Y, v.X); q = np.sqrt((v.X) ** 2 + (v.Y * 1.02) ** 2) - 13.9
        b = np.sqrt(q ** 2 + np.maximum(np.abs(v.Z - .8) - 1.5, 0) ** 2) - 2.0
        return b - .40 * np.abs(np.sin(a * 24)) - .08 * np.sin(v.Z * 4.2)
    p.clay(WOOL, crown, h=.5, wobble=.35, period=6)
    p.clay(WOOL, brim, h=.45, wobble=.2, period=5)
    return p


@part
def Hat_Helmet():
    """Pit helmet with a lamp; somebody else's initials scratched off."""
    p = Part("Hat_Helmet", (-21, -20, 20), (25, 20, 50), dirt=lambda V: np.clip((34 - V[:, 2]) / 14, 0, .5))
    ax = dict(at=(-.6, 0, 29.8), x=(1, 0, .10), z=(-.10, 0, 1))
    def dome(g):
        v = View(g, **ax)
        b = both(ell(v, (0, 0, -.5), (15.2, 14.6, 14.2)), -v.Z, .6)
        ridge = both(ell(v, (0, 0, -.5), (16.1, 15.4, 15.2)), np.maximum(np.abs(v.Y) - 1.7, -v.Z), .8)
        rim = np.sqrt(np.maximum(np.sqrt((v.X / 1.12) ** 2 + v.Y ** 2) - 16.0, 0) ** 2 + (v.Z - .3) ** 2) - .95
        rim = np.maximum(rim, 10 - np.sqrt(v.X ** 2 + v.Y ** 2))
        return union(b, ridge, rim, k=1.4)
    p.clay(ENAMEL, dome, h=.5, wobble=.18, period=6)
    lamp = dict(at=(16.6, 0, 36.6), x=(0, 1, 0), z=(1, 0, .12))
    p.clay(BRASS, lambda g: cut(cylinder(View(g, **lamp), 4.3, -3.4, 2.0, .7), cylinder(View(g, **lamp), 3.4, .6, 5, .3)), h=.32, lo=(11, -6, 31), hi=(21, 6, 43), wobble=.06)
    p.clay(LAMP, lambda g: ell(View(g, **lamp), (0, 0, .7), (3.5, 3.5, 1.3)), h=.3, lo=(14, -5, 32), hi=(21, 5, 42), wobble=0)
    p.clay(LEATHER, lambda g: both(np.abs(np.sqrt(View(g, **ax).X ** 2 + View(g, **ax).Y ** 2) - 15.2) - .5, np.abs(View(g, **ax).Z - 3.4) - 1.0, .4), h=.4, wobble=.08)
    return p


@part
def Hat_Cap():
    p = Part("Hat_Cap", (-20, -19, 22), (26, 19, 46))
    def crown(g):
        v = View(g, (-.5, 0, 29.5), (1, 0, -.05), (.05, 0, 1))
        b = both(ell(v, (.6, 0, 1.0), (16.6, 15.4, 9.4)), -1.2 - v.Z, 1.2)
        a = np.arctan2(v.Y, v.X); q = np.sqrt(v.X ** 2 + v.Y ** 2)
        return smin(b, np.sqrt((q - 12.9) ** 2 + np.maximum(np.abs(v.Z + .2) - 1.4, 0) ** 2) - 1.0, 1.0) + .25 * np.exp(-(np.sin(a * 4) * q / 3) ** 2) * np.clip(q / 6, 0, 1)
    p.clay(TWEED, crown, h=.5, wobble=.35, period=5)
    p.clay(TWEED, lambda g: both(np.abs(View(g, (12, 0, 29.4), (1, 0, -.20), (.2, 0, 1)).Z - .03 * -g.Y ** 2) - .85, np.sqrt((g.X - 9.5) ** 2 + (g.Y * .92) ** 2) - 12.2, .8), h=.45, lo=(6, -14, 22), hi=(24, 14, 34), wobble=.1)
    at = np.array((.6, 0, 40.0)); p.clay(TWEED, lambda g: ell(g, at, (1.8, 1.8, .9)), h=.3, lo=at - 3, hi=at + 3, wobble=0)
    return p


@part
def Marble():
    """Pim's. Lies by the light pool."""
    p = Part("Marble", (-3, -3, -3), (3, 3, 3), keep=.3)
    p.clay("M_Clay_Marble", lambda g: ell(g, (0, 0, 0), (2.4, 2.4, 2.4)), h=.28, wobble=0)
    p.clay("M_Clay_White", lambda g: both(ell(g, (0, 0, 0), (2.46, 2.46, 2.46)), np.abs(g.Z + 1.1 * np.sin(g.X * .9) - .35 * g.Y) - .34, .1), h=.16, wobble=0)
    return p


if __name__ == "__main__":
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for name, make in MAKERS.items():
        if wanted and not any(name.startswith(w) for w in wanted):
            continue
        export(make().build())
    write_manifest()
