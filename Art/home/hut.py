"""CRAFT (Beta 3): the hut, built like somebody bought timber, cut it up and put it together.
Replaces the old box-and-canvas SM_Home_Hut. Same origin and footprint: floor centre, door faces -X, back wall at x=+260,
side walls at y=+-320, floor top z=8, so ADNIHome's furniture still lands where it did.

What is in it: stone pads under every post and sole plate; sole plates, corner posts, studs, noggins, top plates, tie beams and
king posts (the framing shows inside, the cladding is single-skin); overlapping weatherboards outside with nails at the studs,
a few boards proud or bowed; corner boards; real door and window openings with linings across the wall thickness, architraves,
a sill with a drip, a head, glazing bars and glass; a ledged-and-braced door standing open on strap hinges, with a worn brass ring
pull; an oak threshold worn in the middle; chamfered rafters with end-grain tails past the eaves, sarking boards (the roof
underside), barge boards, a ridge beam and cap, and split shingles in courses; a porch on two posts with knee braces and bolts.

Material M_HutWood (built in Art/home/ue_import.py) reads one vertex colour per corner:
  R = damp (1 dry .. 0 soaked: the bottom boards outside),  G = wear (bevels and chamfers catch light; the threshold, the
  floor path and the ring pull are worn),  B = stock (0 weathered grey shingle, ~.35 dark stained frame, ~.8 light pine boards),
  A = end grain (1 on cut ends: darker, rings).
usage: imported by home.py, which builds SM_Home_Hut through build() here."""
import math
import numpy as np
import bpy
import common
from common import MB, finish, export, mat, cyl, tube, cell

HW, IRON, BRASS, GLASS, STONE, MOSS = "M_HutWood", "M_Metal", "M_Brass", "M_Fac_Glass", "M_Rock", "M_Moss"
common.FALLBACK.update({HW: (.55, .34, .17), GLASS: (.7, .85, .95)})
RNG = np.random.default_rng(1912)

# stock tones (vertex B)
GREY, FRAME, OAK, PINE = .08, .36, .5, .8

# ---------------------------------------------------------------- dimensions (hut-local cm)
FX0, FX1, FY = -260., 260., 320.        # cladding planes: front x, back x, side +-y
DEPTH = 10.                             # frame depth inside the cladding plane
FLOOR = 8.                              # floor top
SOLE = (8., 20.)                        # sole plate z
PLATE = (236., 250.)                    # top plate z
RIDGE = 372.                            # top of the rafters at the ridge
EAVE_Y = 398.                           # rafter tails reach this far out
PITCH = (RIDGE - PLATE[1] - 14) / FY    # rafter top falls this much per cm out from the ridge; rafters sit on the top plate
ROOF_X = (-418., 302.)                  # porch at the front, a short gable overhang at the back
DOOR = (-55., 55., FLOOR, 212.)         # y0 y1 z0 z1 on the front wall
OPENINGS = {"front": [DOOR, (-246., -154., 100., 190.)], "back": [], "left": [(-100., 20., 108., 198.)], "right": [(-100., 20., 108., 198.)]}
WALLS = {  # name: (point on the cladding plane, outward normal, along axis, along range)
    "front": (np.array([FX0, 0, 0.]), np.array([-1., 0, 0]), np.array([0, 1., 0]), (-FY, FY)),
    "back": (np.array([FX1, 0, 0.]), np.array([1., 0, 0]), np.array([0, 1., 0]), (-FY, FY)),
    "left": (np.array([0, -FY, 0.]), np.array([0, -1., 0]), np.array([1., 0, 0]), (FX0, FX1)),
    "right": (np.array([0, FY, 0.]), np.array([0, 1., 0]), np.array([1., 0, 0]), (FX0, FX1)),
}
PORCH_POSTS = [(-396., -FY + 8), (-396., FY - 8)]


class HB(MB):
    """MB plus one RGBA colour per face (damp, wear, stock, end grain); damp and wear are baked again after the bevel."""

    def __init__(self):
        super().__init__(); self.fc = []

    def add(self, verts, faces, material, uvs=None, smooth=False, col=None):
        super().add(verts, faces, material, uvs, smooth)
        if col is None: col = (1., 0., .5, 0.)
        cols = col if (len(col) == len(faces) and not np.isscalar(col[0])) else [col] * len(faces)
        self.fc.extend([tuple(c) for c in cols])
        return self


def _axes(t, up):
    t = t / np.linalg.norm(t); up = np.array(up, float)
    u = np.cross(up, t)
    if np.linalg.norm(u) < 1e-4: u = np.cross((1., 0, 0), t)
    u /= np.linalg.norm(u); v = np.cross(t, u)
    return u, v


def prism(m, p0, p1, sec, u, v, tone=FRAME, mat_=HW, bow=0., seg=1, twist=0., caps=True, bow_dir=None, smooth=False):
    """Extrude the 2D section sec [(a,b)...] (a along u, b along v, counter-clockwise) from p0 to p1.
    Grain (texture V) runs along the length; caps are end grain. bow bends the middle out along bow_dir (default v)."""
    p0, p1 = np.array(p0, float), np.array(p1, float); t = p1 - p0; L = np.linalg.norm(t)
    u, v = np.array(u, float), np.array(v, float); bd = v if bow_dir is None else np.array(bow_dir, float)
    sec = np.array(sec, float); n = len(sec); rings = []
    for i in range(seg + 1):
        s = i / seg; c = p0 + t * s + bd * bow * math.sin(math.pi * s)
        ang = twist * (s - .5); ca, sa = math.cos(ang), math.sin(ang)
        rings.append([c + u * (a * ca - b * sa) + v * (a * sa + b * ca) for a, b in sec])
    V = [p for r in rings for p in r]; F, U, C = [], [], []
    per = np.concatenate([[0], np.cumsum(np.linalg.norm(np.roll(sec, -1, 0) - sec, axis=1))])
    o0, o1 = RNG.random() * 3, RNG.random() * 5
    for i in range(seg):
        for j in range(n):
            j2 = (j + 1) % n
            F.append([i * n + j, i * n + j2, (i + 1) * n + j2, (i + 1) * n + j])
            a0, a1 = per[j] / 60 + o0, per[j + 1] / 60 + o0; b0, b1 = L * i / seg / 120 + o1, L * (i + 1) / seg / 120 + o1
            U.append([(a0, b0), (a1, b0), (a1, b1), (a0, b1)]); C.append((1., 0., tone, 0.))
    if caps:
        for i, rev in ((0, True), (seg, False)):
            ids = [i * n + j for j in range(n)]
            F.append(ids[::-1] if rev else ids); U.append([(a / 20 + 50, b / 20 + 50) for a, b in (sec[::-1] if rev else sec)]); C.append((1., 0., tone, 1.))
    m.add(V, F, mat_, U, smooth, C)


def rect(w, h, ch=0.):
    a, b = w / 2, h / 2
    if ch <= 0: return [(-a, -b), (a, -b), (a, b), (-a, b)]
    return [(-a + ch, -b), (a - ch, -b), (a, -b + ch), (a, b - ch), (a - ch, b), (-a + ch, b), (-a, b - ch), (-a, -b + ch)]


def timber(m, p0, p1, w, h, up=(0, 0, 1), ch=0., tone=FRAME, mat_=HW, **k):
    """Beam of w (across, horizontal-ish) x h (up-ish) between two points; ch = chamfer on the four long edges."""
    p0, p1 = np.array(p0, float), np.array(p1, float); u, v = _axes(p1 - p0, up)
    prism(m, p0, p1, rect(w, h, ch), u, v, tone, mat_, **k)


def post(m, x, y, z0, z1, s=16., ch=2.5, tone=FRAME):
    timber(m, (x, y, z0), (x, y, z1), s, s, up=(1, 0, 0), ch=ch, tone=tone)


def slab(m, outline, origin, ax_a, ax_b, normal, thick, tone=PINE, mat_=HW, grain="b"):
    """Flat board: convex outline [(a,b)...] in the plane origin + a*ax_a + b*ax_b, thickness along normal (outwards from the plane)."""
    o, A, B, N = (np.array(x, float) for x in (origin, ax_a, ax_b, normal)); P = np.array(outline, float); n = len(P)
    bot = [o + A * a + B * b for a, b in P]; top = [p + N * thick for p in bot]; V = bot + top
    F = [list(range(n))[::-1], list(range(n, 2 * n))]; o0 = RNG.random(2) * 4
    g = (lambda a, b: (a / 60 + o0[0], b / 120 + o0[1])) if grain == "b" else (lambda a, b: (b / 60 + o0[0], a / 120 + o0[1]))
    U = [[g(a, b) for a, b in P[::-1]], [g(a, b) for a, b in P]]; C = [(1., 0., tone, 0.)] * 2
    for j in range(n):
        j2 = (j + 1) % n; F.append([j, j2, j2 + n, j + n])
        a0, b0 = P[j]; a1, b1 = P[j2]; along_b = abs(b1 - b0) > abs(a1 - a0)
        U.append([g(a0, b0), g(a1, b1), g(a1, b1 + .02), g(a0, b0 + .02)]); C.append((1., 0., tone, 0. if along_b == (grain == "b") else 1.))
    m.add(V, F, mat_, U, False, C)


def box(m, c, s, mat_=IRON, tone=.5, R=None):
    c = np.array(c, float); s = np.array(s, float) / 2
    v = np.array([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)], float) * s
    V = v @ (R.T if R is not None else np.eye(3)) + c
    F = [[0, 1, 3, 2], [4, 6, 7, 5], [0, 4, 5, 1], [2, 3, 7, 6], [0, 2, 6, 4], [1, 5, 7, 3]]
    m.add(V, F, mat_, [[(0, 0), (1, 0), (1, 1), (0, 1)]] * 6, False, (1., 0., tone, 0.))


FLAT = None   # unbevelled parts (nails, sarking, shingles): joined after the bevel, saves ~60k triangles


def nail(m, p, n, r=.7):
    m = FLAT if FLAT is not None else m
    n = np.array(n, float); u, v = _axes(n, (0, 0, 1) if abs(n[2]) < .9 else (1, 0, 0))
    box(m, np.array(p, float) + n * .25, (1.4, 1.4, .5), IRON, R=np.column_stack([u, v, n]))


def bolt(m, p, n):
    p, n = np.array(p, float), np.array(n, float)
    cyl(m, p, p + n * .4, 2.6, IRON, 8); cyl(m, p + n * .4, p + n * 1.6, 1.6, IRON, 6)
    m.fc.extend([(1., 0., .5, 0.)] * (len(m.f) - len(m.fc)))


def stone(m, c, s, seed):
    """Rough stone pad: a box with jittered corners."""
    r = np.random.default_rng(abs(int(seed))); c = np.array(c, float); s = np.array(s, float) / 2
    v = np.array([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)], float) * s
    v[:, :2] *= 1 + r.uniform(-.08, .08, (8, 2)); v[v[:, 2] > 0, 2] += r.uniform(-1.2, 1.2, 4); v[v[:, 2] > 0, :2] *= .9
    F = [[0, 1, 3, 2], [4, 6, 7, 5], [0, 4, 5, 1], [2, 3, 7, 6], [0, 2, 6, 4], [1, 5, 7, 3]]
    m.add(v + c, F, STONE, None, False, (1., 0., .5, 0.))


def roof_z(y):
    """Top of the rafters at side distance y."""
    return RIDGE - PITCH * abs(y)


def sync(m):
    """Faces added through helpers that bypass HB.add's colour (cyl/tube in common) get a neutral colour."""
    m.fc.extend([(1., 0., .5, 0.)] * (len(m.f) - len(m.fc)))


# ================================================================ parts
def foundation(m):
    for x in (FX0 + 8, -90., 80., FX1 - 8):
        for y in (-FY + 8, FY - 8):
            stone(m, (x, y, 3), (34, 32, 12), int(abs(x) * 7 + y))
    for x, y in PORCH_POSTS: stone(m, (x, y, 4), (36, 36, 14), int(abs(x) + y * 3))
    for i in range(32):                                                   # floor boards along X, under the sole plates too
        y = -FY - 2 + 10.25 + 20.5 * i; proud = RNG.uniform(0, .5) if RNG.random() < .3 else 0
        timber(m, (FX0 - 2, y, 6 + proud), (FX1 + 2, y, 6 + proud), 19.8, 4, ch=.8, tone=RNG.uniform(.55, .78))
    for x in (FX0 - 4, FX1 + 4):                                          # sole plates, proud of the cladding as a drip
        for (y0, y1) in ((-FY - 4, DOOR[0] - 4), (DOOR[1] + 4, FY + 4)) if x < 0 else ((-FY - 4, FY + 4),):
            timber(m, (x + (3 if x < 0 else -3), y0, sum(SOLE) / 2), (x + (3 if x < 0 else -3), y1, sum(SOLE) / 2), 16, SOLE[1] - SOLE[0], ch=1.5, tone=FRAME - .05)
    for y in (-FY - 4, FY + 4):
        timber(m, (FX0 - 4, y + (3 if y < 0 else -3), sum(SOLE) / 2), (FX1 + 4, y + (3 if y < 0 else -3), sum(SOLE) / 2), 16, SOLE[1] - SOLE[0], ch=1.5, tone=FRAME - .05)


def threshold(m):
    timber(m, (FX0 - 9, DOOR[0] - 6, 10), (FX0 - 9, DOOR[1] + 6, 10), 22, 8, ch=1.8, tone=OAK - .1)


def frame(m):
    for x in (FX0 + 8, FX1 - 8):
        for y in (-FY + 8, FY - 8): post(m, x, y, SOLE[1], PLATE[1], 16, 2.5)
    for name, (o, out, al, (s0, s1)) in WALLS.items():
        inn = o - out * DEPTH / 2; ops = OPENINGS[name]
        plate_z = sum(PLATE) / 2
        timber(m, inn + al * (s0 + 4) + [0, 0, plate_z], inn + al * (s1 - 4) + [0, 0, plate_z], DEPTH + 2, PLATE[1] - PLATE[0], ch=2., tone=FRAME)
        sts = [s for s in np.arange(s0 + 16 + 30, s1 - 16, 58.)]
        edges = []
        for (a0, a1, z0, z1) in ops:
            edges += [a0 - 3, a1 + 3]
            for s in (a0 - 3, a1 + 3): timber(m, inn + al * s + [0, 0, SOLE[1]], inn + al * s + [0, 0, PLATE[0]], 6, DEPTH, up=-out, tone=FRAME + .04)
            timber(m, inn + al * (a0 - 6) + [0, 0, z1 + 8], inn + al * (a1 + 6) + [0, 0, z1 + 8], DEPTH, 14, ch=1.8, tone=FRAME)      # header
            if z0 > FLOOR + 1:
                timber(m, inn + al * a0 + [0, 0, z0 - 4], inn + al * a1 + [0, 0, z0 - 4], DEPTH, 7, ch=1., tone=FRAME + .04)     # rough sill
                for s in np.arange(a0 + 25, a1 - 10, 45): timber(m, inn + al * s + [0, 0, SOLE[1]], inn + al * s + [0, 0, z0 - 8], 5, DEPTH, up=-out, tone=FRAME + .04)
            for s in np.arange(a0 + 25, a1 - 10, 45): timber(m, inn + al * s + [0, 0, z1 + 15], inn + al * s + [0, 0, PLATE[0]], 5, DEPTH, up=-out, tone=FRAME + .04)
        studs = [s for s in sts if all(not (a0 - 14 < s < a1 + 14) for a0, a1, _, _ in ops)]
        for s in studs: timber(m, inn + al * s + [0, 0, SOLE[1]], inn + al * s + [0, 0, PLATE[0]], 5, DEPTH, up=-out, tone=FRAME + .04)
        marks = sorted([s0 + 16] + studs + edges + [s1 - 16])
        for a, b in zip(marks[:-1], marks[1:]):                           # noggins half way up, not across openings
            mid = (a + b) / 2
            if b - a > 12 and all(not (a0 - 4 < mid < a1 + 4 and z0 < 128 < z1 + 16) for a0, a1, z0, z1 in ops):
                timber(m, inn + al * (a + 3) + [0, 0, 128], inn + al * (b - 3) + [0, 0, 128], DEPTH - 1, 6, tone=FRAME + .04)
    for x in (FX0 + 6, -90., 80., FX1 - 6):                               # tie beams and king posts
        timber(m, (x, -FY + 2, 244), (x, FY - 2, 244), 12, 17, ch=2.5, tone=FRAME - .04)
        timber(m, (x, 0, 252), (x, 0, RIDGE - 26), 10, 10, up=(1, 0, 0), ch=1.5, tone=FRAME - .04)
        for s in (-1, 1): timber(m, (x, s * 4, 258), (x, s * 120, roof_z(120) - 22), 7, 9, up=(1, 0, 0), ch=1.2, tone=FRAME)  # struts
        for s in (-1, 1): bolt(m, (x - 6, s * 300, 244), (-1, 0, 0))


def cladding(m):
    H, EX = 24., 19.5                                                      # board height, exposure
    for name, (o, out, al, (s0, s1)) in WALLS.items():
        rows = int((PLATE[1] - 16) / EX) + 1
        studs = [s for s in np.arange(s0 + 46, s1 - 16, 58.)]
        for r in range(rows):
            zb = 14 + r * EX; zt = min(zb + H, PLATE[1] + 6); h = zt - zb
            if h < 8: break
            cuts = [(a0, a1) for a0, a1, z0, z1 in OPENINGS[name] if zt > z0 + 1 and zb < z1 + 7]
            pieces, a = [], s0 - 2
            for a0, a1 in sorted(cuts): pieces.append((a, a0 - 1)); a = a1 + 1
            pieces.append((a, s1 + 2))
            for p0, p1 in pieces:
                if p1 - p0 < 4: continue
                proud = RNG.uniform(.4, 1.1) if RNG.random() < .18 else RNG.uniform(0, .25)
                bow = RNG.uniform(.6, 1.6) if (RNG.random() < .14 and p1 - p0 > 120) else 0.
                tone = PINE + RNG.uniform(-.24, .12)
                sec = [(1.2 + proud, -h / 2), (4.6 + proud, -h / 2), (1.3 + proud, h / 2), (0, h / 2)]
                base = o + al * 0 + [0, 0, (zb + zt) / 2 + RNG.uniform(-.3, .3)]
                prism(m, base + al * p0, base + al * p1, sec, out, (0, 0, 1), tone, bow=bow, seg=4 if bow else 1, bow_dir=out, twist=RNG.uniform(-.004, .004))
                for s in studs:
                    if p0 + 4 < s < p1 - 4: nail(m, o + al * s + out * (3.8 + proud) + [0, 0, zb + 5], out)
        for s in (s0, s1):                                                 # corner boards over the board ends
            d = 1 if s == s1 else -1
            timber(m, o + al * (s + d * 1) + out * 4.6 + [0, 0, 14], o + al * (s + d * 1) + out * 4.6 + [0, 0, PLATE[1] + 4], 13, 2.6, up=out, ch=.6, tone=PINE - .2)


def opening_trim(m, name, op, door=False):
    o, out, al, _ = WALLS[name]; a0, a1, z0, z1 = op
    inn = -out
    face = o + out * 4.4                                                   # outside face of the boards
    for s in (a0, a1):                                                     # linings across the wall thickness
        d = -1 if s == a0 else 1
        slab(m, [(-1, z0), (DEPTH + 6, z0), (DEPTH + 6, z1 + 2), (-1, z1 + 2)], o + al * (s + d * 0), inn, (0, 0, 1), al * d, 2.4, tone=PINE - .05)
    slab(m, [(-1, a0), (DEPTH + 6, a0), (DEPTH + 6, a1), (-1, a1)], o + [0, 0, z1 + 2], inn, al, (0, 0, 1), 2.4, tone=PINE - .05, grain="a")
    for s in (a0, a1):                                                     # architraves
        d = -1 if s == a0 else 1
        timber(m, face + al * (s + d * 5) + [0, 0, z0 - (0 if door else 9)], face + al * (s + d * 5) + [0, 0, z1 + 9], 10, 2.4, up=out, ch=.8, tone=FRAME + .1)
    timber(m, face + al * (a0 + a1) / 2 + [0, 0, z1 + 9] + out * .4, face + al * (a0 + a1) / 2 + [0, 0, z1 + 9] + out * .4 + al * 0.01, 1, 1) if False else None
    timber(m, face + al * (a0 - 12) + [0, 0, z1 + 14], face + al * (a1 + 12) + [0, 0, z1 + 14], 4, 11, up=out, ch=1., tone=FRAME + .05)       # head
    timber(m, face + al * (a0 - 14) + [0, 0, z1 + 20.5] + out * 1.5, face + al * (a1 + 14) + [0, 0, z1 + 20.5] + out * 1.5, 7, 2.5, up=out, ch=.6, tone=FRAME)  # drip cap
    if not door:
        R = np.column_stack([al, out, np.array([0, 0, 1.])])
        sill_c = o + out * 3 + [0, 0, z0 - 2]
        prism(m, sill_c + al * (a0 - 16), sill_c + al * (a1 + 16), [(-4, -2.5), (9, -1.5), (9, 1.), (-4, 2.5)], out, (0, 0, 1), OAK)   # sloped sill with horns
        timber(m, o - out * (DEPTH + 4) + al * (a0 - 6) + [0, 0, z0 + 1], o - out * (DEPTH + 4) + al * (a1 + 6) + [0, 0, z0 + 1], 12, 3, up=(0, 0, 1), ch=.8, tone=PINE - .1)  # window board
        mid = o - out * 3
        for s in (a0 + 3, a1 - 3): timber(m, mid + al * s + [0, 0, z0], mid + al * s + [0, 0, z1], 6, 6, up=out, ch=.8, tone=FRAME + .12)   # sash
        for z in (z0 + 3, z1 - 3): timber(m, mid + al * a0 + [0, 0, z], mid + al * a1 + [0, 0, z], 6, 6, up=out, ch=.8, tone=FRAME + .12)
        timber(m, mid + al * (a0 + a1) / 2 + [0, 0, z0 + 4], mid + al * (a0 + a1) / 2 + [0, 0, z1 - 4], 3, 4, up=out, tone=FRAME + .12)  # glazing bars
        timber(m, mid + al * (a0 + 4) + [0, 0, (z0 + z1) / 2], mid + al * (a1 - 4) + [0, 0, (z0 + z1) / 2], 3, 4, up=out, tone=FRAME + .12)
        g = mid + out * .2; P = [g + al * a0 + [0, 0, z0], g + al * a1 + [0, 0, z0], g + al * a1 + [0, 0, z1], g + al * a0 + [0, 0, z1]]
        m.add(P, [[0, 1, 2, 3]], GLASS, [[(0, 0), (1, 0), (1, 1), (0, 1)]], False, (1., 0., .5, 0.))


def door(m):
    """Ledged and braced, standing open outwards ~100 degrees on two strap hinges; worn brass ring pull."""
    a0, a1, z0, z1 = DOOR; W, Hd = a1 - a0 - 2, z1 - z0 - 3
    hinge = np.array([FX0 - 4.5, a1 - 1, 0.])
    ang = math.radians(100)
    d = np.array([-math.sin(ang), -math.cos(ang), 0.])                     # from the hinge to the latch edge (closed: -Y)
    n = np.array([-math.cos(ang), math.sin(ang), 0.])                       # outer face normal (closed: -X)
    up = np.array([0, 0, 1.])
    def P(s, z, off=0.): return hinge + d * s + up * z + n * off
    bw = W / 6
    for i in range(6):                                                     # face boards
        s0 = i * bw + .3; s1 = (i + 1) * bw - .3; zz = z0 + 1.5 + RNG.uniform(-.3, .3)
        slab(m, [(s0, zz), (s1, zz), (s1, zz + Hd), (s0, zz + Hd)], hinge, d, up, n, 3.0, tone=FRAME + .08 + RNG.uniform(-.04, .04))
    for z in (z0 + 22, z0 + Hd / 2, z0 + Hd - 22):                         # ledges (inner face)
        timber(m, P(4, z, -1.4), P(W - 4, z, -1.4), 12, 2.8, up=-n, ch=.8, tone=FRAME + .02)
    for za, zb in ((z0 + 22, z0 + Hd / 2), (z0 + Hd / 2, z0 + Hd - 22)):     # braces rise away from the hinge
        timber(m, P(10, za + 6, -1.4), P(W - 10, zb - 6, -1.4), 11, 2.6, up=-n, ch=.8, tone=FRAME + .02)
    for z in (z0 + 22, z0 + Hd - 22):                                      # strap hinges on the outer face, pintles on the jamb
        box(m, P(30, z, 3.3), (4.6, .7, 60), IRON, R=np.column_stack([up, n, d]))
        box(m, P(58, z, 3.3), (6, .7, 7), IRON, R=np.column_stack([up, n, d]))
        for s in (8, 22, 38, 56): nail(m, P(s, z, 3.6), n)
        cyl(m, hinge + up * (z - 5), hinge + up * (z + 5), 1.4, IRON, 8); sync(m)
        box(m, hinge + up * z + np.array([-2.5, 2.5, 0]), (5, 5, 3), IRON)
    zr = z0 + 100                                                          # ring pull, worn bright where the hand goes
    box(m, P(W - 10, zr, 3.6), (9, .8, 12), IRON, R=np.column_stack([up, n, d]))
    tube(m, [P(W - 10 + 4.5 * math.sin(t), zr - 5.5 - 4.5 * math.cos(t), 5.2) for t in np.linspace(0, 2 * math.pi, 13)], .8, BRASS, 6, caps=False); sync(m)
    tube(m, [P(W - 10, zr - 1, 3.9), P(W - 10, zr - 1, 5.6)], .9, IRON, 6); sync(m)
    timber(m, P(W - 2, zr + 14, -2), P(W - 22, zr + 14, -2), 2, 2.2, up=-n, tone=.5, mat_=IRON)  # latch bar inside


def front_porch(m):
    for x, y in PORCH_POSTS: post(m, x, y, 10, PLATE[1], 15, 2.5, FRAME - .03)
    for y in (-FY + 8, FY - 8):                                            # porch plates carry the rafters out to the porch beam
        timber(m, (ROOF_X[0] + 6, y, 244), (FX0 + 16, y, 244), 12, 16, ch=2., tone=FRAME - .03)
    timber(m, (PORCH_POSTS[0][0], -FY - 4, 243), (PORCH_POSTS[0][0], FY + 4, 243), 13, 17, ch=2.5, tone=FRAME - .06)   # porch tie
    for x, y in PORCH_POSTS:
        s = 1 if y < 0 else -1
        timber(m, (x, y, 188), (x, y + s * 56, 244), 8, 8, up=(1, 0, 0), ch=1.2, tone=FRAME)       # knee braces
        timber(m, (x, y, 188), (x + 56, y, 236), 8, 8, up=(0, 1, 0), ch=1.2, tone=FRAME)
        bolt(m, (x - 7.5, y, 196), (-1, 0, 0)); bolt(m, (x - 7.5, y + s * 48, 240), (-1, 0, 0))


def roof(m):
    xs = list(np.arange(ROOF_X[0] + 4, ROOF_X[1] - 2, 54.))
    for x in xs:                                                           # rafters; tails past the eaves show their cut ends
        for s in (-1, 1):
            y0, y1 = s * 5, s * EAVE_Y
            a, b = np.array([x, y0, roof_z(y0) - 7.]), np.array([x, y1, roof_z(y1) - 7.])
            tt = b - a; tt /= np.linalg.norm(tt); nrm = np.cross(tt, (1, 0, 0)) * s
            prism(m, a, b, rect(7, 14, 1.6), (1, 0, 0), nrm if nrm[2] > 0 else -nrm, FRAME - .02)
    timber(m, (ROOF_X[0] - 2, 0, RIDGE - 13), (ROOF_X[1] + 2, 0, RIDGE - 13), 11, 22, ch=2.5, tone=FRAME - .06)     # ridge beam
    for s in (-1, 1):                                                      # sarking: the roof's underside, boards running along X
        dy = 18.6; k = int((EAVE_Y - 4) / dy)
        slope = np.array([0, s * 1., -PITCH]); slope /= np.linalg.norm(slope); nrm = np.cross((1, 0, 0), slope) * (-s)
        if nrm[2] < 0: nrm = -nrm
        for i in range(k):
            yc = s * (6 + dy * (i + .5)); zc = roof_z(yc) + .8; xa, xb = ROOF_X[0] - 6, ROOF_X[1] + 6
            split = RNG.uniform(-200, 200)
            for p0, p1 in ((xa, split - .3), (split + .3, xb)):
                prism(FLAT, (p0, yc, zc), (p1, yc, zc), [(-9.1, -1), (9.1, -1), (9.1, 1), (-9.1, 1)], slope, nrm, PINE - .18)
        # shingles in courses, butts down the slope, each a little different
        exp_, Ls = 19., 40.
        rows = int((EAVE_Y + 4) / exp_)
        for r in range(rows + 1):
            yb = s * (EAVE_Y + 3 - r * exp_)
            if abs(yb) < 10: break
            x = ROOF_X[0] - 8 + (r % 2) * 11
            while x < ROOF_X[1] + 8:
                w = RNG.uniform(16, 30); x1 = min(x + w, ROOF_X[1] + 8)
                L = min(Ls, abs(yb) - 2); ytop = yb - s * L
                lift = RNG.uniform(0, .8); tw = RNG.uniform(-.012, .012)
                zb, zt = roof_z(yb) + 2.6 + 1.3 + lift, roof_z(ytop) + 2.6 + .5
                butt = np.array([(x + x1) / 2, yb, zb]); tip = np.array([(x + x1) / 2, ytop, zt])
                prism(FLAT, butt, tip, [(-(x1 - x) / 2 + .35, -1.1), ((x1 - x) / 2 - .35, -1.1), ((x1 - x) / 2 - .35, 1.1), (-(x1 - x) / 2 + .35, 1.1)],
                      (1, 0, 0), nrm, GREY + RNG.uniform(-.05, .1), twist=tw)
                x = x1 + .5
        for xb in ROOF_X:                                                  # barge boards along the gable edges
            d = -1 if xb == ROOF_X[0] else 1
            a = np.array([xb + d * 8, s * (EAVE_Y + 3), roof_z(EAVE_Y + 3) - 3]); b = np.array([xb + d * 8, s * 3, RIDGE - 3])
            prism(m, a, b, rect(3.2, 24, 1.), (1, 0, 0), nrm, FRAME - .05)
    for s in (-1, 1):                                                      # ridge cap boards
        prism(m, (ROOF_X[0] - 10, s * 9, RIDGE + 7), (ROOF_X[1] + 10, s * 9, RIDGE + 7), [(-10, -1.4), (10, -1.4), (10, 1.4), (-10, 1.4)],
              (0, s * math.cos(.35), -math.sin(.35)), (0, s * math.sin(.35), math.cos(.35)), GREY - .03)
    # stove pipe flashing (pipe from SM_Home_Stove at (200,235) passes here)
    zf = roof_z(235) + 5.5; nrm = np.array([0, PITCH, 1.]); nrm /= np.linalg.norm(nrm)
    box(m, (200, 235, zf), (46, 46, 1.2), IRON, R=np.column_stack([(1, 0, 0), np.cross(nrm, (1, 0, 0)), nrm]))
    cyl(m, (200, 235, zf - 2), (200, 235, zf + 12), 9.5, IRON, 12); sync(m)


def gables(m):
    for x, out in ((FX0, -1.), (FX1, 1.)):                                 # board-and-batten gable ends
        z0 = PLATE[1] + 1; w = 22.
        for i in range(-int(FY / w), int(FY / w) + 1):
            y0, y1 = i * w - w / 2 + .3, i * w + w / 2 - .3
            if y1 < -FY or y0 > FY: continue
            y0, y1 = max(y0, -FY), min(y1, FY)
            top0, top1 = roof_z(y0) - 15, roof_z(y1) - 15
            if min(top0, top1) <= z0 + 2: continue
            pts = [(y0, z0), (y1, z0), (y1, top1)] + ([(0, roof_z(0) - 15)] if y0 < 0 < y1 else []) + [(y0, top0)]
            slab(m, pts, (x + out * 1.5, 0, 0), (0, 1, 0), (0, 0, 1), (out, 0, 0), 2.2, tone=PINE - .08)
            if i % 1 == 0 and y1 < FY - 3:                                  # battens over the joints
                yb = y1 + .3; zt = roof_z(yb) - 17
                if zt > z0 + 6: timber(m, (x + out * 4.6, yb, z0), (x + out * 4.6, yb, zt), 5, 2.2, up=(out, 0, 0), ch=.6, tone=PINE - .2)
    # the HOME board over the porch, on the front gable
    slab(m, [(-56, 274), (56, 274), (56, 298), (-56, 298)], (FX0 - 6.5, 0, 0), (0, 1, 0), (0, 0, 1), (-1, 0, 0), 3, tone=OAK)
    for y in (-48, 48): nail(m, (FX0 - 9.5, y, 286), (-1, 0, 0))


def build_mesh(m):
    foundation(m); threshold(m); frame(m); cladding(m)
    for name, ops in OPENINGS.items():
        for op in ops: opening_trim(m, name, op, door=(name == "front" and op == DOOR))
    door(m); front_porch(m); roof(m); gables(m); sync(m)


# ================================================================ build + bake
def bake(ob):
    """After the bevel: R damp (outside, low down), G wear (narrow bevel/chamfer faces; threshold, floor path, ring pull)."""
    import bmesh
    me = ob.data; bm = bmesh.new(); bm.from_mesh(me); bm.faces.ensure_lookup_table()
    narrow = []
    for f in bm.faces:
        per = sum(e.calc_length() for e in f.edges)
        narrow.append(f.calc_area() / (per / 2 + 1e-9) * 100 < 1.4)
    bm.free()
    attr = me.color_attributes["Col"]; col = np.zeros(len(me.loops) * 4, np.float32); attr.data.foreach_get("color", col); col = col.reshape(-1, 4)
    V = np.array([v.co for v in me.vertices]) * 100; V[:, 1] *= -1                       # back to Unreal cm
    hsh = lambda p: (np.sin(p @ np.array([12.9898, 78.233, 37.719])) * 43758.5453) % 1.0
    noise = hsh(np.round(V / 7.0, 0)); fine = hsh(np.round(V, 1))
    slots = [s.material.name if s.material else "" for s in ob.material_slots]
    for poly in me.polygons:
        if slots[poly.material_index] not in (HW, BRASS): continue
        c = np.array(poly.center) * 100; c[1] *= -1; nz = poly.normal[2]
        outside = c[0] < FX0 - 1 or c[0] > FX1 + 1 or abs(c[1]) > FY + 1
        for li in poly.loop_indices:
            vi = me.loops[li].vertex_index; p = V[vi]
            damp = math.exp(-max(p[2] - 2, 0) / (30 if outside else 9)) * (.55 + .45 * noise[vi])
            if slots[poly.material_index] == HW and p[2] > 200 and outside and nz > .5: damp = max(damp, .25 * noise[vi])   # rain-darkened shingles
            col[li, 0] = 1 - .85 * damp
            wear = (.35 + .65 * fine[vi]) * (.8 if narrow[poly.index] else 0)
            if FX0 - 20 < p[0] < FX0 + 2 and abs(p[1]) < 48 and p[2] < 14 and nz > .5: wear = max(wear, .7 + .3 * fine[vi] - abs(p[1]) / 90)   # threshold
            if FX0 < p[0] < 120 and abs(p[1] + p[0] * .5 * (p[0] > 0)) < 60 and p[2] < 11 and nz > .5: wear = max(wear, .55 * (1 - abs(p[1] + p[0] * .5 * (p[0] > 0)) / 60) * (.6 + .4 * noise[vi]))   # floor path to the bed
            if slots[poly.material_index] == BRASS: wear = 1.
            col[li, 1] = min(wear, 1.)
    attr.data.foreach_set("color", col.ravel())


def preview_wood():
    """Blender stand-in for M_HutWood: texture x stock tint x damp, lighter on wear, darker on end grain."""
    m = bpy.data.materials.get(HW + "_prev") or bpy.data.materials.new(HW + "_prev"); m.use_nodes = True
    nt = m.node_tree; nt.nodes.clear(); out = nt.nodes.new("ShaderNodeOutputMaterial"); b = nt.nodes.new("ShaderNodeBsdfPrincipled"); nt.links.new(b.outputs[0], out.inputs[0])
    import os
    tex = nt.nodes.new("ShaderNodeTexImage"); p = os.path.join(common.TEX, "T_Wood_BC.png"); tex.image = bpy.data.images.load(p, check_existing=True)
    vc = nt.nodes.new("ShaderNodeVertexColor"); vc.layer_name = "Col"; sp = nt.nodes.new("ShaderNodeSeparateColor"); nt.links.new(vc.outputs[0], sp.inputs[0])
    ramp = nt.nodes.new("ShaderNodeValToRGB"); nt.links.new(sp.outputs[2], ramp.inputs[0]); e = ramp.color_ramp.elements
    e[0].position, e[0].color = .05, (.42, .4, .37, 1); e[1].position, e[1].color = .85, (1.12, 1.0, .82, 1)
    mid = e.new(.36); mid.color = (.42, .27, .17, 1)
    mul = nt.nodes.new("ShaderNodeMix"); mul.data_type = "RGBA"; mul.blend_type = "MULTIPLY"; mul.inputs[0].default_value = 1
    nt.links.new(tex.outputs[0], mul.inputs[6]); nt.links.new(ramp.outputs[0], mul.inputs[7])
    damp = nt.nodes.new("ShaderNodeMapRange"); damp.inputs[3].default_value = .4; nt.links.new(sp.outputs[0], damp.inputs[0])
    dm = nt.nodes.new("ShaderNodeMix"); dm.data_type = "RGBA"; dm.blend_type = "MULTIPLY"; dm.inputs[0].default_value = 1
    nt.links.new(mul.outputs[2], dm.inputs[6]); cc = nt.nodes.new("ShaderNodeCombineColor"); [nt.links.new(damp.outputs[0], cc.inputs[i]) for i in range(3)]; nt.links.new(cc.outputs[0], dm.inputs[7])
    endg = nt.nodes.new("ShaderNodeMix"); endg.data_type = "RGBA"; endg.inputs[7].default_value = (.2, .12, .07, 1); nt.links.new(dm.outputs[2], endg.inputs[6])
    ea = nt.nodes.new("ShaderNodeMath"); ea.operation = "MULTIPLY"; ea.inputs[1].default_value = .55; nt.links.new(vc.outputs[1], ea.inputs[0]); nt.links.new(ea.outputs[0], endg.inputs[0])
    wr = nt.nodes.new("ShaderNodeMix"); wr.data_type = "RGBA"; wr.blend_type = "SCREEN"; wr.inputs[7].default_value = (.5, .4, .3, 1); nt.links.new(endg.outputs[2], wr.inputs[6])
    wa = nt.nodes.new("ShaderNodeMath"); wa.operation = "MULTIPLY"; wa.inputs[1].default_value = .6; nt.links.new(sp.outputs[1], wa.inputs[0]); nt.links.new(wa.outputs[0], wr.inputs[0])
    nt.links.new(wr.outputs[2], b.inputs["Base Color"]); b.inputs["Roughness"].default_value = .72
    return m


def build(name="SM_Home_Hut", pivot="", note=""):
    import bmesh
    global FLAT
    FLAT = HB(); m = HB(); build_mesh(m); sync(m); sync(FLAT)
    assert len(m.fc) == len(m.f), (len(m.fc), len(m.f))
    ob = colour_mesh(m, name)
    return finish_hut(ob, m, name)


def colour_mesh(m, name):
    import bmesh
    ob = m.build(name, 0, 1, weighted=False)
    me = ob.data
    if len(me.polygons) != len(m.fc):
        print("HUT: polygon count changed in validate", len(me.polygons), len(m.fc))
    attr = me.color_attributes.new("Col", "FLOAT_COLOR", "CORNER"); me.color_attributes.active_color = attr
    col = np.ones((len(me.loops), 4), np.float32)
    for poly in me.polygons:
        c = m.fc[poly.index] if poly.index < len(m.fc) else (1, 0, .5, 0)
        for li in poly.loop_indices: col[li] = c
    attr.data.foreach_set("color", col.ravel())
    bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=.00005)
    glass = {k for k, s in enumerate(m.slots) if s == GLASS}
    bmesh.ops.recalc_face_normals(bm, faces=[f for f in bm.faces if f.material_index not in glass]); bm.to_mesh(me); bm.free()
    return ob


def finish_hut(ob, m, name):
    finish(ob, .4, 1)
    fl = colour_mesh(FLAT, name + "_flat"); finish(fl, 0, 1)
    common.join(ob, fl); ob.name = name; ob.data.name = name
    bake(ob)
    for s in ob.material_slots:                                            # preview look in Blender only; the FBX keeps the slot name
        if s.material and s.material.name == HW: pass
    return ob
