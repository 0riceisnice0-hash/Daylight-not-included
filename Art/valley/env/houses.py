"""VALLEY ENV: fictional Norwegian painted-timber building kit (Rjukan-style workers' houses, shed, market stall).
run: D:/blender/blender.exe -b -P Art/valley/env/houses.py [-- NameFilter ...]      (filter = substring of the mesh name)

Meshes (each in _N naturalistic and _S calm/simplified, same footprint and silhouette):
  SM_VH_HouseA  2-storey villa 750 x 900 (X x Y), eaves 5.6 m, roof 38 deg, ridge along Y
  SM_VH_HouseB  1.5-storey 650 x 750, roof 45 deg, front gable porch
  SM_VH_Terrace 3-unit workers' terrace 800 x 1800, three front doors with canopies
  SM_VH_Shed    280 x 350 outbuilding on stone pads, plank door, stove pipe
  SM_VH_MarketHut open-fronted sales stall 300 x 400 with counter
Origin = footprint centre at ground z=0; FRONT (street side, main door) faces -X. Plinth continues 120 cm below z=0.
Unreal cm, Z up. Material slots (fixed order): M_V_Paint M_V_Trim M_V_Roof M_V_Snow M_V_Glass M_V_Stone M_V_Brick M_V_Wood M_V_Metal.
UV: 1 unit = 1 m world box projection (V = vertical on walls). Vertex colour: R grime/AO, G edge wear, B per-board random, A 1.
"""
import os, sys, math
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "scripts"))
import numpy as np
import bpy
import common
from common import MB, finish, export, tris, reset

common.EXPORT = os.path.join(common.ART, "export", "valley_env")

SLOTS = ["M_V_Paint", "M_V_Trim", "M_V_Roof", "M_V_Snow", "M_V_Glass", "M_V_Stone", "M_V_Brick", "M_V_Wood", "M_V_Metal"]
PAINT, TRIM, ROOF, SNOW, GLASS, STONE, BRICK, WOOD, METAL = SLOTS
common.FALLBACK.update({PAINT: (.42, .10, .07), TRIM: (.78, .76, .70), ROOF: (.035, .035, .04), SNOW: (.9, .93, .97),
                        GLASS: (.02, .03, .045), STONE: (.30, .29, .27), BRICK: (.36, .15, .10), WOOD: (.16, .10, .06), METAL: (.32, .33, .35)})

V = lambda *a: np.array(a if len(a) != 1 else a[0], float)
X_, Y_, Z_ = V(1, 0, 0), V(0, 1, 0), V(0, 0, 1)
CTX = {"eave": 560.}


def clip(x, a, b): return max(a, min(b, x))
def sm(x, a, b):
    t = clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def hsh(*a):
    s = math.sin(sum(v * k for v, k in zip(a, (12.9898, 78.233, 37.719, 4.581))) + 1.7) * 43758.5453
    return s - math.floor(s)


def grime(p):
    z = p[2]
    g = .30 + .70 * sm(z, -10, 170)
    ez = CTX["eave"]
    if z > ez - 100: g *= 1 - .30 * sm(z, ez - 100, ez + 10)
    return clip(g * (.9 + .1 * hsh(round(p[0] / 15), round(p[1] / 15), round(z / 15))), 0, 1)


class G(MB):
    def __init__(s, var):
        super().__init__(); s.cols = []; s.var = var
        for m in SLOTS: s.slot(m)

    def face(s, pts, mat, hint, wear=.15, rnd=.5, smooth=False):
        P = [np.asarray(p, float) for p in pts]; n = np.zeros(3); k = len(P)
        for i in range(k):
            a, b = P[i], P[(i + 1) % k]
            n += [(a[1] - b[1]) * (a[2] + b[2]), (a[2] - b[2]) * (a[0] + b[0]), (a[0] - b[0]) * (a[1] + b[1])]
        ln = np.linalg.norm(n)
        if ln < 1e-3: return
        n /= ln
        if n @ np.asarray(hint, float) > 0: P = P[::-1]       # authored faces wind clockwise-from-outside (y is mirrored on build)
        ax = int(np.argmax(np.abs(n)))
        uv = [((p[1] / 100, p[2] / 100) if ax == 0 else (p[0] / 100, p[2] / 100) if ax == 1 else (p[0] / 100, p[1] / 100)) for p in P]
        s.add(np.array(P), [list(range(k))], mat, [uv], smooth)
        s.cols.append([(grime(p), wear, rnd, 1.) for p in P])


def extrude(g, prof, org, u, v, w, length, mat, skip=(), wear=.15, rnd=.5, matfn=None):
    prof = [tuple(map(float, p)) for p in prof]; n = len(prof)
    if sum(prof[i][0] * prof[(i + 1) % n][1] - prof[(i + 1) % n][0] * prof[i][1] for i in range(n)) < 0: prof = prof[::-1]
    org, u, v, w = V(org), V(u), V(v), V(w)
    P0 = [org + u * a + v * b for a, b in prof]; P1 = [p + w * length for p in P0]
    sk = lambda h: any(h @ V(d) / (np.linalg.norm(d) + 1e-9) > .95 for d in skip)
    pick = lambda h: matfn(h) if matfn else mat
    for i in range(n):
        j = (i + 1) % n; dx, dy = prof[j][0] - prof[i][0], prof[j][1] - prof[i][1]
        if abs(dx) + abs(dy) < 1e-4: continue
        h = u * dy - v * dx; h = h / np.linalg.norm(h)
        if sk(h): continue
        g.face([P0[i], P0[j], P1[j], P1[i]], pick(h), h, wear, rnd)
    for pts, h in ((P0, -w), (P1, w)):
        if not sk(h): g.face(pts, pick(h), h, wear, rnd)


def box(g, c, s, mat, skip=(), wear=.15, rnd=.5, matfn=None):
    c, s = V(c), V(s)
    if min(s) < .05: return
    extrude(g, [(-s[1] / 2, -s[2] / 2), (s[1] / 2, -s[2] / 2), (s[1] / 2, s[2] / 2), (-s[1] / 2, s[2] / 2)],
            (c[0] - s[0] / 2, c[1], c[2]), Y_, Z_, X_, s[0], mat, skip, wear, rnd, matfn)


def beam(g, p0, p1, wd, ht, mat, up=(0, 0, 1), skip=(), wear=.4, rnd=.5, n=0):
    p0, p1 = V(p0), V(p1); w = p1 - p0; L = np.linalg.norm(w); w = w / L
    u = np.cross(up, w)
    if np.linalg.norm(u) < 1e-5: u = np.cross((1, 0, 0), w)
    u = u / np.linalg.norm(u); v = np.cross(w, u)
    if n: prof = [(wd / 2 * math.cos(2 * math.pi * (k + .5) / n), ht / 2 * math.sin(2 * math.pi * (k + .5) / n)) for k in range(n)]
    else: prof = [(-wd / 2, -ht / 2), (wd / 2, -ht / 2), (wd / 2, ht / 2), (-wd / 2, ht / 2)]
    extrude(g, prof, p0, u, v, w, L, mat, skip, wear, rnd)


class Wl:
    def __init__(s, P, A, N): s.P, s.A, s.N = V(P), V(A), V(N)
    def pt(s, a, z, o=0.): return s.P + s.A * a + Z_ * z + s.N * o


def wbox(g, wl, a0, a1, z0, z1, o0, o1, mat, skip=(), wear=.5, rnd=.5):
    if a1 < a0: a0, a1 = a1, a0
    if a1 - a0 < .05 or z1 - z0 < .05 or abs(o1 - o0) < .05: return
    extrude(g, [(0, 0), (a1 - a0, 0), (a1 - a0, z1 - z0), (0, z1 - z0)], wl.pt(a0, z0, o0), wl.A, Z_, wl.N, o1 - o0, mat, skip, wear, rnd)


def wprof(g, wl, prof, o0, o1, mat, skip=(), wear=.3, rnd=.5, matfn=None):
    extrude(g, prof, wl.pt(0, 0, o0), wl.A, Z_, wl.N, o1 - o0, mat, skip, wear, rnd, matfn)


# ------------------------------------------------------------------ openings
def O(g, kind, a, z0, w, h, panes=2):
    fw = 9 if g.var == "N" else 11
    o = dict(kind=kind, a=a, z0=z0, w=w, h=h, panes=panes, a0=a - w / 2, a1=a + w / 2, z1=z0 + h)
    o["blk"] = (o["a0"] - fw - 3, o["a1"] + fw + 3, -1e9, o["z1"] + fw + 6) if kind in ("door", "sdoor") else \
               (o["a0"] - fw - 5, o["a1"] + fw + 5, z0 - 20, o["z1"] + fw + 6)
    return o


def reveals(g, wl, o, depth, mat=TRIM, bottom=True):
    a0, a1, z0, z1 = o["a0"], o["a1"], o["z0"], o["z1"]
    for pts, h in (([wl.pt(a0, z0), wl.pt(a0, z1), wl.pt(a0, z1, -depth), wl.pt(a0, z0, -depth)], wl.A),
                   ([wl.pt(a1, z0), wl.pt(a1, z1), wl.pt(a1, z1, -depth), wl.pt(a1, z0, -depth)], -wl.A),
                   ([wl.pt(a0, z1), wl.pt(a1, z1), wl.pt(a1, z1, -depth), wl.pt(a0, z1, -depth)], -Z_)) + \
                  ((([wl.pt(a0, z0), wl.pt(a1, z0), wl.pt(a1, z0, -depth), wl.pt(a0, z0, -depth)], Z_),) if bottom else ()):
        g.face(pts, mat, h, .5, .5)


def interior(g, wl, o, d0, depth):
    """Closed dark box behind the glass."""
    a0, a1, z0, z1 = o["a0"], o["a1"], o["z0"], o["z1"]; d1 = d0 + depth
    for pts, h in (([wl.pt(a0, z0, -d0), wl.pt(a0, z1, -d0), wl.pt(a0, z1, -d1), wl.pt(a0, z0, -d1)], wl.A),
                   ([wl.pt(a1, z0, -d0), wl.pt(a1, z1, -d0), wl.pt(a1, z1, -d1), wl.pt(a1, z0, -d1)], -wl.A),
                   ([wl.pt(a0, z1, -d0), wl.pt(a1, z1, -d0), wl.pt(a1, z1, -d1), wl.pt(a0, z1, -d1)], -Z_),
                   ([wl.pt(a0, z0, -d0), wl.pt(a1, z0, -d0), wl.pt(a1, z0, -d1), wl.pt(a0, z0, -d1)], Z_),
                   ([wl.pt(a0, z0, -d1), wl.pt(a1, z0, -d1), wl.pt(a1, z1, -d1), wl.pt(a0, z1, -d1)], wl.N)):
        g.face(pts, GLASS, h, 0, .5)


def window(g, wl, o):
    N = g.var == "N"; a0, a1, z0, z1, ac = o["a0"], o["a1"], o["z0"], o["z1"], o["a"]
    gl = 11 if N else 8
    reveals(g, wl, o, gl)
    g.face([wl.pt(a0, z0, -gl), wl.pt(a1, z0, -gl), wl.pt(a1, z1, -gl), wl.pt(a0, z1, -gl)], GLASS, wl.N, 0, .5)
    interior(g, wl, o, gl, 40 if N else 25)
    if N:
        fw, pr = 9, 3.6
        wbox(g, wl, a0 - fw, a1 + fw, z1, z1 + fw, 0, pr, TRIM, [-wl.N])                       # head board
        wbox(g, wl, a0 - fw - 2, a1 + fw + 2, z1 + fw, z1 + fw + 2.4, 0, pr + 2.6, TRIM, [-wl.N])   # drip cap
        wbox(g, wl, a0 - fw, a0, z0, z1, 0, pr, TRIM, [-wl.N]); wbox(g, wl, a1, a1 + fw, z0, z1, 0, pr, TRIM, [-wl.N])
        wbox(g, wl, a0 - fw - 3, a1 + fw + 3, z0 - 4.5, z0, 0, 8, TRIM, [-wl.N])                # sill
        wbox(g, wl, a0 - fw - 3, a1 + fw + 3, z0 - 6.2, z0 - 4.5, 6.2, 8, TRIM, [-wl.N])        # drip lip
        wbox(g, wl, a0 - fw, a1 + fw, z0 - 17, z0 - 4.5, 0, 2.6, TRIM, [-wl.N])                 # apron
        cb = 3.8                                                                                 # casement ring
        wbox(g, wl, a0, a0 + cb, z0, z1, -6, -1.5, TRIM, [-wl.N]); wbox(g, wl, a1 - cb, a1, z0, z1, -6, -1.5, TRIM, [-wl.N])
        wbox(g, wl, a0 + cb, a1 - cb, z1 - cb, z1, -6, -1.5, TRIM, [-wl.N]); wbox(g, wl, a0 + cb, a1 - cb, z0, z0 + cb + .8, -6, -1.5, TRIM, [-wl.N])
        wbox(g, wl, ac - 1.8, ac + 1.8, z0 + cb, z1 - cb, -6, -.6, TRIM, [-wl.N])
        if o["panes"] == 4:
            zm = z0 + (z1 - z0) * .56; wbox(g, wl, a0 + cb, a1 - cb, zm - 1.8, zm + 1.8, -6, -.6, TRIM, [-wl.N])
    else:
        fw, pr = 11, 5
        wbox(g, wl, a0 - fw, a1 + fw, z1, z1 + fw, 0, pr, TRIM, [-wl.N])
        wbox(g, wl, a0 - fw, a0, z0, z1, 0, pr, TRIM, [-wl.N]); wbox(g, wl, a1, a1 + fw, z0, z1, 0, pr, TRIM, [-wl.N])
        wbox(g, wl, a0 - fw - 3, a1 + fw + 3, z0 - 7, z0, 0, 9, TRIM, [-wl.N])
        wbox(g, wl, ac - 2.5, ac + 2.5, z0, z1, -3, 0.5, TRIM, [-wl.N])
        if o["panes"] == 4:
            zm = z0 + (z1 - z0) * .56; wbox(g, wl, a0, a1, zm - 2.5, zm + 2.5, -3, .5, TRIM, [-wl.N])


def window_box(g, wl, o):
    a0, a1, z0 = o["a0"], o["a1"], o["z0"]
    wbox(g, wl, a0 - 4, a1 + 4, z0 - 30, z0 - 10, 0, 19, WOOD, [-wl.N], .5)
    for a in (a0 + 8, a1 - 8): wbox(g, wl, a - 2, a + 2, z0 - 30, z0 - 8, 0, 17, METAL, [-wl.N], .3)


def door(g, wl, o):
    N = g.var == "N"; a0, a1, z0, z1 = o["a0"], o["a1"], o["z0"], o["z1"]; ac = o["a"]
    dr = 12 if N else 8
    reveals(g, wl, o, dr, bottom=False)
    wbox(g, wl, a0, a1, z0 - 4, z0, -dr - 2, 6, WOOD, [-wl.N], .7)                                # threshold
    if N:
        fw, pr = 10, 3.8
        wbox(g, wl, a0 - fw, a0, z0, z1, 0, pr, TRIM, [-wl.N]); wbox(g, wl, a1, a1 + fw, z0, z1, 0, pr, TRIM, [-wl.N])
        wbox(g, wl, a0 - fw, a1 + fw, z1, z1 + 12, 0, pr, TRIM, [-wl.N]); wbox(g, wl, a0 - fw - 2, a1 + fw + 2, z1 + 12, z1 + 14.5, 0, pr + 2.6, TRIM, [-wl.N])
        e = -dr + 2                                                                              # leaf back face
        wbox(g, wl, a0 + .5, a1 - .5, z0 + .3, z1 - .3, e, e + 3.2, WOOD, [-wl.N], .2)
        o1, o2 = e + 3.2, e + 4.8
        for x0, x1 in ((a0 + .5, a0 + 11.5), (ac - 5.5, ac + 5.5), (a1 - 11.5, a1 - .5)): wbox(g, wl, x0, x1, z0 + .3, z1 - .3, o1, o2, WOOD, [-wl.N], .8)
        zm = z0 + (z1 - z0) * .5
        for y0, y1 in ((z1 - 12, z1 - .3), (zm - 6, zm + 6), (z0 + .3, z0 + 18)): wbox(g, wl, a0 + .5, a1 - .5, y0, y1, o1, o2, WOOD, [-wl.N], .8)
        for zz in (z0 + 25, zm, z1 - 25): wbox(g, wl, a0 - .5, a0 + 12, zz - 3, zz + 3, o2, o2 + 1, METAL, [-wl.N], .3)
        wbox(g, wl, a1 - 12, a1 - 7, z0 + 92, z0 + 116, o2, o2 + 1, METAL, [-wl.N], .6)
        wbox(g, wl, a1 - 30, a1 - 8.5, z0 + 99, z0 + 102.5, o2 + 1, o2 + 3.2, METAL, [-wl.N], .6)
    else:
        fw, pr = 12, 5
        wbox(g, wl, a0 - fw, a0, z0, z1, 0, pr, TRIM, [-wl.N]); wbox(g, wl, a1, a1 + fw, z0, z1, 0, pr, TRIM, [-wl.N])
        wbox(g, wl, a0 - fw, a1 + fw, z1, z1 + 13, 0, pr, TRIM, [-wl.N])
        wbox(g, wl, a0 + .5, a1 - .5, z0 + .3, z1 - .3, -dr + 2, -dr + 7, WOOD, [-wl.N], .3)
        wbox(g, wl, a1 - 22, a1 - 8, z0 + 99, z0 + 103, -dr + 7, -dr + 11, METAL, [-wl.N], .5)


def stoop(g, wl, ac, w=125, z_top=None, steps=3, depth=70, tread=30, rise=22):
    z_top = z_top if z_top is not None else wl_zp(wl) - 3
    wbox(g, wl, ac - w / 2, ac + w / 2, -120, z_top, 0, depth, STONE, [-wl.N], .5)
    z = z_top
    for i in range(steps - 1):
        z -= rise; o0 = depth + i * tread
        wbox(g, wl, ac - w / 2, ac + w / 2, -120, z, o0 - .5, o0 + tread, STONE, [-wl.N], .5)


_ZP = {"v": 55.}
def wl_zp(wl): return _ZP["v"]


def canopy(g, wl, ac, ztop, w=160, d=88):
    N = g.var == "N"; sl = .34; t = 3.4
    zf = ztop - d * sl
    prof = [(-2, ztop), (d, zf), (d, zf + t), (-2, ztop + t)]
    a0, a1 = ac - w / 2, ac + w / 2
    wprof(g, wl, prof, a0, a1, ROOF, wear=.3, matfn=lambda h: WOOD if h[2] < -.3 else ROOF) if False else \
        extrude(g, prof, wl.pt(a0, 0, 0), wl.N, Z_, wl.A, a1 - a0, ROOF, wear=.3, matfn=lambda h: WOOD if h[2] < -.3 else ROOF)
    wbox(g, wl, a0 - 1.5, a1 + 1.5, zf - 9, zf + t + .5, d, d + (2.6 if N else 4), TRIM, [-wl.N], .6)           # front board
    wbox(g, wl, a0 - 1.5, a0 + 1, ztop - 6, ztop + t + 6, -2, d + (2.6 if N else 4), TRIM, [-wl.N], .5) if False else None
    for a in (a0 + 14, a1 - 14):
        beam(g, wl.pt(a, ztop - 34, 0), wl.pt(a, zf - 2, d - 6), 5.5, 5.5, WOOD, up=(0, 0, 1), skip=[], wear=.5)
        wbox(g, wl, a - 2.7, a + 2.7, ztop - 40, ztop - 28, -.5, 4, WOOD, [-wl.N], .5)
    # canopy snow: thick at the wall, thin at the lip
    sn = [(-2, ztop + t), (d + 4, zf + t - 1.2 * (4 * sl)), (d + 4, zf + t - 1.2 * (4 * sl) + 1.5), (d - 8, zf + t + 1.4 + 3.2), (-2, ztop + t + 11)]
    extrude(g, sn, wl.pt(a0 + 1, 0, 0), wl.N, Z_, wl.A, a1 - a0 - 2, SNOW, wear=0, rnd=.5)


# ------------------------------------------------------------------ walls
def build_wall(g, wl, a0, a1, zb, top, opens, breaks=(), bands=(), bs=25., corner_margin=9.):
    N = g.var == "N"
    E = {a0, a1} | set(breaks)
    for o in opens: E |= {o["a0"], o["a1"]}
    bpos = []
    if N and bs:
        k0, k1 = math.ceil(a0 / bs), math.floor(a1 / bs)
        bpos = [k * bs for k in range(k0, k1 + 1) if a0 + corner_margin < k * bs < a1 - corner_margin]
        E |= set(bpos)
    E = sorted(E); E2 = [E[0]]
    for e in E[1:]:
        if e - E2[-1] > .5: E2.append(e)
    for x0, x1 in zip(E2[:-1], E2[1:]):
        mid = (x0 + x1) / 2; blocked = sorted((o["z0"], o["z1"]) for o in opens if o["a0"] < mid < o["a1"])
        lo = zb; segs = []
        for z0, z1 in blocked:
            if z0 > lo + .1: segs.append((lo, z0))
            lo = z1
        tl, tr = top(x0), top(x1)
        rn = hsh(round(x0 / 7), 3.1)
        for zl, zh in segs: g.face([wl.pt(x0, zl), wl.pt(x1, zl), wl.pt(x1, zh), wl.pt(x0, zh)], PAINT, wl.N, .04, rn)
        if max(tl, tr) - lo > .5:
            pts = [wl.pt(x0, lo), wl.pt(x1, lo), wl.pt(x1, tr), wl.pt(x0, tl)]
            g.face(pts, PAINT, wl.N, .04, rn)
    for p in bpos:                                                                                # battens
        zt = top(p) + 1; lo = zb; rn = hsh(round(p), 9.7); cut = []
        for o in sorted(opens, key=lambda o: o["z0"]):
            b = o["blk"]
            if b[0] < p < b[1]: cut.append((b[2], b[3]))
        for c0, c1 in cut:
            if c0 > lo + 2: wbox(g, wl, p - 2.3, p + 2.3, lo, min(c0, zt), 0, 2.3, PAINT, [-wl.N, Z_, -Z_], .6, rn)
            lo = max(lo, c1)
        if zt > lo + 2: wbox(g, wl, p - 2.3, p + 2.3, lo, zt, 0, 2.3, PAINT, [-wl.N, Z_, -Z_], .6, rn)
    for zc, h in bands:
        wbox(g, wl, a0, a1, zc - h / 2, zc + h / 2, 0, 3.6 if N else 5, TRIM, [-wl.N, wl.A, -wl.A], .5)
        if N: wbox(g, wl, a0, a1, zc + h / 2, zc + h / 2 + 2.2, 0, 5.2, TRIM, [-wl.N, wl.A, -wl.A], .5)
    for o in opens:
        {"win": window, "door": door}.get(o["kind"], lambda *a: None)(g, wl, o)


# ------------------------------------------------------------------ plinth
def course_run(rng, lo, hi, fn):
    s = lo; first = True
    while s < hi - 1:
        ln = rng.uniform(25, 90) if first else rng.uniform(70, 135); first = False
        e = min(hi, s + ln)
        if hi - e < 40: e = hi
        fn(s + .5, e - .5, rng.uniform(1.0, 3.6)); s = e


def plinth(g, c, rng):
    S, L, Zp = c["S"], c["L"], c["Zp"]
    if g.var != "N":
        box(g, (0, 0, (Zp - 120) / 2), (S + 6, L + 6, Zp + 120), STONE, wear=.2); return
    cx, cy = S / 2 + 1, L / 2 + 1; ztop = Zp - 5
    box(g, (0, 0, (ztop - 120) / 2), (2 * cx, 2 * cy, ztop + 120), STONE, wear=.1)
    z0 = -50; n = 5; hc = (ztop - z0) / n
    for k in range(n):
        za, zb = z0 + k * hc + .5, z0 + (k + 1) * hc - .5; zc = (za + zb) / 2
        for sx in (-1, 1):
            course_run(rng, -cy - 4, cy + 4, lambda a, b, p: box(g, (sx * (cx + p / 2 - .7), (a + b) / 2, zc), (p + 1.4, b - a, zb - za), STONE, wear=.6, rnd=rng.random()))
        for sy in (-1, 1):
            course_run(rng, -cx, cx, lambda a, b, p: box(g, ((a + b) / 2, sy * (cy + p / 2 - .7), zc), (b - a, p + 1.4, zb - za), STONE, wear=.6, rnd=rng.random()))
    box(g, (0, 0, ztop + 2.5), (2 * cx + 10, 2 * cy + 10, 5), STONE, wear=.9)                      # cap slab


# ------------------------------------------------------------------ roof
def roof_geom(c):
    th = math.radians(c["pitch"]); T, co, si = math.tan(th), math.cos(th), math.sin(th)
    S, L, Hp, go = c["S"], c["L"], c["Hp"], c["go"]
    r = dict(T=T, co=co, si=si, zRu=Hp + 14 + S / 2 * T, tv=4.5 / co, Lh=L / 2 + go, eo=c["eo"], rib=3.4 if c["rmode"] else 0.)
    r["zeu"] = {s: r["zRu"] - (S / 2 + c["eo"][s]) * T for s in (-1, 1)}
    r["Vmax"] = {s: (S / 2 + c["eo"][s]) / co for s in (-1, 1)}
    r["zsof"] = {s: r["zeu"][s] - 12 for s in (-1, 1)}
    return r


def roof(g, c, r, rng):
    N = g.var == "N"; S, L, go = c["S"], c["L"], c["go"]; T, co, si, zRu, tv, Lh = r["T"], r["co"], r["si"], r["zRu"], r["tv"], r["Lh"]
    ylo, yhi = -Lh, Lh; under = lambda h: WOOD if h[2] < -.3 else ROOF
    for s in (-1, 1):
        eo = c["eo"][s]; xe = s * (S / 2 + eo); zeu = r["zeu"][s]; Vm = r["Vmax"][s]
        extrude(g, [(0, zRu), (xe, zeu), (xe, zeu + tv), (0, zRu + tv)], (0, ylo, 0), X_, Z_, Y_, yhi - ylo, ROOF, wear=.3, matfn=under)
        w = V(s * co, 0, -si); nrm = V(s * si, 0, co)
        P = lambda v, y: V(s * v * co, y, zRu + tv - v * si)
        if c["rmode"] == "ribs":
            y = -Lh + 24 + 6
            while y < Lh - 20:
                beam(g, P(6, y), P(Vm - .5, y), 3.4, 3.4, ROOF, up=nrm if False else (0, 0, 1), skip=[], wear=.6, rnd=hsh(y))
                y += 50 if N else 1e9
            if N:
                pass
        elif c["rmode"] == "tiles":
            k = 0; v0 = Vm
            while v0 > 6:
                va = max(0., v0 - 24)
                org = P(va, ylo + 2.5)
                prof = [(0, .3), (v0 - va, 1.4), (v0 - va, 4.0), (0, 1.2)]
                extrude(g, prof, org, w, nrm, Y_, yhi - ylo - 5, ROOF, wear=.55, rnd=hsh(k, 2.2))
                v0 -= 21; k += 1
        # fascia, soffit
        fh = 21 if N else 24; ft = 2.6 if N else 4.5
        box(g, (xe + s * ft / 2, 0, zeu + tv + 1 - fh / 2), (ft, 2 * Lh + 5.2, fh), TRIM, wear=.7)
        if c.get("soffit", True):
            zs = r["zsof"][s]
            box(g, (s * (S / 2 + eo / 2), 0, zs - 1), (eo, 2 * Lh, 2), WOOD, wear=.3)
        else:
            y = ylo + 30
            while y < yhi - 10 and N:
                beam(g, V(s * 4, y, zRu - 4 * T - 6.5), V(xe, y, zeu - 6.5), 6, 12, WOOD, skip=[], wear=.4); y += 62
        # barge boards both ends
        bh = 20 if N else 24
        for ys, yo in ((-1, ylo - 2.8), (1, yhi)):
            extrude(g, [(0, zRu + tv + r["rib"]), (xe, zeu + tv + r["rib"]), (xe, zeu + tv + r["rib"] - bh), (0, zRu + tv + r["rib"] - bh)],
                    (0, yo, 0), X_, Z_, Y_, 2.8 if N else 4.5, TRIM, wear=.7)
        # gutter + downpipe
        if c.get("gutter", True):
            gx = xe + s * (ft + 6.5); zt = zeu + tv - 4
            if N:
                prof = []
                for k in range(0, 7): a = math.pi + k * math.pi / 6; prof.append((s * 6.5 * math.cos(a), 6.5 * math.sin(a)))
                for k in range(6, -1, -1): a = math.pi + k * math.pi / 6; prof.append((s * 5.7 * math.cos(a), 5.7 * math.sin(a)))
                extrude(g, prof, (gx, -Lh + 1, zt), X_, Z_, Y_, 2 * Lh - 2, METAL, wear=.6)
            else:
                box(g, (xe + s * (ft + 4), 0, zt - 3), (8, 2 * Lh - 2, 7), METAL, wear=.3)
            r.setdefault("gx", {})[s] = (gx, zt)
    # ridge cap
    zr = zRu + tv + r["rib"]; hw = 17
    extrude(g, [(-hw, zr + 4 - hw * T), (0, zr + 4), (hw, zr + 4 - hw * T), (hw, zr - hw * T - 1.5), (-hw, zr - hw * T - 1.5)],
            (0, ylo, 0), X_, Z_, Y_, yhi - ylo, ROOF, wear=.7)


def snow_field(g, surf, u0, u1, vmax, outdir, thick, cs, nose, rng_seed):
    nu = max(2, int(round((u1 - u0) / cs))); nv = max(2, int(round(vmax / cs)))
    us = np.linspace(u0, u1, nu + 1); vs = np.linspace(0, vmax, nv + 1)
    J = nv + len(nose); T = [[None] * (J + 1) for _ in range(nu + 1)]; B = [[None] * (J + 1) for _ in range(nu + 1)]
    for i, u in enumerate(us):
        for j, v in enumerate(vs):
            p = surf(u, v); t = thick(u, v)
            T[i][j] = p + Z_ * t; B[i][j] = p + Z_ * (.4 if j == nv else 0.)
        base = surf(u, vmax); t = thick(u, vmax)
        for k, (dh, ft, tz, bz) in enumerate(nose):
            j = nv + 1 + k; q = base + outdir * dh
            T[i][j] = q + Z_ * (t * ft + tz); B[i][j] = q + Z_ * bz
    verts = []; idx = {}
    for i in range(nu + 1):
        for j in range(J + 1):
            idx[("T", i, j)] = len(verts); verts.append(T[i][j])
            idx[("B", i, j)] = len(verts); verts.append(B[i][j])
    F = []; H = []
    def quad(a, b, c_, d, h): F.append([idx[a], idx[b], idx[c_], idx[d]]); H.append(h)
    for i in range(nu):
        for j in range(J):
            quad(("T", i, j), ("T", i + 1, j), ("T", i + 1, j + 1), ("T", i, j + 1), Z_)
            if j >= nv: quad(("B", i, j), ("B", i + 1, j), ("B", i + 1, j + 1), ("B", i, j + 1), -Z_)
        quad(("T", i, J), ("T", i + 1, J), ("B", i + 1, J), ("B", i, J), outdir)
    for i, hh in ((0, -Y_), (nu, Y_)):
        for j in range(J): quad(("T", i, j), ("T", i, j + 1), ("B", i, j + 1), ("B", i, j), hh)
    Vt = np.array(verts); outF = []
    for f, h in zip(F, H):
        P = Vt[f]; n = np.cross(P[1] - P[0], P[2] - P[0]) + np.cross(P[2] - P[0], P[3] - P[0])
        if np.linalg.norm(n) < 1e-6: continue
        outF.append(f[::-1] if n @ h > 0 else f)
    uvs = [[(Vt[k][0] / 100, Vt[k][1] / 100) for k in f] for f in outF]
    g.add(Vt, outF, SNOW, uvs, True)
    for f in outF: g.cols.append([(1., 0., hsh(Vt[k][0] * .1, Vt[k][1] * .1), 1.) for k in f])


def snow(g, c, r, holes=()):
    N = g.var == "N"; T, co, si, zRu, tv, Lh = r["T"], r["co"], r["si"], r["zRu"], r["tv"], r["Lh"]
    base = c["snow_t"] if N else c["snow_t"] * .9; ph = np.random.default_rng(c["seed"]).uniform(0, 6.28, 6)
    for s in (-1, 1):
        Vm = r["Vmax"][s]; side = s
        surf = lambda u, v, s=s: V(s * v * co, u, zRu + tv + r["rib"] - v * si)
        def thick(u, v, s=s, Vm=Vm):
            n = .5 + .5 * (.6 * math.sin(u * .021 + ph[0]) * math.cos(v * .033 + ph[1]) + .4 * math.sin(u * .057 + v * .04 + ph[2]))
            n += .35 * (v / Vm) * s * math.sin(u * .043 + ph[3]) * math.cos(v * .05 + ph[4])
            t = base * (.55 + .65 * clip(n, 0, 1.2))
            t *= .38 + .62 * sm(Vm - v, 0, 120)
            t *= .5 + .5 * sm(Lh - abs(u), 0, 45)
            for (hu0, hu1, hv0, hv1) in holes:
                d = math.hypot(max(hu0 - u, 0, u - hu1), max(hv0 - v, 0, v - hv1)); t *= sm(d, 0, 50)
            return max(t, .9)
        nose = [(5, .8, -1.2, -.6), (10, .45, -3.2, -2.4), (13.5, 0., -1.6, -3.4)] if N else [(8, .5, -2, -2.8)]
        snow_field(g, surf, -Lh + 1.5, Lh - 1.5, Vm, V(s, 0, 0), thick, 28. if N else c.get("snow_cell", 85.), nose, 0)


def chimney(g, c, r, x, y, size, mat):
    N = g.var == "N"; zr = r["zRu"] + r["tv"] - abs(x) * r["T"]
    z0 = r["zRu"] - 150 - abs(x) * r["T"]; zt = zr + c.get("chim_h", 100); h = size / 2
    box(g, (x, y, (z0 + zt - 14) / 2), (size, size, zt - 14 - z0), mat, wear=.3)
    if N:
        box(g, (x, y, zt - 11), (size + 6, size + 6, 4), STONE, wear=.8); box(g, (x, y, zt - 7), (size + 11, size + 11, 6), STONE, wear=.9)
        ho = size * .5 / 2
        for sx in (-1, 1): box(g, (x + sx * (h + 5.5 + ho) / 2 * 1.0 + 0, y, zt - 2), (( (size + 11) / 2 - ho), size + 11, 4), STONE, wear=.9) if False else None
        wd = (size + 11 - size * .5) / 2
        box(g, (x - (size + 11) / 2 + wd / 2, y, zt - 2), (wd, size + 11, 4), STONE, wear=.9); box(g, (x + (size + 11) / 2 - wd / 2, y, zt - 2), (wd, size + 11, 4), STONE, wear=.9)
        box(g, (x, y - (size + 11) / 2 + wd / 2, zt - 2), (size * .5, wd, 4), STONE, wear=.9); box(g, (x, y + (size + 11) / 2 - wd / 2, zt - 2), (size * .5, wd, 4), STONE, wear=.9)
        box(g, (x, y, zt - 3.3), (size * .5, size * .5, .8), METAL, wear=0)
    else:
        box(g, (x, y, zt - 5), (size + 10, size + 10, 8), STONE, wear=.8)
    return (y - size / 2 - 12, y + size / 2 + 12, 0, (size / 2 + 14) / r["co"])


def downpipe(g, c, r, s, y):
    N = g.var == "N"; S, Zp = c["S"], c["Zp"]; gx, zt = r["gx"][s]
    xw = s * (S / 2 + 8.5); zg = zt - 6.5 - 1; d = abs(gx - xw)
    pts = [V(gx, y, zg + 3), V(gx, y, zg - 6), V(xw, y, zg - 6 - d), V(xw, y, Zp + 24), V(xw + s * 13, y, Zp + 10)]
    for a, b in zip(pts[:-1], pts[1:]):
        beam(g, a, b, 7.2, 7.2, METAL, skip=[], wear=.5, n=8 if N else 0)
    for zz in (Zp + 60, Zp + 190, Zp + 330):
        if zz < zg - 6 - d - 15: box(g, (s * (S / 2 + 4.8), y, zz), (9.6 if N else 3, 3, 3.2) if False else (9.6, 12, 2.4), METAL, wear=.4)


def corners(g, c, r):
    N = g.var == "N"; S, L, Zp = c["S"], c["L"], c["Zp"]; zU = lambda x: r["zRu"] - abs(x) * r["T"]
    wd, pr = (9., 3.2) if N else (12., 5.)
    for sx in (-1, 1):
        for sy in (-1, 1):
            ztop = (r["zsof"][sx] if c.get("soffit", True) else zU(sx * S / 2) - 6)
            box(g, (sx * (S / 2 + pr / 2 - wd / 2 + (wd - wd) / 2 * 0 + (-wd / 2 + pr / 2) * 0), sy * (L / 2 + pr / 2 - wd / 2 + 0), (Zp + ztop) / 2) if False else (0, 0, 0),
                (0, 0, 0), TRIM) if False else None
            # board on the eave wall (front/back face) wrapping the corner
            y_out, y_in = sy * (L / 2 + pr), sy * (L / 2 - wd)
            x_in, x_out = sx * S / 2, sx * (S / 2 + pr)
            box(g, ((x_in + x_out) / 2, (y_out + y_in) / 2, (Zp + ztop) / 2), (pr, abs(y_out - y_in), ztop - Zp), TRIM, [], .8)
            # board on the gable wall, slanted top
            xa, xb = sx * S / 2, sx * (S / 2 - wd)
            extrude(g, [(xb, Zp), (xa, Zp), (xa, zU(xa) + .6), (xb, zU(xb) + .6)], (0, sy * L / 2, 0), X_, Z_, sy * Y_, pr, TRIM, wear=.8)


# ------------------------------------------------------------------ house assembly
def house(g, c):
    N = g.var == "N"; S, L, Zp, Hp = c["S"], c["L"], c["Zp"], c["Hp"]; _ZP["v"] = Zp; CTX["eave"] = Hp
    rng = np.random.default_rng(c["seed"]); r = roof_geom(c); zU = lambda a: r["zRu"] - abs(a) * r["T"]
    plinth(g, c, rng)
    bs = c.get("bs", 25.)
    fr = Wl((-S / 2, 0, 0), Y_, -X_); bk = Wl((S / 2, 0, 0), -Y_, X_)
    lf = Wl((0, -L / 2, 0), -X_, -Y_); rt = Wl((0, L / 2, 0), X_, Y_)
    topE = lambda a: Hp + 14
    walls = (("front", fr, -L / 2, L / 2, topE, ()), ("back", bk, -L / 2, L / 2, topE, ()), ("left", lf, -S / 2, S / 2, zU, (0,)), ("right", rt, -S / 2, S / 2, zU, (0,)))
    for name, wl, a0, a1, top, br in walls:
        ops = [O(g, *spec) for spec in c["open"].get(name, [])]
        build_wall(g, wl, a0, a1, Zp, top, ops, br, c.get("bands", ()) if name != "left" and name != "right" or c.get("gable_bands", True) else (), bs)
        if name == "front":
            for o in ops:
                if o["kind"] == "door":
                    stoop(g, fr, o["a"]); canopy(g, fr, o["a"], o["z1"] + 38, 165 if c["S"] < 780 else 160)
                elif o["kind"] == "win" and not N and o["z0"] < Zp + 120 and c.get("wbox"): window_box(g, fr, o)
        if name == "back":
            for o in ops:
                if o["kind"] == "door": stoop(g, bk, o["a"], 120, steps=2)
        for d in c.get("dividers", ()) if name in ("front", "back") else ():
            wbox(g, wl, d - 7, d + 7, Zp, r["zsof"][-1] - 1, 0, 3.6 if N else 5, TRIM, [-wl.N], .8)
    corners(g, c, r)
    roof(g, c, r, rng)
    holes = []
    for (x, y, sz, mt) in c.get("chimneys", ()):
        u0, u1, v0, v1 = chimney(g, c, r, x, y, sz, BRICK if mt == "brick" else STONE); holes.append((u0, u1, v0, v1))
    snow(g, c, r, holes)
    for (s, y) in c.get("pipes", ()): downpipe(g, c, r, s, y)
    if c.get("porch"): porch(g, c, r, fr, c["porch"])
    return r


# ------------------------------------------------------------------ porch (HouseB)
def porch(g, c, r, wl, p):
    N = g.var == "N"; Zp = c["Zp"]; ac, W, D = p["a"], p["w"], p["d"]; a0, a1 = ac - W / 2, ac + W / 2
    zdeck = Zp - 3; pw = 12.
    wbox(g, wl, a0 + 4, a1 - 4, -120, zdeck - 6, 0, D - 8, STONE, [-wl.N], .5)                           # stone base
    if N:
        n = int((W - 4) / 11.8)
        for i in range(n):
            x0 = a0 + 2 + i * (W - 4) / n
            wbox(g, wl, x0 + .5, x0 + (W - 4) / n - .5, zdeck - 6, zdeck, -2, D, WOOD, [-wl.N], .8, hsh(i, 5.5))
    else: wbox(g, wl, a0 + 2, a1 - 2, zdeck - 6, zdeck, -2, D, WOOD, [-wl.N], .5)
    stw = 110; sa0, sa1 = ac - stw / 2, ac + stw / 2; z = zdeck - 6
    for i in range(3):
        o0 = D - 8 + i * 28; z -= 15
        wbox(g, wl, sa0, sa1, -120, z, o0 - .5, o0 + 28, STONE, [-wl.N], .6)
    zb = Zp + 222
    for a in (a0 + 12, a1 - 12):                                                                        # posts
        beam(g, wl.pt(a, zdeck, D - 14), wl.pt(a, zb, D - 14), pw, pw, TRIM, up=wl.N, skip=[], wear=.8) if False else \
            extrude(g, [(-pw / 2 + 2, -pw / 2), (pw / 2 - 2, -pw / 2), (pw / 2, -pw / 2 + 2), (pw / 2, pw / 2 - 2), (pw / 2 - 2, pw / 2), (-pw / 2 + 2, pw / 2), (-pw / 2, pw / 2 - 2), (-pw / 2, -pw / 2 + 2)],
                    wl.pt(a, zdeck, D - 14), wl.A, wl.N, Z_, zb - zdeck, TRIM, wear=.8)
        wbox(g, wl, a - 9, a + 9, zdeck, zdeck + 7, D - 22, D - 6, TRIM, [], .8) if N else None
    wbox(g, wl, a0 + 2, a1 - 2, zb, zb + 18, D - 20, D - 8, TRIM, [], .7)                                  # front beam
    for a in (a0 + 6, a1 - 18): wbox(g, wl, a, a + 12, zb, zb + 18, 0, D - 8, WOOD, [-wl.N], .6)           # side beams to wall
    for a, sg in ((a0 + 18, 1), (a1 - 18, -1)):                                                         # knee braces
        beam(g, wl.pt(a, zb - 50, D - 14), wl.pt(a + sg * 38, zb, D - 14), 4.5, 4.5, TRIM, skip=[], wear=.7) if N else None
        beam(g, wl.pt(a, zb - 50, D - 14), wl.pt(a, zb, D - 14 - 45), 4.5, 4.5, TRIM, skip=[], wear=.7) if N else None
    # rails (sides and front either side of the steps)
    rails = [("side", a0 + 12), ("side", a1 - 12)]
    zr0, zr1 = zdeck + 88, zdeck + 97
    def rail(p0, p1):
        beam(g, p0 + V(0, 0, 0), p1, 6, 9, TRIM, skip=[], wear=.8)
    def bal(a_s, o_s, a_e, o_e, spacing):
        L_ = math.hypot(a_e - a_s, o_e - o_s); n = max(1, int(L_ / spacing))
        for i in range(n + 1):
            t = i / n; wc = wl.pt(a_s + (a_e - a_s) * t, 0, o_s + (o_e - o_s) * t)
            beam(g, V(wc[0], wc[1], zdeck + 11), V(wc[0], wc[1], zr0), 3, 3, TRIM, skip=[], wear=.6)
    for a in (a0 + 12, a1 - 12):
        p0 = wl.pt(a, zr0 + 4.5, 2); p1 = wl.pt(a, zr0 + 4.5, D - 14); beam(g, p0, p1, 6.5, 9, TRIM, skip=[], wear=.8)
        beam(g, wl.pt(a, zdeck + 8, 2), wl.pt(a, zdeck + 8, D - 14), 6, 6, TRIM, skip=[], wear=.8)
        if N: bal(a, 12, a, D - 22, 12.)
    for (fa, fb) in ((a0 + 12, sa0 - 4), (sa1 + 4, a1 - 12)):
        beam(g, wl.pt(fa, zr0 + 4.5, D - 14), wl.pt(fb, zr0 + 4.5, D - 14), 6.5, 9, TRIM, skip=[], wear=.8)
        beam(g, wl.pt(fa, zdeck + 8, D - 14), wl.pt(fb, zdeck + 8, D - 14), 6, 6, TRIM, skip=[], wear=.8)
        if N: bal(fa + 8, D - 14, fb - 6, D - 14, 12.)
    # roof: gable, ridge along the wall normal, gable end faces forward
    tp = math.tan(math.radians(27)); cs = math.cos(math.radians(27)); oh = 16.; hw = W / 2 + oh
    zue = zb + 18 + 4; zur = zue + hw * tp; t = 4.2; tvp = t / cs; D2 = D + 12
    for sg in (-1, 1):
        prof = [(ac, zur), (ac + sg * hw, zue), (ac + sg * hw, zue + tvp), (ac, zur + tvp)]
        wprof(g, wl, prof, -2, D2, ROOF, wear=.3, matfn=lambda h: WOOD if h[2] < -.3 else ROOF)
        # tiles / ribs
        for ob in range(int(D2 / (50 if N else 1e9)) if False else 0): pass
        if N:
            k = 0
            while k < 8:
                pass; k += 1
        # barge board at the front face
        wprof(g, wl, [(ac, zur + tvp + 2), (ac + sg * (hw + 1), zue + tvp + 2), (ac + sg * (hw + 1), zue + tvp + 2 - 17), (ac, zur + tvp + 2 - 17)], D2, D2 + 2.8, TRIM, wear=.7)
    # ridge cap
    extrude(g, [(ac - 14, zur + tvp + 3.5 - 14 * tp), (ac, zur + tvp + 3.5), (ac + 14, zur + tvp + 3.5 - 14 * tp), (ac + 14, zur + tvp - 14 * tp - 1.5), (ac - 14, zur + tvp - 14 * tp - 1.5)],
            wl.pt(0, 0, -2), wl.A, Z_, wl.N, D2 + 2, ROOF, wear=.7)
    # gable infill (vertical boards)
    wprof(g, wl, [(ac - hw + 1, zb + 18), (ac + hw - 1, zb + 18), (ac, zur)], D2 - 6, D2 - 3, PAINT, wear=.1)
    if N:
        for k in range(-int(hw / 25), int(hw / 25) + 1):
            aa = ac + k * 25
            hz = zur - abs(aa - ac) * tp - 3
            if hz > zb + 28: wbox(g, wl, aa - 2.3, aa + 2.3, zb + 18, hz, D2 - 3, D2 - .8, PAINT, [-wl.N, Z_, -Z_], .6, hsh(k, 4.4))
    # porch roof snow
    snow_porch(g, wl, ac, hw, zue, zur, tvp, D2, tp, cs)
    # porch ceiling (underside of roof is wood already)
    extrude(g, [(a0 + 2, zb + 18), (a1 - 2, zb + 18), (a1 - 2, zb + 18.1), (a0 + 2, zb + 18.1)], wl.pt(0, 0, 0), wl.A, Z_, wl.N, D - 8, WOOD, [], .2) if False else None


def snow_porch(g, wl, ac, hw, zue, zur, tvp, D2, tp, cs):
    N = g.var == "N"; base = 9. if N else 8.
    for sg in (-1, 1):
        def surf(u, v, sg=sg):         # u along the normal (depth), v down the slope from the ridge
            return wl.pt(ac + sg * v * cs, zur + tvp - v * tp * cs, u)
        ph = 1.7 * sg
        def thick(u, v, sg=sg, ph=ph):
            n = .5 + .5 * math.sin(u * .05 + ph) * math.cos(v * .06 + ph * 2)
            return max(.9, base * (.6 + .6 * n) * (.4 + .6 * sm((hw / cs) - v, 0, 70)) * (.55 + .45 * sm(D2 - u, 0, 30)))
        # custom grid built in wall frame; field points are wl-space so build here directly
        Vm = hw / cs; cs_ = 24. if N else 70.; nu = max(2, int((D2 + 2) / cs_)); nv = max(2, int(Vm / cs_))
        us = np.linspace(-2, D2 + 1, nu + 1); vs = np.linspace(0, Vm, nv + 1)
        Tt = [[surf(u, v) + Z_ * thick(u, v) for v in vs] for u in us]
        Bt = [[surf(u, v) + Z_ * .3 for v in vs] for u in us]
        # nose past the eave edge
        verts = []; idx = {}
        for i in range(nu + 1):
            for j in range(nv + 1):
                idx[("T", i, j)] = len(verts); verts.append(Tt[i][j]); idx[("B", i, j)] = len(verts); verts.append(Bt[i][j])
            q = surf(us[i], Vm); t = thick(us[i], Vm); dd = wl.A * sg
            idx[("T", i, nv + 1)] = len(verts); verts.append(q + dd * 9 + Z_ * (t * .4 - 2.6))
            idx[("B", i, nv + 1)] = len(verts); verts.append(q + dd * 9 + Z_ * -3.6)
        F = []; H = []
        for i in range(nu):
            for j in range(nv + 1):
                F.append([idx[("T", i, j)], idx[("T", i + 1, j)], idx[("T", i + 1, j + 1)], idx[("T", i, j + 1)]]); H.append(Z_)
            F.append([idx[("T", i, nv + 1)], idx[("T", i + 1, nv + 1)], idx[("B", i + 1, nv + 1)], idx[("B", i, nv + 1)]]); H.append(dd)
            F.append([idx[("B", i, nv)], idx[("B", i + 1, nv)], idx[("B", i + 1, nv + 1)], idx[("B", i, nv + 1)]]); H.append(-Z_)
        for i, hh in ((0, -wl.N), (nu, wl.N)):
            for j in range(nv + 1): F.append([idx[("T", i, j)], idx[("T", i, j + 1)], idx[("B", i, j + 1)], idx[("B", i, j)]]); H.append(hh)
        Vt = np.array(verts); outF = []
        for f, h in zip(F, H):
            P = Vt[f]; n = np.cross(P[1] - P[0], P[2] - P[0]) + np.cross(P[2] - P[0], P[3] - P[0])
            if np.linalg.norm(n) < 1e-6: continue
            outF.append(f[::-1] if n @ h > 0 else f)
        g.add(Vt, outF, SNOW, [[(Vt[k][0] / 100, Vt[k][1] / 100) for k in f] for f in outF], True)
        for f in outF: g.cols.append([(1., 0., hsh(Vt[k][0] * .1, Vt[k][1] * .1), 1.) for k in f])


# ------------------------------------------------------------------ configs
def cfg_A():
    Zp = 55.; z1 = Zp + 90; z2 = Zp + 270 + 80
    return dict(S=750., L=900., Zp=Zp, Hp=560., pitch=38., eo={-1: 45., 1: 45.}, go=30., snow_t=15., rmode="ribs", seed=11,
                bands=[(Zp + 270, 12)], wbox=True, chimneys=[(0, -170, 55, "brick")], pipes=[(-1, -432), (1, 432)],
                open=dict(front=[("win", -300, z1, 90, 135, 4), ("win", -140, z1, 90, 135, 4), ("door", 60, Zp, 90, 210), ("win", 260, z1, 90, 135, 4),
                                 ("win", -300, z2, 90, 125, 2), ("win", -140, z2, 90, 125, 2), ("win", 60, z2, 90, 125, 2), ("win", 260, z2, 90, 125, 2)],
                          back=[("win", -200, z1, 90, 135, 4), ("win", 0, z1, 90, 135, 4), ("win", 200, z1, 90, 135, 4),
                                ("win", -200, z2, 90, 125, 2), ("win", 0, z2, 90, 125, 2), ("win", 200, z2, 90, 125, 2)],
                          left=[("win", -150, z1, 90, 135, 4), ("win", 150, z1, 90, 135, 4), ("win", -150, z2, 90, 125, 2), ("win", 150, z2, 90, 125, 2), ("win", 0, 650, 60, 90, 2)],
                          right=[("win", -150, z1, 90, 135, 4), ("win", 150, z1, 90, 135, 2), ("win", -150, z2, 90, 125, 2), ("win", 150, z2, 90, 125, 2), ("win", 0, 650, 60, 90, 2)]))


def cfg_B():
    Zp = 55.; z1 = Zp + 90
    return dict(S=650., L=750., Zp=Zp, Hp=Zp + 380., pitch=45., eo={-1: 40., 1: 40.}, go=30., snow_t=14., rmode="tiles", seed=23, bands=[],
                chimneys=[(0, 120, 50, "stone")], pipes=[(-1, -357), (1, 357)], wbox=True, gable_bands=False,
                porch=dict(a=-110, w=250, d=190),
                open=dict(front=[("door", -110, Zp, 90, 210), ("win", 120, z1, 90, 135, 4), ("win", 270, z1, 90, 135, 4)],
                          back=[("win", -180, z1, 90, 135, 4), ("win", 0, z1, 90, 135, 4), ("win", 180, z1, 90, 135, 4)],
                          left=[("win", -130, z1, 90, 135, 4), ("win", 130, z1, 90, 135, 4), ("win", -100, 360, 70, 105, 4), ("win", 100, 360, 70, 105, 4)],
                          right=[("win", -130, z1, 90, 135, 4), ("win", 130, z1, 90, 135, 4), ("win", -100, 360, 70, 105, 4), ("win", 100, 360, 70, 105, 4)]))


def cfg_T():
    Zp = 55.; z1 = Zp + 90; z2 = Zp + 270 + 80; op = dict(front=[], back=[], left=[], right=[])
    for uc in (-600, 0, 600):
        op["front"] += [("door", uc - 190, Zp, 90, 210), ("win", uc + 20, z1, 90, 135, 4), ("win", uc + 200, z1, 90, 135, 4),
                        ("win", uc - 190, z2, 90, 125, 2), ("win", uc + 20, z2, 90, 125, 2), ("win", uc + 200, z2, 90, 125, 2)]
        op["back"] += [("win", uc - 100, z1, 90, 135, 4), ("win", uc + 100, z1, 90, 135, 4), ("win", uc - 100, z2, 90, 125, 2), ("win", uc + 100, z2, 90, 125, 2)]
    for w in ("left", "right"): op[w] = [("win", -180, z1, 90, 135, 4), ("win", 180, z1, 90, 135, 4), ("win", -180, z2, 90, 125, 2), ("win", 180, z2, 90, 125, 2), ("win", 0, 640, 60, 90, 2)]
    return dict(S=800., L=1800., Zp=Zp, Hp=560., pitch=36., eo={-1: 45., 1: 45.}, go=25., snow_t=14., rmode="ribs", seed=37, bands=[(Zp + 270, 12)], snow_cell=90.,
                chimneys=[(0, -300, 55, "brick"), (0, 300, 55, "brick")], pipes=[(-1, -889), (-1, 889), (1, -889), (1, 889)], dividers=[-300, 300], open=op)


CFG = {"HouseA": (cfg_A, house), "HouseB": (cfg_B, house), "Terrace": (cfg_T, house)}


# ------------------------------------------------------------------ shed
def shed(g, c=None):
    N = g.var == "N"; S, L, Zp = 280., 350., 38.; _ZP["v"] = Zp
    c = dict(S=S, L=L, Zp=Zp, Hp=Zp + 190, pitch=30., eo={-1: 30., 1: 30.}, go=25., snow_t=13., rmode="ribs", seed=51, gutter=False)
    CTX["eave"] = c["Hp"]; rng = np.random.default_rng(51); r = roof_geom(c); zU = lambda a: r["zRu"] - abs(a) * r["T"]
    # stone pads and timber sill frame
    for px in (-S / 2 + 12, 0, S / 2 - 12):
        for py in (-L / 2 + 12, -L / 6, L / 6, L / 2 - 12):
            if px == 0 and abs(py) > L / 3: continue
            j = rng.uniform(-2, 2, 3)
            box(g, (px + j[0], py + j[1], -30), (30 + j[2] * 2, 30 - j[2] * 2, 100 + (rng.uniform(0, 8))), STONE, wear=.7, rnd=rng.random())
    box(g, (0, 0, (Zp + 22) / 2), (S + 2, L + 2, Zp - 22), WOOD, wear=.4)
    fr = Wl((-S / 2, 0, 0), Y_, -X_); bk = Wl((S / 2, 0, 0), -Y_, X_); lf = Wl((0, -L / 2, 0), -X_, -Y_); rt = Wl((0, L / 2, 0), X_, Y_)
    topE = lambda a: c["Hp"] + 14
    ops = {"front": [O(g, "sdoor", -60, Zp, 84, 176), O(g, "win", 100, Zp + 85, 55, 60, 4)], "back": [O(g, "win", 0, Zp + 85, 55, 60, 4)],
           "left": [O(g, "win", 0, Zp + 215, 40, 50, 2)], "right": []}
    for name, wl, a0, a1, top, br in (("front", fr, -L / 2, L / 2, topE, ()), ("back", bk, -L / 2, L / 2, topE, ()), ("left", lf, -S / 2, S / 2, zU, (0,)), ("right", rt, -S / 2, S / 2, zU, (0,))):
        build_wall(g, wl, a0, a1, Zp, top, ops[name], br, (), 20.)
    o = ops["front"][0]; a0, a1, z0, z1 = o["a0"], o["a1"], o["z0"], o["z1"]
    reveals(g, fr, o, 9, bottom=False)
    wbox(g, fr, a0 - 9, a0, z0, z1, 0, 3.4, TRIM, [-fr.N]); wbox(g, fr, a1, a1 + 9, z0, z1, 0, 3.4, TRIM, [-fr.N]); wbox(g, fr, a0 - 9, a1 + 9, z1, z1 + 9, 0, 3.4, TRIM, [-fr.N])
    pw = (a1 - a0 - 1) / 4
    for i in range(4): wbox(g, fr, a0 + .5 + i * pw + .4, a0 + .5 + (i + 1) * pw - .4, z0 + .3, z1 - .3, -7, -3.2, WOOD, [-fr.N], .5, hsh(i, 8.8))
    for zz in (z0 + 24, z1 - 24): wbox(g, fr, a0 + 1, a1 - 1, zz - 7, zz + 7, -3.2, -1.4, WOOD, [-fr.N], .8)
    beam(g, fr.pt(a0 + 6, z0 + 24, -1.4), fr.pt(a1 - 6, z1 - 24, -1.4), 12, 1.8, WOOD, up=fr.N, skip=[], wear=.8)
    for zz in (z0 + 24, z1 - 24): wbox(g, fr, a0 - 2, a0 + 46, zz - 2.5, zz + 2.5, -1.4, -.2, METAL, [-fr.N], .5)
    wbox(g, fr, a1 - 22, a1 - 8, z0 + 86, z0 + 102, -1.4, 1.5, METAL, [-fr.N], .5)
    box(g, (-S / 2 - 24, -60, 16), (50, 110, 32), STONE, wear=.7)                                      # step slab
    for sx, nm in ((-1, "front"),):
        pass
    corners(g, c, r)
    roof(g, c, r, rng)
    # stove pipe through the roof, rear half
    px, py = 55., -90.; zr = r["zRu"] + r["tv"] - px * r["T"] + 3
    beam(g, V(px, py, zr - 40), V(px, py, zr + 85), 13, 13, METAL, skip=[], wear=.5, n=10)
    beam(g, V(px, py, zr + 85), V(px, py, zr + 92), 17, 17, METAL, skip=[], wear=.5, n=10)
    for k in range(4):
        a = k * math.pi / 2 + .785; beam(g, V(px + 8 * math.cos(a), py + 8 * math.sin(a), zr + 92), V(px + 8 * math.cos(a), py + 8 * math.sin(a), zr + 100), 1.8, 1.8, METAL, skip=[], wear=.3)
    box(g, (px, py, zr + 101.5), (28, 28, 2.4), METAL, wear=.7)
    snow(g, c, r, [(py - 20, py + 20, 0, (px + 20) / r["co"])])
    return r


# ------------------------------------------------------------------ market stall
def market(g, c=None):
    N = g.var == "N"; S, L, Zp = 300., 400., 24.; _ZP["v"] = Zp
    c = dict(S=S, L=L, Zp=Zp, Hp=Zp + 245, pitch=30., eo={-1: 85., 1: 35.}, go=30., snow_t=14., rmode="ribs", seed=64, soffit=False, gutter=False)
    CTX["eave"] = c["Hp"]; Hp = c["Hp"]; rng = np.random.default_rng(64); r = roof_geom(c); zU = lambda a: r["zRu"] - abs(a) * r["T"]
    # deck on stone pads
    for px in (-130, 0, 130):
        for py in (-170, 0, 170):
            j = rng.uniform(-2, 2, 3); box(g, (px + j[0], py + j[1], -25), (34 + j[2], 34 - j[2], 100), STONE, wear=.7, rnd=rng.random())
    box(g, (-8, 0, Zp - 11), (330, 410, 10), WOOD, wear=.3)
    n = 28
    for i in range(n if N else 1):
        y0 = -208 + i * 416 / n if N else -208; y1 = y0 + (416 / n if N else 416)
        box(g, (-8, (y0 + y1) / 2, Zp - 3), (336, (y1 - y0) - (.8 if N else 0), 6), WOOD, wear=.8, rnd=hsh(i, 1.1))
    box(g, (-190, 140, 3), (44, 100, 9 + 2), STONE, wear=.7) if False else None
    box(g, (-182, 142, 4 + Zp * 0), (34, 92, Zp - 4 - 2 if False else 18), STONE, wear=.7)               # entrance step
    # back wall and side half-walls
    bk = Wl((S / 2, 0, 0), -Y_, X_); lf = Wl((0, -L / 2, 0), -X_, -Y_); rt = Wl((0, L / 2, 0), X_, Y_)
    build_wall(g, bk, -L / 2, L / 2, Zp, lambda a: Hp + 14, [O(g, "win", 90, Zp + 105, 70, 80, 4)], (), (), 25.)
    for wl in (lf, rt):
        build_wall(g, wl, -S / 2, S / 2, Zp, lambda a: Zp + 105, [], (), (), 25.)
        wbox(g, wl, -S / 2 - 2, S / 2 + 2, Zp + 105, Zp + 112, -2, 6, TRIM, [], .8)
    # posts, header, plates
    pw = 14. if N else 16.
    for sx in (-1, 1):
        for sy in (-1, 1):
            zt = Hp - 10
            box(g, (sx * (S / 2 - pw / 2 + (3 if sx > 0 else 0)), sy * (L / 2 - pw / 2 + 3), (Zp + zt) / 2), (pw, pw, zt - Zp), TRIM if sx < 0 else TRIM, wear=.8)
    box(g, (-S / 2 + 3, 0, Hp + 1.5), (14, L + 6, 23), TRIM, wear=.7)                                    # front header
    for sy in (-1, 1): box(g, (0, sy * (L / 2 - 4), Hp + 1.5), (S + 6, 12, 23), TRIM, wear=.7)            # side plates
    for y in (-L / 2 + 20, 0, L / 2 - 20): beam(g, V(-S / 2, y, Hp - 3), V(S / 2, y, Hp - 3), 10, 16, WOOD, skip=[], wear=.4)
    for sy in (-1, 1):                                                                                   # knee braces at the front
        beam(g, V(-S / 2 + 8, sy * (L / 2 - 8), Hp - 78), V(-S / 2 + 8, sy * (L / 2 - 80), Hp - 10), 7, 7, TRIM, skip=[], wear=.7)
    # sign board
    sw = Wl((-S / 2 - 4, 0, 0), Y_, -X_)
    wbox(g, sw, -115, 115, Hp - 74, Hp - 36, 0, 3, PAINT, [-sw.N], .1)
    wbox(g, sw, -119, 119, Hp - 78, Hp - 74, 0, 4.4, TRIM, [-sw.N], .7); wbox(g, sw, -119, 119, Hp - 36, Hp - 32, 0, 4.4, TRIM, [-sw.N], .7)
    wbox(g, sw, -119, -115, Hp - 74, Hp - 36, 0, 4.4, TRIM, [-sw.N], .7); wbox(g, sw, 115, 119, Hp - 74, Hp - 36, 0, 4.4, TRIM, [-sw.N], .7)
    for a in (-100, 100): wbox(g, sw, a - 1, a + 1, Hp - 32, Hp - 12, 0, 1.6, METAL, [-sw.N], .3)
    # counter
    cw = Wl((-S / 2 + 2, 0, 0), Y_, -X_)
    build_wall(g, cw, -188, 96, Zp, lambda a: Zp + 94, [], (), (), 25.)
    wbox(g, cw, -196, 104, Zp + 94, Zp + 100, -14, 22, WOOD, [], .9)
    wbox(g, cw, 96, 104, Zp, Zp + 94, -14, 1, PAINT, [], .1) if False else None
    wbox(g, cw, 90, 96, Zp, Zp + 94, -42, 0, TRIM, [], .7)
    wbox(g, cw, -188, 96, Zp + 40, Zp + 44, -42, -2, WOOD, [], .5)                                      # under-shelf
    # back shelving and peg rail
    for zz in (Zp + 95, Zp + 155):
        wbox(g, bk, -190, 190, zz, zz + 3.5, 0, 28, WOOD, [-bk.N], .8)
        for a in (-170, -60, 60, 170): beam(g, bk.pt(a, zz - 20, 1), bk.pt(a, zz, 24), 3, 3, WOOD, skip=[], wear=.4)
    wbox(g, bk, -190, 190, Zp + 196, Zp + 204, 2, 6, TRIM, [-bk.N], .8)
    for a in range(-170, 180, 40): beam(g, bk.pt(a, Zp + 200, 8), bk.pt(a, Zp + 196, 18), 1.8, 1.8, METAL, skip=[], wear=.5)
    # crates
    for (x, y, z, sx_, sy_, sz_) in ((-155, -120, Zp + 100, 45, 34, 26), (-150, -60, Zp + 100, 45, 34, 26), (-155, -140, Zp + 126, 40, 30, 24), (60, 140, Zp, 50, 36, 28), (90, -150, Zp, 50, 36, 28)):
        crate(g, x, y, z, sx_, sy_, sz_)
    corners_market(g, c, r)
    roof(g, c, r, rng)
    snow(g, c, r, [])
    return r


def crate(g, x, y, z, sx, sy, sz):
    t = 1.8
    box(g, (x, y, z + t / 2), (sx, sy, t), WOOD, wear=.7)
    for dx in (-1, 1): box(g, (x + dx * (sx / 2 - t / 2), y, z + sz / 2), (t, sy, sz), WOOD, wear=.8, rnd=.2)
    for dy in (-1, 1): box(g, (x, y + dy * (sy / 2 - t / 2), z + sz / 2), (sx - 2 * t, t, sz), WOOD, wear=.8, rnd=.7)
    for dx in (-1, 1): box(g, (x + dx * (sx / 2 - 3), y, z + sz + .01), (4, sy + .4, 1.4), WOOD, wear=.9) if False else None


def corners_market(g, c, r):
    pass


# ------------------------------------------------------------------ main
BUILD = {"HouseA": lambda g: house(g, cfg_A()), "HouseB": lambda g: house(g, cfg_B()), "Terrace": lambda g: house(g, cfg_T()), "Shed": shed, "MarketHut": market}
NOTES = {
    "HouseA": "Detached 2-storey villa, footprint 750(X) x 900(Y), front faces -X, main door on the front at y=+60 (3 steps down to ground), eave 560, ridge ~867 (+cap/snow), roof 38 deg, ridge along Y. Plinth to z=-120.",
    "HouseB": "1.5-storey house, footprint 650(X) x 750(Y), roof 45 deg, front gable porch (deck z=52) centred y=-110 extends to x=-515, door at y=-110, eave 435, ridge ~775 (+snow).",
    "Terrace": "3-unit workers' terrace 800(X) x 1800(Y), doors at y=-790,-190,+410 on the front (-X), small canopies, eave 560, ridge ~800, ridge along Y.",
    "Shed": "Outbuilding 280(X) x 350(Y) on stone pads, floor frame at z=38, plank door at y=-60 on front (-X), eave 228, ridge ~320 (+snow), stove pipe at the back.",
    "MarketHut": "Open-fronted market stall 300(X) x 400(Y), open side faces -X with counter (counter top z=124, 40 cm overhang), entrance gap at y=+96..+196, floor z=24, eave 269, front roof overhang 85 cm.",
}


def main():
    flt = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    for base, fn in BUILD.items():
        for var in ("N", "S"):
            name = f"SM_VH_{base}_{var}"
            if flt and not any(f in name for f in flt): continue
            reset(); g = G(var); fn(g)
            ob = g.build(name, bevel=0)
            me = ob.data
            if len(me.polygons) == len(g.cols):
                ca = me.color_attributes.new("Col", "FLOAT_COLOR", "CORNER")
                for pg, cl in zip(me.polygons, g.cols):
                    for li, col in zip(pg.loop_indices, cl): ca.data[li].color = col
            else:
                print("WARN colour count mismatch", name, len(me.polygons), len(g.cols))
            export(ob, "env_building", "footprint centre at ground z=0, front/door faces -X", "simple", NOTES[base] + (" Naturalistic variant." if var == "N" else " Simplified variant, same footprint/silhouette."))


main()
