"""The cavern as a signed field (negative = air), in Unreal cm. Everything is a list of world-space shapes, so any grid can evaluate it."""
import math, os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(os.path.dirname(HERE), "scripts")]
import numpy as np
from sdf import Grid, smin, smax, nets

LO, HI = np.array((-2200., -6200., -1750.)), np.array((10300., 6100., 3500.))
START = np.array((-900., 250., 0.)); CRACK = np.array((1400., -1300., 2600.)); POOL = np.array((300., -300., 0.)); BED = np.array((1000., -250., 0.))
LIFT = np.array((-500., -900., 0.)); DRIP = np.array((-250., 1050., 0.)); LOOK = np.array((1500., 1150., 320.)); BR0 = np.array((1950., 300., 0.)); BR1 = np.array((2650., 300., 60.))
OUT = (CRACK - POOL) / np.linalg.norm(CRACK - POOL); LAKE = -1060.
# name, top z, outline, how far the foot spreads per cm of depth (negative = undercut)
SHELVES = [
    ("Farm", 0, [(-1600, -1700), (1250, -1650), (1650, -1250), (1800, -500), (1800, 80), (1960, 130), (1965, 470), (1820, 560), (1850, 1000), (1830, 1700), (-1600, 1700)], .02),
    ("Lookout", 320, [(1230, 860), (1600, 830), (1790, 960), (1800, 1300), (1700, 1750), (1150, 1750)], .03),
    ("First", 60, [(2650, -480), (3250, -620), (3900, -480), (4080, 100), (3980, 800), (3500, 1060), (2900, 1010), (2640, 600)], .06),
    ("Low", -300, [(3500, -3400), (4600, -3700), (6100, -3100), (6300, -1900), (5400, -1300), (4000, -1400), (3400, -2200)], .10),
    ("Middle", -60, [(5200, -800), (6300, -1000), (7700, -700), (8300, 300), (7300, 900), (5900, 800), (5150, 200)], .05),
    ("Upper", 480, [(2900, 2300), (4200, 2000), (5500, 2500), (5900, 3600), (5000, 5200), (2600, 5000), (2300, 3200)], .03),
    ("Balcony", 900, [(6000, 1300), (7000, 1200), (8200, 1700), (9900, 2300), (9900, 4200), (6800, 3600), (5950, 2300)], -.02),
    ("North", 650, [(2300, -3000), (3300, -2700), (4300, -3000), (5000, -4000), (4600, -6000), (2400, -6000), (1900, -3900)], .02),
    ("Far", -420, [(7000, -2000), (8200, -1300), (10000, -1600), (10000, -4200), (7300, -4300), (6700, -3000)], .06),
    ("Stair", 290, [(7500, -700), (8800, -900), (9300, 0), (9000, 1000), (8000, 1150), (7650, 300)], .03)]
COLUMNS = [((3250, -1750), 250, 330), ((4750, 1650), 300, 420), ((6650, -1500), 330, 460), ((2350, 2500), 210, 330), ((7900, 900), 260, 420), ((5200, -2700), 190, 300)]
_cache = {}


def noise(g, period, seed, flat=False):
    """Smooth lattice noise, about -1..1, fixed in the world. flat = 2D (no Z)."""
    key = (period, seed, flat); dims = np.ceil((HI - LO) / period).astype(int) + 6
    if flat: dims[2] = 1
    if key not in _cache: _cache[key] = np.random.default_rng(seed).uniform(-1, 1, dims).astype(np.float32) * (1.5 if flat else 1.9)
    L = _cache[key]; M = []
    for i in range(3):
        if flat and i == 2: continue
        q = (g.ax[i].astype(float) - LO[i]) / period + 1; j = np.clip(q.astype(int), 0, dims[i] - 4); f = q - j; j0 = j.min(); m = np.zeros((len(q), j.max() - j0 + 4), np.float32); r = np.arange(len(q)); k = j - j0
        m[r, k] = (1 - f) ** 3 / 6; m[r, k + 1] = (3 * f ** 3 - 6 * f ** 2 + 4) / 6; m[r, k + 2] = (-3 * f ** 3 + 3 * f ** 2 + 3 * f + 1) / 6; m[r, k + 3] = f ** 3 / 6; M.append((m, j0))
    mx, x0 = M[0]; my, y0 = M[1]; L = L[x0:x0 + mx.shape[1], y0:y0 + my.shape[1]]
    if flat: return (mx @ L[:, :, 0] @ my.T)[:, :, None]
    mz, z0 = M[2]; L = L[:, :, z0:z0 + mz.shape[1]]; L = np.tensordot(L, mz, (2, 1)); L = np.tensordot(my, L, (1, 1)).transpose(1, 0, 2); return np.tensordot(mx, L, (1, 0))


class Win:
    """A sub-box of a grid that quacks like a grid."""
    def __init__(s, g, sl):
        s.ax = [g.ax[i][sl[i]] for i in range(3)]; s.h = g.h; s.n = np.array([len(a) for a in s.ax]); s.lo = np.array([a[0] for a in s.ax], float); s.X, s.Y, s.Z = np.meshgrid(*s.ax, indexing="ij", sparse=True)


def window(g, lo, hi):
    a = np.maximum(np.floor((np.asarray(lo, float) - g.lo) / g.h).astype(int), 0); b = np.minimum(np.ceil((np.asarray(hi, float) - g.lo) / g.h).astype(int) + 1, g.n)
    if np.any(a >= b): return None, None
    sl = tuple(slice(i, j) for i, j in zip(a, b)); return sl, Win(g, sl)


def ell(g, c, r):
    x, y, z = ((A - ci) for A, ci in zip((g.X, g.Y, g.Z), c)); k0 = np.sqrt((x / r[0]) ** 2 + (y / r[1]) ** 2 + (z / r[2]) ** 2); k1 = np.sqrt((x / r[0] ** 2) ** 2 + (y / r[1] ** 2) ** 2 + (z / r[2] ** 2) ** 2) + 1e-7
    return (k0 * (k0 - 1) / k1).astype(np.float32)


def rbox(g, c, s, r):
    q = [np.abs(A - ci) - (si / 2 - r) for A, ci, si in zip((g.X, g.Y, g.Z), c, s)]; o = np.sqrt(sum(np.maximum(v, 0) ** 2 for v in q))
    return (o + np.minimum(np.maximum(np.maximum(q[0], q[1]), q[2]), 0) - r).astype(np.float32)


def capsule(g, a, b, ra, rb=None):
    a, b = np.array(a, float), np.array(b, float); rb = ra if rb is None else rb; d = b - a
    t = np.clip(((g.X - a[0]) * d[0] + (g.Y - a[1]) * d[1] + (g.Z - a[2]) * d[2]) / (d @ d), 0, 1)
    return (np.sqrt((g.X - a[0] - t * d[0]) ** 2 + (g.Y - a[1] - t * d[1]) ** 2 + (g.Z - a[2] - t * d[2]) ** 2) - (ra + (rb - ra) * t)).astype(np.float32)


def poly(X, Y, P):
    """Signed distance to a 2D polygon, negative inside."""
    P = np.array(P, float); d = np.full(np.broadcast(X, Y).shape, 1e18); s = np.ones(d.shape); n = len(P)
    for i in range(n):
        a, b = P[i], P[i - 1]; e = b - a; wx, wy = X - a[0], Y - a[1]; t = np.clip((wx * e[0] + wy * e[1]) / (e @ e), 0, 1); d = np.minimum(d, (wx - e[0] * t) ** 2 + (wy - e[1] * t) ** 2)
        c1, c2, c3 = Y >= a[1], Y < b[1], e[0] * wy > e[1] * wx; s = np.where((c1 & c2 & c3) | (~c1 & ~c2 & ~c3), -s, s)
    return (s * np.sqrt(d)).astype(np.float32)


def outline(g, i, rough=1.):
    """Shelf outline with a natural wobble. The terrace keeps its bridge lip exact."""
    w = noise(g, 420, 70 + i, True) * 75 + noise(g, 150, 90 + i, True) * 26; k = np.clip(np.hypot(g.X - BR0[0], g.Y - BR0[1]) / 260 - .35, 0, 1) * np.clip(np.hypot(g.X - BR1[0], g.Y - BR1[1]) / 320 - .4, 0, 1)
    return poly(g.X, g.Y, SHELVES[i][2]) + w * k * rough


def ground(g, i):
    """Height of shelf i: gently uneven, flat enough to build on."""
    z = SHELVES[i][1] + noise(g, 520, 30 + i, True) * 7 + noise(g, 170, 50 + i, True) * 2.2
    if i == 0:                                                                        # low banks along the walls, trodden hollows where people walk
        z = z + 34 * _step(np.maximum(np.abs(g.Y) - 1080, -1010 - g.X) + noise(g, 420, 61, True) * 110, 0, 190) * _step(np.hypot(g.X - DRIP[0], g.Y - DRIP[1]), 260, 480) * _step(np.hypot(g.X - RAMP[0][0], g.Y - RAMP[0][1]), 330, 620) * (1 - _step(g.X, 900, 1300))
        z = z - 5 * (1 - _step(path(g), 35, 110))
    return z


def _step(x, a, b): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)


PATHS = [(START, POOL), (POOL, BED - (170, 0, 0)), (POOL, LIFT + (0, 180, 0)), (START, DRIP - (60, 170, 0)), (POOL, BR0 - (120, 0, 0))]


def path(g):
    """Distance to the nearest worn path. The shader in tools/materials_light.py uses the same lines."""
    d = None
    for a, b in PATHS:
        e = (b - a)[:2]; t = np.clip(((g.X - a[0]) * e[0] + (g.Y - a[1]) * e[1]) / (e @ e), 0, 1); q = np.hypot(g.X - a[0] - t * e[0], g.Y - a[1] - t * e[1]); d = q if d is None else np.minimum(d, q)
    return d


RAMP = (np.array((330., 1170., 0.)), np.array((1300., 1130., 322.)))


def ramp(g):
    a, b = RAMP; d = (b - a)[:2]; L = np.linalg.norm(d); d = d / L; t = (g.X - a[0]) * d[0] + (g.Y - a[1]) * d[1]; s = np.abs((g.Y - a[1]) * d[0] - (g.X - a[0]) * d[1]); u = np.clip(t / L, 0, 1)
    return t, s, L, a[2] + (b[2] - a[2]) * (u * .85 + .15 * u * u * (3 - 2 * u))


def void(g):
    """The hollow, before ground, columns or dressing."""
    d = rbox(g, (250, 0, 600), (3550, 3150, 2500), 620)
    for c, r in (((1400, -900, 500), (1500, 1500, 2220)), ((4700, 0, 300), (4300, 4250, 2550)), ((6700, -1700, 200), (2000, 2300, 2050)), ((3300, 2600, 500), (1900, 1800, 1750)),
                 ((3900, -4700, 500), (1250, 1300, 850)), ((8700, 2600, 1100), (1350, 1350, 950)), ((8800, -2700, -150), (1250, 1450, 900)), ((4600, 4600, 750), (1500, 1250, 800))):
        d = smin(d, ell(g, c, r), 320)
    # the corner over the lift and the pool hangs lower, so the hall beyond feels higher
    near = np.clip((900 - g.X) / 1800, 0, 1); d = smax(d, (g.Z - (3700 - 2650 * near)).astype(np.float32), 260)
    d = d + noise(g, 1500, 1) * 190; d = d + noise(g, 620, 2) * 80; d = d + noise(g, 260, 3) * 26
    # beds of harder and softer stone: long shallow steps running round the walls
    w = g.Z + noise(g, 1300, 4) * 130 + g.X * .045; k = 150.; s = w / k - np.floor(w / k); d = d + (np.clip(s / .72, 0, 1) ** 2 - .4) * 34 * np.clip(1 - s, 0, .28) / .28
    return d.astype(np.float32)


def crack(g):
    """Irregular slit along the sun line. Never narrower than the kept-clear shaft."""
    rel = [A - c for A, c in zip((g.X, g.Y, g.Z), CRACK)]; t = sum(a * b for a, b in zip(rel, OUT)); u = np.array((.78, .62, 0.)); u -= OUT * (u @ OUT); u /= np.linalg.norm(u); v = np.cross(OUT, u)
    a = sum(p * q for p, q in zip(rel, u)); b = sum(p * q for p, q in zip(rel, v)); bend = 34 * np.sin(a / 130) + 18 * np.sin(a / 47 + t / 160); half = 118 * np.clip(1 - (np.abs(a) / 390) ** 2.4, 0, 1) ** .6
    d = np.abs(b - bend * np.clip(np.abs(a) / 130 - .4, 0, 1)) - half; d = np.maximum(d, np.abs(a) - 385); return np.maximum(d, -(t + 520)).astype(np.float32)


def shape(g, dressed=None, rng=None):
    """Rock field (negative = air is void; here positive void means rock). Returns rock: negative inside stone."""
    V = void(g); rock = -V
    fl = -1170 + noise(g, 900, 5, True) * 150 + 260 * np.clip((np.hypot((g.X - 3300) / 2600, (g.Y + 300) / 2200) - .75), 0, 1.2); rock = smin(rock, (g.Z - fl).astype(np.float32), 120)
    for (x, y), r, f in COLUMNS:
        sl, w = window(g, (x - 1100, y - 1100, LO[2]), (x + 1100, y + 1100, HI[2])); 
        if sl is None: continue
        bx, by = x + noise(w, 700, 6) * 120, y + noise(w, 700, 7) * 120; q = np.hypot(w.X - bx, w.Y - by) - r - (f - r) * np.clip(np.abs(w.Z - 500) / 1600, 0, 1.2) ** 2 * 2.2; rock[sl] = smin(rock[sl], q.astype(np.float32), 160)
    for i, (n, top, P, spread) in enumerate(SHELVES):
        P = np.array(P); m = 350; sl, w = window(g, (*(P.min(0) - m), LO[2]), (*(P.max(0) + m), top + 700))
        if sl is None: continue
        o = outline(w, i); dep = np.maximum(top - w.Z, 0); o3 = o - dep * spread + noise(w, 330, 8) * 46 * np.clip(dep / 120, 0, 1) + 26 * np.sin(dep / 62 + 2 * noise(w, 700, 9)) * np.clip(dep / 90, 0, 1)
        rock[sl] = smin(rock[sl], smax(o3.astype(np.float32), (w.Z - ground(w, i)).astype(np.float32), 22), 12)
    # ramp up to the lookout
    sl, w = window(g, (100, 700, -300), (1700, 1750, 900))
    if sl is not None:
        t, s, L, z = ramp(w); body = smax(np.maximum(s - 165 - np.maximum(z - w.Z, 0) * .25, np.maximum(-t - 40, t - L - 60)).astype(np.float32), (w.Z - z).astype(np.float32), 16); rock[sl] = smin(rock[sl], body, 12)
    # the broken natural arch between the first ledge and the middle one, and a whole one far off
    for a, b, r, gap in (((3980, 150, -40), (5300, 50, -190), 105, 1), ((5300, -1500, -410), (6900, -2300, -520), 130, 0), ((5600, 2700, 560), (6300, 2500, 800), 120, 0)):
        a, b = np.array(a, float), np.array(b, float); sl, w = window(g, np.minimum(a, b) - 500, np.maximum(a, b) + 600)
        if sl is None: continue
        N = 9; P = [a + (b - a) * k / N + np.array((0, 0, 170 * math.sin(math.pi * k / N))) for k in range(N + 1)]; q = None
        for k in range(N):
            if gap and k in (3, 4, 5): continue
            c = capsule(w, P[k], P[k + 1], r * (.8 if gap and k in (2, 6) else 1)); q = c if q is None else smin(q, c, 60)
        rock[sl] = smin(rock[sl], q, 90)
    return rock


def keep_clear(g, rock):
    """Cut back whatever the dressing pushed into space the game needs."""
    def cut(lo, hi, fn, k=14):
        sl, w = window(g, lo, hi)
        if sl is not None: rock[sl] = smax(rock[sl], -fn(w).astype(np.float32), k)
    cut((-100, -1750, -5), (2300, 100, 3500), lambda w: np.maximum(capsule(w, POOL + (0, 0, 40), CRACK + OUT * 900, 142), 8 - w.Z))
    for i, (n, top, P, _) in enumerate(SHELVES):                                  # head room over every shelf
        P = np.array(P); cut((*(P.min(0) - 50), top - 40), (*(P.max(0) + 50), top + 520), lambda w: smax(np.maximum(outline(w, i) + 130, void(w) + 60).astype(np.float32), np.maximum(ground(w, i) - w.Z, w.Z - top - (430 if i == 0 else 330)).astype(np.float32), 26) if i != 0 else farm_air(w))
    def ramp_air(w): t, s, L, z = ramp(w); return np.maximum(np.maximum(s - 135, np.maximum(-t - 200, t - L - 120)), np.maximum(z - w.Z, w.Z - z - 330))
    cut((50, 800, -20), (1700, 1600, 900), ramp_air); cut((1150, 800, 300), (1900, 1650, 900), lambda w: smax((outline(w, 1) + 45).astype(np.float32), np.maximum(ground(w, 1) - w.Z, w.Z - 760).astype(np.float32), 20))
    cut(LOOK + (0, -2300, -230), (7550, 2600, 1400), lambda w: np.maximum(capsule(w, LOOK + (150, 0, 190), (6600, -100, 420), 150, 900), 110 - w.Z))  # nothing in front of the view
    cut((1780, 60, -260), (2800, 540, 560), lambda w: rbox(w, (2300, 300, 190), (1100, 420, 700), 60) if False else np.maximum(np.maximum(np.abs(w.Y - 300) - 190, np.abs(w.X - 2300) - 345), w.Z - 500) )  # the bridge gap
    cut((1560, 760, 290), (2060, 1540, 700), lambda w: np.maximum(np.maximum(np.abs(w.X - 1800) - 210, np.abs(w.Y - 1150) - 340), np.maximum(ground(w, 1) - w.Z, w.Z - 660)))  # no rocks along the lookout's edge
    cut((2560, 0, 20), (3120, 600, 560), lambda w: np.maximum(np.maximum(np.maximum(np.abs(w.Y - 300) - 230, np.abs(w.X - 2840) - 240), w.Z - 500), ground(w, 2) - w.Z))  # where the bridge lands
    cut((-420, 880, -60), (-80, 1220, 40), lambda w: ell(w, (*DRIP[:2], 6), (135, 115, 46)))                         # basin
    return rock


def farm_air(w):
    """The terrace: the inner rectangle is always open, edges follow the rock."""
    r = rbox(w, (250, 0, 400), (2990, 2700, 1400), 260) ; ex = np.minimum(capsule(w, (*LIFT[:2], 100), (*(LIFT[:2] + (0, 500)), 100), 190), capsule(w, (*START[:2], 100), (*POOL[:2], 100), 170))
    r = np.maximum(r, void(w) + 40); r = np.minimum(r, ex); z = ground(w, 0); sh = np.minimum(outline(w, 1) - 20, _ramp_body(w)); return np.maximum(np.maximum(r, z + 3.5 - w.Z), -sh)


def _ramp_body(w):
    t, s, L, z = ramp(w); return np.maximum(s - 190, np.maximum(-t - 60, t - L - 60))
