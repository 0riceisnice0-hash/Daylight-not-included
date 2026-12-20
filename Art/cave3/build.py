"""The Hollow, pass 1 (greybox): exact flat floor, 30 degree slope tunnel, ramp, walls, roof, lift shaft, plaza. Writes Art/export/cave3.
usage: blender -b -P build.py        Every polygon is built in Unreal cm and oriented so its normal points into the air (the room)."""
import os, sys; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(os.path.dirname(HERE), "scripts")]
import common
from common import *
from layout import *
common.EXPORT = os.environ.get("DNI_CAVE_EXPORT") or os.path.join(ART, "export", "cave3"); os.makedirs(common.EXPORT, exist_ok=True)
for n, c in (("M_Hollow_Rock", (.2, .23, .31)), ("M_Hollow_Floor", (.25, .2, .15)), ("M_Water", (.1, .15, .18))):
    if n not in common.MATS: common.MATS.append(n); common.FALLBACK[n] = c


class Poly:
    def __init__(s): s.P = []; s.air = []; s.col = []; s.free = []
    def add(s, pts, air, col=(1, 0, 0, 0), free=False):
        """pts: convex polygon (any winding); air: a vector from the surface into the room."""
        p = np.array(pts, float); n = np.cross(p[1] - p[0], p[2] - p[0])
        if n @ np.array(air, float) < 0: p = p[::-1]
        s.P.append(p); s.col.append(col); s.free.append(free)
    def build(s, name, material="M_Hollow_Rock", sculpt=None):
        V, T, C, FR = [], [], [], []
        for p, c, f in zip(s.P, s.col, s.free):
            o = len(V); V += [tuple(q) for q in p]; C += [c] * len(p); FR += [f] * len(p); T += [(o, o + k, o + k + 1) for k in range(1, len(p) - 1)]
        V = np.array(V); T = np.array(T); key = np.round(V * 4).astype(np.int64); _, idx, inv = np.unique(key, axis=0, return_index=True, return_inverse=True); inv = inv.ravel()
        col = np.array(C, np.float32)[idx]; V = V[idx]; T = inv[T]; allfree = np.ones(len(V), bool); np.logical_and.at(allfree, inv, np.array(FR)); pinned = ~allfree; T = T[(T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2])]
        NN = None
        if sculpt is not None:
            V, col, NN = sculpt(V, T, col, pinned)
        me = bpy.data.meshes.new(name); me.vertices.add(len(V)); me.vertices.foreach_set("co", (V * [.01, -.01, .01]).ravel()); F = T[:, ::-1]
        me.loops.add(F.size); me.loops.foreach_set("vertex_index", F.ravel().astype(np.int32)); me.polygons.add(len(F)); me.polygons.foreach_set("loop_start", np.arange(len(F), dtype=np.int32) * 3); me.update()
        ca = me.color_attributes.new(name="Col", type="BYTE_COLOR", domain="POINT"); ca.data.foreach_set("color", col.ravel())
        FN = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); ax = np.abs(FN).argmax(1); P = V[T.ravel()] / 400; A = np.repeat(ax, 3); uv = me.uv_layers.new(name="UVMap")
        uv.data.foreach_set("uv", np.column_stack([np.where(A == 0, P[:, 1], P[:, 0]), np.where(A == 2, P[:, 1], P[:, 2])]).ravel())
        me.polygons.foreach_set("use_smooth", [NN is not None] * len(F))
        if NN is not None: me.normals_split_custom_set_from_vertices((NN * [1, -1, 1]).tolist())
        ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); me.materials.append(mat(material)); return ob


def rect_xy(P, x0, x1, y0, y1, z, col=(1, 1, 0, 0), air=(0, 0, 1)): P.add([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], air, col)


X0, X1 = HALL["x"]; Y0, Y1 = HALL["y"]; ROOF = HALL["roof"]; YW = HALL["wall_y_west"]; WALL = (.8, 0, 0, 0)


def floor():
    P = Poly()
    for x0, x1, y0, y1 in ((X0, PORTALX, Y0, YW), (PORTALX, FOOTX, Y0, RAMPY[0]), (FOOTX, X1, Y0, Y1)):          # cut into long strips so no triangle is huge
        xs = np.unique(np.r_[np.arange(x0, x1, 50.), x0, x1]); ys = np.unique(np.r_[np.arange(y0, y1, 50.), y0, y1])
        if x0 == FOOTX: xs = np.unique(np.r_[xs, np.arange(1400, 1701, 25.)]); ys = np.unique(np.r_[ys, np.arange(2000, 2301, 25.)])        # fine cells round the Sunspot for its worn ring
        if x0 == PORTALX: xs = np.unique(np.r_[xs, np.arange(SLICE[0], SLICE[1] + .1, 12.5)]); ys = np.unique(np.r_[ys, np.arange(SLICE[2], SLICE[3] + .1, 12.5)])     # Beta 3 style-gate slice: fine enough for broken rock faces
        for a, b in zip(xs[:-1], xs[1:]):
            for c, d in zip(ys[:-1], ys[1:]):
                r = math.hypot((.5 * (a + b) - SUNSPOT[0]) / 2., .5 * (c + d) - SUNSPOT[1]); ring = math.exp(-((r - 62) / 14.) ** 2); inside = float(r < 56)      # oval 90 x 180 (wear ring at its rim, bleached stone inside)
                rect_xy(P, a, b, c, d, 0., (1, min(1, ring + .6 * inside), 0, 0))
    return P


def rect_dist(x, y):
    """Distance from (x, y) to the nearest flat area (buildable rectangles, the home zone). Zero on them."""
    d = np.full(len(x), 1e9)
    for r in RECTS + [HOME]: d = np.minimum(d, np.hypot(np.maximum(np.maximum(r[0] - x, x - r[2]), 0), np.maximum(np.maximum(r[1] - y, y - r[3]), 0)))
    return d


def margin_h(V, flat=True):
    """Height of the floor (0 on the flat areas), and the distance to the flat areas."""
    x, y, z = V.T; d = rect_dist(x, y); n1, n2 = vnoise(V, 650, 61), vnoise(V, 170, 62)
    h = sstep(d, 0, 120) * (np.minimum(.5 * d, 135) * (.8 + .35 * n1) + 32 * np.clip(vnoise(V, 300, 63) - .2, 0, 1) * sstep(d, 100, 400) + 9 * n2 * sstep(d, 60, 300))
    stal = np.clip((vnoise(V, 420, 64) - .45) / .55, 0, 1) ** 1.5; rocks = np.clip(vnoise(V, 140, 65) - .3, 0, 1)                                       # stalagmites and loose rocks, only in the margin
    wd = np.minimum.reduce([x - X0, X1 - x, y - Y0, np.where(x < PORTALX, YW - y, 1e9)])                                                           # distance to the nearest wall
    h = h + 235 * stal * sstep(d, 180, 420) * sstep(wd, 250, 500) + 30 * rocks * sstep(d, 60, 200)
    h = np.clip(np.maximum(h, 0), 0, 260)
    if flat:                                                                                                       # Beta 3: level hollows where water lies, so no gap shows under it
        for px, py, r, hs in WATER_SITES:
            m = (1 - sstep(np.hypot(x - px, y - py), r, r + 120)) * sstep(d, 0, 30); h = h * (1 - m) + hs * m
    return h, d, n2


# Beta 3: where water lies in the rubble margin (x, y, radius). The pool is DNIMineCorner's (keep in step with DNIMineCorner.cpp);
# the others get FACTORYART's puddles. Each is levelled at the height its middle had.
POOL_SITE = (-6300., -2200.)
_WS = [(*POOL_SITE, 140.), (-6330., 1050., 110.), (-6340., -450., 110.)]
WATER_SITES = []


def water_sites(): WATER_SITES[:] = [(px, py, r, float(margin_h(np.array([[px, py, 0.]]), False)[0][0]) - 4) for px, py, r in _WS]


def floor_sculpt(V, T, col, pinned):
    """The floor stays dead flat on the buildable rectangles and the home zone; the margin round them is a low rubble slope up to the walls."""
    h, d, n2 = margin_h(V); D = V.copy(); D[:, 2] += h; c = col.copy(); m = d > 0
    c[m, 0] = np.clip(.8 - .35 * sstep(d[m], 0, 300), .3, 1); c[m, 1] = np.clip(.75 - .2 * n2[m], 0, 1); c[m, 2] = np.clip(.2 + .75 * np.clip(vnoise(V[m], 500, 66) * 1.4 + .2, 0, 1) * sstep(d[m], 40, 300), 0, 1); c[m, 0] = c[m, 0] * (1 - .25 * np.clip(vnoise(V[m], 500, 66), 0, 1)); c[m, 3] = 0
    D, c = slice_floor(V, D, c, d)
    return D, c, vertex_normals(D, T)


# ---------------------------------------------------------------- Beta 3 STYLE GATE slice: one wall-and-floor junction done properly
# The rubble strip at the foot of the ramp's retaining rock face, x SLICE[0]..SLICE[1], y SLICE[2]..SLICE[3] (the face is at y 1850).
# Rocks are part of the floor mesh itself: each is a convex block of flat broken faces (the lowest of several tilted planes), so it has
# hard-won facets and an uneven outline, and soil banks up round its foot. Stalagmites are tall narrow blocks on a flowstone skirt.
# The puddle is a real dip in the ground; the water surface (SM_Hollow_SliceWater) sits below the rim and tucks under the bank.
SLICE = (-100., 900., 1500., 1850.)
PUDDLE = dict(c=(560., 1615.), r=(78., 46.), depth=10.)
# Rocks: each is the convex hull of a handful of random points in a squashed, tilted box, so it has a few big flat broken faces and an
# outline that is never round. Two or three overlap in a clump. Strata slabs poke out of the soil at an angle. Chunks sit half sunk in the
# retaining face. All flat shaded and pushed well below the ground: there is no base to see; soil heaps round their feet instead.
ROCKS = [   # centre x, y, z (above the soil), size x, y, z, yaw, pitch, roll, points
    (330., 1790., 40., 210., 120., 190., 15., 8., -6., 16), (250., 1745., 10., 140., 90., 110., -30., -12., 5., 12),
    (420., 1815., 70., 150., 80., 160., 60., 4., 10., 13), (520., 1800., 20., 110., 80., 120., 5., -8., 0., 11),
    (150., 1700., -18., 260., 60., 75., 28., -24., 4., 12), (60., 1650., -22., 190., 50., 60., 34., -26., 0., 10),     # tilted strata slabs
    (445., 1665., -10., 130., 70., 58., -15., 10., 18., 11), (705., 1730., 10., 120., 95., 140., 40., 3., -4., 13),
    (760., 1790., 50., 100., 80., 150., -20., 0., 6., 11), (640., 1770., -5., 70., 60., 70., 0., 0., 0., 9),
    (300., 1862., 260., 120., 60., 200., 10., 0., 30., 12), (600., 1866., 190., 160., 60., 120., -10., 0., -20., 12),        # chunks in the face
    (80., 1866., 420., 140., 60., 160., 20., 0., 10., 12), (720., 1862., 70., 110., 50., 90., 0., 0., 0., 10),
]
_SLICE_TOP = None   # (xs, ys, rock top z grid) set by slice_rocks()
def slice_soil(x, y):
    return 2 + .30 * np.clip(y - 1530, 0, None) + 6 * vnoise(np.c_[x, y, 0 * x], 90, 71)
def puddle_dip(x, y):
    cx, cy = PUDDLE["c"]; rx, ry = PUDDLE["r"]; a = np.arctan2(y - cy, x - cx)
    rr = np.hypot((x - cx) / rx, (y - cy) / ry) / (1 + .18 * np.sin(3 * a + 1) + .1 * np.sin(5 * a + 2))
    return PUDDLE["depth"] * (1 - sstep(rr, .45, 1.15)), rr
def slice_rocks():
    """The retaining face over the slice becomes bedded rock: layers 50-130 cm thick that dip the same way, each split into blocks by
    joints, each block a convex hull with broken faces. The bottom layer steps out into the floor as a ledge and goes under the soil;
    a few blocks that fell off it lie half buried. Flat shaded. Also a 12.5 cm grid of how high rock stands, for the soil banks."""
    global _SLICE_TOP
    import bmesh
    from mathutils.bvhtree import BVHTree
    from mathutils import Euler
    rng = np.random.default_rng(31); Vs, Ts, Cs = [], [], []; o = 0
    def hull(P, wet_top=True):
        nonlocal o
        bm = bmesh.new()
        for p in P: bm.verts.new(p)
        bmesh.ops.convex_hull(bm, input=bm.verts[:]); bmesh.ops.dissolve_limit(bm, angle_limit=math.radians(3), verts=bm.verts[:], edges=bm.edges[:])
        bmesh.ops.triangulate(bm, faces=bm.faces[:]); bm.verts.index_update()
        V = np.array([v.co[:] for v in bm.verts]); T = np.array([[v.index for v in f.verts] for f in bm.faces]); bm.free()
        c0 = V.mean(0); FN = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); flip = (FN * (V[T].mean(1) - c0)).sum(1) < 0; T[flip] = T[flip][:, ::-1]
        V = V[T].reshape(-1, 3); T = np.arange(len(V)).reshape(-1, 3)
        FN = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); FN /= np.linalg.norm(FN, axis=1, keepdims=True) + 1e-9; up = np.repeat(FN[:, 2], 3); down = up < -.5
        zt = np.clip((V[:, 2] - V[:, 2].min()) / max(1., np.ptp(V[:, 2])), 0, 1)
        C = np.c_[np.where(down, .35, .55 + .4 * zt), .05 + 0 * zt, np.clip(.2 + .5 * (up > .6) * wet_top, 0, 1), np.where(np.abs(up) < .3, .35, .05)]
        Vs.append(V); Ts.append(T + o); Cs.append(C); o += len(V)
    def block(x0, x1, z0, z1, yf, yb=1985., chip=10.):
        """A jointed block: front face near y yf, back hidden in the wall, bedding planes top and bottom dipping with the strata."""
        dip = lambda x: .10 * (x - 400.)
        pts = []
        for x in np.linspace(x0, x1, 4):
            for z, yy in ((z0, yf + rng.uniform(-6, 10)), (z1, yf + rng.uniform(0, 24)), (.5 * (z0 + z1), yf - rng.uniform(0, chip))):
                pts.append((x + rng.uniform(-chip, chip), yy, z + dip(x) + rng.uniform(-chip * .4, chip * .4)))
            pts += [(x, yb, z0 + dip(x)), (x, yb, z1 + dip(x))]
        for _ in range(4): pts.append((rng.uniform(x0, x1), yf - rng.uniform(-4, chip * 1.5), rng.uniform(z0, z1) + dip(.5 * (x0 + x1))))
        hull(np.array(pts))
    # layers up the face
    z = -60.; k = 0; prev_out = 0.
    while z < 820:
        t = rng.uniform(55, 130) if k else 95.; x = SLICE[0] - rng.uniform(0, 80)
        out = rng.uniform(90, 170) if k == 0 else max(5., prev_out - rng.uniform(15, 60))                           # each layer steps back: no overhang over the soil
        prev_out = out
        while x < SLICE[1] + 40:
            w = rng.uniform(90, 230); x1 = min(x + w, SLICE[1] + 60)
            top = z + t
            if top + .10 * (x1 - 400.) + 12 < zf(x1) - 70 and top + .10 * (x - 400.) + 12 < zf(x) - 70:
                block(x + rng.uniform(2, 5), x1 - rng.uniform(2, 5), z - 2, top, 1850. - out - rng.uniform(-10, 18), chip=6 + .06 * w)
            x = x1
        z += t; k += 1
    # blocks that fell off the bottom ledge and lie in the soil
    for cx, cy, sx, sy, sz, yaw, tilt in ((60., 1650., 120., 70., 45., 20., 14.), (300., 1610., 90., 60., 40., -35., 22.), (420., 1740., 150., 90., 45., 8., -10.),
                                          (780., 1700., 80., 55., 40., 50., 18.), (640., 1660., 50., 40., 28., 0., 30.)):
        base = float(slice_soil(np.array([cx]), np.array([cy]))[0])
        P = np.c_[rng.uniform(-.5, .5, 16), rng.uniform(-.5, .5, 16), rng.choice([-.5, .5], 16) + rng.uniform(-.08, .08, 16)] * [sx, sy, sz]
        R = np.array(Euler((math.radians(tilt), math.radians(rng.uniform(-8, 8)), math.radians(yaw)), "XYZ").to_matrix())
        hull(P @ R.T + [cx, cy, base - sz * .12])
    V, T, C = np.concatenate(Vs), np.concatenate(Ts), np.concatenate(Cs)
    tree = BVHTree.FromPolygons(V.tolist(), T.tolist())
    xs = np.arange(SLICE[0] - 100, SLICE[1] + 100.1, 12.5); ys = np.arange(SLICE[2] - 50, 1950.1, 12.5); top = np.full((len(xs), len(ys)), -1e9)
    for i, x in enumerate(xs):
        for j, y in enumerate(ys):
            h = tree.ray_cast(Vector((x, y, 2000.)), Vector((0, 0, -1)), 4000)
            if h[0] is not None: top[i, j] = h[0][2]
    _SLICE_TOP = (xs, ys, top); print("CHECK slice rocks tris", len(T))
    return V, T, C
def _bank(x, y, soil):
    """Soil heaps up against the rocks: up to half the rock's height above the soil at its foot, falling away over about 70 cm."""
    xs, ys, top = _SLICE_TOP; i = np.clip(np.round((x - xs[0]) / 12.5).astype(int), 0, len(xs) - 1); j = np.clip(np.round((y - ys[0]) / 12.5).astype(int), 0, len(ys) - 1)
    out = soil.copy()
    for di in range(-6, 7):
        for dj in range(-6, 7):
            dist = 12.5 * math.hypot(di, dj)
            if dist > 78: continue
            t = top[np.clip(i + di, 0, len(xs) - 1), np.clip(j + dj, 0, len(ys) - 1)]
            out = np.maximum(out, soil + np.clip(t - soil, 0, 120) * .5 - dist * .55 - 4)
    return out, top[i, j]
def slice_z(x, y):
    soil = slice_soil(x, y) * sstep(y, SLICE[2], SLICE[2] + 40)
    cxp, cyp = PUDDLE["c"]; flat = 1 - sstep(np.hypot((x - cxp) / 1.5, y - cyp), 60, 140); soil = soil * (1 - flat) + float(slice_soil(np.array([cxp]), np.array([cyp]))[0]) * flat
    dip, rr = puddle_dip(x, y); soil = soil - dip
    bank, rock = _bank(x, y, soil)
    bank = np.where(rr < 1.25, soil, bank)                                                                                 # the puddle keeps its dip
    bank = bank * sstep(y, SLICE[2], SLICE[2] + 40)                                                                        # the buildable floor's edge stays at z 0
    return bank, rock, bank, dip, rr
def slice_floor(V, D, c, d):
    x, y = V[:, 0], V[:, 1]
    m = sstep(x, SLICE[0], SLICE[0] + 150) * (1 - sstep(x, SLICE[1] - 150, SLICE[1])) * (y > SLICE[2] + .5)
    if not m.any(): return D, c
    z, rock, bank, dip, rr = slice_z(x, y)
    D = D.copy(); D[:, 2] = D[:, 2] * (1 - m) + z * m
    rockness = 0 * x + 0.                                                                                                  # the rock itself is SM_Hollow_SliceRocks
    cc = c.copy()
    cc[:, 3] = cc[:, 3] * (1 - m) + rockness * m                                                                          # A: bare broken rock
    cc[:, 2] = cc[:, 2] * (1 - m) + np.clip(.25 + .5 * sstep(rr, 1.6, .9) + .35 * ((rock > -1e8) * (1 - sstep(rock - bank, 0, 60))), 0, 1) * m   # B: damp round the puddle and at rock feet
    cc[:, 0] = cc[:, 0] * (1 - m) + np.clip(.95 - .45 * np.exp(-((rock - bank) / 12.) ** 2) * (rock > -1e8) - .35 * dip / 10, .35, 1) * m        # R: dark in the contact creases
    cc[:, 1] = cc[:, 1] * (1 - m) + (1 - rockness) * .8 * m
    return D, cc


def slice_water():
    """The puddle's surface: level, 1.5 cm under the lowest point of its rim, reaching 4 cm past the waterline so its edge is under the bank."""
    cx, cy = PUDDLE["c"]; rx, ry = PUDDLE["r"]; a = np.linspace(0, 2 * math.pi, 49)[:-1]
    ring = np.array([[cx + math.cos(t) * rx * 1.05, cy + math.sin(t) * ry * 1.05] for t in a]); L = float(slice_z(ring[:, 0], ring[:, 1])[0].min()) - 1.5
    V = [(cx, cy, L)]
    for t in a:
        for r in np.arange(5., 400., 2.):
            px, py = cx + math.cos(t) * r, cy + math.sin(t) * r
            if slice_z(np.array([px]), np.array([py]))[0][0] > L + .5: break
        V.append((cx + math.cos(t) * (r + 4), cy + math.sin(t) * (r + 4), L))
    n = len(a); T = [(0, 1 + i, 1 + (i + 1) % n) for i in range(n)]
    V = np.array(V); T = np.array(T); FN = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); T[FN[:, 2] < 0] = T[FN[:, 2] < 0][:, ::-1]
    print("CHECK puddle level", round(L, 1), "rim", round(float(np.hypot(V[1:, 0] - cx, V[1:, 1] - cy).max()), 1))
    return V, T, np.tile([.4, 0, 1, 0], (len(V), 1))


def margin_props():
    """Where FACTORYART's rocks, puddles and glowing clusters go: only in the rubble margin, never on the flat floor, the beam path, the ramp or the home zone. Heights come from the same floor function."""
    rng = np.random.default_rng(7); xs, ys = np.meshgrid(np.arange(X0 + 100, X1, 110.), np.arange(Y0 + 100, Y1, 110.)); P = np.column_stack([xs.ravel() + rng.uniform(-40, 40, xs.size), ys.ravel() + rng.uniform(-40, 40, xs.size), np.zeros(xs.size)])
    h, d, _ = margin_h(P); x, y = P[:, 0], P[:, 1]
    wd = np.minimum.reduce([x - X0, X1 - x, y - Y0, np.where(x < PORTALX, YW - y, 1e9)])
    ok = (d > 90) & (d < 520) & (wd > 170) & ~((x > -1400) & (y > 1450)) & ~(x > 2150) & ~((y > 1850) & (x > -1400))
    def slope(px, py):
        q = np.array([[px + dx, py + dy, 0] for dx, dy in ((100, 0), (-100, 0), (0, 60), (0, -60))]); hh, _, _ = margin_h(q); return hh.max() - hh.min(), hh.max()
    out = []; used = []
    for i in np.flatnonzero(ok):
        px, py = P[i, 0], P[i, 1]
        if any(np.hypot(px - a, py - b) < 210 for a, b in used) or rng.random() > .85: continue
        r = rng.random(); far = px < -4200 or (px > 700 and py > 1200)                                                                             # the far end and the ramp foot get the glowing clusters
        rg, hmax = slope(px, py); yaw = float(rng.uniform(0, 360))
        if any(math.hypot(px - a, py - b) < r_ + 200 for a, b, r_, _ in WATER_SITES): continue
        if r < .56: out.append(("SM_Rock_Boulder_" + "ABCDE"[int(rng.integers(5))], px, py, float(h[i]) - 12, yaw, 1.0))
        elif r < .76: out.append(("SM_Rock_Stalagmites_" + "ABC"[int(rng.integers(3))], px, py, float(h[i]) - 8, yaw, 1.0))
        else: out.append(("SM_Rock_MushroomCluster" if (rng.random() < .5 or not far) else "SM_Rock_CrystalCluster", px, py, float(h[i]) - 6, yaw, 1.0))
        used.append((px, py))
    for k, (px, py, r_, hs) in enumerate(WATER_SITES[1:]):
        out.append(("SM_Rock_Puddle_" + "AB"[k % 2], px, py, hs + .8, float(rng.uniform(0, 180)), 1.0))
    write_json(dict(version=1, props=[dict(mesh=m, x=round(float(a), 1), y=round(float(b), 1), z=round(float(c), 1), yaw=round(e, 1), scale=s) for m, a, b, c, e, s in out]), "margin_props.json"); print("CHECK props", len(out))


yc_, hc_, RAD = (RAMPY[0] + RAMPY[1]) / 2, TUNV - 300., 300.
ARCH = [(RAMPY[0], 0.), (RAMPY[0], hc_ * .5), (RAMPY[0], hc_)] + [(yc_ + RAD * math.cos(math.radians(t)), hc_ + RAD * math.sin(math.radians(t))) for t in range(165, 14, -15)] + [(RAMPY[1], hc_), (RAMPY[1], hc_ * .5), (RAMPY[1], 0.)]
XT = np.unique(np.r_[np.arange(X0, X1 + 1, 100.), FOOTX, PORTALX, np.arange(-100., 901., 25.)]); YT = np.unique(np.r_[np.arange(Y0, Y1 + 1, 100.), RAMPY[0], RAMPY[1], YW])      # Beta 3: XT finer over the style-gate slice
ticks = lambda T, a, b: T[(T >= a - 1e-6) & (T <= b + 1e-6)]
ZT = np.arange(0, ROOF + 1, 100.)


def panel(P, pt, us, vs, air, col=WALL, free=True):
    """Grid of quads; pt(u, v) -> 3D point."""
    for u0, u1 in zip(us[:-1], us[1:]):
        for v0, v1 in zip(vs[:-1], vs[1:]): P.add([pt(u0, v0), pt(u1, v0), pt(u1, v1), pt(u0, v1)], air, col, free)


def hall(P=None):
    P = Poly(); W = (0, 0, 0, 0)
    panel(P, lambda u, v: (X1, u, v), ticks(YT, Y0, Y1), ZT, (-1, 0, 0))                                            # +X wall
    panel(P, lambda u, v: (X0, u, v), ticks(YT, Y0, YW), ZT, (1, 0, 0))                                             # -X wall
    panel(P, lambda u, v: (u, Y0, v), XT, ZT, (0, 1, 0))                                                            # -Y wall
    panel(P, lambda u, v: (u, YW, v), ticks(XT, X0, PORTALX), ZT, (0, -1, 0))                                       # +Y wall, west part, set back
    panel(P, lambda u, v: (FOOTX if False else u, RAMPY[1], v), ticks(XT, FOOTX, X1), ZT, (0, -1, 0))               # +Y wall, east part
    n = 34                                                                                                            # +Y wall over the ramp: rows follow the ramp surface
    for a, b in zip(ticks(XT, PORTALX, FOOTX)[:-1], ticks(XT, PORTALX, FOOTX)[1:]):
        for k in range(n):
            f = lambda x, k: (x, RAMPY[1], max(zf(x) - 12, 0) + (ROOF - max(zf(x) - 12, 0)) * k / n); P.add([f(a, k), f(b, k), f(b, k + 1), f(a, k + 1)], (0, -1, 0), WALL, True)
    for a, b in zip(ticks(XT, PORTALX, FOOTX)[:-1], ticks(XT, PORTALX, FOOTX)[1:]):                                # the ramp's retaining face seen from the hall
        for k in range(24):
            f = lambda x, k: (x, RAMPY[0], (zf(x) + 8) * k / 24); P.add([f(a, k), f(b, k), f(b, k + 1), f(a, k + 1)], (0, -1, 0), (.9, .3, .1, 0), True)
    P.add([(PORTALX, YW, 0), (PORTALX, RAMPY[0], 0), (PORTALX, RAMPY[0], ROOF), (PORTALX, YW, ROOF)], (1, 0, 0), WALL)   # step face beside the portal
    P.add([(PORTALX, RAMPY[0], zf(PORTALX) + 8), (PORTALX, RAMPY[0], ROOF), (PORTALX, RAMPY[0] + 1, ROOF)], (1, 0, 0), WALL) if False else None
    for (ya, ha), (yb, hb) in zip(ARCH[:-1], ARCH[1:]):                                                              # the tunnel mouth is an arch: rock above it up to the roof
        P.add([(PORTALX, ya, zf(PORTALX) + ha), (PORTALX, yb, zf(PORTALX) + hb), (PORTALX, yb, ROOF), (PORTALX, ya, ROOF)], (1, 0, 0), WALL)
    sx, sy = SHAFT["x"], SHAFT["y"]                                                                                  # roof, with the lift shaft hole
    for a, b in zip(XT[:-1], XT[1:]):
        for c, d in zip(YT[:-1], YT[1:]):
            if b <= X0 or a >= X1 or d <= Y0 or c >= Y1: continue
            if a < PORTALX and c >= YW: continue                                                                      # solid beside the tunnel
            if a >= PORTALX and c < RAMPY[0] and d > RAMPY[0]: continue
            if a >= sx[0] and b <= sx[1] and c >= sy[0] and d <= sy[1]: continue
            if a < X0 or b > X1 or c < Y0 or d > Y1: continue
            P.add([(a, c, ROOF), (b, c, ROOF), (b, d, ROOF), (a, d, ROOF)], (0, 0, -1), WALL, True)
    return P


# ---------------------------------------------------------------- the sculpt: rock layers, bays and soft bumps, pushed only INTO the rock
_tab = {}
def vnoise(P, period, seed):
    """Smooth 3D value noise, about -1..1, fixed in the world."""
    if seed not in _tab: _tab[seed] = np.random.default_rng(seed).uniform(-1, 1, 64 ** 3).astype(np.float32)
    t = _tab[seed]; q = P / period; i = np.floor(q).astype(np.int64); f = q - i; f = f * f * (3 - 2 * f); out = 0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                ii = ((i[:, 0] + dx) % 64) + 64 * ((i[:, 1] + dy) % 64) + 4096 * ((i[:, 2] + dz) % 64); w = (f[:, 0] if dx else 1 - f[:, 0]) * (f[:, 1] if dy else 1 - f[:, 1]) * (f[:, 2] if dz else 1 - f[:, 2]); out = out + t[ii] * w
    return out


def sstep(x, a, b): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)


def vertex_normals(V, T):
    n = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); N = np.zeros_like(V)
    for k in range(3): np.add.at(N, T[:, k], n)
    return N / (np.linalg.norm(N, axis=1, keepdims=True) + 1e-9)


HMID, HEDGE, HCOVE = 1500., 600., 2100.                                                                              # roof over the farm (14 m), at the wall foot (4.5 m), and how wide the cove is


def Hfield(x, y, V=None):
    """Roof height over (x, y): a vault that rises from the walls, higher over the ramp. Same function for every vertex, so shared vertices stay shared."""
    e = np.minimum.reduce([x - X0, X1 - x, y - Y0, np.where(x < PORTALX, YW - y, Y1 - y)]); e = np.clip(e, 0, None)
    P = np.column_stack([x, y, np.zeros_like(x)]); hm = HMID + 240 * vnoise(P, 3200, 12) + 90 * vnoise(P, 1100, 13)
    u = np.clip(e / HCOVE, 0, 1); he = HEDGE + 520 * np.clip(vnoise(P, 2300, 24) + .35, 0, 1.3); H = he + (hm - he) * (1 - (1 - u) ** 2)       # Beta 3: real walls (6.5-12 m) before the vault turns over
    xc = np.clip(x, PORTALX, FOOTX); Hr = ((FOOTX - xc) * T30 + 950) * sstep(y, 600, 2000) * sstep(x, PORTALX - 2500, PORTALX)
    # Beta 3 (CAVE): the middle of the hall lifts into a high dome, so the room feels massive when it opens up. Nothing near the walls,
    # the plaza or the lift yard moves (those sit above the hall at z 2200).
    dome = DOME_H * np.exp(-(((x - DOME_C[0]) / DOME_R[0]) ** 2 + ((y - DOME_C[1]) / DOME_R[1]) ** 2)) * sstep(e, 250, 2400) * (1 + .25 * vnoise(P, 1700, 19))
    H = H + dome
    out = np.maximum(H, Hr)
    under_town = ((x < PORTALX - 100) & (y > 800)) | ((x > 2300) & (y > 400))
    out = np.where(under_town, np.minimum(out, 1900.), out)
    return out


DOME_C, DOME_R, DOME_H = (-2300., -900.), (4600., 2700.), 950.


def remap(V):
    """Squeezes every column of the box hall to its roof height. The lowest 200 cm of a wall (and the parapet) are left alone."""
    x, y, z = V.T; ramp = (x > PORTALX - 1) & (x < FOOTX + 1) & (y > RAMPY[0] - 1); zb = np.where(ramp, np.maximum((FOOTX - x) * T30 - 12, 0), 0.)
    portal = (np.abs(x - PORTALX) < 1) & (y > RAMPY[0] - 1); zb = np.where(portal, zf(PORTALX), zb); kk = np.where(portal, TUNV + 100, 200.)                       # the arch at the mouth keeps its shape
    H = Hfield(x, y); t = z - zb; k = (H - zb - kk) / np.maximum(ROOF - zb - kk, 1.); t2 = np.where(t <= kk, t, kk + (t - kk) * k); out = V.copy(); out[:, 2] = zb + t2; return out


_g = np.meshgrid(np.arange(2800., 3201., 50.), np.arange(1000., 1401., 50.)); SHAFT_Z0 = float(Hfield(_g[0].ravel(), _g[1].ravel()).min()) - 8


def sculpt(V, T, col, pinned):
    V = remap(V); N = vertex_normals(V, T); x, y, z = V.T
    roofness = np.clip(-N[:, 2], 0, 1); wallness = 1 - roofness
    lay = z + 420 * vnoise(V, 1800, 5) + 160 * vnoise(V, 700, 18) + .03 * x; s = lay / 520 - np.floor(lay / 520)                                      # a few irregular strata that come and go
    keep = np.clip(vnoise(V, 1800, 6) * 1.6 - .1, 0, 1); ledge = np.where(s < .8, s / .8, (1 - s) / .2) ** 1.8 * keep * .45
    bay = (vnoise(V, 1500, 7) + 1) * .5; bump = (vnoise(V, 380, 8) + 1) * .5; fine = vnoise(V, 130, 9); buttress = np.clip(vnoise(V, 900, 11) + .2, 0, 1)
    alcove = np.clip(vnoise(V, 1300, 31) - .2, 0, 1) ** 1.2 * sstep(z, 300, 900) * (1 - sstep(z, 2600, 3400)); boulder = np.clip(vnoise(V, 420, 32) - .25, 0, 1) * (1 - sstep(z, 0, 260)) * 160
    over = 330 * np.clip(vnoise(V, 1100, 41) - .1, 0, 1) * sstep(z, 450, 1300) * (1 - sstep(z, 3200, 4600)) * (1 - ((x > -1800) & (x < 1900) & (y > 1750))) * (1 - (x > 2200))
    dcc = np.minimum.reduce([np.hypot(x - X0, y - Y0), np.hypot(x - X0, y - YW), np.hypot(x - X1, y - Y0)]); cc = 360 * sstep(1300 - dcc, 0, 1100) * sstep(z, 500, 1600)      # the hall's corners curve in above head height
    # Beta 3: rock shelves. Each stratum leans out as it rises, then the next one steps back: a ledge you can read from the farm.
    # Where 'lean' is negative the stratum leans in instead (an overhang lip). Shelves stay calm over the ramp, the beam and the home nook.
    lean = np.clip(vnoise(V, 1500, 33) * 1.8, -1, 1); keep2 = np.clip(vnoise(V, 1900, 34) * 1.5 + .45, 0, 1)
    calm = 1 - .75 * ((x > -1800) & (x < 1900) & (y > 1750)) - .6 * ((x > 2200) & (y > 800))
    shelf = 150 * keep2 * np.where(lean > 0, s, 1 - s) * np.abs(lean) ** .5 * sstep(z, 260, 600) * np.clip(calm, 0, 1)
    dw = 22 * ledge - shelf + 75 * keep2 * sstep(z, 260, 600) - over - cc + 70 * bay ** 1.4 + 20 * bump + 3 * fine + 330 * alcove + 260 * (1 - buttress) ** 1.5 * sstep(z, 200, 800)                # bays and buttresses
    dr = 110 * np.clip(vnoise(V, 2400, 12), 0, 1) + 70 * np.clip(vnoise(V, 1100, 13), 0, 1) + 14 * np.abs(vnoise(V, 300, 14))
    dr = dr - 520 * np.clip(vnoise(V, 950, 35) - .2, 0, 1) ** 1.3 * sstep(z, 1500, 2300) + 160 * np.clip(vnoise(V, 600, 36), 0, 1) * sstep(z, 1300, 2000)   # Beta 3: hanging rock masses and pockets in the high dome
    dw = dw * sstep(Hfield(x, y) - z, 0, 300)                                                                                  # walls fade out under the roof so wall and roof meet cleanly
    d = wallness * dw + roofness * dr; d *= sstep(z, 0, 240) ** 1.2                                                         # nothing at the floor line
    d *= 1 - .75 * ((x > 2250) & (y > 850) & (z < 700))                                                                       # calmer wall behind the hut
    dist_shaft = np.hypot(np.clip(np.maximum(2800 - x, x - 3200), 0, None), np.clip(np.maximum(1000 - y, y - 1400), 0, None)); d *= np.where(z > 300, np.clip(dist_shaft / 300, 0, 1), 1)
    near_portal = (y > 1690) & (x < PORTALX + 800) & (x > PORTALX - 2); d *= np.where(near_portal, sstep(np.abs(x - PORTALX), 0, 700), 1)
    d = np.where((y < 1750) & (x < PORTALX - 1) & (np.abs(y - YW) < 1), np.minimum(d, 70), d)                                # a thin cheek of rock between hall and tunnel
    ramp = (x > PORTALX - 1) & (x < FOOTX + 1); zr = (FOOTX - x) * T30
    d = np.where(ramp & (y > 2449), d * sstep(z - zr, 0, 260) / np.maximum(sstep(z, 0, 240) ** 1.2, 1e-3), d)                # the wall behind the ramp meets the ramp surface
    d = np.where(ramp & (np.abs(y - RAMPY[0]) < 1), d * .35 * sstep(zr - z, 0, 600), d)                                      # the ramp's retaining face stops short of its top edge
    d = np.where(ramp & (np.abs(y - RAMPY[0]) < 1), np.maximum(d, 0), d)                                                   # Beta 3: the retaining face never juts out as a ledge
    flute = (ramp & (np.abs(y - RAMPY[0]) < 1)) * (24 * np.abs(np.sin(x / 95. + 2 * vnoise(V, 400, 15))) * sstep(zr - z, 0, 200) * sstep(z, 0, 120))
    mag = (55 * (vnoise(V, 500, 16) * .4 + .6) + 56 * np.clip(vnoise(V, 420, 32) - .3, 0, 1)) * (1 - sstep(z, 0, 170)) * sstep(z, 0.5, 40)                       # rocky skirting with boulders, only in the 100 cm margin beside the buildable floor
    dc = np.hypot(x - X0, y - Y0); cin = 55 * sstep(700 - dc, 0, 500) * (1 - sstep(z, 1200, 3500)) * sstep(z, 0.5, 40)   # far corners are rounded off by a rock column
    toe = -np.minimum(mag + cin, 95) * (1 - (x > 2250) * sstep(y, 600, 900)) * (~((np.abs(y - RAMPY[1]) < 1) | (np.abs(y - RAMPY[0]) < 1)))
    d = np.where(pinned, 0, d + flute + toe); D = V - N * d[:, None]
    ao = np.clip(.92 - .5 * (np.maximum(d, 0) / 300) - .3 * np.clip(1 - z / 260, 0, 1) - .12 * roofness, .2, 1) * (1 - .4 * sstep(-x, 1500, 6600))      # darker towards the far end
    warm = sstep(x, -3000, 2600); far = sstep(-x, 2500, 6600)                                                                # warmer earth near home, cooler and greener far off
    moss = np.clip((650 - z) / 650, 0, 1) * np.clip(.35 + .5 * far + .6 * vnoise(V, 520, 10), 0, 1) + .3 * (ledge > .55) * (.4 + .6 * far) * np.clip(1 - z / 1800, 0, 1); earth = np.clip(1 - z / 220, 0, 1) * .5 + .5 * warm * np.clip(vnoise(V, 900, 17) + .6, 0, 1)
    c = np.column_stack([ao, np.clip(earth, 0, 1), np.clip(moss, 0, 1), np.clip((ledge - .62) * 3, 0, 1)]).astype(np.float32); c = np.where(pinned[:, None], col, c)
    return D, c, vertex_normals(D, T)


def _tp(x): return 1 - .5 * float(sstep(np.array(x, float), 750, 1150))          # the lip drops towards the foot so the Sunspot shows from the farm


def ramp():
    """The natural way in: a lumpy earth-and-rock slope on the 30 degree plane from the hall floor to the daylight mouth, plus a rough rock lip along its open edge."""
    P = Poly(); G = (1, 1, 0, 0)
    xs = np.unique(np.r_[np.arange(MOUTHX, FOOTX, 50.), MOUTHX, FOOTX, PORTALX, CEILX]); ys = np.r_[1850., 1935., np.arange(1975., 2450., 40.), 2450.]      # Beta 3: finer, so rock ribs and the talus read
    for a, b in zip(xs[:-1], xs[1:]):
        for c, d in zip(ys[:-1], ys[1:]):
            if False: continue                                                                # the lip stands there, no floor under it
            P.add([(a, c, zf(a)), (b, c, zf(b)), (b, d, zf(b)), (a, d, zf(a))], (0, 0, 1), G, True)
    tk = ticks(XT, PORTALX, FOOTX)
    for a, b in zip(tk[:-1], tk[1:]):
        sec = lambda x: [(1850., zf(x) + 8), (1850., zf(x) + 66 * _tp(x)), (1892., zf(x) + 112 * _tp(x)), (1935., zf(x) + 78 * _tp(x)), (1935., zf(x) - 6)]       # Beta 3: a knee-to-waist rock lip, so the hall opens up beside you on the way down
        nrm = [(0, -1, 0), (0, -.3, 1), (0, .3, 1), (0, 1, 0)]
        for k in range(4): P.add([(a, *sec(a)[k]), (b, *sec(b)[k]), (b, *sec(b)[k + 1]), (a, *sec(a)[k + 1])], nrm[k], (.9, .5, 0, 0), True)
    for x, n in ((FOOTX, (1, 0, 0)), (PORTALX, (-1, 0, 0))): P.add([(x, *q) for q in [(1850., zf(x) + 8), (1850., zf(x) + 66 * _tp(x)), (1892., zf(x) + 112 * _tp(x)), (1935., zf(x) + 78 * _tp(x)), (1935., zf(x) - 6)]], n, (.9, .5, 0, 0), True)
    return P


def ramp_sculpt(V, T, col, pinned):
    x, y, z = V.T; plane = (FOOTX - x) * T30; lip = (x > PORTALX - 1) & (x < FOOTX + 1) & (y < 1940) & (z - plane > 20)
    fade = sstep(FOOTX - x, 0, 150) * sstep(x - MOUTHX, 0, 150) * sstep(y, 1935, 2030) * sstep(2450 - y, 0, 100)
    side = sstep(np.abs(y - 2150), 150, 280)                                                                                   # stones only beside the beam's corridor
    n1, n2, n3 = vnoise(V, 700, 51), vnoise(V, 230, 52), vnoise(V, 330, 53)
    stones = 70 * side * np.clip(n3 - .05, 0, 1) ** 1.3 * sstep(y, 2150, 2200)                                         # Beta 3: none by the low lip (nothing to climb it by)
    rib = 26 * np.clip(vnoise(V * [1, 2.2, 1], 260, 59) - .1, 0, 1) ** .8                                                      # rock ribs that cross the slope (natural, not treads)
    talus = ((55 + 25 * n2) * sstep(y, 2290, 2390) + 35 * np.clip(vnoise(V, 160, 60), 0, 1) * sstep(y, 2280, 2380)) * (1 - sstep(y, 2380, 2440)) * sstep(x, PORTALX - 300, PORTALX + 150)    # broken rock heaped at the wall foot (meets the wall at the ramp line)
    dz = fade * (12 * n1 + 6 * n2 + 4 * np.abs(vnoise(V, 90, 54)) + stones + rib) + sstep(FOOTX - x, 0, 150) * sstep(x - MOUTHX, 0, 150) * talus
    rocky = np.clip(stones / 35 + rib / 18 + talus / 60, 0, 1)
    dl = np.where(lip, (.45 + .55 * sstep(FOOTX - x, 0, 900)) * np.maximum(0, -15 + 45 * np.clip(vnoise(V, 700, 55) + .3, 0, 1.4) + 28 * vnoise(V, 220, 56) + 18 * np.abs(vnoise(V, 70, 57)) + 150 * np.clip(vnoise(V, 330, 58) - .3, 0, 1)), 0)
    D = V.copy(); D[:, 2] += dz + dl
    under = (x > PORTALX + 1) & (y < 1934) & ~lip; D[:, 2] -= 160 * under * sstep(1934 - y, 0, 60)                   # Beta 3: the floor hidden under the low lip drops away, so nobody can stand inside the lip
    c = np.column_stack([np.full(len(V), .8) * (.9 + .1 * n2) * (1 - .25 * sstep(y, 2380, 2450)), np.where(lip, .3, .85 - .6 * rocky), np.where(lip, .3, .2 + .3 * np.clip(n3, 0, 1) + .25 * sstep(y, 2330, 2450)), np.where(lip, .5, .55 * rocky)]).astype(np.float32)
    return D, c, vertex_normals(D, T)


def slope():
    """The arched tunnel and the smooth floor from the top of the stairs to the plaza."""
    P = Poly(); y0, y1 = RAMPY; G = (1, 1, 0, 0)
    xs = np.unique(np.r_[np.arange(MOUTHX, PORTALX, 150.), MOUTHX, PORTALX, CEILX])
    # arched passage x PORTALX .. CEILX: rings of the arch profile, walls roughened later (only outwards)
    rx = np.unique(np.r_[np.arange(PORTALX, CEILX, -150.), CEILX])[::-1]                                          # ascending from CEILX to PORTALX
    for a, b in zip(rx[:-1], rx[1:]):
        for (ya, ha), (yb, hb) in zip(ARCH[:-1], ARCH[1:]): P.add([(a, ya, zf(a) + ha), (b, ya, zf(b) + ha), (b, yb, zf(b) + hb), (a, yb, zf(a) + hb)], (0, (yc_ - ya + yc_ - yb) * .5, (hc_ - ha + hc_ - hb) * .5), WALL, True)
    for (ya, ha), (yb, hb) in zip(ARCH[:-1], ARCH[1:]):                                                            # the trench's rock face where the arch meets the plaza floor
        P.add([(CEILX, ya, zf(CEILX) + ha), (CEILX, yb, zf(CEILX) + hb), (CEILX, yb, SURF), (CEILX, ya, SURF)], (-1, 0, 0), WALL)
    for a, b in zip(xs[:-1], xs[1:]):                                                                              # open trench walls, in rows, rough
        if b <= CEILX + .1:
            for y, d in ((y0, (0, 1, 0)), (y1, (0, -1, 0))):
                za, zb = min(zf(a), SURF), min(zf(b), SURF); nr = max(1, int(max(SURF - za, SURF - zb) // 100))
                for k in range(nr):
                    t0, t1 = k / nr, (k + 1) / nr; pts = [(a, y, za + t0 * (SURF - za)), (b, y, zb + t0 * (SURF - zb)), (b, y, zb + t1 * (SURF - zb)), (a, y, za + t1 * (SURF - za))]
                    pts = [p for i_, p in enumerate(pts) if np.linalg.norm(np.array(p) - np.array(pts[i_ - 1])) > 1e-6]
                    if len(pts) >= 3: P.add(pts, d, WALL, True)
    return P


def tunnel_sculpt(V, T, col, pinned):
    N = vertex_normals(V, T); x, y, z = V.T; h = z - (FOOTX - x) * T30
    d = (20 + 120 * np.clip(vnoise(V, 600, 21) + .3, 0, 1) + 30 * (vnoise(V, 230, 23) + 1) * .5 + 14 * vnoise(V, 170, 22)) * np.where(y < 2000, .4, 1) * sstep(h, 0, 180) * sstep(np.abs(x - PORTALX), 0, 350) * sstep(np.abs(x - CEILX), 0, 200) * sstep(SURF - z, 150, 500)
    d = np.where(pinned, 0, np.maximum(d, 0)); D = V - N * d[:, None]
    c = np.column_stack([np.full(len(V), .55) * (.8 + .2 * sstep(h, 0, 500)), np.clip(1 - h / 250, 0, 1) * .5, np.clip((200 - h) / 200, 0, 1) * .5, np.clip(d / 90 - .4, 0, 1)]).astype(np.float32)
    return D, np.where(pinned[:, None], col, c), vertex_normals(D, T)


def ground(rect, holes=(), margin=2500., step=60., seed=80, flat_mouth=None):
    """Beta 3 (CAVE): outside ground instead of a walled pen (user: "toy houses in a walled pen"). Flat at SURF inside rect; at its edge
    the ground breaks into a steep rock bank (about 4-6 m, too steep to climb) and then rolls up into hills to the skyline. The bank's
    foot wanders outward by up to 4 m so the open ground is never a rectangle. The hall's roof always stays at least 2.5 m below.
    rect (x0, x1, y0, y1); holes: rects left open (the tunnel mouth, the lift shaft); flat_mouth: (x, y0, y1) where the bank must rise
    straight from the edge (over the tunnel mouth)."""
    x0, x1, y0, y1 = rect
    xs = np.unique(np.r_[np.arange(x0 - margin, x1 + margin + 1, step), x0, x1, [h[k] for h in holes for k in (0, 1)]])
    ys = np.unique(np.r_[np.arange(y0 - margin, y1 + margin + 1, step), y0, y1, [h[k] for h in holes for k in (2, 3)]])
    X, Y = np.meshgrid(xs, ys, indexing="ij"); x, y = X.ravel(), Y.ravel(); P3 = np.c_[x, y, 0 * x]
    dx = np.maximum(x0 - x, x - x1); dy = np.maximum(y0 - y, y - y1); d = np.where((dx > 0) & (dy > 0), np.hypot(np.maximum(dx, 0), np.maximum(dy, 0)), np.maximum(dx, dy))
    warp = 400 * np.clip(vnoise(P3, 1300, seed) * .5 + .5 + .25 * vnoise(P3, 450, seed + 1), 0, 1)
    if flat_mouth is not None:
        mx, my0, my1 = flat_mouth; warp *= 1 - (1 - sstep(np.abs(x - mx), 150, 700)) * (1 - sstep(np.maximum(my0 - y, y - my1), 0, 500))
    e = d - warp
    if flat_mouth is not None:                                                                                              # the ground rises on both sides of the slot as it goes east: a cutting into the hill, so the tunnel mouth sits in the hillside
        mx, my0, my1 = flat_mouth; ds = np.maximum(my0 - y, y - my1); cut = x - (MOUTHX + 450)
        e = np.where(ds > 0, np.maximum(e, np.minimum(cut, 1500) - .6 * np.maximum(ds - 450, 0) + 40 * vnoise(P3, 300, seed + 7)), e)
    t = np.clip(e / 230, 0, 1); bankH = (430 + 170 * vnoise(P3, 900, seed + 2))
    ridge = 1 - np.abs(vnoise(P3, 380, seed + 3)); brk = 70 * ridge ** 3 * sstep(e, 20, 120) + 25 * vnoise(P3, 140, seed + 4) * sstep(e, 10, 60)
    hill = (650 + 600 * (vnoise(P3, 2600, seed + 5) * .5 + .5)) * sstep(e, 230, margin - 200) + 140 * vnoise(P3, 1100, seed + 6) * sstep(e, 400, 1200)
    zb = bankH * (1 - (1 - t) ** 2); L = 85 + 30 * vnoise(P3, 1500, seed + 9); q = (zb + 25 * vnoise(P3, 600, seed + 10)) / L
    zb = np.minimum(zb, (np.floor(q) + sstep(q - np.floor(q), .55, 1)) * L) * sstep(e, 0, 15) + zb * (1 - sstep(e, 0, 15))   # bedded rock: risers and narrow ledges, not a draped sheet
    z = SURF + np.where(e > 0, zb + brk * .5 + hill, 0.)
    hall = (x > X0 - 50) & (x < X1 + 50) & (y > Y0 - 50) & (y < Y1 + 50); roof = Hfield(x, y)
    z = np.where(e > 0, np.maximum(z, roof + 250 + 260 * sstep(e, 0, 200) + 120 * vnoise(P3, 700, seed + 8)), z)        # never through the hall roof; no box edge at the hall's outline
    print("CHECK ground", rect, "min clearance over the hall", round(float((z - roof)[hall & (e > 0)].min()) if (hall & (e > 0)).any() else -1))
    steep = np.clip((z - SURF) / 200, 0, 1) * (1 - sstep(e, 260, 700))
    col = np.c_[1 - .45 * np.exp(-np.maximum(e, 0) / 60) * (e > 0), np.where(e > 0, .15 + .85 * sstep(e, 300, 900), 1.), .35 * sstep(e, 400, 1500), np.where(e > 0, .6 * steep, 0)].astype(np.float32)
    nx_, ny_ = len(xs), len(ys); T = []
    for i in range(nx_ - 1):
        for j in range(ny_ - 1):
            cx_, cy_ = .5 * (xs[i] + xs[i + 1]), .5 * (ys[j] + ys[j + 1])
            if any(h[0] < cx_ < h[1] and h[2] < cy_ < h[3] for h in holes): continue
            a, b, c, dd = i * ny_ + j, (i + 1) * ny_ + j, (i + 1) * ny_ + j + 1, i * ny_ + j + 1
            T += [(a, b, c), (a, c, dd)]
    V = np.c_[x, y, z]; T = np.array(T)
    FN = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); T[FN[:, 2] < 0] = T[FN[:, 2] < 0][:, ::-1]
    return V, T, col


def plaza():
    """Beta 3: the town's ground: flat round the Perfect Mirror and the houses, then rock banks and hills, with the tunnel mouth cut into
    the foot of the hill to the east. No walls."""
    (x0, x1), (y0, y1) = PLAZA["x"], PLAZA["y"]; a, b = RAMPY
    return ground((x0, x1, y0, y1), holes=[(MOUTHX, x1, a, b)], flat_mouth=(x1, a, b), seed=80)


def yard():
    """Beta 3: the lift yard's ground: flat round the lift-house, banks and hills round it, the shaft open."""
    (ax0, ax1), (ay0, ay1) = YARD["x"], YARD["y"]
    return ground((ax0, ax1, ay0, ay1), holes=[(SHAFT["x"][0], SHAFT["x"][1], SHAFT["y"][0], SHAFT["y"][1])], margin=2000., seed=90)


def shaft():
    """The lift shaft: four walls from the edge of the roof's hole straight up to the town. Beta 3: each wall's bottom edge follows the roof
    exactly (the roof is not sculpted at the hole), so there is no collar box hanging below the ceiling any more."""
    P = Poly(); (x0, x1), (y0, y1), z1 = SHAFT["x"], SHAFT["y"], SHAFT["top"]
    def zb(x, y): return float(Hfield(np.array([float(x)]), np.array([float(y)]))[0]) - 3
    for (ax, ay), (bx, by), air in (((x0, y0), (x1, y0), (0, 1, 0)), ((x0, y1), (x1, y1), (0, -1, 0)), ((x0, y0), (x0, y1), (1, 0, 0)), ((x1, y0), (x1, y1), (-1, 0, 0))):
        for k in range(8):
            f0, f1 = k / 8, (k + 1) / 8; p0 = (ax + (bx - ax) * f0, ay + (by - ay) * f0); p1 = (ax + (bx - ax) * f1, ay + (by - ay) * f1)
            P.add([(*p0, zb(*p0)), (*p1, zb(*p1)), (*p1, z1), (*p0, z1)], air, WALL)
    return P


def make_mesh(name, V, T, col, material="M_Hollow_Rock"):
    """A mesh straight from arrays (Unreal cm), smooth shaded, vertex colour Col, box UVs like Poly.build."""
    V = np.asarray(V, float); T = np.asarray(T, np.int64); col = np.asarray(col, np.float32); NN = vertex_normals(V, T)
    me = bpy.data.meshes.new(name); me.vertices.add(len(V)); me.vertices.foreach_set("co", (V * [.01, -.01, .01]).ravel()); F = T[:, ::-1]
    me.loops.add(F.size); me.loops.foreach_set("vertex_index", F.ravel().astype(np.int32)); me.polygons.add(len(F)); me.polygons.foreach_set("loop_start", np.arange(len(F), dtype=np.int32) * 3); me.update()
    ca = me.color_attributes.new(name="Col", type="BYTE_COLOR", domain="POINT"); ca.data.foreach_set("color", col.ravel())
    FN = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); ax = np.abs(FN).argmax(1); P = V[T.ravel()] / 400; A = np.repeat(ax, 3); uv = me.uv_layers.new(name="UVMap")
    uv.data.foreach_set("uv", np.column_stack([np.where(A == 0, P[:, 1], P[:, 0]), np.where(A == 2, P[:, 1], P[:, 2])]).ravel())
    me.polygons.foreach_set("use_smooth", [True] * len(F)); me.normals_split_custom_set_from_vertices((NN * [1, -1, 1]).tolist())
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); me.materials.append(mat(material)); return ob


def make_flat(name, V, T, col, material="M_Hollow_Rock"):
    """Like make_mesh, but flat shaded (every triangle keeps its own vertices): broken faces stay broken."""
    ob = make_mesh(name, V, T, col, material); me = ob.data; me.polygons.foreach_set("use_smooth", [False] * len(me.polygons))
    FN = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); FN /= np.linalg.norm(FN, axis=1, keepdims=True) + 1e-9
    me.normals_split_custom_set((np.repeat(FN, 3, axis=0) * [1, -1, 1]).tolist()); return ob


def lathe(centre, z0, z1, radius, sides, rings, seed, bend=(0., 0.)):
    """A rough rock spindle round a vertical axis: radius(t) for t 0 (z0) .. 1 (z1). Returns V, T and the t of each vertex. Caps both ends."""
    V, T, TT = [], [], []
    for k in range(rings + 1):
        t = k / rings; z = z0 + (z1 - z0) * t; r = radius(t); bx, by = bend[0] * t * t, bend[1] * t * t
        for i in range(sides):
            a = 2 * math.pi * i / sides; px, py = centre[0] + math.cos(a) * r, centre[1] + math.sin(a) * r
            j = 1 + .28 * float(vnoise(np.array([[px * 1.3, py * 1.3, z * .7]]), 70 + 0 * seed, 40 + seed % 7)[0]) + .12 * float(vnoise(np.array([[px, py, z]]), 25, 47)[0])
            V.append((centre[0] + math.cos(a) * r * j + bx, centre[1] + math.sin(a) * r * j + by, z)); TT.append(t)
    for k in range(rings):
        for i in range(sides):
            a, b = k * sides + i, k * sides + (i + 1) % sides; c, d = b + sides, a + sides; T += [(a, b, c), (a, c, d)]
    for end, k in ((0, 0), (1, rings)):
        c0 = len(V); V.append((centre[0] + bend[0] * end, centre[1] + bend[1] * end, z0 + (z1 - z0) * end)); TT.append(end)
        for i in range(sides):
            a, b = k * sides + i, k * sides + (i + 1) % sides; T.append((c0, b, a) if end == 0 else (c0, a, b))
    V = np.array(V); T = np.array(T); ns = rings * sides * 2
    FN = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); C = V[T].mean(1)
    side_out = (FN[:2 * sides, :2] * (C[:2 * sides, :2] - V[:sides].mean(0)[:2])).sum() > 0                            # judge the winding on the first ring only (no bend there)
    if not side_out: T[:ns] = T[:ns, ::-1]
    mid = V.mean(0); FN = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]])
    cap = np.arange(len(T)) >= ns; bad = cap & ((FN * (C - mid)).sum(1) < 0); T[bad] = T[bad][:, ::-1]                    # caps face away from the middle
    return V, T, np.array(TT)


def bvh_of(obs):
    from mathutils.bvhtree import BVHTree
    V, T, o = [], [], 0
    for ob in obs:
        me = ob.data; v = np.empty(len(me.vertices) * 3); me.vertices.foreach_get("co", v); v = v.reshape(-1, 3) * [100, -100, 100]
        me.calc_loop_triangles(); t = np.empty(len(me.loop_triangles) * 3, np.int64); me.loop_triangles.foreach_get("vertices", t); V.append(v); T.append(t.reshape(-1, 3)[:, ::-1] + o); o += len(v)
    return BVHTree.FromPolygons(np.concatenate(V).tolist(), np.concatenate(T).tolist())


def keep_clear(x, y):
    """Places nothing hangs or stands: the beam and ramp corridor, the home zone, the lift shaft, the portal."""
    return (y > 1600 and x > PORTALX - 700) or (x > 2150 and y > 700) or (abs(x - 3000) < 450 and abs(y - 1200) < 450)


def stalactites(roof):
    """Beta 3: stalactites hang from the high roof in clusters (one big one with a few smaller around it) plus a few loners.
    Embedded 60 cm into the rock; no collision (they are far overhead)."""
    rng = np.random.default_rng(11); Vs, Ts, Cs = [], [], []; o = 0; n = 0
    def one(x, y, L, fat):
        nonlocal o, n
        if keep_clear(x, y): return
        h = roof.ray_cast(Vector((x, y, 400.)), Vector((0, 0, 1)), 5000)
        if h[0] is None or h[1][2] > -.45 or h[0][2] < 950: return
        top = h[0][2]; L = min(L, (top - 800) * .45); r0 = L * fat + 8
        if L < 40: return
        sides = 7 if L < 180 else 10; rings = 4 if L < 160 else 8; ph = rng.uniform(0, 6)
        prof = lambda t: r0 * (1 - t) ** 1.6 * (1 + .12 * math.sin(t * 13 + ph)) + 3 + r0 * .9 * max(0., .18 - t) / .18
        V, T, t = lathe((x, y), top + 60, top - L, prof, sides, rings, n, (rng.uniform(-.05, .05) * L, rng.uniform(-.05, .05) * L))
        wet = np.clip(t * 1.4 - .3, 0, 1); C = np.c_[.8 - .35 * t, .05 + 0 * t, .2 + .6 * wet, .25 * (t > .55)]
        Vs.append(V); Ts.append(T + o); Cs.append(C); o += len(V); n += 1
    centres = []
    for _ in range(4000):
        if len(centres) >= 26: break
        x, y = rng.uniform(X0 + 300, X1 - 300), rng.uniform(Y0 + 300, Y1 - 300)
        if keep_clear(x, y) or any(math.hypot(x - a, y - b) < 1300 for a, b in centres): continue
        centres.append((x, y))
    for cx, cy in centres:
        one(cx, cy, rng.uniform(260, 560), rng.uniform(.2, .3))
        for _ in range(int(rng.integers(3, 9))):
            a, r = rng.uniform(0, 2 * math.pi), rng.uniform(90, 320); one(cx + math.cos(a) * r, cy + math.sin(a) * r, rng.uniform(60, 240), rng.uniform(.14, .24))
    for _ in range(60):
        one(rng.uniform(X0 + 200, X1 - 200), rng.uniform(Y0 + 200, Y1 - 200), rng.uniform(50, 150), rng.uniform(.15, .25))
    print("CHECK stalactites", n, "clusters", len(centres))
    return np.concatenate(Vs), np.concatenate(Ts), np.concatenate(Cs)


def lip_rocks():
    """Beta 3: the ramp's open edge is a broken line of boulders on the low lip: waist high at most, so the hall opens up beside you."""
    rng = np.random.default_rng(23); Vs, Ts, Cs = [], [], []; o = 0; x = PORTALX + 40
    while x < FOOTX - 80:
        near_foot = sstep(x, 500, 1000); H = (rng.uniform(55, 120) + (rng.random() < .18) * rng.uniform(30, 80)) * (1 - .55 * near_foot); R = rng.uniform(34, 46) * (1 - .3 * near_foot)
        y = 1886 + rng.uniform(-10, 10); z0 = zf(x) - 30; ph = rng.uniform(0, 6)
        prof = lambda t, R=R, ph=ph: R * (math.sin(math.pi * (.12 + .86 * t)) ** .55) * (1 + .1 * math.sin(5 * t + ph))
        V, T, t = lathe((x, y), z0, zf(x) + H, prof, 9, 6, int(x) % 97, (rng.uniform(-12, 12), rng.uniform(-6, 0)))
        V[:, 0] = x + (V[:, 0] - x) * rng.uniform(1.0, 1.5)                                                                   # longer along the ramp
        zt = (V[:, 2] - z0) / (H + 30); C = np.c_[.5 + .4 * zt, .15 + 0 * zt, .3 - .2 * zt, .35 * (zt > .7)]
        Vs.append(V); Ts.append(T + o); Cs.append(C); o += len(V); x += rng.uniform(55, 100)
    print("CHECK lip rocks", len(Vs))
    return np.concatenate(Vs), np.concatenate(Ts), np.concatenate(Cs)


COLUMNS = [(-5600., -3340., 100.), (-6320., 600., 140.), (-6350., -2800., 125.), (-4400., -3340., 100.), (-1300., -3350., 95.), (1600., -3340., 100.)]


def columns():
    """Beta 3: rock columns where a stalactite met a stalagmite, floor to roof, half sunk into the walls. They stay in the rubble margin."""
    Vs, Ts, Cs = [], [], []; o = 0
    for k, (x, y, r) in enumerate(COLUMNS):
        xi, yi = np.clip(x, X0 + 300, X1 - 300), np.clip(y, Y0 + 300, YW - 300); top = float(Hfield(np.array([xi]), np.array([yi]))[0]) + 450
        prof = lambda t, r=r, top=top: r * (1 + .5 * math.exp(-t * top / 160.) + 2.2 * math.exp(-(1 - t) * top / 380.)) * (1 - .16 * math.sin(math.pi * t) + .08 * math.sin(7 * t + k))
        V, T, t = lathe((x, y), -40., top, prof, 16, 34, 50 + k)
        z = V[:, 2]; C = np.c_[np.clip(.45 + .45 * np.minimum(z / 300, 1), 0, 1), .25 * (z < 160), np.clip(.55 - z / 900, .1, .6), .15 + 0 * z]
        Vs.append(V); Ts.append(T + o); Cs.append(C); o += len(V)
    print("CHECK columns", len(COLUMNS))
    return np.concatenate(Vs), np.concatenate(Ts), np.concatenate(Cs)


def main():
    reset(); done = []; water_sites(); _rocks = slice_rocks()
    for name, fn, note in (("SM_Hollow_Floor", floor, "Dead flat z=0. The buildable floor."), ("SM_Hollow_Hall", hall, "Hall walls, roof, portal face, ramp retaining face and parapet."),
                           ("SM_Hollow_Ramp", ramp, "The natural downhill way in: lumpy earth and rock on the 30 degree plane, with a rough rock lip."), ("SM_Hollow_Slope", slope, "Ramp and 30 degree tunnel, one floor plane up to the plaza."), 
                           ("SM_Hollow_Shaft", shaft, "Carved lift shaft from the roof above the lift up to the town level.")):
        ob = fn().build(name, "M_Hollow_Floor" if name.endswith("Floor") else "M_Hollow_Rock", sculpt if name.endswith("Hall") else floor_sculpt if name.endswith("Floor") else tunnel_sculpt if name.endswith("Slope") else ramp_sculpt if name.endswith("Ramp") else None); export(ob, "room", "world origin", "complex", note, nanite=False); done.append(name)
    for name, fn, note in (("SM_Hollow_Plaza", plaza, "Beta 3: the town's ground: flat court, rock banks, hills; the tunnel mouth in the hill's foot."),
                           ("SM_Hollow_Yard", yard, "Beta 3: the lift yard's ground: flat court, rock banks, hills; the shaft open.")):
        ob = make_mesh(name, *fn(), material="M_Hollow_Rock"); export(ob, "room", "world origin", "complex", note); done.append(ob.name)
    hall_ob = bpy.data.objects["SM_Hollow_Hall"]; roof = bvh_of([hall_ob])
    # STYLE GATE (user, 20 Dec 00:10): no more cone stalactites, lathe columns or rounded lumps. Held back until the slice passes CRITIC.
    if os.environ.get("DNI_CAVE_OLD_STYLE"):
        ob = make_mesh("SM_Hollow_Stalactites", *stalactites(roof)); export(ob, "room", "world origin", "none", "Beta 3: stalactites from the high roof. No collision.", nanite=False); done.append(ob.name)
        ob = make_mesh("SM_Hollow_LipRocks", *lip_rocks()); export(ob, "room", "world origin", "complex", "Beta 3: boulders along the ramp's open edge.", nanite=False); done.append(ob.name)
        ob = make_mesh("SM_Hollow_Columns", *columns()); export(ob, "room", "world origin", "complex", "Beta 3: rock columns, floor to roof, in the rubble margin.", nanite=False); done.append(ob.name)
    else:
        update_manifest([], remove=("SM_Hollow_Stalactites", "SM_Hollow_LipRocks", "SM_Hollow_Columns"))
        for f in ("SM_Hollow_Stalactites", "SM_Hollow_LipRocks", "SM_Hollow_Columns"):
            if os.path.exists(os.path.join(common.EXPORT, f + ".fbx")): os.remove(os.path.join(common.EXPORT, f + ".fbx"))
    ob = make_flat("SM_Hollow_SliceRocks", *_rocks); export(ob, "room", "world origin", "complex", "Beta 3 style gate: broken rock clumps and strata at the foot of the ramp face, sunk into the soil.", nanite=False); done.append(ob.name)
    ob = make_mesh("SM_Hollow_SliceWater", *slice_water(), material="M_Water"); export(ob, "room", "world origin", "none", "Beta 3 style gate: the puddle's water, level, in a real dip.", nanite=False); done.append(ob.name)
    margin_props()
    write_json(dict(version=1, tunnel_mouth_x=MOUTHX, ceiling_end_x=CEILX, foot_x=FOOTX, mirror=MIRROR.round(1).tolist()), "layout_notes.json"); print("CHECK built", done)


if __name__ == "__main__": main()
