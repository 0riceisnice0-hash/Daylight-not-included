"""The Beta 2 hall as a signed field, Unreal cm: one flat buildable floor, a river along the -Y wall, a lookout shelf in the -X wall."""
import math, os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(os.path.dirname(HERE), "scripts")]
import numpy as np
from sdf import Grid, smin, smax, nets

LO, HI = np.array((-3100., -3000., -330.)), np.array((8800., 6500., 3600.))
START = np.array((-900., 250., 0.)); CRACK = np.array((1400., -1300., 2600.)); POOL = np.array((300., -300., 0.)); BED = np.array((1000., -250., 0.)); LIFT = np.array((-500., -900., 0.))
LOOK = np.array((-1950., 3500., 320.)); RAMP = (np.array((-1860., 1500., 0.)), np.array((-1860., 2720., 320.)))
OUT = (CRACK - POOL) / np.linalg.norm(CRACK - POOL)
FLOOR = ((-1600., -1550.), (7200., 5000.))                  # the buildable rectangle, river not included
RIVER_Y, WATER, BEDZ = (-2050., -1550.), -20., -48.
TUNNEL = (900., 420.)                                       # y and half width kept solid in the -X wall for the village stairs
PILLARS = [((6350, 350), 250), ((6150, 3950), 280), ((3150, 4250), 240), ((600, 4150), 230)]
# mouth centre, reach into the wall, all at floor level: (centre x, y), (half x, half y), height
ALCOVES = [((1950, 5250), (850, 950), 900), ((4700, 5300), (800, 1000), 1100), ((7500, 2200), (1000, 900), 1200)]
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


def capsule(g, a, b, ra, rb=None):
    a, b = np.array(a, float), np.array(b, float); rb = ra if rb is None else rb; d = b - a
    t = np.clip(((g.X - a[0]) * d[0] + (g.Y - a[1]) * d[1] + (g.Z - a[2]) * d[2]) / (d @ d), 0, 1)
    return (np.sqrt((g.X - a[0] - t * d[0]) ** 2 + (g.Y - a[1] - t * d[1]) ** 2 + (g.Z - a[2] - t * d[2]) ** 2) - (ra + (rb - ra) * t)).astype(np.float32)


def _step(x, a, b): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)


def rect(X, Y, c, h, r):
    """Rounded rectangle in plan, negative inside."""
    qx, qy = np.abs(X - c[0]) - h[0] + r, np.abs(Y - c[1]) - h[1] + r
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r


PATHS = [(START, POOL), (POOL, BED - (170, 0, 0)), (POOL, LIFT + (0, 180, 0)), (LIFT + (250, 100, 0), np.array((300., -1480., 0.))), (POOL, np.array((1900., 900., 0.)))]


def path(g):
    """Distance to the nearest worn path. The shader in tools/materials_light.py uses the same lines."""
    d = None
    for a, b in PATHS:
        e = (b - a)[:2]; t = np.clip(((g.X - a[0]) * e[0] + (g.Y - a[1]) * e[1]) / (e @ e), 0, 1); q = np.hypot(g.X - a[0] - t * e[0], g.Y - a[1] - t * e[1]); d = q if d is None else np.minimum(d, q)
    return d


def river(g):
    """Distance from the river's edge in plan, negative over the water."""
    w = noise(g, 900, 40, True) * 45 + noise(g, 320, 41, True) * 14; return np.maximum(g.Y - (RIVER_Y[1] - 62 + w), (RIVER_Y[0] - 100) - g.Y)


def ground(g):
    """Floor height: within a few cm of level everywhere, then a soft bank into the river."""
    z = np.clip(noise(g, 620, 30, True) * 2.0 + noise(g, 190, 31, True) * .8, -3, 3) - 1.0 * (1 - _step(path(g), 35, 110))
    s = _step(-river(g), -58, 85); return (z * (1 - s) + (BEDZ + noise(g, 170, 32, True) * 5) * s).astype(np.float32)


def ramp(g):
    a, b = RAMP; d = (b - a)[:2]; L = np.linalg.norm(d); d = d / L; t = (g.X - a[0]) * d[0] + (g.Y - a[1]) * d[1]; s = np.abs((g.Y - a[1]) * d[0] - (g.X - a[0]) * d[1]); u = np.clip(t / L, 0, 1)
    return t, s, L, a[2] + (b[2] - a[2]) * (u * .85 + .15 * u * u * (3 - 2 * u))


def roof(g):
    e = _step(rect(g.X, g.Y, (2800, 1450), (4400, 3550), 900), -2600, 0); start = np.clip((1500 - g.X) / 2600, 0, 1) * np.clip((1800 - g.Y) / 2600, 0, 1)
    z = 2960 - 330 * e - 330 * start + noise(g, 1700, 2, True) * 120
    near = 1 - _step(np.hypot(g.X - CRACK[0], g.Y - CRACK[1]), 350, 1300); return (z + (2520 - z) * near).astype(np.float32)      # the rock comes down to meet the opening


def void(g, rough=1.):
    """The hollow with no floor in it."""
    n = (noise(g, 1500, 1) * 120 + noise(g, 620, 3) * 52 * rough + noise(g, 260, 4) * 14 * rough); lean = 330 * _step(g.Z, 500, 2900)
    # buttresses and bays: the walls push in and fall back as they run along, always outside the floor
    fold = np.abs(noise(g, 780, 9, True)) ** .8 * 250 * (1 - .6 * _step(g.Z, 700, 2600)); d = rect(g.X, g.Y, (2800, 1425), (4640, 3715), 620) + lean + n - fold + 70
    wx, wy = g.X + noise(g, 700, 10, True) * 150, g.Y + noise(g, 700, 11, True) * 150
    for c, h, top in ALCOVES:                                                           # wide low vaults, not doorways
        q = rect(wx, wy, c, h, 420); k = np.sqrt(np.maximum(q / min(h) + 1, 0) ** 2 * .55 + (np.maximum(g.Z, 0) / top) ** 2); d = smin(d, np.maximum(q, (k - 1) * min(h) * .8).astype(np.float32) + n * .5, 260)
    look = smax((rect(g.X, g.Y, (-1900, 2960), (640, 1640), 330) + n * .5).astype(np.float32), (g.Z - 1500).astype(np.float32), 500); d = smin(d, look, 190)
    d = smax(d.astype(np.float32), (g.Z - roof(g) + noise(g, 620, 5) * 40 * rough).astype(np.float32), 900)
    if rough:                                                                           # layers of harder and softer stone run level round the hall, strong in places, worn away in others
        lay = g.Z + noise(g, 1300, 12) * 110 + g.X * .03; k = 210.; s = lay / k - np.floor(lay / k); keep = np.clip(noise(g, 1000, 13) + .55, 0, 1) * _step(g.Z, 40, 160)
        d = d + (np.clip(s / .72, 0, 1) ** 2 - .4) * 44 * np.clip(1 - s, 0, .28) / .28 * keep
        d = d - 24 * np.abs(np.sin(g.X / 74 + 1.6 * noise(g, 330, 14, True))) * _step(-g.Y, 1500, 2100) * _step(g.Z, 60, 300) * np.clip(noise(g, 1100, 15, True) + .4, 0, 1)      # water-worn flutes over the river
    for x, s in ((-1700, -1), (7300, 1)):                                               # low arches where the river comes in and goes out
        d = smin(d, (np.hypot((g.Y + 1840) / 1.9, np.maximum(g.Z + 20, 0)) - 104 + 30 * np.clip(s * (g.X - x) / 500, 0, 9) + np.maximum(np.abs(g.X - x) - 800, 0)).astype(np.float32), 40)
    return d.astype(np.float32)


def crack(g):
    """Irregular slit along the sun line, opening outwards so the sky shows from below. Never narrower than the kept-clear shaft."""
    rel = [A - c for A, c in zip((g.X, g.Y, g.Z), CRACK)]; t = sum(a * b for a, b in zip(rel, OUT)); u = np.array((.78, .62, 0.)); u -= OUT * (u @ OUT); u /= np.linalg.norm(u); v = np.cross(OUT, u)
    a = sum(p * q for p, q in zip(rel, u)); b = sum(p * q for p, q in zip(rel, v)); flare = 1 + .35 * np.clip(t / 500, 0, 1); bend = 34 * np.sin(a / 130) + 18 * np.sin(a / 47 + t / 160); half = 135 * flare * np.clip(1 - (np.abs(a) / (430 * flare)) ** 2.4, 0, 1) ** .6
    d = np.abs(b - bend * np.clip(np.abs(a) / 130 - .4, 0, 1)) - half; d = np.maximum(d, np.abs(a) - 425 * flare); return np.maximum(d, -(t + 620)).astype(np.float32)


def shelf(g):
    """Lookout shelf and its ramp, both outside the main floor."""
    o = rect(g.X, g.Y, (-2080, 3560), (445, 860), 120) + noise(g, 300, 33, True) * 16; s = smax(o.astype(np.float32), (g.Z - 320 - noise(g, 420, 34, True) * 3).astype(np.float32), 14)
    t, q, L, z = ramp(g); return smin(s, smax(np.maximum(q - 190, np.maximum(-t - 30, t - L - 90)).astype(np.float32), (g.Z - z).astype(np.float32), 14), 10)


def pillars(g, rock, rough=1.):
    for (x, y), r in PILLARS:
        sl, w = window(g, (x - 1000, y - 1000, LO[2]), (x + 1000, y + 1000, HI[2]))
        if sl is None: continue
        bx, by = x + noise(w, 900, 6) * 70, y + noise(w, 900, 7) * 70; q = np.hypot(w.X - bx, w.Y - by) - r - 260 * _step(w.Z, 900, 2900) ** 1.4 - 60 * (1 - _step(w.Z, 0, 420)) + noise(w, 420, 8) * 38 * rough; rock[sl] = smin(rock[sl], q.astype(np.float32), 260)


def shape(g, rough=1.):
    """Rock field: negative inside stone."""
    rock = -void(g, rough); pillars(g, rock, rough); rock = smin(rock, (g.Z - ground(g)).astype(np.float32), 18)
    sl, w = window(g, (-2900, 1300, -300), (-1300, 4700, 700))
    if sl is not None: rock[sl] = smin(rock[sl], shelf(w).astype(np.float32), 10)
    return rock


def keep_clear(g, rock):
    """Cut back whatever the dressing pushed into space the game needs."""
    def cut(lo, hi, fn, k=14):
        sl, w = window(g, lo, hi)
        if sl is not None: rock[sl] = smax(rock[sl], -fn(w).astype(np.float32), k)
    cut((-100, -1800, -5), (2400, 100, 3600), lambda w: np.maximum(capsule(w, POOL + (0, 0, 40), CRACK + OUT * 1000, 142), 12 - w.Z))
    def floor_air(w):
        p = np.min([np.hypot(w.X - x, w.Y - y) - r - 175 for (x, y), r in PILLARS], 0); e = rect(w.X, w.Y, (2800, 1700), (4330, 3230), 200)
        return np.maximum(np.maximum(np.maximum(e, -p), ground(w) + 1.5 - w.Z), w.Z - 420)
    cut((-1700, -1700, -60), (7300, 5100, 460), floor_air)
    def ramp_air(w): t, s, L, z = ramp(w); return np.maximum(np.maximum(s - 160, np.maximum(-t - 260, t - L - 200)), np.maximum(z + 1.5 - w.Z, w.Z - z - 330))
    cut((-2200, 1150, -20), (-1500, 3100, 800), ramp_air)
    cut((-2500, 2600, 300), (-1400, 4500, 900), lambda w: np.maximum(rect(w.X, w.Y, (-1850, 3560), (520, 760), 120), np.maximum(321.5 - w.Z, w.Z - 800)))
    return rock
