"""Machines. Names as agreed with MACHINES (docs/design/MACHINES.md). +X = facing. Origin = footprint bottom centre unless the note says 'pivot'."""
from f3lib import *


@part("SM_Mac_GenBase", "machine", .7, note="200 x 200 x 45 base plus the two hinge posts (to z 76). Panel hinge axis is Y through (0,0,70). Footprint 2x2.",
      sockets={"panel_hinge": [0, 0, 70], "cable": [0, 0, 45], "dial_centre": [101.5, 60, 55], "lamp": [98, -60, 55]}, footprint="2x2x1")
def f(m):
    for sx in (-1, 1):
        for sy in (-1, 1):
            pb(m, (92 * sx, 92 * sy, 22), (16, 16, 44), NAVY); pb(m, (92 * sx, 92 * sy, 3), (22, 22, 6), CHAR); mbx(m, (92 * sx, 92 * sy, 45.5), (17.5, 17.5, 3))
            bolt(m, (92 * sx + 8.6 * sx, 92 * sy, 25), (sx, 0, 0), 2, 1.2); bolt(m, (92 * sx, 92 * sy + 8.6 * sy, 25), (0, sy, 0), 2, 1.2)
    for s in (-1, 1):
        pb(m, (0, 92 * s, 38), (168, 12, 14), NAVY); pb(m, (92 * s, 0, 38), (12, 168, 14), NAVY); pb(m, (0, 92 * s, 9), (168, 10, 8), CHAR); pb(m, (92 * s, 0, 9), (10, 168, 8), CHAR)
    pb(m, (0, 0, 9), (176, 176, 5), CHAR); pb(m, (0, 0, 28), (150, 14, 10), NAVY); pb(m, (0, 0, 28), (14, 150, 10), NAVY)    # underframe and cross beams
    for k in range(8): wb(m, (0, -70 + 20 * k, 31), (160, 19, 4))
    for x in (-50, 50):                                                                                              # ribbed vents on the sides
        for k in range(4): pb(m, (x, 99.4, 18 + 6 * k), (36, 1.4, 2.2), NAVY); pb(m, (x, -99.4, 18 + 6 * k), (36, 1.4, 2.2), NAVY)
    cyl(m, (0, 0, 40), (0, 0, 62), 5, M, 12); lathe(m, [(7, 40), (7, 46), (5.5, 47)], P, 12, uv=("cell", NAVY))
    for s in (-1, 1):                                                                                                # hinge posts with gussets, outside the panel
        pb(m, (0, 96.5 * s, 58), (14, 7, 38), NAVY); mt(m, [(0, 96.5 * s, 56)], 1) if False else None
        pb(m, (-12, 96.5 * s, 52), (22, 7, 8), NAVY, rot(0, 40)); pb(m, (12, 96.5 * s, 52), (22, 7, 8), NAVY, rot(0, -40))
        cyl(m, (0, 92.5 * s, 70), (0, 100 * s, 70), 6, M, 14)
        pb(m, (0, 101 * s, 56), (24, 2, 42), NAVY); cyl(hw(m), (0, 100 * s, 70), (0, 102.2 * s, 70), 8.2, M, 12)      # gear bracket on the post: carries the tilt pinion
        cyl(hw(m), (0, 100.4 * s, 42.5), (0, 106 * s, 42.5), 1.7, M, 8); cyl(hw(m), (0, 104.7 * s, 42.5), (0, 106.2 * s, 42.5), 3, M, 6)
        gear(hw(m), (0, 103.5 * s, 42.5), rot(0, 0, 90), 1.7, 4.8, 9.2, 8, 2.5, M)                                           # tilt pinion; meshes the sector on the panel
        for bz in (44, 68): bolt(hw(m), (8.5, 102 * s, bz), (0, s, 0), 1.5, 1) if False else None
        for bx, bz in ((-8.5, 40), (8.5, 40), (-8.5, 72), (8.5, 72)): bolt(hw(m), (bx, 102 * s, bz), (0, s, 0), 1.5, 1.1)
    pb(m, (99, 60, 31), (3, 34, 20), CHAR) if False else None
    pb(m, (96, 60, 49.5), (8, 24, 9), CHAR); pb(m, (96, -60, 49.5), (8, 24, 9), CHAR)                           # shelves under dial and lamp
    pb(m, (99, 0, 25), (2, 70, 14), CREAM)                                                                          # name plate
    for dy in (-30, 30): bolt(m, (100.2, dy, 25), (1, 0, 0), 1.4, .8)
    text(m, "SUNPOWER", np.array([100.4, 0, 25.]), 6, tf((0, 1, 0)) @ np.eye(3) if False else tf((0, -1, 0)), P, NAVY, .3)


@part("SM_Mac_GenPanel", "machine", .5, note="180 x 180 x 8, pivot = centre. At rest the cell face looks UP (+Z). Trunnion pins along Y. Material slot with M_Fac_Solar is the cells (custom data 0 = Output). Keep tilt within 50 degrees of horizontal so the lower edge clears the base.",
      pivots={"hinge": [0, 0, 0]}, footprint="2x2")
def f(m):
    pb(m, (0, 0, -1.5), (176, 176, 5), CHAR)
    for s in (-1, 1):
        pb(m, (0, 86 * s, 0), (180, 8, 8), YELLOW); pb(m, (86 * s, 0, 0), (8, 172, 8), YELLOW)
        for t in (-1, 1): pb(m, (86 * s, 86 * t, .5), (12, 12, 9), NAVY); bolt(m, (86 * s, 86 * t, 5), (0, 0, 1), 2, 1)
    cell_ = 40.5
    for i in range(4):
        for j in range(4):
            x0, y0 = -83 + 41.5 * i + .75, -83 + 41.5 * j + .75
            facequad(m, [(x0, y0, 4.1), (x0 + cell_, y0, 4.1), (x0 + cell_, y0 + cell_, 4.1), (x0, y0 + cell_, 4.1)], (0, 0, 1), SOLAR)
    for k in (-3, -1, 1, 3):
        mbx(m, (k * 41.5 / 2, 0, 4.2), (.8, 166, .5)); mbx(m, (0, k * 41.5 / 2, 4.2), (166, .8, .5))
    for s in (-1, 1):
        cyl(m, (0, 90 * s, 0), (0, 104.5 * s, 0), 6, M, 14)                                                                 # trunnion pin runs out through the post and the bracket
        gear(hw(m), (0, 103.5 * s, 0), rot(0, 0, 90), 4, 18.3, 22.7, 24, 2.5, M, None, -140, -40)                          # tilt sector: fixed to the panel, driven by the base pinion
        cyl(hw(m), (0, 104.7 * s, 0), (0, 106.2 * s, 0), 5, M, 10)


@part("SM_Mac_GenDial", "machine", .5, note="ACTOR FRAME (origin = GenBase origin): dial housing with its face at x=101.5, centred (101.5,60,55). Needle is SM_Mac_Needle at that point. Ticks: red, amber, then green from three quarters.",
      sockets={"needle_root": [102, 60, 55]}, footprint="part")
def f(m):
    pb(m, (97, 60, 55), (10, 32, 32), CHAR)
    lathe(m, [(15, -4), (16, 0), (16, 2.2), (14, 3)], P, 24, (101, 60, 55), rot(0, 90), ("cell", CHAR)) if False else None
    cyl(m, (98, 60, 55), (101.4, 60, 55), 14.5, P, 24, ("cell", CREAM)); lathe(m, [(14.6, 0), (16.4, 0), (16.4, 2.4), (14.6, 2.4)], P, 24, (99.2, 60, 55), rot(0, -90), ("cell", NAVY)) if False else None
    for k in range(11):
        a = math.radians(125 - 25 * k); col = RED if k < 3 else NAVY if k < 8 else GREEN
        pb(m, (101.6, 60 + 11.4 * math.sin(a), 55 + 11.4 * math.cos(a)), (.8, 1.7 if k % 5 else 2.8, 3.4), col, rot(0, 0, -math.degrees(a)))
    for s in (-1, 1):
        pb(m, (98, 60 + 16 * s, 55), (11, 2.4, 34), NAVY); pb(m, (98, 60, 55 + 16 * s), (11, 34, 2.4), NAVY)
    pb(m, (96, 60, 47), (6, 20, 4), CHAR)
    pb(m, (101, 60, 43), (3, 26, 5), CREAM) if False else None


@part("SM_Mac_Needle", "machine", .1, coll="none", note="Pivot at the needle root; rest pose points up (+Z); turns about X. Sweep -125..+125 degrees: set roll about X, 0 = straight up (red end low).",
      pivots={"root": [0, 0, 0]}, footprint="part")
def f(m):
    pb(m, (.6, 0, 5.4), (1.2, 2.2, 10.5), RED, taper=.35); cyl(m, (-.4, 0, 0), (1.4, 0, 0), 2.2, P, 12, ("cell", CHAR))


@part("SM_Mac_Lamp", "machine", .2, coll="none", note="Glow bulb in a cage, origin = bulb centre, faces +X. Material M_Fac_Lamp (custom data 0 State, 1 Blink).", sockets={"centre": [0, 0, 0]}, footprint="part")
def f(m):
    lathe(m, [(.02, -6), (5, -5), (6.4, -1), (6.4, 2), (4.4, 5.4), (.02, 6.4)], LAMP, 14, (0, 0, 0), rot(0, 90))
    for a in (0, 90): R = rot(0, 0, a); mt(m, [R @ np.array([-5, 7.4, 0]), R @ np.array([4, 7.4, 0]), R @ np.array([8, 0, 0]), R @ np.array([4, -7.4, 0]), R @ np.array([-5, -7.4, 0])], .6, 5)
    cyl(m, (-6.4, 0, 0), (-4, 0, 0), 7, P, 14, ("cell", CHAR))


@part("SM_Mac_Pylon", "machine", .6, note="40 x 40 x 270: timber pole, brass insulators. Cable socket (0,0,260). Footprint 1x1, three levels tall and thin.",
      sockets={"cable": [0, 0, 260], "glow_centre": [0, 0, 236]}, footprint="1x1x3")
def f(m):
    cyl(m, (0, 0, 0), (0, 0, 238), 10.5, W, 12); pb(m, (0, 0, 2.5), (50, 50, 5), CHAR)
    for a in (0, 90, 180, 270):
        R = rot(a); pb(m, R @ np.array([14, 0, 11]), (22, 5, 5), CHAR, R @ rot(0, -38)); pb(m, R @ np.array([20, 0, 4]), (10, 8, 4), CHAR, R)
    pb(m, (0, 0, 20), (25, 25, 5), NAVY); pb(m, (0, 0, 140), (25, 25, 4), NAVY)
    pb(m, (0, 0, 225), (22, 22, 4), NAVY); pb(m, (0, 0, 218), (24, 24, 3), CHAR)
    pb(m, (0, 0, 238), (16, 60, 8), NAVY); pb(m, (0, 0, 238), (3, 60, 3), CHAR)
    for s in (-1, 1):
        lathe(m, [(4, 241), (6.5, 244), (5, 249), (6.5, 253), (3.4, 256)], P, 12, (0, 26 * s, 0), uv=("cell", NAVY)); mt(m, [(0, 26 * s, 241), (0, 26 * s, 243)], 4, 8)
        mt(m, [(0, 18 * s, 218), (0, 26 * s, 238)], 2.2, 5)
    lathe(m, [(4, 241), (7, 245), (5.4, 251), (7.4, 256), (4.4, 262), (1.6, 265)], P, 14, (0, 0, 0), uv=("cell", NAVY)); mt(m, [(0, 0, 238), (0, 0, 241)], 3.2, 8)
    for z in (200, 160): pt(m, arc((0, 0, z), (1, 0, 0), (0, 1, 0), 11.6, 0, 360, 12), 1.6, CHAR, 6, caps=False)


@part("SM_Mac_PylonGlow", "machine", .3, coll="none", note="ACTOR FRAME: faint glowing ring around the pole at z 236, M_Fac_Strip (custom data 0 Power) so it reads live.", footprint="part")
def f(m):
    lathe(m, [(11.8, 231), (13, 232.4), (13, 236), (11.8, 237.4)], STRIP, 14, (0, 0, 0))


@part("SM_Mac_Battery", "machine", .7, note="80 x 80 x 90 cabinet. Gauge window on +X (the SM_Mac_BatteryGauge bar sits in it). Terminals on top.",
      sockets={"cable": [0, 0, 98], "gauge_bottom": [40.6, 0, 22]}, footprint="1x1x1")
def f(m):
    pb(m, (0, 0, 4), (86, 86, 8), CHAR); pb(m, (0, 0, 49), (80, 80, 82), NAVY)
    for sx in (-1, 1):
        for sy in (-1, 1): pb(m, (37 * sx, 37 * sy, 47), (8, 8, 86), NAVY); bolt(m, (41.4 * sx, 37 * sy, 20), (sx, 0, 0), 1.6, 1); bolt(m, (41.4 * sx, 37 * sy, 70), (sx, 0, 0), 1.6, 1)
    for s in (-1, 1): pb(m, (0, 40.5 * s, 82), (70, 1.2, 14), CHAR); pb(m, (0, 40.5 * s, 25), (60, 1.2, 8), NAVY)
    pb(m, (0, 0, 91.5), (82, 82, 3), CHAR)
    for s in (-1, 1):
        cyl(m, (0, 20 * s, 93), (0, 20 * s, 100), 6, M, 12); pb(m, (0, 20 * s, 99), (12, 12, 2.6), NAVY if s > 0 else RED); mt(m, [(0, 20 * s, 99)], 1) if False else None
    pb(m, (40.2, 0, 49), (2.4, 24, 66), CHAR); pb(m, (40.3, 0, 49), (2, 18, 60), NAVY)
    for z in (21, 77): pb(m, (40.3, 0, z), (3, 30, 4), NAVY)
    pb(m, (40.4, 0, 86), (1.4, 22, 5), CREAM)
    pt(m, [(-30, 41, 46), (-36, 44, 46), (-36, 44, 60), (-30, 41, 60)], 2, RUBBER, 8)
    pb(m, (40.2, 0, 11), (1.6, 40, 9), CREAM); text(m, "VOLT & CO", np.array([41.1, 0, 11.]), 4.4, tf((0, -1, 0)), P, NAVY, .3)


@part("SM_Mac_BatteryGauge", "machine", .2, coll="none", note="Pivot at the BOTTOM of the bar, at socket gauge_bottom (40.6,0,22); scale Z 0..1 by charge (full height 54). M_Fac_Lamp: State 0 red empty .. 1 green full.", pivots={"bottom": [0, 0, 0]}, footprint="part")
def f(m):
    box(m, (0, 0, 27), (1.2, 14, 54), LAMP)


@part("SM_Mac_Unplugged", "machine", .3, note="30 x 4 x 30 card facing +X, amber plug icon in M_Fac_Lamp (State 0.5). The machine billboards it above itself.", footprint="part")
def f(m):
    pb(m, (0, 0, 0), (3, 30, 30), CHAR); pb(m, (1.8, 0, 0), (1, 26, 26), NAVY)
    pb(m, (2.6, 0, 4), (1.2, 12, 10), LAMP, R=None) if False else box(m, (2.8, 0, 3), (1.2, 12, 9), LAMP)
    for y in (-3.4, 3.4): box(m, (2.8, y, 10), (1.2, 2.4, 6), LAMP)
    box(m, (2.8, 0, -5.5), (1.2, 4, 8), LAMP)
    pb(m, (2.4, 0, -1), (.8, 24, 2), RED, rot(0, 0, 45)) if False else None


# ---------------------------------------------------------------- harvester (sizes per MACHINES, 15 Dec). Rest pose: arm straight out along +X.
@part("SM_Mac_HarvBase", "machine", .7, note="80 x 80 x 26 plinth. Turret pivot (0,0,26). Little lip on +X shows the facing. Footprint 1x1.",
      sockets={"turret": [0, 0, 26], "cable": [-34, 0, 14], "drop_cell_centre": [100, 0, 30]}, footprint="1x1x1")
def f(m):
    pb(m, (0, 0, 4), (80, 80, 8), CHAR); pb(m, (0, 0, 16), (68, 68, 16), NAVY)
    for sx in (-1, 1):
        for sy in (-1, 1): pb(m, (35 * sx, 35 * sy, 14), (10, 10, 24), NAVY); bolt(m, (35 * sx, 35 * sy, 26.4), (0, 0, 1), 2, 1)
    lathe(m, [(23, 22), (24, 24), (24, 25.4), (21, 26)], P, 20, uv=("cell", CHAR))
    pb(m, (42, 0, 7), (10, 34, 14), NAVY, taper=.8); pb(m, (46.6, 0, 8), (1, 24, 6), CHAR)
    mbx(m, (42, 0, 14.5), (8.6, 27, 1.2))                                                                                    # bare steel tread on the step lip: this is where boots land
    for k in range(4): mbx(hw(m), (39.6 + 1.6 * k, 0, 15.3), (.8, 24, .7))
    for sx in (-1, 1):
        for sy in (-1, 1): mbx(m, (35 * sx, 35 * sy, 26.4), (10.6, 10.6, 1))
    gear(hw(m), (0, 0, 25), np.eye(3), 22.5, 24.6, 27.2, 30, 2, M)                                                        # turntable ring gear under the turret
    pc = (30.7 * math.cos(math.radians(200)), 30.7 * math.sin(math.radians(200)))
    gear(hw(m), (pc[0], pc[1], 25), np.eye(3), 1.5, 3.7, 6.3, 6, 2, M, None, phase=18)                                      # yaw pinion driven by the motor can above it
    cyl(m, (pc[0], pc[1], 26), (pc[0], pc[1], 40), 5.4, P, 12, ("cell", NAVY)); cyl(hw(m), (pc[0], pc[1], 40), (pc[0], pc[1], 42), 3.4, M, 8)
    pb(m, (pc[0] - 8.5, pc[1], 29), (3, 12, 10), CHAR)
    for a in (0, 90, 180, 270): R = rot(a); bolt(hw(m), np.array([pc[0], pc[1], 26.4]) + R[:, 0] * 3.8, (0, 0, 1), 1.0, .8) if False else None                  # the lip: faces +X
    for s in (-1, 1): pb(m, (-34.4, 16 * s, 14), (1.4, 10, 8), NAVY)
    pb(m, (-35, 0, 14), (6, 16, 9), CHAR)
    pb(m, (0, 34.3, 15), (30, 1.6, 9), CREAM); text(m, "PICK-A-PEAR", np.array([0, 35.2, 15.]), 4.2, tf((1, 0, 0)), P, NAVY, .3)


@part("SM_Mac_HarvTurret", "machine", .6, note="46 x 46 x 18 drum, origin = its bottom centre = the turret pivot (world z 26). Turns about Z.",
      pivots={"yaw": [0, 0, 0]}, footprint="part")
def f(m):
    lathe(m, [(23, 0), (23.4, 1), (23.4, 14), (21, 18)], P, 24, uv=("cell", NAVY))
    for a in range(0, 360, 60): R = rot(a); bolt(m, R[:, 0] * 19 + [0, 0, 18], (0, 0, 1), 1.6, 1)


@part("SM_Mac_HarvHousing", "machine", .6, note="22 x 30 x 34 on the turret; same origin as the turret (so it turns with it). Shoulder pivot at (0,0,44) from that origin (world z 70), axis Y. Faces +X.",
      sockets={"shoulder": [0, 0, 44]}, footprint="part")
def f(m):
    pb(m, (-4, 0, 30), (14, 24, 24), NAVY); pb(m, (-10, 0, 42), (10, 18, 6), CHAR)
    for k in range(3): pb(m, (-11.4, 0, 22 + 5 * k), (1.2, 18, 2), NAVY)
    for s in (-1, 1):
        pb(m, (3, 13 * s, 34), (22, 4, 34), NAVY, taper=.96); cyl(m, (0, 11 * s, 44), (0, 16 * s, 44), 6, M, 14)
        cyl(m, (0, 15 * s, 44), (0, 16.2 * s, 44), 8.4, P, 14, ("cell", NAVY))                                           # bearing housing flange on the plate
        for a in (45, 135, 225, 315): bolt(hw(m), np.array([0, 16.2 * s, 44]) + np.array([6.8 * math.cos(math.radians(a)), 0, 6.8 * math.sin(math.radians(a))]), (0, s, 0), 1.0, .8)
        cyl(hw(m), (0, 18.8 * s, 44), (0, 20.4 * s, 44), 3.6, M, 8)                                                      # pin end cap (the arm's shoulder pin ends here)
        cyl(hw(m), (0, 14.8 * s, 30.9), (0, 20.4 * s, 30.9), 1.3, M, 6)
        gear(hw(m), (9.1, 17.6 * s, 31), rot(0, 0, 90), 1.3, 3.2, 5.9, 5, 2.4, M)                                         # shoulder pinion: turns the arm's sector


@part("SM_Mac_HarvUpper", "machine", .6, note="Origin = shoulder (axis Y), 80 long along +X, ~10 thick. Elbow at (80,0,0). Positive pitch lifts the tip.",
      pivots={"shoulder": [0, 0, 0]}, sockets={"elbow": [80, 0, 0]}, footprint="part")
def f(m):
    cyl(m, (0, -9, 0), (0, 9, 0), 7.4, P, 16, ("cell", NAVY))
    pb(m, (42, 0, 0), (66, 11, 13), NAVY, taper=.88); pb(m, (42, 0, 0), (58, 12.4, 3.4), NAVY)
    mt(m, [(14, 0, 8), (70, 0, 8)], 2.4, 8); pb(m, (40, 0, 7), (8, 8, 4), CHAR)
    for s in (-1, 1): pb(m, (74, 8 * s, 0), (14, 4, 14), NAVY)
    for s in (-1, 1): bolt(m, (30, 6.2 * s, 0), (0, s, 0), 1.6, .9)
    for s in (-1, 1):                                                                                                      # shoulder drive: stub through the housing plate, sector gear fixed to the arm
        cyl(hw(m), (0, 9 * s, 0), (0, 18 * s, 0), 3.4, M, 10)
        gear(hw(m), (0, 17.6 * s, 0), rot(0, 0, 90), 3.4, 9.8, 12.6, 12, 2.4, M, None, -112, 2)


@part("SM_Mac_HarvElbow", "machine", .4, note="15 dia joint, axis Y, origin = elbow. Covers the fork between upper arm and forearm.", pivots={"elbow": [0, 0, 0]}, footprint="part")
def f(m):
    cyl(m, (0, -10, 0), (0, 10, 0), 7.5, P, 16, ("cell", NAVY))
    for s in (-1, 1):                                                                                                      # bearing housing flange, bolts, steel cap and pin end on each side
        cyl(m, (0, 9.6 * s, 0), (0, 12 * s, 0), 8.6, P, 14, ("cell", NAVY))
        for a in (45, 135, 225, 315): bolt(hw(m), np.array([0, 12 * s, 0]) + np.array([6.6 * math.cos(math.radians(a)), 0, 6.6 * math.sin(math.radians(a))]), (0, s, 0), 1.0, .8)
        cyl(hw(m), (0, 12 * s, 0), (0, 13.6 * s, 0), 3.8, M, 8); cyl(hw(m), (0, 13.6 * s, 0), (0, 14.8 * s, 0), 1.7, M, 6)


@part("SM_Mac_HarvFore", "machine", .6, note="Origin = elbow, 72 long along +X, ~8 thick, wrist at (72,0,0). Positive pitch lifts the tip.",
      pivots={"elbow": [0, 0, 0]}, sockets={"wrist": [72, 0, 0]}, footprint="part")
def f(m):
    cyl(m, (0, -6, 0), (0, 6, 0), 5.2, P, 14, ("cell", NAVY))
    pb(m, (38, 0, 0), (58, 8, 9), NAVY, taper=.9); pb(m, (38, 0, 4.6), (50, 5, 1.6), NAVY)
    cyl(m, (68, 0, -4.6), (68, 0, 4.6), 4.6, P, 12, ("cell", NAVY)); cyl(hw(m), (68, 0, 4.6), (68, 0, 6.2), 2.6, M, 8)
    for a in (0, 90, 180, 270): bolt(hw(m), np.array([68, 0, 4.6]) + rot(a) @ np.array([3.6, 0, 0]), (0, 0, 1), .8, .7)
    pb(m, (52, 0, -5.6), (26, 4, 3), CHAR)


@part("SM_Mac_HarvHand", "machine", .4, note="Origin = wrist, 8 x 16 x 12, points +X (turn it to point down). Finger roots are 5 cm out from the wrist and 5 cm to each side.",
      sockets={"finger_root_left": [5, -5, 0], "finger_root_right": [5, 5, 0], "grip_point": [20, 0, 0]}, footprint="part")
def f(m):
    pb(m, (4, 0, 0), (8, 16, 12), NAVY); pb(m, (6, 0, 0), (4, 18, 8), CHAR)
    for s in (-1, 1): cyl(m, (5, 5 * s, 4), (5, 5 * s, 7), 2.2, M, 8)


@part("SM_Mac_HarvClaw", "machine", .3, note="ONE finger for +Y (the -Y one is this mirrored in Y). Origin = its root, axis Z. 15 long along +X, tip curls toward y=0. Yaw +25 opens it. Place at (5,+-5,0) from the wrist.",
      pivots={"root": [0, 0, 0]}, sockets={"tip": [15, -3, 0]}, footprint="part")
def f(m):
    cyl(m, (0, 0, -3.4), (0, 0, 3.4), 2.8, P, 10, ("cell", CHAR))
    pb(m, (6, .6, 0), (10, 3.6, 6), NAVY); pb(m, (12.4, -.6, 0), (6, 3.2, 5.6), NAVY, rot(15)); pb(m, (15, -2.4, 0), (3.4, 2.8, 5), NAVY, rot(40))
    pb(m, (6.6, -1.4, 0), (9, 1.2, 4.6), RUBBER); pb(m, (13, -2.2, 0), (4.6, 1.2, 4.2), RUBBER, rot(15))


# ---------------------------------------------------------------- sprinkler
@part("SM_Mac_SprBase", "machine", .6, note="56 x 56 x 8 foot plate. Footprint 1x1.", sockets={"cable": [0, 0, 4]}, footprint="1x1x1")
def f(m):
    pb(m, (0, 0, 2), (56, 56, 4), CHAR); lathe(m, [(20, 4), (22, 5.4), (22, 7), (12, 8)], P, 18, uv=("cell", TEAL))
    for a in (45, 135, 225, 315): bolt(m, rot(a)[:, 0] * 23 + [0, 0, 4], (0, 0, 1), 2, 1.2)


@part("SM_Mac_SprPost", "machine", .5, note="Pipe post, 9 dia, from the floor up to z 58, with a valve wheel on +X. Head pivot (0,0,58).", sockets={"head": [0, 0, 58]}, footprint="part")
def f(m):
    lathe(m, [(7, 8), (4.5, 12), (4.5, 54), (6, 56), (6, 58)], P, 14, uv=("cell", ORANGE))
    lathe(m, [(6.2, 24), (7, 25), (7, 28), (6.2, 29)], M, 14); lathe(m, [(6.2, 40), (7, 41), (7, 43), (6.2, 44)], M, 14)
    cyl(m, (4, 0, 32), (11, 0, 32), 1.6, M, 8); knob(m, (11, 0, 32), (1, 0, 0), 5.6, RED, 5, 3)


@part("SM_Mac_SprHead", "machine", .4, note="18 dia x 9 hub, origin (0,0,58) on top of the post, spins about Z. Nozzle arms are SM_Mac_SprNozzle (placed by code).",
      pivots={"spin": [0, 0, 0]}, footprint="part")
def f(m):
    lathe(m, [(7, 0), (9, 1.6), (9, 6), (6, 9), (2.4, 9.6)], P, 16, uv=("cell", ORANGE)); cyl(m, (0, 0, 8), (0, 0, 11), 1.8, M, 8)


@part("SM_Mac_SprNozzle", "machine", .3, note="One arm, 26 long along +X from the hub (origin at its root), nozzle tip angled 30 degrees up. Spray exits at (26,0,3).",
      sockets={"spray": [26, 0, 3]}, footprint="part")
def f(m):
    pt(m, [(2, 0, 4), (12, 0, 4), (20, 0, 4.6)], 2, ORANGE, 8); pb(m, (23.6, 0, 5.6), (8, 5.4, 5.4), YELLOW, rot(0, -30)); lathe(m, [(2.2, 0), (1.4, 2)], P, 8, (27, 0, 7.2), rot(0, 60), ("cell", CHAR))


# ---------------------------------------------------------------- planter (stretch)
@part("SM_Mac_PlanterBase", "machine", .7, note="64 x 64 x 30 body. Footprint 1x1.", sockets={"cable": [0, -30, 12], "chute_pivot": [0, 0, 78]}, footprint="1x1x1")
def f(m):
    pb(m, (0, 0, 3), (66, 66, 6), CHAR); pb(m, (0, 0, 17), (60, 60, 22), TEAL)
    for sx in (-1, 1):
        for sy in (-1, 1): pb(m, (29 * sx, 29 * sy, 17), (8, 8, 26), ORANGE)
    pb(m, (31, 0, 18), (2, 30, 12), CREAM); text(m, "SEED-O-MATIC", np.array([32.1, 0, 18.]), 3.2, tf((0, -1, 0)), P, NAVY, .3); pb(m, (0, 0, 29), (36, 36, 2), CHAR)


@part("SM_Mac_PlanterHopper", "machine", .6, note="ACTOR FRAME (origin = floor): seed hopper, 44 dia, funnel from z 30 to 70, swivel collar up to 80. Chute pivot (0,0,78).", sockets={"chute_pivot": [0, 0, 78]}, footprint="part")
def f(m):
    lathe(m, [(8, 30), (10, 34), (22, 70), (23.4, 70), (23.4, 72.4), (21.4, 72.4), (20, 70.8), (7, 36), (6, 32)], P, 20, uv=("cell", YELLOW))
    lathe(m, [(8, 40), (9.4, 41), (9.4, 78), (7, 80)], P, 16, uv=("cell", ORANGE)); cyl(m, (0, 0, 74), (0, 0, 82), 8.4, M, 14)
    for a in (0, 90, 180, 270): R = rot(a); pb(m, R[:, 0] * 22.8 + [0, 0, 64], (1.6, 3, 8), CHAR, R)


@part("SM_Mac_PlanterChute", "machine", .4, note="Origin at its root (0,0,78), 62 long along +X; swivels about Z and tips about Y. Mouth at (60,0,-6) pointing down.",
      pivots={"root": [0, 0, 0]}, sockets={"mouth": [60, 0, -6]}, footprint="part")
def f(m):
    cyl(m, (0, 0, 0), (50, 0, 0), 5.4, P, 12, ("cell", TEAL)); lathe(m, [(5.4, 50), (4, 56), (3.2, 60)], P, 12, (0, 0, 0), rot(0, 90), ("cell", ORANGE))
    pb(m, (58, 0, -2.6), (8, 9, 4), YELLOW) if False else None
    cyl(m, (60, 0, 0), (60, 0, -6.4), 3.2, M, 10); lathe(m, [(5, 0), (6, 3)], P, 12, (0, 0, 0), None, ("cell", YELLOW)) if False else None
    pb(m, (6, 0, 0), (12, 14, 12), ORANGE)

