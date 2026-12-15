"""Optics: shared base, per-kind yoke, frames and glass as separate parts. All 1x1, under 100 cm tall so they sit inside one level.
Stack in the actor: Base at (0,0,0) -> Yoke at (0,0,40) yaws about Z -> Frame/Ring/Cradle + Glass at (0,0,64) pitch about Y. Optical axis = +X of the pitched part."""
from f3lib import *
YAW_Z, TRUN_Z = 40., 24.


@part("SM_Opt_Base", "optic", .7, note="Shared stand, 1x1, 40 tall. Yaw pivot socket (0,0,40). Three rubber feet.",
      sockets={"yaw": [0, 0, 40]}, footprint="1x1x1")
def f(m):
    lathe(m, [(40, 0), (43, 2), (43, 7), (38, 9), (22, 11), (14, 16)], P, 28, uv=("cell", TEAL))
    for a in (30, 150, 270):
        R = rot(a); d = R[:, 0]
        pb(m, d * 36 + [0, 0, 8], (20, 10, 5), CHAR, R); pt(m, [d * 44 + [0, 0, 0], d * 44 + [0, 0, 2.6]], 7, RUBBER, 12); bolt(m, d * 36 + [0, 0, 10.5], (0, 0, 1), 2, 1.2)
        pb(m, d * 18 + [0, 0, 18], (22, 4, 14), TEAL, R @ rot(0, -35)) if False else None
    lathe(m, [(10, 11), (10, 34), (11.5, 36), (11.5, 38), (8, 40)], P, 20, uv=("cell", TEAL))
    lathe(m, [(13, 22), (14, 23), (14, 27), (13, 28)], M, 20)
    cyl(m, (10, 0, 30), (16, 0, 30), 2.2, M, 8); knob(m, (16, 0, 30), (1, 0, 0), 6, YELLOW, 5, 3)


def yoke(m, col, accent):
    lathe(m, [(17, 0), (18, 1), (18, 5), (14, 6)], P, 24, uv=("cell", col))
    pb(m, (0, 0, 3), (14, 92, 6), col)
    for s in (-1, 1):
        pb(m, (0, 45.5 * s, 22), (13, 5, 44), col, taper=.94); pb(m, (0, 45.5 * s, 3.5), (15, 7, 7), CHAR)
        cyl(m, (0, 43 * s, TRUN_Z), (0, 48.6 * s, TRUN_Z), 5.2, M, 14); knob(m, (0, 48.6 * s, TRUN_Z), (0, s, 0), 5.6, accent, 5, 1.6)
        for z in (8, 38): bolt(m, (0, 48 * s, z), (0, s, 0), 1.5, .8)
        V = np.array([[-1.6, 44, 4], [-1.6, 44, 14], [-1.6, 34, 4], [1.6, 44, 4], [1.6, 44, 14], [1.6, 34, 4]]) * [1, s, 1]
        m.add(V, [[0, 1, 2], [5, 4, 3], [0, 3, 4, 1], [1, 4, 5, 2], [2, 5, 3, 0]], P, [cell(col, 3)] * 2 + [cell(col, 4)] * 3)


for nm, col, acc in (("Mirror", ORANGE, YELLOW), ("Splitter", TEAL, CREAM), ("Lens", NAVY, SKY), ("Prism", PURPLE, PINK)):
    part("SM_Opt_Yoke" + nm, "optic", .6, note=f"{nm} fork. Origin = yaw pivot (sits on SM_Opt_Base socket 'yaw'); yaws about Z. Trunnion axis Y at local (0,0,{TRUN_Z:.0f}) -> world z {YAW_Z + TRUN_Z:.0f}.",
         pivots={"yaw": [0, 0, 0]}, sockets={"trunnion": [0, 0, TRUN_Z]}, footprint="part")((lambda c, a: (lambda m: yoke(m, c, a)))(col, acc))


def panel_frame(m, col, trim, back):
    for s in (-1, 1):
        pb(m, (-1.4, 0, 33.4 * s), (7, 72, 5), col); pb(m, (-1.4, 33.4 * s, 0), (7, 5, 62), col)
        pb(m, (-1.2, 0, 36 * s), (8, 72, 1.8), trim) if False else None
        for t in (-1, 1): pb(m, (-1.4, 33.4 * s, 33.4 * t), (8, 9, 9), trim); bolt(m, (2.8, 33.4 * s, 33.4 * t), (1, 0, 0), 1.8, 1)
        cyl(m, (0, 35 * s, 0), (0, 44 * s, 0), 4.6, M, 12)
    pb(m, (-4.6, 0, 0), (3, 64, 64), back)
    pb(m, (-6.4, 0, 0), (2, 8, 64), trim); pb(m, (-6.4, 0, 0), (2, 64, 8), trim)
    pt(m, [(-7, 0, 10), (-14, 0, 8), (-16, 0, 3), (-16, 0, -3), (-14, 0, -8), (-7, 0, -10)], 2.2, RUBBER, 8)


@part("SM_Opt_MirrorFrame", "optic", .5, note="72 x 72 frame, pivot = trunnion centre (world z 64 on the stack), pitches about Y. Reflecting face looks +X; the glass is a separate part on plane x=0.",
      pivots={"trunnion": [0, 0, 0]}, footprint="part")
def f(m): panel_frame(m, YELLOW, ORANGE, CREAM)


@part("SM_Opt_MirrorGlass", "optic", 0, coll="none", note="Mirror glass: 62 x 62 quad EXACTLY on plane x=0 facing +X (single sided), material M_Glass_Mirror. Same pivot as the frame. This is the reflecting surface the solver should use.", footprint="part")
def f(m): facequad(m, [(0, -31, -31), (0, 31, -31), (0, 31, 31), (0, -31, 31)], (1, 0, 0), "M_Glass_Mirror")


@part("SM_Opt_SplitterFrame", "optic", .5, note="Beam splitter frame, 72 x 72, same pivot and axes as the mirror frame; teal with a dashed centre rule showing 'half'.",
      pivots={"trunnion": [0, 0, 0]}, footprint="part")
def f(m):
    panel_frame(m, TEAL, CREAM, NAVY)
    for k in range(5): pb(m, (2.2, -24 + 12 * k, 0), (1.6, 6.4, 3.4), CREAM)


@part("SM_Opt_SplitterGlass", "optic", 0, coll="none", note="Half-silvered pane: 62 x 62 x 1.2 slab centred on plane x=0, material M_Fac_GlassHalf (translucent). Same pivot as the frame.", footprint="part")
def f(m): box(m, (0, 0, 0), (1.2, 62, 62), HALF)


@part("SM_Opt_LensRing", "optic", .5, note="Round lens mount, axis = X (light travels along X), outer r 36, pins on Y to the yoke. Pivot = trunnion centre.", pivots={"trunnion": [0, 0, 0]}, footprint="part")
def f(m):
    t = MB(); ring(t, (0, 0), 29, 36, -6, 6, 0, 359.4, 28, P, NAVY); ring(t, (0, 0), 28, 30.5, -2.2, 2.2, 0, 359.4, 28, P, SKY); merge(m, t, rot(0, 90))
    for s in (-1, 1):
        cyl(m, (0, 35.5 * s, 0), (0, 44 * s, 0), 4.6, M, 12)
        for a in (0, 90) if False else (45, 135, 225, 315): d = rot(0, 0, a)[:, 2]; bolt(m, np.array([6.4, 0, 0]) + d * 33, (1, 0, 0), 1.8, 1)
    pt(m, arc((-6.4, 0, 0), (0, 1, 0), (0, 0, 1), 32, 20, 120, 8), 1.8, RUBBER, 8, caps=False)


@part("SM_Opt_LensGlass", "optic", 0, coll="none", note="Biconvex lens, axis X, radius 29.5, 14 thick at the middle, material M_Fac_Glass. Pivot = trunnion centre.", footprint="part")
def f(m): lathe(m, [(.02, -7), (10, -6.3), (20, -4.8), (27, -2.8), (29.5, -1.2), (29.5, 1.2), (27, 2.8), (20, 4.8), (10, 6.3), (.02, 7)], GLASS, 28, (0, 0, 0), rot(0, 90))


@part("SM_Opt_PrismCradle", "optic", .5, note="Ring + four clamps that hold the crystal; axis X, pivot = trunnion centre (the crystal centre).", pivots={"trunnion": [0, 0, 0]}, footprint="part")
def f(m):
    t = MB(); ring(t, (0, 0), 27, 33, -3.5, 3.5, 0, 359.4, 24, P, PURPLE); merge(m, t, rot(0, 90))
    for a in (45, 135, 225, 315): d = rot(0, 0, a)[:, 2]; pb(m, d * 21 + [0, 0, 0], (7, 4, 10), PINK, rot(0, 0, a) @ rot(0, 0, 0)) if False else pb(m, d * 21, (7, 5, 5), PINK, rot(0, 0, 0) @ np.eye(3))
    for s in (-1, 1): cyl(m, (0, 32.5 * s, 0), (0, 44 * s, 0), 4.6, M, 12)


@part("SM_Opt_PrismCrystal", "optic", .3, coll="none", note="Square-section bipyramid crystal, 60 long on the X axis (light in at -X tip, four faces fan the beams), 36 across the corners. Material M_Fac_Glass.", footprint="part")
def f(m): lathe(m, [(.02, -30), (14, -13), (18, 0), (14, 13), (.02, 30)], GLASS, 4, (0, 0, 0), rot(0, 90))


@part("SM_Opt_DiffBase", "optic", .6, note="Diffuser stand: 1x1, post to z 50. Dome socket (0,0,50). On a scaffold it simply stands on the deck.", sockets={"dome": [0, 0, 50]}, footprint="1x1x1")
def f(m):
    lathe(m, [(36, 0), (40, 2), (40, 6), (34, 8), (16, 10), (11, 14)], P, 28, uv=("cell", CREAM))
    for a in (45, 135, 225, 315): bolt(m, rot(a)[:, 0] * 31 + [0, 0, 8], (0, 0, 1), 2, 1.3)
    lathe(m, [(8, 10), (8, 44), (10, 46), (10, 49), (6, 50)], P, 16, uv=("cell", ORANGE))
    lathe(m, [(11, 24), (12, 25), (12, 29), (11, 30)], M, 16)
    for a in (0, 120, 240): R = rot(a); pb(m, R[:, 0] * 14 + [0, 0, 20], (16, 4, 4), ORANGE, R @ rot(0, -50) if False else R)


@part("SM_Opt_DiffDome", "optic", .3, note="Frosted dome with brass collar, origin = dome base centre (0,0,0), r 36, 34 tall. Dome material M_Fac_GlassFrost (custom data 0 'Glow' 0..1 for how much light it gets).",
      sockets={"centre": [0, 0, 16]}, footprint="part")
def f(m):
    lathe(m, [(30, 0), (34, 1), (34, 6), (30, 7)], P, 28, uv=("cell", ORANGE))
    lathe(m, [(31, 6), (36, 10), (36.4, 15), (33, 22), (24, 30), (12, 34), (.02, 35)], FROST, 28)
    for a in range(0, 360, 60): R = rot(a); pb(m, R[:, 0] * 33.8 + [0, 0, 3], (2, 4, 5), YELLOW, R)
    lathe(m, [(.02, 34.5), (3.4, 35), (3.4, 37.4), (.02, 38.4)], P, 12, uv=("cell", ORANGE))
