"""Wave 7: extra crops for CROPS: Mushroom, Glowberry, Potato, Sunflower. Plants SM_<Crop>_S0 sprout, _S1 young, _S2 growing, _S3 ripe (+ _Fruit) (origin = soil surface centre, within +/-35 cm),
_Belt (origin underside centre, fits 25 cm) and SM_CrateFull_<Crop> (the sell crate heaped with produce, same footprint/origin as SM_Crate)."""
from f3lib import *
import f3_decor as D
import f3_belts
pb, wb = D.pb, D.wb
BROWN = ORANGE


def ball(m, c, r, col, n=10, sq=1.):
    lathe(m, [(.02, -r * sq), (r * .7, -r * .7 * sq), (r, 0), (r * .7, r * .7 * sq), (.02, r * sq)], P, n, c, None, ("cell", col))


def leaf(m, c, ln, w, yaw, pitch, col, th=1.6):
    R = rot(yaw) @ rot(0, -pitch); pb(m, np.array(c, float) + R[:, 0] * ln / 2, (ln, w, th), col, R, .5)


def stalk(m, c, h, r, col, lean=0.):
    pts = [(c[0] + lean * (t ** 2) * h, c[1], c[2] + h * t) for t in np.linspace(0, 1, 6)]
    pt(m, pts, r, col, 6)


def cap(m, c, r, h, col, stem=CREAM):
    lathe(m, [(.02, 0), (r * .28, 0), (r * .24, h * .55), (r * .2, h * .7)], P, 10, c, None, ("cell", stem))
    lathe(m, [(r * .2, h * .6), (r, h * .72), (r * .95, h * .9), (r * .6, h * 1.2), (.02, h * 1.3)], P, 14, c, None, ("cell", col))


# ---- Mushroom (cave-native, low light)
@part("SM_Mushroom_S0", "crop", .3, note="Mushroom sprout: three tiny pinheads. Origin soil surface.", footprint="part")
def f(m):
    for x, y in ((0, 0), (5, 4), (-4, 5)): cap(m, (x, y, 0), 2.6, 3, BROWN)


@part("SM_Mushroom_S1", "crop", .3, note="Mushroom growing: five small caps. Origin soil surface.", footprint="part")
def f(m):
    for x, y, r, h in ((0, 0, 6, 9), (10, 6, 5, 7), (-9, 8, 5.5, 8), (4, -11, 5, 7), (-8, -9, 4, 6)): cap(m, (x, y, 0), r, h, BROWN)


@part("SM_Mushroom_S3", "crop", .4, note="Mushroom ripe: a cluster of big round caps up to 26 cm high, brown with cream stems. Origin soil surface.", footprint="part")
def f(m):
    for x, y, r, h in ((0, 0, 12, 20), (18, 10, 9, 14), (-16, 14, 10, 16), (6, -20, 9, 13), (-18, -12, 8, 12), (22, -14, 6, 9), (-2, 26, 6, 8)): cap(m, (x, y, 0), r, h, BROWN if (x + y) % 2 else RED if False else BROWN)
    for x, y in ((6, 4), (-6, -6)): ball(m, (x, y, 0), 1.6, CREAM, 6, .5)


@part("SM_Mushroom_Belt", "crop", .3, note="Mushroom on the belt: one cap + stem, origin underside, ~18 high.", footprint="part")
def f(m): cap(m, (0, 0, 0), 8, 13, BROWN)


# ---- Glowberry (shrub with glowing berries, medium light)
@part("SM_Glowberry_S0", "crop", .3, note="Glowberry sprout: two leaves.", footprint="part")
def f(m): stalk(m, (0, 0, 0), 7, .8, GREEN); leaf(m, (0, 0, 6), 6, 3, 40, 20, LIME); leaf(m, (0, 0, 6), 6, 3, 220, 20, LIME)


@part("SM_Glowberry_S1", "crop", .3, note="Glowberry growing: leafy shrub, no berries yet, 28 high.", footprint="part")
def f(m):
    for k in range(7): a = k * 51; stalk(m, (0, 0, 0), 12 + 3 * (k % 3), 1, GREEN); leaf(m, (0, 0, 10 + 3 * (k % 3)), 14, 7, a, 30 - 8 * (k % 3), GREEN if k % 2 else LIME)


@part("SM_Glowberry_S3", "crop", .3, note="Glowberry ripe: shrub with ~14 purple/blue berries, 36 high. Berries are in a separate material slot colour (PURPLE/SKY); use M_Fac_Lamp on SM_Glowberry_S3_Glow for the glow.", footprint="part")
def f(m):
    for k in range(8): a = k * 45; stalk(m, (0, 0, 0), 14 + 3 * (k % 3), 1.1, GREEN); leaf(m, (0, 0, 12 + 3 * (k % 3)), 16, 8, a, 25 - 6 * (k % 3), GREEN if k % 2 else LIME)
    for k in range(14):
        a = math.radians(k * 63); r = 10 + 8 * (k % 3) / 2; ball(m, (r * math.cos(a), r * math.sin(a), 14 + 2.5 * (k % 5)), 3.2, PURPLE if k % 2 else SKY, 8)


@part("SM_Glowberry_S3_Glow", "crop", .2, coll="none", note="ACTOR FRAME of the ripe glowberries: emissive berry cores (M_Fac_Lamp), same origin.", footprint="part")
def f(m):
    for k in range(14):
        a = math.radians(k * 63); r = 10 + 8 * (k % 3) / 2; lathe(m, [(.02, -2.2), (2.2, 0), (.02, 2.2)], LAMP, 6, (r * math.cos(a), r * math.sin(a), 14 + 2.5 * (k % 5)))


@part("SM_Glowberry_Belt", "crop", .3, note="Glowberry on the belt: a small bunch of 3 berries, origin underside.", footprint="part")
def f(m):
    for x, y, z in ((0, 0, 4), (5, 3, 5), (-4, 4, 4.6)): ball(m, (x, y, z), 4, PURPLE, 8)
    pb(m, (0, 2, 9), (1.4, 1.4, 5), GREEN)


# ---- Potato (leafy, root crop, light)
@part("SM_Potato_S0", "crop", .3, note="Potato sprout: a purple-green shoot.", footprint="part")
def f(m): stalk(m, (0, 0, 0), 6, .9, PURPLE); leaf(m, (0, 0, 5), 5, 3, 90, 40, LIME)


@part("SM_Potato_S1", "crop", .3, note="Potato growing: bushy low plant, 24 high.", footprint="part")
def f(m):
    for k in range(9): leaf(m, (0, 0, 7 + 2 * (k % 4)), 14, 8, k * 40, 35 - 5 * (k % 3), GREEN if k % 2 else LIME)
    stalk(m, (0, 0, 0), 14, 1.4, GREEN)


@part("SM_Potato_S3", "crop", .3, note="Potato ripe: big bushy plant with pale flowers, 34 high, and three tubers half out of the soil.", footprint="part")
def f(m):
    for k in range(12): leaf(m, (0, 0, 9 + 2 * (k % 5)), 18, 10, k * 30, 30 - 6 * (k % 3), GREEN if k % 2 else LIME)
    stalk(m, (0, 0, 0), 20, 1.6, GREEN)
    for k in range(5): a = math.radians(k * 72); ball(m, (7 * math.cos(a), 7 * math.sin(a), 30 + k % 2 * 3), 2.4, PINK, 6)
    for x, y, r in ((18, 8, 6.5), (-16, 14, 5.5), (4, -20, 6)): ball(m, (x, y, 1), r, CARD, 10, .75)


@part("SM_Potato_Belt", "crop", .3, note="A potato on the belt, origin underside, 12 x 9 x 9.", footprint="part")
def f(m): ball(m, (0, 0, 4.5), 6, CARD, 10, .72)


# ---- Sunflower (tall, needs lots of light)
@part("SM_Sunflower_S0", "crop", .3, note="Sunflower sprout: two round seed leaves.", footprint="part")
def f(m): stalk(m, (0, 0, 0), 6, .9, GREEN); ball(m, (3, 0, 7), 3, LIME, 8, .35); ball(m, (-3, 0, 7), 3, LIME, 8, .35)


@part("SM_Sunflower_S1", "crop", .4, note="Sunflower growing: green stalk 62 high, big leaves, a closed bud.", footprint="part")
def f(m):
    stalk(m, (0, 0, 0), 62, 1.8, GREEN)
    for k in range(5): leaf(m, (0, 0, 14 + 9 * k), 15, 9, k * 144, 20, GREEN)
    ball(m, (1, 0, 64), 5, LIME, 8)


@part("SM_Sunflower_S3", "crop", .4, note="Sunflower ripe: stalk 100 high, leaves, a head of 22 cm radius with petals, face tilted towards +X (it follows the light), centre dark. Head origin about (4,0,104).", footprint="part")
def f(m):
    stalk(m, (0, 0, 0), 98, 2.4, GREEN, lean=.02)
    for k in range(6): leaf(m, (0, 0, 14 + 12 * k), 20, 11, k * 144 + 20, 25, GREEN)
    R = rot(0, 18)
    c = np.array([6, 0, 104.])
    lathe(m, [(.02, 0), (11.5, 0), (12, 2), (.02, 3.2)], P, 18, c + R[:, 2] * 0, R @ rot(0, 90) @ np.eye(3), ("cell", CHAR)) if False else None
    for k in range(16): a = k * 22.5; Rk = R @ rot(a, 0, 0) if False else rot(0, 0, 0); v = np.array([0, math.cos(math.radians(a)), math.sin(math.radians(a))]); pb(m, c + v * 17, (2.2, 9, 5), YELLOW if k % 2 else ORANGE, R @ rot(0, 0, 0) @ rot(0, 0, 0), .6) if False else pb(m, c + R @ (v * 17), (2.2, 9, 5), YELLOW if k % 2 else ORANGE, R @ rot(a + 90, 0, 0), .6)
    pb(m, c + R @ np.array([1, 0, 0]), (3, 24, 24), CHAR, R @ rot(45, 0, 0)); pb(m, c + R @ np.array([2.4, 0, 0]), (2, 18, 18), NAVY if False else CARD, R)
    pb(m, c + R @ np.array([-3, 0, 0]), (3, 14, 14), GREEN, R)


@part("SM_Sunflower_Belt", "crop", .3, note="Sunflower head on the belt: small flat head with petals, origin underside, ~22 across.", footprint="part")
def f(m):
    for k in range(10): a = math.radians(k * 36); pb(m, (8 * math.cos(a), 8 * math.sin(a), 3), (7, 3, 2.4), YELLOW, rot(k * 36), .6)
    pb(m, (0, 0, 3.6), (11, 11, 3.5), CHAR)


# ---- sell crates, per crop (the standard crate plus a heap of the produce)
def crate_with(m, heap):
    PARTS["SM_Crate"]["fn"](m); heap(m)


@part("SM_CrateFull_Mushroom", "belt", .6, note="SM_Crate heaped with mushrooms. Same origin/footprint as SM_Crate.", footprint="1x1x1")
def f(m): crate_with(m, lambda m: [cap(m, (-24 + 24 * (i % 3), -20 + 20 * (i // 3), 10 + 2 * (i % 2)), 9, 11, BROWN) for i in range(9)])


@part("SM_CrateFull_Glowberry", "belt", .6, note="SM_Crate heaped with glowberries.", footprint="1x1x1")
def f(m): crate_with(m, lambda m: [ball(m, (-26 + 9.5 * (i % 6), -22 + 11 * (i // 6), 20 + 3 * (i % 3)), 5, PURPLE if i % 2 else SKY, 8) for i in range(24)])


@part("SM_CrateFull_Potato", "belt", .6, note="SM_Crate heaped with potatoes.", footprint="1x1x1")
def f(m): crate_with(m, lambda m: [ball(m, (-26 + 13 * (i % 5), -24 + 16 * (i // 5), 18 + 3 * (i % 3)), 7, CARD, 8, .75) for i in range(15)])


@part("SM_CrateFull_Sunflower", "belt", .6, note="SM_Crate with sunflower heads laid in.", footprint="1x1x1")
def f(m): crate_with(m, lambda m: [(lambda i: [pb(m, (-20 + 20 * (i % 3), -20 + 20 * (i // 3), 20), (16, 16, 3), CHAR), [pb(m, (-20 + 20 * (i % 3) + 11 * math.cos(math.radians(k * 45)), -20 + 20 * (i // 3) + 11 * math.sin(math.radians(k * 45)), 20), (6, 3, 2.4), YELLOW, rot(k * 45), .6) for k in range(8)]])(i) for i in range(9)])


# ---- sell crates for the six existing crops (own simple produce heaps, no dependency on Art/crops)
def _grid(n, cols, x0=-26, dx=13, y0=-24, dy=16):
    return [(x0 + dx * (i % cols), y0 + dy * (i // cols)) for i in range(n)]


@part("SM_CrateFull_Tomato", "belt", .6, note="SM_Crate heaped with tomatoes.", footprint="1x1x1")
def f(m): crate_with(m, lambda m: [ball(m, (x, y, 19 + 3 * (i % 3)), 7.5, RED, 10) for i, (x, y) in enumerate(_grid(15, 5))])


@part("SM_CrateFull_Carrot", "belt", .6, note="SM_Crate with a bundle of carrots lying in it.", footprint="1x1x1")
def f(m): crate_with(m, lambda m: [pb(m, (-4 + 4 * (i % 3), -36 + 8 * i + 0, 18 + 5 * (i % 2)), (14, 8, 6), ORANGE, rot(0, 0, 0)) if False else (lathe(m, [(.02, 0), (4.5, 1), (4, 22), (.02, 38)], P, 8, (-28, -30 + 9 * i, 21), rot(0, 90), ("cell", ORANGE)), pb(m, (-30, -30 + 9 * i, 21), (8, 5, 5), GREEN)) for i in range(7)])


@part("SM_CrateFull_Strawberry", "belt", .6, note="SM_Crate heaped with strawberries.", footprint="1x1x1")
def f(m): crate_with(m, lambda m: [ball(m, (x, y, 18 + 2 * (i % 3)), 4.8, PINK if i % 4 == 0 else RED, 8) for i, (x, y) in enumerate(_grid(30, 6, -30, 11, -26, 11))])


@part("SM_CrateFull_Chili", "belt", .6, note="SM_Crate with chilies laid in.", footprint="1x1x1")
def f(m): crate_with(m, lambda m: [pb(m, (-24 + 8 * (i % 6), -22 + 14 * (i // 6), 19 + 2 * (i % 2)), (4, 22, 4), RED if i % 3 else LIME, rot(i * 25, 0, 0), .7) for i in range(18)])


@part("SM_CrateFull_Pumpkin", "belt", .6, note="SM_Crate with pumpkins.", footprint="1x1x1")
def f(m): crate_with(m, lambda m: [ball(m, (x, y, 22 + 3 * (i % 2)), 14, ORANGE, 10, .75) for i, (x, y) in enumerate(((-20, -20), (20, -20), (-20, 20), (20, 20), (0, 0)))])


@part("SM_CrateFull_Glowcap", "belt", .6, note="SM_Crate with glowcap mushrooms.", footprint="1x1x1")
def f(m): crate_with(m, lambda m: [cap(m, (x, y, 12), 8, 12, SKY if i % 2 else TEAL) for i, (x, y) in enumerate(_grid(9, 3, -24, 24, -24, 24))])


# ---- extra growth stage S2 and the Fruit meshes (CROPS expects S0..S3 + Fruit + Belt; fruit origin = stem tip for hanging fruit, base otherwise)
@part("SM_Mushroom_S2", "crop", .3, note="Mushroom stage 2: three medium caps, 14 high.", footprint="part")
def f(m):
    for x, y, r, h in ((0, 0, 8, 13), (12, 7, 6.5, 10), (-10, 9, 6, 10)): cap(m, (x, y, 0), r, h, BROWN)


@part("SM_Mushroom_Fruit", "crop", .3, note="Mushroom fruit: one big cap on a stem. Origin = base.", footprint="part")
def f(m): cap(m, (0, 0, 0), 10, 16, BROWN)


@part("SM_Glowberry_S2", "crop", .3, note="Glowberry stage 2: fuller shrub with green berries starting, 32 high.", footprint="part")
def f(m):
    for k in range(8): a = k * 45; stalk(m, (0, 0, 0), 12 + 3 * (k % 3), 1.1, GREEN); leaf(m, (0, 0, 11 + 3 * (k % 3)), 15, 8, a, 25 - 6 * (k % 3), GREEN if k % 2 else LIME)
    for k in range(5): a = math.radians(k * 72); ball(m, (10 * math.cos(a), 10 * math.sin(a), 14 + 2 * (k % 3)), 2.2, LIME, 6)


@part("SM_Glowberry_Fruit", "crop", .3, note="Glowberry fruit: a bunch of three berries hanging from a short stem. Origin = stem tip (top).", footprint="part")
def f(m):
    pb(m, (0, 0, -3), (1.2, 1.2, 6), GREEN)
    for x, y, z in ((0, 0, -9), (3.4, 2, -7.5), (-3, 3, -8)): ball(m, (x, y, z), 3.2, PURPLE, 8)


@part("SM_Potato_S2", "crop", .3, note="Potato stage 2: bushy plant with flower buds, 30 high.", footprint="part")
def f(m):
    for k in range(10): leaf(m, (0, 0, 8 + 2 * (k % 4)), 16, 9, k * 36, 32 - 6 * (k % 3), GREEN if k % 2 else LIME)
    stalk(m, (0, 0, 0), 17, 1.5, GREEN)
    for k in range(3): a = math.radians(k * 120); ball(m, (6 * math.cos(a), 6 * math.sin(a), 24 + k % 2 * 2), 1.8, PINK, 6)


@part("SM_Potato_Fruit", "crop", .3, note="Potato fruit: one tuber, 13 x 10 x 9. Origin = base.", footprint="part")
def f(m): ball(m, (0, 0, 4.5), 6.5, CARD, 10, .7)


@part("SM_Sunflower_S2", "crop", .4, note="Sunflower stage 2: stalk 90 high with a yellow-green bud opening.", footprint="part")
def f(m):
    stalk(m, (0, 0, 0), 88, 2.1, GREEN)
    for k in range(6): leaf(m, (0, 0, 14 + 11 * k), 18, 10, k * 144, 22, GREEN)
    R = rot(0, 14); c = np.array([5, 0, 92.])
    for k in range(10): a = math.radians(k * 36); pb(m, c + R @ np.array([0, 9 * math.cos(a), 9 * math.sin(a)]), (2, 6, 4), LIME, R @ rot(k * 36, 0, 0), .6)
    pb(m, c, (4, 14, 14), GREEN, R)


@part("SM_Sunflower_Fruit", "crop", .3, note="Sunflower fruit (the harvested head): a 30 cm disc of dark seeds with a yellow petal ring, lying flat. Origin = base.", footprint="part")
def f(m):
    for k in range(14): a = math.radians(k * 25.7); pb(m, (14 * math.cos(a), 14 * math.sin(a), 3), (9, 3.6, 2.6), YELLOW if k % 2 else ORANGE, rot(k * 25.7), .6)
    pb(m, (0, 0, 3.8), (20, 20, 5), CHAR)
