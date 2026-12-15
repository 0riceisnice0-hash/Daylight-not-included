"""Wave 9 (BUILDER brief): belt counter sign and belt tunnel in/out. Frame: origin bottom centre of the belt cell, belt flows +X."""
from f3lib import *
import f3_decor as D
pb, wb = D.pb, D.wb


@part("SM_Belt_Counter", "belt", .6, note="Belt counter: sign board on a post beside a straight belt. Whole cell (belt included, like SM_Belt_Straight); board at y +46, z 90..118, 38 wide on Y, faces +X and -X (readable from both ways along the belt). Display socket at (0,46,104).",
      sockets={"in": [-50, 0, 30], "out": [50, 0, 30], "display": [0, 46, 104]}, footprint="1x1x1")
def f(m):
    PARTS["SM_Belt_Straight"]["fn"](m)
    wb(m, (0, 46, 45), (8, 8, 90)); pb(m, (0, 46, 3), (22, 22, 6), CHAR)
    wb(m, (0, 46, 104), (7, 40, 28)); pb(m, (0, 46, 120), (9, 44, 3), TEAL)
    for s in (-1, 1):
        pb(m, (4.2 * s, 46, 104), (1.2, 32, 20), CREAM)
        for k in range(3): pb(m, (4.9 * s, 46 - 9 + 9 * k, 104), (.8, 6, 12), NAVY)
    for s in (-1, 1): bolt(m, (0, 46 + 18 * s, 114), (1, 0, 0), 1.5, 1); bolt(m, (0, 46 + 18 * s, 94), (1, 0, 0), 1.5, 1)


def hood(m, x0, x1, mouth_x):
    """Stone hood over x0..x1, 64 high, with a dark mouth on the face at mouth_x (belt enters/leaves there)."""
    PARTS["SM_Belt_Straight"]["fn"](m)
    L = x1 - x0; cx = (x0 + x1) / 2; sgn = -1 if mouth_x == x0 else 1
    for s in (-1, 1):
        pb(m, (cx, 41 * s, 34), (L, 12, 64), GREY, None, .97); pb(m, (cx, 41 * s, 66), (L + 2, 16, 5), CREAM)
    pb(m, (cx, 0, 59), (L, 70, 10), GREY)                                              # roof slab
    pb(m, (cx, 0, 66), (L + 2, 80, 5), CREAM)
    pb(m, (x1 if sgn < 0 else x0, 0, 40), (6, 70, 64), CHAR)                           # dark back wall inside the hood
    pb(m, (cx, 0, 45), (L - 2, 68, 2), CHAR)                                           # dark roof underside
    for s in (-1, 1): pb(m, (mouth_x, 33 * s, 46), (4, 6, 36), CHAR)                   # mouth jambs
    pb(m, (mouth_x, 0, 56), (5, 72, 12), GREY); pb(m, (mouth_x + 2.6 * (1 if mouth_x == x0 else -1) * -1, 0, 63), (2, 40, 6), CHAR) if False else None
    pb(m, (mouth_x - (3 if mouth_x == x0 else -3), 0, 40), (1, 58, 28), (CHAR)) if False else None
    for k in range(3): pb(m, (cx + (k - 1) * L * .3, 41 * 1, 50), (L * .22, 13, 6), CHAR)


@part("SM_Belt_TunnelIn", "belt", .6, note="Belt tunnel entry: the belt (z30) runs from -X into a dark stone hood over the +X half of the cell, 64 high, mouth at x 0. Includes the belt like SM_Belt_Straight.", sockets={"in": [-50, 0, 30], "mouth": [0, 0, 30]}, footprint="1x1x1")
def f(m): hood(m, 0, 50, 0)


@part("SM_Belt_TunnelOut", "belt", .6, note="Belt tunnel exit: a dark stone hood over the -X half of the cell, 64 high, mouth at x 0 where the belt (z30) leaves towards +X.", sockets={"out": [50, 0, 30], "mouth": [0, 0, 30]}, footprint="1x1x1")
def f(m): hood(m, -50, 0, 0)
