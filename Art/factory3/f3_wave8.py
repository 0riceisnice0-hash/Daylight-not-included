"""Wave 8 (MACHINES brief): grow lamp, composter, fertiliser sack. Origin bottom centre, +X front."""
from f3lib import *
from f3_wave7 import ball
import f3_decor as D
pb, wb = D.pb, D.wb


@part("SM_Mac_GrowLamp", "machine", .6, note="Grow lamp 1x1, 170 tall: slim post on a base plate, arm to a hood holding a flat 70 x 70 lamp head facing down at z ~150 (underside z 142). Emitter is SM_Mac_GrowLampGlow. Sockets: cable, lamp_face (head underside centre).",
      sockets={"cable": [-30, 0, 10], "lamp_face": [0, 0, 141]}, footprint="1x1x2")
def f(m):
    pb(m, (0, 0, 3), (60, 60, 6), CHAR); pb(m, (0, 0, 8), (48, 48, 6), TEAL)
    for sx in (-1, 1):
        for sy in (-1, 1): pb(m, (24 * sx, 24 * sy, 7), (8, 8, 12), ORANGE); bolt(m, (24 * sx, 24 * sy, 13.4), (0, 0, 1), 2, 1)
    cyl(m, (0, 0, 10), (0, 0, 140), 5.5, P, 12, ("cell", NAVY))
    for z in (30, 60): lathe(m, [(5.5, z), (7.4, z + 1), (7.4, z + 4), (5.5, z + 5)], P, 12, uv=("cell", YELLOW))
    pb(m, (-30, 0, 20), (14, 14, 22), CHAR); pb(m, (-24, 0, 10), (18, 10, 6), CHAR)                          # cable box
    pb(m, (0, 0, 143), (16, 16, 6), ORANGE)
    pb(m, (0, 0, 150), (72, 72, 8), NAVY, None, .97)                                                          # hood
    for s in (-1, 1): pb(m, (0, 35 * s, 147), (72, 3, 10), YELLOW); pb(m, (35 * s, 0, 147), (3, 72, 10), YELLOW)
    pb(m, (0, 0, 156), (50, 50, 6), TEAL, None, .8)
    for k in range(5): pb(m, (-20 + 10 * k, 0, 160), (4, 40, 3), GREY)                                         # heat fins
    pb(m, (36.5, 0, 150), (2, 18, 5), CREAM) if False else None


@part("SM_Mac_GrowLampGlow", "machine", .2, coll="none", note="Emitter panel under the grow lamp head: 64 x 64 x 2 at z 141..143. Material M_Fac_Strip, custom data 0 = Power (0..1). Same origin as SM_Mac_GrowLamp.", footprint="1x1x2")
def f(m):
    box(m, (0, 0, 142), (64, 64, 2), STRIP)


@part("SM_Mac_Composter", "machine", .6, note="Composter 1x1, 90 tall: slatted wood bin with green corner posts, a hopper lip at the back (-X, top ~60) where items drop in, and a hatch/chute on the front (+X) at z 30 where sacks come out. Unpowered. SM_Mac_CompostFill is the heap inside.",
      sockets={"in": [-45, 0, 60], "out": [45, 0, 30]}, footprint="1x1x1")
def f(m):
    for k in range(5):
        z = 10 + 14 * k
        wb(m, (0, -41, z), (84, 4, 12)); wb(m, (0, 41, z), (84, 4, 12)); wb(m, (-41, 0, z), (4, 84, 12))
        if k >= 2 or True: wb(m, (41, -26, z), (4, 32, 12)); wb(m, (41, 26, z), (4, 32, 12))
    for sx in (-1, 1):
        for sy in (-1, 1): pb(m, (42 * sx, 42 * sy, 38), (9, 9, 76), GREEN); pb(m, (42 * sx, 42 * sy, 2), (13, 13, 4), CHAR)
    wb(m, (0, 0, 4), (80, 80, 4))
    pb(m, (-44, 0, 62), (28, 70, 4), GREEN, rot(0, 0, 0)); pb(m, (-56, 0, 70), (4, 70, 20), GREEN)                # hopper lip, slanted catch
    for s in (-1, 1): pb(m, (-44, 36 * s, 68), (28, 3, 14), GREEN)
    pb(m, (41, 0, 40), (6, 40, 6), ORANGE); pb(m, (41, 0, 20), (6, 40, 6), ORANGE)                         # hatch frame
    pb(m, (41, -22, 30), (6, 4, 16), ORANGE); pb(m, (41, 22, 30), (6, 4, 16), ORANGE)
    pb(m, (47, 0, 30), (6, 30, 6), CHAR); knob(m, (47, 0, 38), (1, 0, 0), 3.4, YELLOW, 5, 2)                 # chute lip and handle
    pb(m, (42.6, 0, 70), (1.4, 26, 12), CREAM); 
    lathe(m, [(.02, 0), (9, 0), (9, 2), (.02, 2)], P, 12, (-44, 20, 72), None, ("cell", RED)) if False else None
    text(m, "COMPOST", np.array([42.6, 0, 70.]), 3.6, tf((0, 1, 0)), P, NAVY, .3) if False else None


@part("SM_Mac_CompostFill", "machine", .5, coll="none", note="Heap of dark compost, 80 x 80, TOP at local z 0 (scale Z with fill; it hangs downward, so place it with its origin at the fill level). Same origin XY as the composter.", footprint="1x1x1")
def f(m):
    lathe(m, [(.02, 0), (34, -2), (38, -10), (38, -60), (.02, -60)], P, 10, uv=("cell", CHAR))
    for k in range(6): a = math.radians(k * 60); ball(m, (16 * math.cos(a), 16 * math.sin(a), 0), 4, GREEN if k % 2 else CHAR, 6, .6) if False else pb(m, (16 * math.cos(a), 16 * math.sin(a), 1.2), (6, 3, 2), GREEN if k % 2 else LIME, rot(k * 60))


@part("SM_Item_Fertiliser", "item", .4, note="Fertiliser sack, 22 x 16 x 26, origin at its underside centre; tied neck, teal label.", footprint="part")
def f(m):
    lathe(m, [(.02, 0), (9, 0), (10.5, 3), (11, 12), (9, 20), (4, 24), (.02, 24.5)], P, 10, (0, 0, 0), None, ("cell", CARD))
    pb(m, (0, 0, 22), (9, 9, 3), RED); knob(m, (0, 0, 25), (0, 0, 1), 4, CARD, 4, 2)
    pb(m, (8.4, 0, 12), (1.4, 12, 9), TEAL); pb(m, (9.2, 0, 12), (.8, 7, 3), CREAM)
