"""Belts, supports, merger, splitter, crate, chute mouth. Belt surface z=30. Rail top 36. Flow is +X in the straight mesh (v of the rubber UV runs along the flow)."""
from f3lib import *
RAIL_Y, RAIL_W = 39.5, 9                      # rail centre and thickness: spans 35..44, rubber is +-30


def feet(m, spots):
    for x, y in spots:
        pb(m, (x, y, 4), (12, 11, 8), CHAR); bolt(m, (x, y, 8), (0, 0, 1), 1.5, 1)


def chevrons(m, y, s, xs=(-20, 0, 20)):
    for x in xs:
        for t in (-1, 1): pb(m, (x, (y + RAIL_W / 2 + .35) * s, 24 + 2.8 * t), (9.5, .7, 3), CHAR, rot(0, 38 * t))


@part("SM_Belt_Straight", "belt", .7, note="100 x 100. Flow +X. Frame = M_MetalPainted/M_Metal, rubber = M_Fac_Rubber (UV v in metres along flow, scroll with Tread+Speed*Time). Rubber top z=30, rail top z=36, 60 cm rubber.",
      sockets={"in": [-50, 0, 30], "out": [50, 0, 30], "item_surface": [0, 0, 30]}, footprint="1x1x1")
def f(m):
    for s in (-1, 1):
        pb(m, (0, RAIL_Y * s, 22), (100, RAIL_W, 28), YELLOW); pb(m, (0, (RAIL_Y + 1.4) * s, 10.5), (100, RAIL_W + 2.8, 5), CHAR)
        chevrons(m, RAIL_Y, s)
        for x in (-33, 33): bolt(m, (x, (RAIL_Y + RAIL_W / 2) * s, 30), (0, s, 0), 1.6, 1.1)
        for x in (-48, 48): pb(m, (x, RAIL_Y * s, 36.4), (4, RAIL_W + 1, 1.6), CHAR)
    for x in (-24, 24): pb(m, (x, 0, 11), (8, 80, 6), CHAR)
    pb(m, (8, 0, 11.5), (28, 30, 7), TEAL); cyl(m, (8, 14, 11.5), (8, 20, 11.5), 4, M, 12)
    feet(m, [(x, y) for x in (-38, 38) for y in (-36, 36)])
    beltloop(m, 42, 30, 8, 22, 0)


@part("SM_Belt_Turn", "belt", .7, note="Fed from -Y (flow +Y), exits +X: a LEFT turn, quarter circle radius 50 about (50,-50) in the cell. Mirror Y (scale -1) for the right turn. Rubber v in metres along the flow.",
      sockets={"in": [0, -50, 30], "out": [50, 0, 30], "arc_centre": [50, -50, 0]}, footprint="1x1x1")
def f(m):
    c = (50, -50)
    ring(m, c, 85.5, 94.5, 12, 36, 90.2, 179.8, 16, P, YELLOW); ring(m, c, 84, 96, 8, 13, 90.2, 179.8, 16, P, CHAR)
    ring(m, c, 5.5, 14.5, 12, 36, 90.5, 179.5, 8, P, YELLOW); ring(m, c, 4, 16, 8, 13, 90.5, 179.5, 8, P, CHAR)
    for a in (110, 135, 160):
        d = np.array([math.cos(math.radians(a)), math.sin(math.radians(a)), 0]); along = np.array([d[1], -d[0], 0])
        p = np.array([50, -50, 24]) + d * 95.4; yaw = math.degrees(math.atan2(along[1], along[0]))
        for t in (-1, 1): pb(m, p + [0, 0, 2.8 * t], (9.5, .8, 3), CHAR, rot(yaw) @ rot(0, 38 * t))
    for a in (112, 135, 158):
        R = rot(a); pb(m, np.array([50, -50, 11]) + R[:, 0] * 50, (62, 6, 6), CHAR, R)
    feet(m, [(50 + 82 * math.cos(math.radians(a)), -50 + 82 * math.sin(math.radians(a))) for a in (100, 170)] + [(34, -34)])
    n = 9; E = math.pi / 2 * .5; u = lambda r: (r - 20.5) / 59.
    for i in range(n):
        a0, a1 = 180 - 90 * i / n, 180 - 90 * (i + 1) / n                               # flow runs from 180 down to 90 degrees
        ring(m, c, 20, 80, 27, 30, a1 - .1, a0 + .1, 3, RUB, lambda r, t, i=i: (u(r), E * (i + 1 - t) / n))
    for a in (180, 90):                                                                  # roller hubs at both ends
        d = np.array([math.cos(math.radians(a)), math.sin(math.radians(a))]); p = np.array(c) + d * 50
        pb(m, (p[0], p[1], 21), (14, 14, 3), CHAR) if False else None


@part("SM_Belt_Ramp", "belt", .7, note="200 x 100 (two cells, +X flow, climbs 100 over 200). Origin = bottom centre of the 2-cell footprint at the LOW level. Entry surface z=30 at x=-100, exit z=130 at x=+100. Place with yaw 180 for a ramp DOWN. The high end has no feet: put an SM_Belt_Support under x=+60..100.",
      sockets={"in": [-100, 0, 30], "out": [100, 0, 130], "mid_support": [0, 0, 70]}, footprint="2x1x2")
def f(m):
    a = math.degrees(math.atan(.5)); R = rot(0, -a)
    zs = lambda x: 80 + .5 * x                                                         # rubber surface height above the floor at x
    for s in (-1, 1):
        y0, y1 = (RAIL_Y - RAIL_W / 2) * s, (RAIL_Y + RAIL_W / 2) * s
        hexa(m, [(-100, y0, zs(-100) - 22), (100, y0, zs(100) - 22), (100, y0, zs(100) + 6), (-100, y0, zs(-100) + 6)],
             [(-100, y1, zs(-100) - 22), (100, y1, zs(100) - 22), (100, y1, zs(100) + 6), (-100, y1, zs(-100) + 6)], YELLOW)
        y0, y1 = (RAIL_Y - RAIL_W / 2 - 1.4) * s, (RAIL_Y + RAIL_W / 2 + 1.4) * s
        hexa(m, [(-100, y0, zs(-100) - 25), (100, y0, zs(100) - 25), (100, y0, zs(100) - 20), (-100, y0, zs(-100) - 20)],
             [(-100, y1, zs(-100) - 25), (100, y1, zs(100) - 25), (100, y1, zs(100) - 20), (-100, y1, zs(-100) - 20)], CHAR)
        for x in (-60, 0, 60):
            for t in (-1, 1):
                c = np.array([x, (RAIL_Y + RAIL_W / 2 + .35) * s, zs(x) - 8]) + R @ np.array([0, 0, 2.8 * t]); pb(m, c, (9.5, .7, 3), CHAR, R @ rot(0, 38 * t))
        for x in (-80, 80): bolt(m, (x, (RAIL_Y + RAIL_W / 2) * s, zs(x) - 8), (0, s, 0), 1.6, 1.1)
        for x in (-96, 96): pb(m, (x, RAIL_Y * s, zs(x) + 6.4), (4, RAIL_W + 1, 1.6), CHAR, R)
    for x in (-60, 60): pb(m, (x, 0, zs(x) - 19), (8, 80, 6), CHAR, R)
    pb(m, (-4, 0, zs(0) - 18), (60, 30, 8), TEAL, R)
    t = MB(); beltloop(t, 102, 30, 8, -8, 0); merge(m, t, R, (0, 0, zs(0)))
    feet(m, [(-88, -36), (-88, 36), (-40, -36), (-40, 36)])


@part("SM_Belt_SupportTop", "belt", .7, note="Origin = TOP of the cross bar, hangs 40 cm down. Put at z = 100*level + 8 (under the belt chassis). Legs at y=+-47; a ground belt along X passes between them (clear 44 each side). Extend with SM_Belt_SupportLeg, end with SM_Belt_SupportFoot.",
      sockets={"leg_bottom": [0, 0, -40]}, footprint="1x1")
def f(m):
    pb(m, (0, 0, -6), (14, 100, 12), TEAL); pb(m, (0, 0, -.6), (16, 96, 1.2), CHAR)
    for s in (-1, 1):
        pb(m, (0, 47 * s, -26), (9, 6, 28), ORANGE)
        mt(m, [(0, 44 * s, -12), (0, 28 * s, -3)], 1.8, 6); bolt(m, (7.4, 40 * s, -6), (1, 0, 0), 2, 1.2); bolt(m, (-7.4, 40 * s, -6), (-1, 0, 0), 2, 1.2)
        pb(m, (0, 47 * s, -40), (13, 10, 2), CHAR)


@part("SM_Belt_SupportLeg", "belt", .6, note="Origin = top, hangs 100 down. Plain so it may be stacked or scaled in Z. Legs y=+-47.", footprint="1x1")
def f(m):
    for s in (-1, 1):
        pb(m, (0, 47 * s, -50), (9, 6, 100), ORANGE); pb(m, (0, 47 * s, -.8), (13, 10, 1.6), CHAR); pb(m, (0, 47 * s, -99.2), (13, 10, 1.6), CHAR)
        for z in (-25, -75): bolt(m, (4.6, 47 * s, z), (1, 0, 0), 1.5, 1)
    pb(m, (0, 0, -60), (4, 88, 3), CHAR) if False else None


@part("SM_Belt_SupportFoot", "belt", .5, note="Origin = ground (z=0), 8 cm tall, one pair of foot plates under the legs.", footprint="1x1")
def f(m):
    for s in (-1, 1):
        pb(m, (0, 47 * s, 3), (22, 12, 6), CHAR); pb(m, (0, 47 * s, 7), (13, 10, 2), ORANGE)
        for x in (-8, 8): bolt(m, (x, 47 * s, 6), (0, 0, 1), 1.5, 1.2)


def junction(m, corner_col, out_dirs):
    """Plus-shaped belt junction. The hub is flow +X. out_dirs = {(dx,dy): ...} not used; arms are given by the caller."""
    pb(m, (0, 0, 10.5), (100, 100, 5), CHAR)
    for sx in (-1, 1):
        for sy in (-1, 1):
            pb(m, (sx * 40.5, sy * 40.5, 22), (19, 19, 28), corner_col)
            pb(m, (sx * 40.5, sy * 40.5, 36.4), (20, 20, 1.6), CHAR)
            bolt(m, (sx * 40.5, sy * 40.5, 36.8), (0, 0, 1), 1.8, 1.2)
    feet(m, [(x, y) for x in (-40, 40) for y in (-40, 40)])


@part("SM_Belt_Merger", "belt", .7, note="Three belts in (-X back, +Y side, -Y side), one out (+X). Rubber arms flow towards the hub; items alternate. All four sides open.",
      sockets={"in_back": [-50, 0, 30], "in_left": [0, -50, 30], "in_right": [0, 50, 30], "out": [50, 0, 30]}, footprint="1x1x1")
def f(m):
    junction(m, TEAL, None)
    strip_quad(m, -50, 50, -30, 30, 30, (1, 0)); strip_quad(m, -30, 30, 30, 50, 30, (0, -1)); strip_quad(m, -30, 30, -50, -30, 30, (0, 1))
    for k in (-1, 0, 1):                                                                  # converging chevrons on the hub, painted
        pb(m, (6 + 12 * k * 0, 0, 30.5), (1, 1, 1), CHAR) if False else None
    for s in (-1, 1): pb(m, (14, 15 * s, 30.4), (16, 3, .8), CREAM, rot(-40 * s))
    pb(m, (22, 0, 30.4), (16, 3, .8), CREAM)


@part("SM_Belt_Splitter", "belt", .7, note="One belt in (-X), three out (+X, +Y, -Y), items alternate. Rubber arms flow away from the hub.",
      sockets={"in": [-50, 0, 30], "out_fwd": [50, 0, 30], "out_left": [0, -50, 30], "out_right": [0, 50, 30]}, footprint="1x1x1")
def f(m):
    junction(m, ORANGE, None)
    strip_quad(m, -50, 50, -30, 30, 30, (1, 0)); strip_quad(m, -30, 30, 30, 50, 30, (0, 1)); strip_quad(m, -30, 30, -50, -30, 30, (0, -1))
    pb(m, (0, 0, 33), (22, 22, 6), YELLOW, rot(45)); pb(m, (0, 0, 36.6), (12, 12, 1.6), CHAR, rot(45))
    for s in (-1, 1): pb(m, (-12, 15 * s, 30.4), (14, 3, .8), CREAM, rot(40 * s))


@part("SM_Crate", "belt", .7, note="Storage crate, 100 x 100 x 66, in-slot on -X and out-slot on +X at belt height (z 30). Fill pile is SM_Crate_Fill.",
      sockets={"in": [-50, 0, 30], "out": [50, 0, 30], "fill_pivot": [0, 0, 10]}, footprint="1x1x1")
def f(m):
    for k in range(5): wb(m, (0, -36 + 18 * k, 5), (84, 17, 4))
    for s in (-1, 1):
        for z in (14, 28, 44, 58):
            if z in (28, 44):                                                        # the belt slots sit in -X and +X walls, z 24..52
                wb(m, (42 * s, -33 * 1, z), (4, 28, 13)); wb(m, (42 * s, 33 * 1, z), (4, 28, 13))
            else: wb(m, (42 * s, 0, z), (4, 88, 13))
            wb(m, (0, 42 * s, z), (80, 4, 13))
        for t in (-1, 1):
            pb(m, (45 * s, 45 * t, 33), (10, 10, 66), ORANGE); pb(m, (45 * s, 45 * t, 67), (11.5, 11.5, 3), CHAR)
            bolt(m, (50.4 * s, 45 * t, 18), (s, 0, 0), 1.6, 1); bolt(m, (50.4 * s, 45 * t, 48), (s, 0, 0), 1.6, 1)
        pb(m, (47.5 * s, 0, 53.5), (5, 40, 3), YELLOW); pb(m, (47 * s, 0, 24), (6, 40, 3), CHAR)       # lintel and sill of each slot
        pt(m, [(-12, 46 * s, 34), (-12, 49 * s, 34), (12, 49 * s, 34), (12, 46 * s, 34)], 1.6, RUBBER, 8)
    for s in (-1, 1):
        pb(m, (47 * s, 0, 27), (14, 52, 4), CHAR); pb(m, (50 * s + s * 0.5, 0, 28.5), (2, 54, 3), YELLOW)   # lips for the belt to feed over
    pb(m, (0, 0, 66), (4, 4, 1), CHAR) if False else None


@part("SM_Crate_Fill", "belt", .5, note="Heap of produce, origin at its bottom centre (0,0,10); scale Z 0.05..1 by fill (50 = full). 76 x 76 x 40.", footprint="1x1")
def f(m):
    lathe(m, [(.02, 40), (14, 39), (26, 34), (34, 24), (38, 12), (38, 0)], P, 8, uv=("cell", RED))
    lathe(m, [(.02, 30), (10, 29), (20, 24), (30, 14), (36, 6)], P, 8, (0, 0, 0), rot(0, 0), ("cell", ORANGE))


@part("SM_Belt_ChuteMouth", "belt", .7, note="Belt end that tips into the sell chute. 1x1. Belt arrives from -X at z=30; the funnel throat opens over +X at z 20. Face of the chute (HOME) should meet x=+50.",
      sockets={"in": [-50, 0, 30], "drop": [44, 0, 22]}, footprint="1x1x1")
def f(m):
    for s in (-1, 1):
        pb(m, (-18, RAIL_Y * s, 22), (64, RAIL_W, 28), YELLOW); pb(m, (-18, (RAIL_Y + 1.4) * s, 10.5), (64, RAIL_W + 2.8, 5), CHAR); chevrons(m, RAIL_Y, s, (-30, -8))
    feet(m, [(x, y) for x in (-44, -2) for y in (-36, 36)]); pb(m, (-18, 0, 11), (8, 80, 6), CHAR)
    t = MB(); beltloop(t, 18, 30, 8, 22, 0); merge(m, t, None, (-26, 0, 0))
    # hopper: a sloped throat in front, over the chute
    def q(x, y, z): return [(x, -y, z), (x, y, z), (x, y, z), (x, -y, z)]
    for s in (-1, 1):
        hexa(m, [(14, 30 * s, 40), (14, 40 * s, 40), (50, 40 * s, 18), (50, 30 * s, 18)], [(14, 30 * s, 62), (14, 40 * s, 62), (50, 46 * s, 62), (50, 30 * s, 62)], YELLOW) if False else None
        pb(m, (30, 44 * s, 42), (50, 7, 44), ORANGE, taper=1); pb(m, (30, 44 * s, 65.5), (52, 9, 4), YELLOW)
        pb(m, (6, 46 * s, 26), (8, 8, 52), CHAR)
    pb(m, (50, 0, 40), (6, 94, 52), ORANGE); pb(m, (50, 0, 66.5), (8, 98, 4), YELLOW)
    pb(m, (30, 0, 20), (50, 80, 5), CHAR, rot(0, 12))                                       # the floor slopes down to the throat
    for k in range(5): pb(m, (10, -24 + 12 * k, 56), (1.4, 8, 22), RUBBER)                    # rubber flaps the fruit pushes through
    pb(m, (30, 0, 64), (46, 60, 3), CREAM) if False else None
    text(m, "SELL", np.array([53.4, 0, 44.]), 13, tf((0, 1, 0), (0, 0, 1)) @ np.diag([-1, 1, 1]) if False else tf((0, -1, 0)), P, RED, .5)
    pb(m, (53.2, 0, 46), (1.8, 70, 28), CREAM)
