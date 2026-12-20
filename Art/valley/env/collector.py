"""ENVART: the ridge collector (OPTICS' ADNIRidgeCollector) as equipment bolted to the mountain: a heliostat on a concrete footing.
Unreal cm, X forward, Z up. Pieces and their origins (they match the actor's components; nothing is scaled in game):
  SM_VR_CollPost   actor origin (ground). Footing sunk 60 cm into the rock, grout, base plate on 4 anchor bolts, gussets, steel post,
                   azimuth slewing drive with its motor, cable conduit and a junction box. Top of the drive at z=345.
  SM_VR_CollYoke   YawPivot (z=380 on the actor). Turntable, pedestal and the elevation gearbox; turns with yaw, not pitch.
  SM_VR_CollFrame  PitchPivot (= glass centre). Torque tube along Y behind the glass, hub, four ribs, purlins, diagonal struts.
  SM_VR_CollGlass  PitchPivot. 4 x 3 m of mirror in 12 facets (98 cm) with aluminium edge strips, canted very slightly inwards (the
                   collector is "slightly concave", OPTICS). Reflecting face at x=0, facing +X.
Materials: M_V_Concrete, M_V_RustPaint (old grey paint, rust coming through: the brief's "rusty ridge collector"), M_V_Metal
(galvanised: bolts, conduit, edge strips), M_V_Mirror.
usage: blender -b -P Art/valley/env/collector.py"""
import math, os, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(HERE)), "scripts"))
import common
common.EXPORT = os.path.join(common.ART, "export", "valley_env")
common.FALLBACK.update({"M_V_Concrete": (.45, .45, .43), "M_V_RustPaint": (.32, .30, .27), "M_V_Metal": (.6, .62, .64), "M_V_Mirror": (.9, .92, .95)})
from common import MB, box, cyl, tube, export, reset, rot

CON, RUST, GALV, GLASS = "M_V_Concrete", "M_V_RustPaint", "M_V_Metal", "M_V_Mirror"


def post():
    mb = MB()
    box(mb, (0, 0, -15), (170, 170, 90), CON)                       # footing, top at z=30, 60 cm into the rock
    box(mb, (0, 0, 32), (96, 96, 4), CON)                           # grout pad
    box(mb, (0, 0, 36), (80, 80, 4), RUST)                          # base plate
    for sx in (-1, 1):
        for sy in (-1, 1):
            cyl(mb, (sx * 31, sy * 31, 30), (sx * 31, sy * 31, 52), 2.2, GALV, n=8)
            box(mb, (sx * 31, sy * 31, 41), (7, 7, 4), GALV)          # nut
            box(mb, (sx * 31, sy * 31, 38.6), (10, 10, 0.8), GALV)    # washer
    for a in range(4):                                              # gussets: plate welded between base plate and post
        R = rot(yaw=a * 90)
        c = np.array([30, 0, 54]) @ R.T
        box(mb, c, (20, 2, 32), RUST, R=R, taper=0.25)
    cyl(mb, (0, 0, 38), (0, 0, 306), 21, RUST, n=24)                # the post
    cyl(mb, (0, 0, 306), (0, 0, 310), 30, RUST, n=24)               # top flange
    for a in range(12):                                             # flange bolts
        t = a * math.pi / 6
        cyl(mb, (27 * math.cos(t), 27 * math.sin(t), 305), (27 * math.cos(t), 27 * math.sin(t), 313), 1.4, GALV, n=6)
    cyl(mb, (0, 0, 310), (0, 0, 345), 35, RUST, n=28)               # slewing drive housing (fixed ring)
    cyl(mb, (0, 0, 330), (0, 0, 334), 37, RUST, n=28)               # its lip
    box(mb, (24, 30, 327), (22, 20, 26), RUST)                      # worm gearbox
    cyl(mb, (24, 40, 327), (24, 72, 327), 9, RUST, n=14)            # motor
    cyl(mb, (24, 72, 327), (24, 76, 327), 6, GALV, n=12)
    tube(mb, [(0, 24, 315), (0, 25, 300), (0, 25, 140)], 2.2, GALV, n=8)   # conduit down the post
    tube(mb, [(0, 25, 112), (0, 25, 60), (0, 40, 40), (0, 70, 30)], 2.2, GALV, n=8)
    box(mb, (0, 29, 126), (18, 12, 26), GALV)                       # junction box
    box(mb, (0, 35.4, 126), (16, 0.8, 24), GALV)                    # its lid
    return mb.build("SM_VR_CollPost", bevel=0.6, angle=40)


def yoke():
    mb = MB()
    cyl(mb, (0, 0, -35), (0, 0, -27), 36, RUST, n=28)               # turntable
    box(mb, (-10, 0, -16), (46, 50, 22), RUST, taper=0.85)          # pedestal
    cyl(mb, (-30, -30, 0), (-30, 30, 0), 17, RUST, n=20)            # elevation gearbox along Y
    for sy in (-1, 1):
        box(mb, (-30, sy * 34, -8), (30, 8, 26), RUST)              # bearing blocks
        cyl(mb, (-30, sy * 30, 0), (-30, sy * 39, 0), 11, GALV, n=16)
    box(mb, (-52, 18, -6), (18, 22, 20), RUST)                      # elevation motor
    cyl(mb, (-52, 29, -6), (-52, 52, -6), 8, RUST, n=12)
    return mb.build("SM_VR_CollYoke", bevel=0.5, angle=40)


def frame():
    mb = MB()
    cyl(mb, (-30, -212, 0), (-30, 212, 0), 9, RUST, n=16)           # torque tube
    box(mb, (-24, 0, 0), (20, 70, 46), RUST)                        # hub plate
    for y in (-150, -50, 50, 150):
        box(mb, (-13, y, 0), (8, 5, 296), RUST)                     # ribs (C-section read as a box)
        box(mb, (-18, y, 0), (2, 9, 296), RUST)                     # rib flange
        box(mb, (-24, y, 0), (12, 14, 30), RUST)                    # clamp to the tube
        for sz in (-1, 1):
            tube(mb, [(-30, y, sz * 8), (-16, y, sz * 135)], 2.4, RUST, n=8)   # strut
    for z in (-110, -37, 37, 110):
        box(mb, (-5.5, 0, z), (5, 404, 5), RUST)                     # purlins behind the facets
    return mb.build("SM_VR_CollFrame", bevel=0.5, angle=40)


def glass():
    mb = MB()
    gap, W, H = 3.0, 400.0, 300.0
    fw, fh = (W - 3 * gap) / 4, (H - 2 * gap) / 3
    for i in range(4):
        for j in range(3):
            y = -W / 2 + fw / 2 + i * (fw + gap)
            z = -H / 2 + fh / 2 + j * (fh + gap)
            # canted ~0.25 deg towards the middle: a shallow dish
            R = rot(yaw=-y / 200 * 0.25, pitch=z / 150 * 0.25)
            box(mb, np.array([-0.45, y, z]), (0.9, fw, fh), GLASS, R=R)
            for (dy, dz, sy, sz) in ((0, fh / 2, fw + 1.6, 1.6), (0, -fh / 2, fw + 1.6, 1.6), (fw / 2, 0, 1.6, fh), (-fw / 2, 0, 1.6, fh)):
                box(mb, np.array([-0.9, y + dy, z + dz]), (2.0, sy, sz), GALV, R=R)
            box(mb, np.array([-2.0, y, z]), (1.0, fw - 6, fh - 6), RUST, R=R)   # backing sheet
    return mb.build("SM_VR_CollGlass", bevel=0, angle=40, weighted=False)


reset()
for build, note in ((post, "origin: actor root on the ground; footing to z=-60; drive top z=345"),
                    (yoke, "origin: YawPivot (actor z=380)"),
                    (frame, "origin: PitchPivot (glass centre); tube 30 cm behind the glass"),
                    (glass, "origin: PitchPivot; reflecting face at x=0 facing +X; 4 x 3 m")):
    export(build(), "prop", "see note", "complex", note)
