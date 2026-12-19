"""Belts, supports, merger, splitter, crate, chute mouth. Belt surface z=30. Rail top 36. Flow is +X in the straight mesh (v of the rubber UV runs along the flow).
CRAFT rebuild (Dec 19): rails are C-channels (web outside, flanges in), idler rollers and end drums with axles and bearing caps, a return run, a slotted
tension take-up, cross braces and bolted end plates so one piece visibly bolts to the next."""
from f3lib import *
RAIL_Y, RAIL_W = 39.5, 9                      # old rail centre and thickness (kept for the junction pieces)
WEB_Y, FL_C = 43.25, 41.0                     # C rail: web centre y, flange centre y (flange spans y 38..44)


def hw(m):
    """Unbevelled detail accumulator (bolts, caps, rollers, axles): cheap in triangles, joined after the bevel."""
    if m.late is None: m.late = MB()
    return m.late


def merge2(m, t, R=None, T=(0, 0, 0)):
    merge(m, t, R, T)
    if t.late is not None: merge(hw(m), t.late, R, T)


def feet(m, spots, h=8.):
    """Foot plate + painted pedestal + anchor bolts, reaching up under the rail's bottom flange (z=h). Spot = (x, y) or (x, y, yaw, height)."""
    for sp in spots:
        x, y = sp[0], sp[1]; yaw = sp[2] if len(sp) > 2 else 0; hh = sp[3] if len(sp) > 3 and sp[3] else h; R = rot(yaw); pl = sp[4] if len(sp) > 4 else (16, 13)
        pb(m, (x, y, 1.2), (pl[0], pl[1], 2.4), CHAR, R)
        pb(m, (x, y, 2.4 + (hh - 2.4) / 2), (7, 7, hh - 2.4), ORANGE, R)
        for a, b in ((-5.6, -4), (5.6, 4)): bolt(hw(m), np.array([x, y, 2.4]) + R @ np.array([a, b, 0]), (0, 0, 1), 1.5, 1.1)


def hexnut(m, c, axis, r=1.9, h=1.4): cyl(m, c, np.array(c, float) + np.array(axis, float) * h, r, M, 6)


def chassis(m, x0, x1, dlo, dhi, plate_lo=True, plate_hi=True, take_up=True):
    """Everything of a straight belt run along +X between rail ends x0..x1 with end drums at dlo, dhi (axis Y), belt surface z=30.
    Rails are C-channels with windows in the web so the idlers, the drum ends and the return run show from the side."""
    L = x1 - x0; cx = (x0 + x1) / 2; h = hw(m); span = dhi - dlo
    k = 3 if span >= 70 else 1
    if span >= 150: k = int(round((span - 32) / 22)) + 1
    idl = [(dlo + dhi) / 2] if k == 1 else list(np.linspace(dlo + 18, dhi - 18, k))
    ups = sorted(set([dlo, dhi] + idl))
    for s in (-1, 1):
        pb(m, (cx, WEB_Y * s, 31.1), (L, 1.5, 6.2), YELLOW); pb(m, (cx, WEB_Y * s, 11.9), (L, 1.5, 4.2), YELLOW)           # web bands above and below the windows
        for xu in ups: pb(m, (xu, WEB_Y * s, 21), (6, 1.5, 14), YELLOW)                                                      # web uprights (stiffeners) carry the bearings
        pb(m, (cx, FL_C * s, 35.1), (L, 6, 1.8), YELLOW)                      # top flange
        pb(m, (cx, FL_C * s, 8.9), (L, 6, 1.8), YELLOW)                       # bottom flange
        for xe in (x0 + 6, x1 - 6): mbx(m, (xe, FL_C * s, 36.3), (7, 6.2, .9))   # bare steel tread caps where feet and tools land
        for xp, on in ((x0, plate_lo), (x1, plate_hi)):                       # joint end plates, bolted face to face with the next piece
            if not on: continue
            e = 1 if xp == x1 else -1; xc = xp - e * 1.25
            pb(m, (xc, 40.7 * s, 22.5), (2.5, 13.4, 29), ORANGE)
            for zb in (14, 31): bolt(h, (xp - e * 2.5, 45.6 * s, zb), (-e, 0, 0), 1.6, 1.2)
        for xd in (dlo, dhi):                                                 # bearing block + cap for each end drum
            if xd == dlo and take_up:
                xp = xd + 2.0                                                 # slotted take-up bracket: plate, dark slot, bearing cap riding in it, adjusting screw
                pb(m, (xp, 44.8 * s, 22), (14, 1.6, 12), YELLOW); pb(h, (xp, 45.75 * s, 22), (9.5, .4, 3.6), CHAR)
                cyl(h, (xd, 45.5 * s, 22), (xd, 47.2 * s, 22), 3.0, M, 8)
                cyl(h, (xd - 3, 46.2 * s, 22), (x0 + 2.6, 46.2 * s, 22), 1.0, M, 6); hexnut(h, (xd - 4.6, 46.2 * s, 22), (-1, 0, 0), 1.9, 1.6)
            else:
                pb(h, (xd, 45.7 * s, 22), (6, 1.8, 6), CHAR); cyl(h, (xd, 46.5 * s, 22), (xd, 47.4 * s, 22), 3.0, M, 8); cyl(h, (xd, 47.4 * s, 22), (xd, 48 * s, 22), 1.3, M, 6)
        for xi in idl: pb(h, (xi, 45.7 * s, 24.6), (5.4, 1.8, 5.4), CHAR); cyl(h, (xi, 46.5 * s, 24.6), (xi, 47.4 * s, 24.6), 2.2, M, 8)
        for xi in ([(dlo + dhi) / 2] if span < 150 else [dlo + span * .3, dhi - span * .3]): pb(h, (xi, 45.7 * s, 11.8), (4.6, 1.8, 4.6), CHAR)
    for xd in (dlo, dhi):                                                     # end drums: axle, lagging discs just outside the belt edge
        cyl(h, (xd, -43.8, 22), (xd, 43.8, 22), 2.2, M, 6)
        for s in (-1, 1): cyl(h, (xd, 30.3 * s, 22), (xd, 33.2 * s, 22), 6.9, M, 14)
    for xi in idl: cyl(h, (xi, -43.8, 24.6), (xi, 43.8, 24.6), 3.0, M, 12)    # carrying idlers: under the top run, axle ends reach the rail
    for xi in ([(dlo + dhi) / 2] if span < 150 else [dlo + span * .3, dhi - span * .3]): cyl(h, (xi, -43.8, 11.8), (xi, 43.8, 11.8), 2.2, M, 10)    # return idler carries the lower run
    n = max(2, int(round(L / 34)))
    for xb in np.linspace(x0 + 14, x1 - 14, n): pb(m, (xb, 0, 9.9), (5, 82, 3.2), CHAR)   # cross braces between the rails
    t = MB(); beltloop(t, (dhi - dlo) / 2, 30, 8, 22, 0); merge(m, t, None, ((dlo + dhi) / 2, 0, 0))


@part("SM_Belt_Straight", "belt", .7, note="100 x 100. Flow +X. Frame = C-channel rails (M_MetalPainted/M_Metal), rollers and drums steel, rubber = M_Fac_Rubber (UV v in metres along flow, scroll with Tread+Speed*Time). Rubber top z=30, rail top z=36, 60 cm rubber. Bolted end plates at x=+-50; slotted tension take-up at -X.",
      sockets={"in": [-50, 0, 30], "out": [50, 0, 30], "item_surface": [0, 0, 30]}, footprint="1x1x1")
def f(m):
    chassis(m, -50, 50, -42, 42)
    feet(m, [(x, y) for x in (-38, 38) for y in (-40.5, 40.5)])


@part("SM_Belt_Turn", "belt", .7, note="Fed from -Y (flow +Y), exits +X: a LEFT turn, quarter circle radius 50 about (50,-50) in the cell. Mirror Y (scale -1) for the right turn. Rubber v in metres along the flow. C-channel rails, radial idlers, bolted end plates.",
      sockets={"in": [0, -50, 30], "out": [50, 0, 30], "arc_centre": [50, -50, 0]}, footprint="1x1x1")
def f(m):
    c = np.array([50., -50.]); D = lambda a: np.array([math.cos(math.radians(a)), math.sin(math.radians(a)), 0.])
    for (ra, rb, fa, fb, nn) in ((93, 94.5, 88.5, 94.5, 14), (5.5, 7, 5.5, 11.5, 8)):      # outer rail, inner rail: web, then two flanges
        rm = (ra + rb) / 2                                                                  # web: bands above/below windows plus uprights where the idlers sit
        ring(m, c, ra, rb, 28, 34.6, 90.2, 179.8, nn, P, YELLOW); ring(m, c, ra, rb, 9.4, 14, 90.2, 179.8, nn, P, YELLOW)
        for au in (91.2, 106, 128, 150, 172, 178.8):
            dd = math.degrees(2.6 / rm); ring(m, c, ra, rb, 13.5, 28.5, max(90.2, au - dd), min(179.8, au + dd), 1, P, YELLOW)
        ring(m, c, fa, fb, 34.5, 36, 90.2, 179.8, nn, P, YELLOW); ring(m, c, fa, fb, 8, 9.5, 90.2, 179.8, nn, P, YELLOW)
    for a, ra in ((96, 91.5), (176, 91.5)):                                                   # bare steel tread caps on the outer rail top
        R = rot(a); mbx(m, np.array([c[0], c[1], 36.3]) + D(a) * ra, (6.2, 7, .9), R)
    for a in (180, 90):                                                                       # bolted end plates at both ends of both rails
        e = -1 if a == 180 else 1
        for rc, ln, rb in ((92.5, 10, 95.8), (8.5, 11, 4.0)):
            aa = a + e * math.degrees(1.25 / rc)
            pb(m, np.array([c[0], c[1], 22.5]) + D(aa) * rc, (ln, 2.5, 29), ORANGE, rot(aa))
            T = np.array([-math.sin(math.radians(a)), math.cos(math.radians(a)), 0]); inb = T * e
            for z in (14, 31): bolt(hw(m), np.array([c[0], c[1], z]) + D(a) * rb + inb * 2.5, inb, 1.6, 1.2)
    for a in (106, 128, 150, 172):                                                            # radial idlers with axle through both webs and bearing caps
        d = D(a); p = lambda r, z: np.array([c[0], c[1], z]) + d * r
        h = hw(m); cyl(h, p(4.5, 24.6), p(95, 24.6), 3.0, M, 12) if False else cyl(h, p(6, 24.6), p(93, 24.6), 3.0, M, 12)
        cyl(h, p(93, 24.6), p(97, 24.6), 1.3, M, 6); cyl(h, p(94.6, 24.6), p(96.2, 24.6), 2.5, M, 8); cyl(h, p(3.7, 24.6), p(5.4, 24.6), 2.5, M, 8)
    for a in (117, 139, 161):
        R = rot(a); pb(m, np.array([50, -50, 10]) + R[:, 0] * 50, (74, 5, 3.2), CHAR, R)
    n = 9; E = math.pi / 2 * .5; u = lambda r: (r - 20.5) / 59.
    for i in range(n):
        a0, a1 = 180 - 90 * i / n, 180 - 90 * (i + 1) / n                               # flow runs from 180 down to 90 degrees
        ring(m, tuple(c), 20, 80, 27, 30, a1 - .1, a0 + .1, 3, RUB, lambda r, t, i=i: (u(r), E * (i + 1 - t) / n))
    feet(m, [(50 + 91.5 * math.cos(math.radians(a)), -50 + 91.5 * math.sin(math.radians(a)), a) for a in (104, 166)] + [(50 + 10 * math.cos(math.radians(135)), -50 + 10 * math.sin(math.radians(135)), 135, 0, (12, 9))])


@part("SM_Belt_Ramp", "belt", .7, note="200 x 100 (two cells, +X flow, climbs 100 over 200). Origin = bottom centre of the 2-cell footprint at the LOW level. Entry surface z=30 at x=-100, exit z=130 at x=+100. Place with yaw 180 for a ramp DOWN. The high end has no feet: put an SM_Belt_Support under x=+60..100.",
      sockets={"in": [-100, 0, 30], "out": [100, 0, 130], "mid_support": [0, 0, 70]}, footprint="2x1x2")
def f(m):
    a = math.degrees(math.atan(.5)); R = rot(0, -a)
    zs = lambda x: 80 + .5 * x                                                         # rubber surface height above the floor at x
    t = MB(); chassis(t, -111.8, 111.8, -102, 102); merge2(m, t, R, np.array([0, 0, zs(0)]) - R @ np.array([0, 0, 30.]))
    feet(m, [(-88, -40.5, 0, zs(-88) - 22.5), (-88, 40.5, 0, zs(-88) - 22.5), (-40, -40.5, 0, zs(-40) - 22.5), (-40, 40.5, 0, zs(-40) - 22.5)])


@part("SM_Belt_SupportTop", "belt", .7, note="Origin = TOP of the cross bar, hangs 40 cm down. Put at z = 100*level + 8 (under the belt chassis). Legs at y=+-47; a ground belt along X passes between them (clear 44 each side). Extend with SM_Belt_SupportLeg, end with SM_Belt_SupportFoot. Clip plates and bolts clamp the rail flange.",
      sockets={"leg_bottom": [0, 0, -40]}, footprint="1x1")
def f(m):
    pb(m, (0, 0, -6), (14, 100, 12), TEAL); pb(m, (0, 0, -.6), (16, 96, 1.2), CHAR)
    for s in (-1, 1):
        pb(m, (0, FL_C * s, 2.2), (15, 7, 1.4), ORANGE)                                        # clip plate lying on the rail's bottom flange
        for x in (-4.5, 4.5): bolt(hw(m), (x, FL_C * s, 2.9), (0, 0, 1), 1.6, 1.2); cyl(hw(m), (x, FL_C * s, -12), (x, FL_C * s, -14.4), 1.8, M, 6)
        leg(m, s, -12, -40)
        for sg in (-1, 1): pt(m, [(sg * 3.5, 45 * s, -13), (sg * 3.5, 38.5 * s, -4)], 1.2, ORANGE, 4)       # gusset struts up to the bar
        pb(m, (0, 47 * s, -40), (13, 10, 2), CHAR)


def leg(m, s, ztop, zbot):
    """C-channel leg at y=47s, opening towards the belt centre, with bolts on the web face."""
    hgt = ztop - zbot; zc = (ztop + zbot) / 2
    pb(m, (0, (47 + 2.2) * s, zc), (9, 1.6, hgt), ORANGE)
    for sx in (-1, 1): pb(m, (3.7 * sx, 47 * s, zc), (1.6, 6, hgt), ORANGE)


@part("SM_Belt_SupportLeg", "belt", .6, note="Origin = top, hangs 100 down. Plain so it may be stacked or scaled in Z. Legs y=+-47 (C-channel, bolt plates at each end).", footprint="1x1")
def f(m):
    for s in (-1, 1):
        leg(m, s, -1.6, -98.4)
        pb(m, (0, 47 * s, -.8), (13, 10, 1.6), CHAR); pb(m, (0, 47 * s, -99.2), (13, 10, 1.6), CHAR)
        for z in (-25, -75): bolt(hw(m), (0, 49.9 * s, z), (0, s, 0), 1.5, 1)
        for x in (-4, 4): bolt(hw(m), (x, 47 * s, -2.4), (0, 0, 1), 1.3, .9); bolt(hw(m), (x, 47 * s, -97.6), (0, 0, -1), 1.3, .9)


@part("SM_Belt_SupportFoot", "belt", .5, note="Origin = ground (z=0), 8 cm tall, one pair of foot plates under the legs.", footprint="1x1")
def f(m):
    for s in (-1, 1):
        pb(m, (0, 47 * s, 1.6), (24, 14, 3.2), CHAR); pb(m, (0, 47 * s, 5.6), (13, 10, 4.8), ORANGE)
        for sx in (-1, 1):
            pb(m, (4.6 * sx, 47 * s, 5.2), (1.6, 6, 4), ORANGE, rot(0, 0, 0))
            for sy in (-1, 1): bolt(hw(m), (9.5 * sx, (47 + 5.2 * sy) * s, 3.2), (0, 0, 1), 1.6, 1.3)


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
    chassis(m, -50, 14, -44, -8, True, False)
    feet(m, [(x, y) for x in (-44, -2) for y in (-40.5, 40.5)])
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
