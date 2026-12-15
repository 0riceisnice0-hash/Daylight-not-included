"""Wave 5: seasonal and celebration decor. Origin bottom centre (hanging items: origin at the hook), face +X."""
from f3lib import *
import f3_decor as D
pb, wb = D.pb, D.wb
FLAGS = (RED, YELLOW, TEAL, ORANGE, PINK, SKY)


@part("SM_Decor_Bunting", "decor", .4, note="Festival bunting, 200 long on Y between two end rings (origin at the left end ring), sagging 14 in the middle with 9 triangle flags. Hang it between posts or walls. Suggested id Bunting.",
      sockets={"end_a": [0, 0, 0], "end_b": [0, 200, 0]}, footprint="2x1x1")
def f(m):
    pts = [(0, y, -14 * math.sin(math.pi * y / 200)) for y in np.linspace(0, 200, 17)]
    pt(m, pts, 1.2, CHAR, 5)
    for k in range(9):
        y = 12 + 22 * k; z = -14 * math.sin(math.pi * y / 200)
        V = np.array([[0, y - 8, z], [0, y + 8, z], [0, y, z - 20]]); m.add(V, [[0, 1, 2], [2, 1, 0]], P, [cell(FLAGS[k % 6], 5)] * 2) if False else pb(m, (0, y, z - 9), (1.6, 14, 17), FLAGS[k % 6], rot(0, 0, 0), .35)


@part("SM_Decor_FestivalTable", "decor", .6, note="Harvest-festival table 200 x 80 x 78 (long axis Y), checked cloth, pumpkins, a bread loaf and a jug on top. Footprint 2x1. Suggested id FestivalTable.", footprint="2x1x1")
def f(m):
    for sx in (-1, 1):
        for sy in (-1, 1): wb(m, (32 * sx, 86 * sy, 36), (7, 7, 72))
    wb(m, (0, 0, 74), (80, 196, 6)); wb(m, (0, 0, 60), (66, 180, 4))
    pb(m, (0, 0, 77.6), (84, 150, 1.4), CREAM)
    for k in range(9): pb(m, (0, -70 + 17.5 * k, 78.4), (84, 8.5, .8), RED if k % 2 else CREAM)
    for k, (y, r) in enumerate(((-62, 11), (-44, 8), (30, 10))):
        lathe(m, [(.02, 0), (r, 1), (r * 1.1, r * .6), (r * .8, r * 1.1), (.02, r * 1.15)], P, 12, (0, y, 78.6), None, ("cell", ORANGE)); pb(m, (0, y, 78.6 + r * 1.2), (2.4, 2.4, 5), GREEN)
    lathe(m, [(.02, 0), (7, 0), (8, 8), (6, 14), (4, 18), (.02, 18)], P, 12, (10, 0, 78.6), None, ("cell", TEAL))
    pb(m, (-12, 52, 82), (14, 30, 7), ORANGE, rot(0, 0, 8), .8)
    for y in (-30, 70): lathe(m, [(.02, 0), (6, 0), (6.4, 3), (.02, 3)], P, 10, (-20, y, 78.6), None, ("cell", CHAR))


@part("SM_Decor_Scarecrow", "decor", .6, note="Scarecrow made of cave junk: pickaxe crossbar for arms, a bucket for a head with a tiny lit-lantern nose, a rusty-pan hat, ragged sack body. 60 wide x 40 deep x 160 high. Suggested id Scarecrow.", footprint="1x1x2")
def f(m):
    wb(m, (0, 0, 70), (7, 7, 140)); pb(m, (0, 0, 2), (30, 30, 4), CHAR)
    pb(m, (0, 0, 108), (4, 100, 5), GREY, None, 1)
    for s in (-1, 1): pb(m, (0, 52 * s, 108), (6, 10, 14), GREY, rot(0, 0, 25 * s))
    lathe(m, [(.02, 80), (18, 82), (21, 112), (14, 118), (.02, 118)], P, 12, (0, 0, 0), None, ("cell", CARD))          # sack body
    pb(m, (0, 0, 98), (6, 36, 4), RED)
    lathe(m, [(.02, 118), (14, 118), (16, 143), (.02, 143)], P, 14, (0, 0, 0), None, ("cell", GREY))                   # bucket head
    for s in (-1, 1): pb(m, (14, 7 * s, 134), (2, 4, 4), CHAR)
    pb(m, (16, 0, 126), (3, 8, 3), CHAR)
    lathe(m, [(.02, 143), (22, 143), (22, 145), (.02, 150)], P, 14, (0, 0, 0), None, ("cell", CHAR))                   # pan hat
    mt(m, [(0, 42, 106), (0, 46, 92), (0, 44, 80)], 1.2, 5); knob(m, (0, 44, 76), (0, 0, -1), 4, ORANGE, 5, 3)         # dangling lantern


@part("SM_Decor_WindChimes", "decor", .4, note="Wind chimes for the beam mouth: origin at the hook (0,0,0), five brass tubes of varied length under a wooden disc with a wind vane, hangs 70 down. Suggested id WindChimes. Pivot 'sway' at the hook.", pivots={"sway": [0, 0, 0]}, footprint="part")
def f(m):
    pb(m, (0, 0, -2), (2, 2, 6), CHAR)
    lathe(m, [(.02, -8), (14, -8), (14, -12), (.02, -12)], P, 14, uv=("cell", ORANGE))
    for k in range(5):
        a = k * 72; R = rot(a); p = R[:, 0] * 9; L = (46, 54, 40, 58, 50)[k]
        mt(m, [p + [0, 0, -12], p + [0, 0, -22]], .35, 4); cyl(m, p + [0, 0, -22], p + [0, 0, -22 - L], 2.2, P, 8, ("cell", YELLOW))
    mt(m, [(0, 0, -12), (0, 0, -40)], .4, 4); lathe(m, [(.02, -40), (4, -42), (.02, -46)], P, 8, uv=("cell", RED))
    pb(m, (0, 0, -52), (1.2, 18, 12), TEAL, None, .8)


@part("SM_Decor_VillageMailbox", "decor", .6, note="Village letter mailbox on a post, 40 x 30 x 120, opening and flag face +X; red flag (pivot 'flag' at (6,-16,98), raise by yaw about X) . Suggested id VillageMailbox.", pivots={"flag": [6, -16, 98]}, sockets={"slot": [16, 0, 100]}, footprint="1x1x2")
def f(m):
    wb(m, (0, 0, 50), (8, 8, 100)); pb(m, (0, 0, 2), (24, 24, 4), CHAR)
    pb(m, (0, 0, 106), (36, 24, 22), NAVY, taper=.95)
    lathe(m, [(.02, 0), (12, 0), (12, 17), (.02, 17)], P, 14, (0, 0, 95), rot(0, 90) if False else None, ("cell", NAVY)) if False else None
    pb(m, (18.2, 0, 108), (1.4, 18, 3), CHAR); pb(m, (18.4, 0, 104), (1.4, 12, 10), CREAM) if False else None
    pb(m, (0, 0, 118.4), (36, 26, 2), TEAL); pb(m, (-18.4, 0, 106), (1.6, 14, 14), CREAM)
    pb(m, (6, -14, 109), (3, 3, 20), CHAR); pb(m, (6, -14, 120), (3, 3, 9), RED, rot(0, 0, 0)); pb(m, (6, -17, 120), (3, 10, 8), RED)
    pb(m, (18.4, 0, 110), (1.2, 20, 12), CHAR); pb(m, (19, 0, 110), (1, 16, 8), CARD)
