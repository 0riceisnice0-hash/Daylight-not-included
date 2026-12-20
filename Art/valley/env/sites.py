"""TERRAIN (art): the two finished places' own kit, built for the job (siblings brief: "the farm yard and the mirror station").
Unreal cm, X forward, Z up, origin on the ground. Materials are the shared valley set (env_mats.py).
  SM_VS_Fence     one 4 m bay of an old post-and-rail yard fence: two split-log posts, three rails pegged on, a little sag.
                  Posts at x=0 and x=400 (the next bay starts on this one's last post). Ground at z=0, posts sunk 40 cm.
  SM_VS_Trough    a plank water trough on two trestles with iron straps, 180 x 60 cm, rim at 70 cm, a little water standing in it.
  SM_VS_Platform  the operator's platform on the ridge: 4 x 3 m deck of planks on 6 posts (deck at z=60), railing on three sides,
                  open at -X (the steps side). Front (+X) faces the valley.
  SM_VS_Scope     a spotting scope on a wooden survey tripod; eyepiece at 1.45 m. The tube points along +X, tilted 30 deg down
                  (the ridge -> yard sight line is 30.3 deg down, tools/valley_layout.py), so the actor only needs a yaw.
usage: D:/blender/blender.exe -b -P Art/valley/env/sites.py"""
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(HERE)), "scripts"))
import common  # noqa: E402

common.EXPORT = os.path.join(common.ART, "export", "valley_env")
common.FALLBACK.update({"M_V_Wood": (.16, .10, .06), "M_V_Metal": (.6, .62, .64), "M_V_RustPaint": (.32, .30, .27),
                        "M_V_Glass": (.02, .03, .045), "M_V_Water": (.05, .08, .07), "M_V_Rubber": (.03, .03, .03), "M_V_Concrete": (.45, .45, .43)})
from common import MB, box, cyl, tube, export, reset, rot  # noqa: E402

WOOD, IRON, PAINT, GLASS, WATER, RUBBER = "M_V_Wood", "M_V_Metal", "M_V_RustPaint", "M_V_Glass", "M_V_Water", "M_V_Rubber"
RNG = np.random.default_rng(7)


def jitter(a):
    return float(RNG.uniform(-a, a))


def fence():
    mb = MB()
    for x in (0.0, 400.0):
        lean = rot(yaw=jitter(20), pitch=jitter(1.5))
        top = np.array([0, 0, 125]) @ lean.T + (x, 0, 0)
        tube(mb, [(x, 0, -40), tuple(top)], [7.5, 6.5], WOOD, n=7)                      # split-log post, slightly tapered
        cyl(mb, tuple(top), tuple(top + (0, 0, 2)), 6.5, WOOD, n=7, r2=4)                 # weathered cut top
    for z in (35.0, 70.0, 105.0):
        sag = 2.5 + jitter(1.0)
        pts = [(x, 4.5 + jitter(0.4), z - sag * math.sin(math.pi * x / 400.0)) for x in np.linspace(-6, 406, 9)]
        tube(mb, pts, 4.2 + jitter(0.4), WOOD, n=6)                                      # round rail on the field side of the posts
        for x in (0.0, 400.0):
            cyl(mb, (x, -2, z), (x, 9, z), 1.2, WOOD, n=5)                               # wooden peg through rail and post
    ob = mb.build("SM_VS_Fence", bevel=0.5)
    export(ob, "prop", "first post, ground", "simple box", note="4 m bay, posts at x=0 and x=400")


def trough():
    mb = MB()
    L, W, H = 180.0, 60.0, 34.0
    z0 = 36.0
    box(mb, (0, 0, z0 + 2), (L, W, 4), WOOD)                                              # bottom
    for s in (-1, 1):
        box(mb, (0, s * (W / 2 - 2), z0 + H / 2), (L, 4, H), WOOD, R=rot(roll=s * 8))      # sides, splayed out a little
        box(mb, (s * (L / 2 - 2), 0, z0 + H / 2), (4, W - 4, H), WOOD)                     # ends
    for x in (-60.0, 60.0):
        for s in (-1, 1):                                                                  # iron strap round the trough
            box(mb, (x, s * (W / 2 + 0.4), z0 + H / 2), (5, 0.6, H + 2), IRON, R=rot(roll=s * 8))
        box(mb, (x, 0, z0 - 0.3), (5, W + 2, 0.6), IRON)
    box(mb, (0, 0, z0 + H - 9), (L - 9, W - 9, 0.5), WATER)                                # water a hand below the rim
    for x in (-55.0, 55.0):                                                                # trestles: two splayed legs + a cross bar
        for s in (-1, 1):
            tube(mb, [(x, s * 34, 0), (x, s * 18, z0)], 4.5, WOOD, n=6)
        box(mb, (x, 0, z0 - 4), (8, W + 6, 8), WOOD)
    ob = mb.build("SM_VS_Trough", bevel=0.6)
    export(ob, "prop", "centre, ground", "simple box")


def platform():
    mb = MB()
    DX, DY, DZ = 400.0, 300.0, 60.0
    for x in (-DX / 2 + 10, 0.0, DX / 2 - 10):                                             # posts on concrete pads
        for y in (-DY / 2 + 10, DY / 2 - 10):
            box(mb, (x, y, -10), (30, 30, 30), "M_V_Concrete")
            box(mb, (x, y, DZ / 2), (14, 14, DZ), WOOD)
    for y in (-DY / 2 + 10, DY / 2 - 10):                                                  # bearers
        box(mb, (0, y, DZ - 14), (DX, 10, 20), WOOD)
    for x in np.arange(-DX / 2 + 30, DX / 2, 60):                                          # joists
        box(mb, (x, 0, DZ - 12), (6, DY - 10, 16), WOOD)
    n = int(DX / 14.5)
    for i in range(n):                                                                     # deck planks with gaps, a few a bit uneven
        x = -DX / 2 + 7.25 + i * 14.5
        box(mb, (x, 0, DZ - 1.5 + jitter(0.3)), (13.5, DY, 3), WOOD, R=rot(yaw=jitter(0.4)))
    RH = 105.0
    rails = [((DX / 2 - 4, -DY / 2 + 4), (DX / 2 - 4, DY / 2 - 4)),                        # valley side
             ((-DX / 2 + 4, DY / 2 - 4), (DX / 2 - 4, DY / 2 - 4)),
             ((-DX / 2 + 4, -DY / 2 + 4), (DX / 2 - 4, -DY / 2 + 4))]
    for (ax, ay), (bx, by) in rails:
        length = math.hypot(bx - ax, by - ay)
        for t in np.linspace(0, 1, max(2, int(length / 130) + 1)):
            px, py = ax + (bx - ax) * t, ay + (by - ay) * t
            box(mb, (px, py, DZ + RH / 2), (9, 9, RH), WOOD)
        for z, h in ((DZ + RH, 6), (DZ + RH * 0.5, 4)):
            c = ((ax + bx) / 2, (ay + by) / 2, z)
            yaw = math.degrees(math.atan2(by - ay, bx - ax))
            box(mb, c, (length + 9, 10 if h == 6 else 5, h), WOOD, R=rot(yaw=yaw))
    for s in (-1, 1):
        tube(mb, [(-DX / 2 - 46, s * 52, 0), (-DX / 2, s * 52, DZ)], 4, WOOD, n=6)          # stringers
    box(mb, (-DX / 2 - 30, 0, 20), (30, 110, 5), WOOD)                                    # two treads up at -X
    box(mb, (-DX / 2 - 12, 0, 40), (26, 110, 5), WOOD)
    ob = mb.build("SM_VS_Platform", bevel=0.5)
    export(ob, "prop", "deck centre, ground", "complex", note="deck top at z=60, open at -X")


def scope():
    mb = MB()
    head = np.array([0.0, 0.0, 108.0])
    for a in (90.0, 210.0, 330.0):                                                         # survey tripod: wooden legs, brass-ish feet
        r = math.radians(a)
        foot = np.array([48 * math.cos(r), 48 * math.sin(r), 0.0])
        tube(mb, [tuple(foot + (0, 0, -6)), tuple(foot * 0.25 + (0, 0, 40)), tuple(head + (0, 0, -6))], [2.2, 2.6, 2.8], WOOD, n=6)
        cyl(mb, tuple(foot + (0, 0, -6)), tuple(foot + (0, 0, 6)), 1.4, IRON, n=6)
    cyl(mb, tuple(head + (0, 0, -8)), tuple(head), 8, IRON, n=12)                         # tripod head
    cyl(mb, tuple(head), tuple(head + (0, 0, 7)), 3, IRON, n=8)                           # pan bolt
    pitch = rot(pitch=30.0)                                                               # +pitch about Y tips +X down
    c = head + (0, 0, 13)

    def p(x, z=0.0):
        return tuple(np.array([x, 0.0, z]) @ pitch.T + c)

    tube(mb, [p(-24), p(-10), p(28), p(40)], [3.0, 3.6, 4.0, 4.6], PAINT, n=14)          # body, olive-grey paint, wider at the objective
    cyl(mb, p(40), p(46), 4.9, RUBBER, n=14)                                               # dew shield
    cyl(mb, p(45.5), p(45.8), 4.0, GLASS, n=14, caps=True)                                 # objective glass
    tube(mb, [p(-24), p(-32, 4), p(-38, 8)], [1.8, 1.6, 2.0], RUBBER, n=10)               # angled eyepiece
    box(mb, p(4, -5), (10, 4, 6), IRON, R=pitch)                                           # clamp onto the head
    ob = mb.build("SM_VS_Scope", bevel=0.2)
    export(ob, "prop", "tripod centre, ground", "simple box", note="eyepiece ~1.45 m; aims +X, 30 deg down")


reset()
for fn in (fence, trough, platform, scope):
    reset()
    fn()
