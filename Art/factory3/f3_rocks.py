"""Wave 10: cave margin props for WORLD. Rounded stylised rock (M_Rock), puddles, and small glowing accents. Origin bottom centre on the ground."""
from f3lib import *
ROCK = "M_Rock"


def blob(m, c, r, seed, noise=.16, lat=9, lon=14, flat=True, mat=ROCK):
    """Lumpy rounded rock: ellipsoid radii r=(rx,ry,rz) centred at c, radial noise, flat bottom at c.z - rz*0.55."""
    g = np.random.default_rng(seed); ph = g.uniform(0, 6.28, (3, 3)); amp = g.uniform(.5, 1, (3, 3))
    V = []
    for i in range(lat + 1):
        th = math.pi * i / lat
        for j in range(lon):
            a = 2 * math.pi * j / lon
            d = np.array([math.sin(th) * math.cos(a), math.sin(th) * math.sin(a), math.cos(th)])
            n = sum(amp[k, l] * math.sin((l + 1.7) * (d[k] * 2.3 + d[(k + 1) % 3]) + ph[k, l]) for k in range(3) for l in range(3)) / 9
            p = d * (1 + noise * n * 2.2) * np.array(r) + c
            if flat: p[2] = max(p[2], c[2] - r[2] * .55)
            V.append(p)
    F = []
    for i in range(lat):
        for j in range(lon):
            a, b = i * lon + j, i * lon + (j + 1) % lon
            if i == 0: F.append([a, (i + 1) * lon + (j + 1) % lon, (i + 1) * lon + j] if False else [b, (i + 1) * lon + j, (i + 1) * lon + (j + 1) % lon][::-1][::-1])
            elif i == lat - 1: F.append([a, b, (i + 1) * lon + j])
            else: F.append([a, b, (i + 1) * lon + (j + 1) % lon, (i + 1) * lon + j])
    m.add(V, F, mat, None, True)


def boulder(name, size, seed, note, parts):
    @part(name, "rock", .0, note=note, footprint="part")
    def f(m):
        lo = min(c[2] - r[2] * .55 for c, r, sd in parts)
        for (c, r, sd) in parts: blob(m, np.array(c, float) - [0, 0, lo], r, seed + sd)
    return f


# 0.6 .. 2.5 m rounded boulders; origin bottom centre
boulder("SM_Rock_Boulder_A", 60, 1, "Boulder A, ~60 cm wide x 45 high, single rounded stone.", [((0, 0, 24), (30, 27, 24), 0)])
boulder("SM_Rock_Boulder_B", 110, 11, "Boulder B, ~110 cm, a big stone with a small one leaning on it.", [((0, 0, 40), (55, 46, 42), 0), ((50, 30, 14), (22, 20, 15), 5)])
boulder("SM_Rock_Boulder_C", 160, 21, "Boulder C, ~160 x 120 x 100, wide flat-topped rock.", [((0, 0, 40), (80, 60, 45), 0), ((-40, -50, 12), (28, 24, 16), 3)])
boulder("SM_Rock_Boulder_D", 200, 31, "Boulder D, ~200 cm, tall rounded rock, two lobes.", [((0, 0, 70), (70, 60, 78), 0), ((55, -35, 40), (48, 42, 42), 2)])
boulder("SM_Rock_Boulder_E", 250, 41, "Boulder E, ~250 cm, huge boulder with two smaller ones at its foot.", [((0, 0, 85), (118, 100, 95), 0), ((95, 70, 22), (36, 30, 24), 4), ((-100, 60, 18), (30, 26, 20), 6)])


def stalagmite(m, c, h, r, seed):
    g = np.random.default_rng(seed); lon = 9; rings = [(1.0, 0), (.78, .35), (.52, .68), (.24, .9), (.03, 1.0)]
    V = []; F = []
    for k, (rr, t) in enumerate(rings):
        for j in range(lon): a = 2 * math.pi * j / lon; w = 1 + .12 * math.sin(3 * a + seed + k); V.append([c[0] + r * rr * w * math.cos(a) + 2 * t * math.sin(seed), c[1] + r * rr * w * math.sin(a), c[2] + h * t])
    for k in range(len(rings) - 1):
        for j in range(lon): a, b = k * lon + j, k * lon + (j + 1) % lon; F.append([a, b, (k + 1) * lon + (j + 1) % lon, (k + 1) * lon + j])
    m.add(V, F, ROCK, None, True)


for nm, cl, sd in (("A", [(0, 0, 90, 20), (26, 12, 55, 13), (-18, 20, 40, 10)], 1), ("B", [(0, 0, 130, 26), (-30, -10, 80, 16), (30, 24, 60, 14), (10, -32, 35, 9)], 2), ("C", [(0, 0, 60, 16), (20, 14, 100, 14), (-22, 12, 45, 12), (8, -22, 70, 12), (-26, -18, 30, 8)], 3)):
    part(f"SM_Rock_Stalagmites_{nm}", "rock", .0, note=f"Stalagmite cluster {nm}: tall rounded rock spikes on a low rock footing (up to ~{max(c[2] for c in cl)} high).", footprint="part")(
        (lambda cl, sd: (lambda m: (blob(m, np.array([0, 0, 6.]), (max(c[3] for c in cl) * 2.2, max(c[3] for c in cl) * 2, 10), sd, .1), [stalagmite(m, (x, y, 6), h, r, sd * 7 + i) for i, (x, y, h, r) in enumerate(cl)])))(cl, sd))


@part("SM_Rock_Puddle_A", "rock", 0, coll="none", note="Shallow puddle A, irregular oval ~160 x 110, flat surface (z 0.6) with a thin raised rim of 0 height; assign LOOK's glossy water material to the single 'M_Rock'? no: material slot M_Fac_GlassHalf stands in until LOOK assigns.", footprint="part")
def f(m):
    n = 18; g = np.random.default_rng(5); V = [[0, 0, .6]]
    for j in range(n): a = 2 * math.pi * j / n; r = 1 + .22 * math.sin(2 * a + 1) + .1 * math.sin(5 * a); V.append([80 * r * math.cos(a), 55 * r * math.sin(a), .6])
    m.add(V, [[0, 1 + j, 1 + (j + 1) % n] for j in range(n)][::-1] if False else [[0, 1 + (j + 1) % n, 1 + j] for j in range(n)], "M_Hollow_Puddle", None, False)


@part("SM_Rock_Puddle_B", "rock", 0, coll="none", note="Shallow puddle B, a bean shape ~220 x 90, flat surface z 0.6, material stand-in M_Fac_GlassHalf (LOOK assigns the glossy water).", footprint="part")
def f(m):
    n = 20; V = [[0, 0, .6]]
    for j in range(n): a = 2 * math.pi * j / n; r = 1 + .3 * math.cos(a) * 0 + .18 * math.sin(3 * a); x = 110 * math.cos(a) * r; y = 45 * math.sin(a) * r + 18 * math.cos(a) ** 2 - 6; V.append([x, y, .6])
    m.add(V, [[0, 1 + (j + 1) % n, 1 + j] for j in range(n)], "M_Hollow_Puddle", None, False)


@part("SM_Rock_MushroomCluster", "rock", .3, note="Small cave mushroom cluster decor, 5 caps up to 42 high; glowing underside/caps in SM_Rock_MushroomCluster_Glow (M_Fac_Lamp), same origin.", footprint="part")
def f(m):
    blob(m, np.array([0, 0, 4.]), (30, 28, 8), 51, .12)
    for x, y, h, r, col in ((0, 0, 40, 14, TEAL), (20, 10, 26, 10, SKY), (-18, 12, 30, 11, PINK), (8, -20, 20, 8, TEAL), (-20, -14, 14, 6, SKY)):
        lathe(m, [(.02, 6), (r * .22, 6), (r * .2, 6 + h * .55), (r * .15, 6 + h)], P, 10, (x, y, 0), None, ("cell", CREAM))
        lathe(m, [(r * .2, 6 + h * .9), (r, 6 + h * .95), (r * .85, 6 + h * 1.15), (r * .5, 6 + h * 1.38), (.02, 6 + h * 1.45)], P, 14, (x, y, 0), None, ("cell", col))


@part("SM_Rock_MushroomCluster_Glow", "rock", .2, coll="none", note="ACTOR FRAME: emissive cap undersides for the mushroom cluster (M_Fac_Lamp).", footprint="part")
def f(m):
    for x, y, h, r in ((0, 0, 40, 14), (20, 10, 26, 10), (-18, 12, 30, 11), (8, -20, 20, 8)): lathe(m, [(.02, 6 + h * .93), (r * .92, 6 + h * .93), (r * .3, 6 + h * 1.0), (.02, 6 + h)], LAMP, 12, (x, y, 0))


@part("SM_Rock_CrystalCluster", "rock", .2, note="Small crystal cluster accent, ~60 high, on a rock base; crystals M_Fac_Glass, cores SM_Rock_CrystalCluster_Glow (M_Fac_Lamp).", footprint="part")
def f(m):
    blob(m, np.array([0, 0, 6.]), (34, 30, 10), 61, .12)
    for x, y, h, r, tl, yw in ((0, 0, 60, 8, 0, 0), (14, 8, 42, 6, 15, 30), (-12, 10, 38, 6, -15, 120), (4, -16, 30, 5, 18, -70)):
        R = rot(yw) @ rot(0, tl); lathe(m, [(.02, 0), (r, 0), (r, h * .7), (.02, h)], GLASS, 6, (x, y, 8), R)


@part("SM_Rock_CrystalCluster_Glow", "rock", .2, coll="none", note="ACTOR FRAME: bright crystal cores (M_Fac_Lamp), same origin.", footprint="part")
def f(m):
    for x, y, h, r, tl, yw in ((0, 0, 60, 8, 0, 0), (14, 8, 42, 6, 15, 30), (-12, 10, 38, 6, -15, 120)):
        R = rot(yw) @ rot(0, tl); lathe(m, [(.02, 0), (r * .4, 0), (r * .4, h * .55), (.02, h * .8)], LAMP, 6, (x, y, 8), R)
