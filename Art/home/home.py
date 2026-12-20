"""HOME set: the hut and its furniture, lift, sell chute, spring basin, the Perfect Mirror, outside portal, wall dressing, cave cat, moth.
All Unreal cm, X forward, Z up. Each asset says where its origin is. Facing: furniture faces -X (the open front of the hut) unless noted.
Dressing (Moss, Roots, Glowcap, Crystal) grows along local +Z from its origin: align +Z with the surface normal when placing.
usage: blender -b -P home.py [-- NameFilter ...]      writes Art/export/home/   (textures first: blender -b -P textures.py)"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(os.path.dirname(HERE), "scripts"))
import common
common.EXPORT = os.path.join(common.ART, "export", "home")
HOME_TEX = os.path.join(common.EXPORT, "textures")
common.FALLBACK.update({"M_Brass": (.78, .56, .2), "M_Canvas": (.86, .76, .56), "M_Moss": (.14, .34, .1), "M_Water": (.2, .52, .62),
                        "M_Hollow_Glowcap": (.45, 1., .85), "M_Hollow_Crystal": (.5, .62, 1.), "M_Hollow_Lantern": (1., .78, .4), "M_DNI_Sun": (1., .95, .7), "M_CatFur": (.86, .5, .2), "M_HomeSky": (.5, .7, 1.), "M_Hollow_Rock": (.32, .34, .38), "M_DNI_WaterFall": (.6, .75, .8)})
_orig_mat = common.mat


def _home_mat(name):
    """Own materials read T_<Name>_BC (and _ORM) from export/home/textures; everything else is the shared set."""
    if name not in ("M_Brass", "M_Canvas", "M_Moss", "M_Water", "M_Hollow_Glowcap", "M_Hollow_Crystal", "M_Hollow_Lantern", "M_DNI_Sun", "M_CatFur", "M_HomeSky"):
        return _orig_mat(name)
    m = bpy.data.materials.get(name)
    if m and m.get("dni"):
        return m
    m = bpy.data.materials.new(name); m["dni"] = True; m.use_nodes = True
    nt = m.node_tree; b = nt.nodes["Principled BSDF"]; stem = "T_" + {"M_Hollow_Glowcap": "HomeGlow", "M_Hollow_Crystal": "Crystal"}.get(name, name[2:])
    p = os.path.join(HOME_TEX, stem + "_BC.png")
    if os.path.exists(p):
        t = nt.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(p, check_existing=True); nt.links.new(t.outputs[0], b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = .8
    if name == "M_Brass":
        b.inputs["Metallic"].default_value = 1; b.inputs["Roughness"].default_value = .3
    if name in ("M_Hollow_Glowcap", "M_Hollow_Crystal", "M_Hollow_Lantern", "M_DNI_Sun", "M_HomeSky"):
        b.inputs["Emission Strength"].default_value = 1.0
        if p and os.path.exists(p): nt.links.new(t.outputs[0], b.inputs["Emission Color"])
    return m


common.mat = _home_mat
from props import *   # helpers: pb wb mbx pt mt bolt arc knob text tf, palette indices
HREG = {}
BR, CV, MOSS, WATER, GLOW, CRY, FUR, HSKY = "M_Brass", "M_Canvas", "M_Moss", "M_Water", "M_Hollow_Glowcap", "M_Hollow_Crystal", "M_CatFur", "M_HomeSky"
LANTG, SUNM = "M_Hollow_Lantern", "M_DNI_Sun"
ROCK, GRASS, VILL = "M_Rock", "M_Grass", "M_Village"


def asset(name, pivot, collision="simple", bevel=.6, seg=1, note="", kind="home"):
    def deco(fn): HREG[name] = (fn, pivot, collision, bevel, seg, kind, note); return fn
    return deco


# ---------------------------------------------------------------- helpers
def bx(m, c, s, mat_, R=None, uv=None, taper=1.): box(m, np.array(c, float), s, mat_, R, uv, taper)


def beam(m, p0, p1, w, h, mat_=W, col=None, up=(0, 0, 1)):
    """Box of cross-section w x h between two points (long axis along the way)."""
    p0, p1 = np.array(p0, float), np.array(p1, float); t = p1 - p0; L = np.linalg.norm(t); t /= L
    u = np.cross(up, t)
    if np.linalg.norm(u) < 1e-3: u = np.cross((1, 0, 0), t)
    u /= np.linalg.norm(u); v = np.cross(t, u); R = np.column_stack([t, u, v])
    if mat_ == P: box(m, (p0 + p1) / 2, (L, w, h), P, R, ("cell", col))
    else: box(m, (p0 + p1) / 2, (L, w, h), mat_, R, "grain" if mat_ == W else None)


def blob(m, c, r, mat_, uv=None, n=14, k=8, R=None, smooth=True):
    """Ellipsoid, radii r=(rx,ry,rz). uv: palette cell index or None for a wrapped map."""
    rx, ry, rz = (r, r, r) if np.isscalar(r) else r; V = []
    for i in range(k + 1):
        a = -math.pi / 2 + math.pi * i / k; a = max(min(a, math.pi / 2 - .03), -math.pi / 2 + .03)
        for j in range(n):
            q = 2 * math.pi * j / n; V.append([rx * math.cos(a) * math.cos(q), ry * math.cos(a) * math.sin(q), rz * math.sin(a)])
    V = np.array(V) @ (R.T if R is not None else np.eye(3)) + np.array(c, float); F, U = [], []
    for i in range(k):
        for j in range(n):
            j2 = (j + 1) % n; F.append([i * n + j, i * n + j2, (i + 1) * n + j2, (i + 1) * n + j])
            if uv == "fur":    # side projection: u along the body, v from belly to back, so tabby bands run across the back
                Vl = lambda a_: (V[a_] - np.array(c, float))
                q = [i * n + j, i * n + j2, (i + 1) * n + j2, (i + 1) * n + j]
                U.append([((np.array(V[a_]) - np.array(c, float))[0] / (2 * rx) + .5, (np.array(V[a_]) - np.array(c, float))[2] / (2 * rz) + .5) for a_ in q])
            else:
                U.append(cell(uv, 4) if uv is not None else [(j / n, i / k), ((j + 1) / n, i / k), ((j + 1) / n, (i + 1) / k), (j / n, (i + 1) / k)])
    def capuv(ids):
        if uv == "fur": return [((V[a_][0] - c[0]) / (2 * rx) + .5, (V[a_][2] - c[2]) / (2 * rz) + .5) for a_ in ids]
        return cell(uv, n) if isinstance(uv, int) else [(0, 0)] * n
    ids0 = list(range(n))[::-1]; ids1 = list(range(k * n, k * n + n))
    F.append(ids0); U.append(capuv(ids0)); F.append(ids1); U.append(capuv(ids1))
    m.add(V, F, mat_, U, smooth)


def sheet(m, A, B, C, D, nu, nv, mat_, sag=0., thick=2., uv=None):
    """Closed thin solid between corners A-B (u) and D-C (v up). Sags by `sag` cm along the normal in the middle."""
    A, B, C, D = (np.array(x, float) for x in (A, B, C, D)); nrm = np.cross(B - A, D - A); nrm /= np.linalg.norm(nrm)
    top, bot = [], []
    for j in range(nv + 1):
        for i in range(nu + 1):
            u, v = i / nu, j / nv; p = (A * (1 - u) + B * u) * (1 - v) + (D * (1 - u) + C * u) * v
            p = p + nrm * sag * math.sin(math.pi * u) * math.sin(math.pi * v); top.append(p); bot.append(p - nrm * thick)
    V = top + bot; o = (nu + 1) * (nv + 1); F, U = [], []
    q = lambda i, j: j * (nu + 1) + i
    for j in range(nv):
        for i in range(nu):
            a, b, c, d = q(i, j), q(i + 1, j), q(i + 1, j + 1), q(i, j + 1)
            F += [[a, b, c, d], [d + o, c + o, b + o, a + o]]
            if uv is None: U += [[(i / nu, j / nv), ((i + 1) / nu, j / nv), ((i + 1) / nu, (j + 1) / nv), (i / nu, (j + 1) / nv)]] * 1 + [[(i / nu, (j + 1) / nv), ((i + 1) / nu, (j + 1) / nv), ((i + 1) / nu, j / nv), (i / nu, j / nv)]]
            else: U += [cell(uv, 4), cell(uv, 4)]
    for i in range(nu):
        for j0, j1 in ((0, 0), (nv, nv)):
            a, b = q(i, j0), q(i + 1, j0); F.append([a, b, b + o, a + o]); U.append(cell(uv or 0, 4))
    for j in range(nv):
        for i0 in (0, nu):
            a, b = q(i0, j), q(i0, j + 1); F.append([a, b, b + o, a + o]); U.append(cell(uv or 0, 4))
    m.add(V, F, mat_, U, False)


def lamp(m, c=(0, 0, 0), hang=True):
    """Lantern, origin at the top ring when hang. Glass and flame use the lens and yellow palette cells (warm glow)."""
    z = np.array(c, float)
    pt(m, arc(z + [0, 0, 4], (1, 0, 0), (0, 0, 1), 4, -20, 200, 9), .8, CHAR, 6)
    cyl(m, z + [0, 0, 0], z + [0, 0, -4], 2.2, P, 8, ("cell", CHAR))
    lathe(m, [(7, -5), (8, -6), (5, -9)], P, 10, c=z, uv=("cell", CHAR))
    for a in (45, 135, 225, 315): d = rot(a)[:, 0]; pt(m, [z + d * 6 + [0, 0, -9], z + d * 6.5 + [0, 0, -26]], .8, CHAR, 6)
    lathe(m, [(6.2, -26), (6.6, -17), (6.0, -9.5)], LANTG, 10, c=z)
    lathe(m, [(5, -29), (6.6, -27), (6.6, -26)], P, 10, c=z, uv=("cell", CHAR)); blob(m, z + [0, 0, -18], (2.6, 2.6, 4.2), P, YELLOW, 8, 5)
    mt(m, [z + [0, 0, -5], z + [0, 0, 9]], .5, 5) if hang else None


# ================================================================ THE HUT
@asset("SM_Home_Hut", "floor centre of the hut (floor top z=8). Front wall at x=-260 with the door (y -55..55) standing open outwards; back wall x=+260; sides y=+-320; ridge 372; porch to x=-418 on posts at (-396,+-312)", bevel=.8,
       note="CRAFT Beta 3: built in Art/home/hut.py (framed timber, weatherboards, shingles). Vertex colour R damp, G wear, B stock, A end grain for M_HutWood. The old function below is unused")
def f(m):
    for i in range(16):                                                                       # floor boards
        wb(m, (0, -320 + 20 + 40 * i, 4 + .4 * (i % 3 - 1)), (520, 38.4, 8))
    for i in range(18):                                                                       # back wall planks
        wb(m, (254, -320 + 17.8 + 35.6 * i, 125 + (i % 4) * 1.5), (8, 35, 250 - (i % 4) * 3))
    for z in (60, 195): wb(m, (248, 0, z), (6, 650, 12))
    for s in (-1, 1):
        for i in range(14): wb(m, (-260 + 18.6 + 37.1 * i, s * 316, 55 + (i % 3) * 2), (36.4, 7, 110 - (i % 3) * 4))   # lower side walls
        wb(m, (0, s * 318, 112), (540, 10, 8))                                                 # sill
        wb(m, (0, s * 317, 242), (540, 14, 16))                                                # top plate
        for x in (-260, -90, 80, 250): wb(m, (x, s * 317, 130), (14, 14, 260 if x < 0 else 250))   # posts
        sheet(m, (-250, s * 322, 112), (-95, s * 322, 112), (-95, s * 322, 238), (-250, s * 322, 238), 5, 4, CV, 3, 2)        # canvas curtains
        sheet(m, (85, s * 322, 112), (245, s * 322, 112), (245, s * 322, 238), (85, s * 322, 238), 5, 4, CV, 3, 2)
        for x in (-90, 80):                                                                    # window frame between the curtains
            wb(m, (x + (8 if x < 0 else -8) * 0, s * 318, 175), (4, 8, 126))
        wb(m, (-5, s * 320, 118), (170, 10, 6)); wb(m, (-5, s * 320, 232), (170, 10, 6))
        pb(m, (-5, s * 322, 175), (166, 2, 112), CARD)                                          # shutters open: a dark glimpse
        for x in (-60, 50): wb(m, (x, s * 326, 175), (4, 3, 112))
        bx(m, (-5, s * 324, 120), (176, 14, 4), W)                                              # window sill with a pot
        blob(m, (-30, s * 324, 129), (5, 5, 4.5), P, ORANGE, 8, 4); blob(m, (-30, s * 324, 138), (6, 6, 6), P, GREEN, 8, 4)
        pb(m, (-260, s * 330, 5), (22, 20, 10), CHAR); pb(m, (250, s * 330, 5), (22, 20, 10), CHAR)
    for x in (-260, -90, 80, 250):                                                            # trusses
        wb(m, (x, 0, 252), (14, 662, 14))
        for s in (-1, 1): beam(m, (x, s * 325, 244), (x, 0, 336), 10, 10); beam(m, (x, s * 140, 252), (x, 0, 300), 8, 8)
        wb(m, (x, 0, 280), (10, 6, 56))
    cyl(m, (-310, 0, 335), (285, 0, 335), 7, W, 10)                                           # ridge pole
    for i in range(9):                                                                        # rafters
        x = -270 + 68 * i
        for s in (-1, 1): beam(m, (x, s * 350, 241), (x, 0, 333), 7, 6)
    for s in (-1, 1):                                                                         # canvas roof, one sheet each side
        sheet(m, (-300, s * 352, 246), (278, s * 352, 246), (278, 0, 340), (-300, 0, 340), 12, 6, CV, 5, 2.5)
        pb(m, (-11, s * 356, 244), (586, 8, 6), RED)                                           # red eave trim
        for i in range(6): pb(m, (-300 + 116 * i, s * 175, 301 - 2.4), (4, 340, 3), CREAM) if False else None
    for x in (-300, 278): pb(m, (x, 0, 340), (4, 12, 6), RED)
    n = 11                                                                                    # striped awning over the front
    for i in range(n):
        y0, y1 = -330 + 660 / n * i, -330 + 660 / n * (i + 1)
        sheet(m, (-262, y0, 262), (-262, y1, 262), (-395, y1, 215), (-395, y0, 215), 1, 4, P, 3, 2.5, uv=(RED if i % 2 == 0 else CREAM))
        blob(m, (-395, (y0 + y1) / 2, 214), ((y1 - y0) / 2, (y1 - y0) / 2, 4), P, RED if i % 2 == 0 else CREAM, 10, 4)
    for s in (-1, 1): beam(m, (-390, s * 320, 3), (-390, s * 320, 214), 9, 9); beam(m, (-390, s * 320, 190), (-262, s * 320, 240), 8, 8)   # awning posts and braces
    for y in (-300, 300): pb(m, (-258, y, 245), (4, 14, 40), RED)
    wb(m, (-268, 0, 262), (12, 660, 14))                                                       # lintel
    wb(m, (-272, 0, 281), (5, 130, 24)); text(m, "HOME", (-275.5, 0, 281), 16, tf((0, 1, 0)), P, CREAM, .5)   # little sign
    for y in (-320, 320):                                                                      # rope ties on the front posts
        for z in (60, 140): cyl(m, (-392 if abs(y) > 0 else -392, y, z), (-387, y, z), 5.2, P, 10, ("cell", CARD))
    for s in (-1, 1): bx(m, (-130, s * 150, 1.4), (2, 2, 2), W) if False else None
    pb(m, (-300, 0, 4), (200, 300, 8), CARD) if False else None
    for i in range(5):                                                                         # stone step at the door
        pass
    bx(m, (-282, 0, 3), (36, 300, 6), ROCK); bx(m, (-310, 0, 1.5), (26, 270, 3), ROCK)


# ================================================================ FURNITURE
@asset("SM_Home_Bed", "floor centre. Head at +X (against the back wall), 205 long x 105 wide. 'Rest' is on the whole bed", bevel=.8, seg=2)
def f(m):
    for sx, sy, h in ((1, 1, 78), (1, -1, 78), (-1, 1, 46), (-1, -1, 46)): wb(m, (sx * 98, sy * 48, h / 2), (9, 9, h))
    for s in (-1, 1): wb(m, (0, s * 48, 22), (200, 6, 14)); wb(m, (0, s * 48, 40), (200, 3, 3))
    for x in (-60, 0, 60): wb(m, (x, 0, 20), (6, 94, 5))
    for i in range(7): wb(m, (100, -42 + 14 * i, 55 + 8 * (1 - abs(i - 3) / 3)), (4, 13, 38 + 14 * (1 - abs(i - 3) / 3)))   # scalloped headboard
    wb(m, (100, 0, 76), (6, 100, 5)); wb(m, (-100, 0, 30), (5, 96, 22))
    bx(m, (-1, 0, 33), (190, 90, 14), CV, uv=None)                                             # mattress
    for i in range(6):                                                                         # patchwork quilt over the foot
        for j in range(4): pb(m, (-86 + 28 * i, -33.75 + 22.5 * j, 41.2), (27.4, 22, 3), (RED, CREAM, TEAL, ORANGE, CREAM, YELLOW)[(i * 2 + j) % 6])
    blob(m, (84, -20, 46), (14, 20, 6.5), P, CREAM, 12, 6); blob(m, (84, 22, 46), (14, 20, 6.5), P, CREAM, 12, 6)    # two pillows
    blob(m, (-60, 28, 47.5), (9, 7, 3.5), P, PINK, 10, 4)                                      # a tiny cushion
    wb(m, (118, 0, 8), (4, 102, 6)) if False else None


@asset("SM_Home_Stove", "floor centre of the stove. Chimney pipe tops out at z=335 (passes through the roof canvas)", bevel=.5,
       note="Door glass is the LENS palette cell; the fire light is a point light placed by ADNIHome at (0,-18,34)")
def f(m):
    for a in (45, 135, 225, 315): d = rot(a)[:, 0]; pt(m, [d * 20 + [0, 0, 0], d * 21 + [0, 0, 14]], 3, CHAR, 6)
    lathe(m, [(0.1, 14), (24, 14), (26, 20), (27, 38), (25, 62), (20, 70), (14, 72)], P, 20, uv=("cell", CHAR))
    lathe(m, [(14, 72), (14, 78)], P, 14, uv=("cell", CHAR))
    cyl(m, (0, 0, 78), (0, 0, 335), 7.4, P, 12, ("cell", CHAR))                                 # pipe
    for z in (150, 240): cyl(m, (0, 0, z), (0, 0, z + 4), 9, P, 12, ("cell", CHAR))
    lathe(m, [(7.4, 335), (13, 335), (15, 341), (2, 346)], P, 12, uv=("cell", CHAR))            # rain cap
    pb(m, (-24, 0, 36), (4, 22, 24), CHAR); pb(m, (-26.5, 0, 36), (1.2, 15, 17), LENS)         # door with glass
    pb(m, (-26, 12, 44), (3, 3, 3), ORANGE)
    lathe(m, [(0.1, 72.5), (11, 72.5), (13, 80), (10, 90), (6, 94), (0.1, 95)], P, 16, c=(6, 6, 0), uv=("cell", TEAL))   # kettle
    pt(m, arc((6, 6, 92), (1, 0, 0), (0, 0, 1), 10, 20, 160, 9) * [1, 1, 1] + [0, 0, -2], .9, CHAR, 6)
    pt(m, [(14, 6, 82), (20, 6, 90), (22, 6, 93)], 1.3, TEAL, 6)
    for i in range(3):                                                                          # firewood stack at its side
        for j in range(3 - i): cyl(m, (-10 + 11 * j + 5.5 * i, 46 + 14, 7 + 11 * i), (10 + 11 * j + 5.5 * i, 46 + 14, 7 + 11 * i), 5.2, W, 10)
    wb(m, (0, 60, 1.5), (30, 50, 3)) if False else None


@asset("SM_Home_Shelves", "floor centre at the wall; faces -X; 210 wide (Y), 34 deep, 200 tall. Back is at x=+17", bevel=.5)
def f(m):
    for s in (-1, 1): wb(m, (0, s * 103, 100), (32, 6, 200))
    wb(m, (14, 0, 100), (4, 206, 200))
    for z in (4, 52, 102, 150, 198): wb(m, (0, 0, z), (34, 210, 4.5))
    jars = (RED, TEAL, ORANGE, YELLOW, GREEN, PINK)
    for i in range(5):                                                                          # jars on the lowest shelf
        lathe(m, [(.1, 6.3), (7, 6.5), (8, 12), (8, 24), (5, 28), (5, 30), (.1, 30)], P, 12, c=(-2, -84 + 40 * i, 0), uv=("cell", LENS))
        blob(m, (-2, -84 + 40 * i, 17), (5, 5, 7), P, jars[i], 10, 5)
    for i in range(7): pb(m, (-2, -95 + 9 * i, 71), (14, 7.6, 30 - 3 * (i % 3)), (RED, NAVY, GREEN, ORANGE, TEAL, CREAM, PURPLE)[i])   # books
    beam(m, (-2, -28, 56), (-2, -28, 98), 12, 4, P, YELLOW) if False else None
    for i in range(3): lathe(m, [(.1, 106), (9, 107), (10, 118), (8, 122), (.1, 122)], P, 14, c=(-2, -60 + 50 * i, 0), uv=("cell", (ORANGE, RED, YELLOW)[i]))
    lathe(m, [(.1, 154), (6, 155), (7, 162), (5.5, 166)], P, 12, c=(-2, 55, 0), uv=("cell", ORANGE))
    for a in range(5): d = rot(72 * a + 20)[:, 0]; blob(m, (-2, 55, 176) + d * 7 + np.array([0, 0, 2]), (7, 3.4, 1.3), "M_Leaf", None, 8, 3, rot(72 * a + 20, 18))
    for i in range(4): lathe(m, [(.1, 154), (4, 154.5), (4, 160), (.1, 160)], P, 10, c=(0, -70 + 14 * i, 0), uv=("cell", (CREAM, TEAL)[i % 2]))   # mugs
    pb(m, (-4, 80, 164), (22, 26, 24), CARD); pb(m, (-4, 80, 178), (24, 28, 2), CARD)        # little boxes
    pb(m, (-4, 70, 205), (18, 60, 6), RED) if False else None
    pt(m, [(-4, -100, 195), (-10, -90, 188), (-10, -60, 188), (-4, -50, 195)], .6, CREAM, 5)   # hanging drying herb string
    for i in range(5): blob(m, (-8, -92 + 10 * i, 183), (3, 3, 6), "M_Leaf", None, 6, 3)


@asset("SM_Home_Rug", "floor centre; round, 260 across, 1.6 tall", collision="none", bevel=.2)
def f(m):
    for r, c, z in ((130, RED, 0), (112, CREAM, .5), (94, TEAL, 1.0), (72, ORANGE, 1.4), (50, CREAM, 1.8), (28, RED, 2.2)):
        cyl(m, (0, 0, z), (0, 0, z + .6), r, P, 28, ("cell", c))
    for a in range(0, 360, 12):                                                                  # tassels
        d = rot(a)[:, 0]; beam(m, d * 130, d * 138, 3, 1, P, CREAM)


@asset("SM_Home_Workbench", "floor centre. Front faces -X, pegboard at +X, 190 long (Y), 66 deep", bevel=.5)
def f(m):
    for sx, sy in ((1, 1), (1, -1), (-1, 1), (-1, -1)): wb(m, (sx * 28, sy * 86, 40), (8, 8, 80))
    for i in range(5): wb(m, (-26 + 13 * i, 0, 83), (12.6, 190, 5))
    for z in (14, 40): wb(m, (0, 0, z), (60, 176, 3))
    wb(m, (30, 0, 130), (4, 190, 90)) if False else None
    pb(m, (30, 0, 140), (3, 186, 80), CARD)
    for i in range(5): beam(m, (28, -80 + 40 * i, 100), (28, -80 + 40 * i, 178), 3, 3, P, CHAR) if False else None
    for y, z, c in ((-70, 160, RED), (-30, 150, TEAL), (14, 165, ORANGE)): pb(m, (27, y, z), (2, 5, 40), c); pb(m, (26, y, z + 24), (3, 12, 9), CHAR)    # hung tools
    pt(m, arc((26, 60, 150), (0, 1, 0), (0, 0, 1), 16, 0, 360, 17), 1.5, CHAR, 6, caps=False)
    pb(m, (-18, 62, 92), (16, 16, 12), CHAR); pb(m, (-18, 62, 100), (6, 4, 8), CHAR); cyl(m, (-30, 62, 94), (-6, 62, 94), 1, M, 6)    # vice
    pb(m, (-6, -60, 88), (20, 7, 6), RED); pb(m, (-6, -52, 86.5), (4, 3, 3), CHAR)             # screwdriver
    pb(m, (-12, -20, 89), (3, 14, 4), YELLOW)
    lathe(m, [(.1, 85.5), (6, 85.5), (6.6, 100), (.1, 100)], P, 12, c=(-8, 20, 0), uv=("cell", LENS))
    for i in range(4): blob(m, (-8, 20, 90 + 0 * i), (3, 3, 2), P, ORANGE, 8, 3)
    for i in range(3): pb(m, (-6, -4 + 18 * i, 87.6), (5, 6, 3), GREY)


@asset("SM_Home_OrderBoard", "base centre of the two posts; faces -X; 190 wide (Y), 260 tall. Order cards pinned on a cork field", bevel=.5)
def f(m):
    for s in (-1, 1): wb(m, (0, s * 86, 125), (12, 12, 250)); bx(m, (0, s * 86, 3), (22, 22, 6), ROCK)
    wb(m, (-2, 0, 110), (8, 176, 120)); pb(m, (-6.6, 0, 108), (1.4, 164, 108), CARD)
    wb(m, (-3, 0, 180), (10, 190, 6)); wb(m, (-3, 0, 50), (10, 190, 6))
    for s in (-1, 1): beam(m, (-6, s * 98, 232), (-6, s * 40, 262), 8, 8)
    sheet(m, (-18, -104, 240), (-18, 104, 240), (6, 104, 276), (6, -104, 276), 6, 2, CV, 2, 2.2)                  # little canvas roof
    wb(m, (-8, 0, 222), (6, 120, 22)); text(m, "ORDERS", (-11.5, 0, 222), 14, tf((0, 1, 0)), P, CREAM, .4)
    cards = ((-60, 130, 38, 28, CREAM, 3), (-14, 140, 30, 34, YELLOW, -4), (36, 125, 36, 30, CREAM, 5), (-48, 88, 30, 24, PINK, -2), (8, 92, 36, 28, CREAM, 2), (56, 86, 26, 30, SKY, -6))
    for y, z, w, h, c, a in cards:
        q = math.radians(a); r, u = np.array([0, math.cos(q), math.sin(q)]), np.array([0, -math.sin(q), math.cos(q)]); R = np.column_stack([np.cross(r, u), r, u])
        box(m, np.array([-8.4, y, z], float), (.8, w, h), P, R, ("cell", c)); bx(m, (-9.3, y, z + h / 2 - 3), (1.4, 3.4, 3.4), P, None, ("cell", RED))


@asset("SM_Home_Mailbox", "base centre of the post; box opens toward -X; 150 tall", bevel=.5)
def f(m):
    wb(m, (0, 0, 60), (9, 9, 120)); bx(m, (0, 0, 3), (20, 20, 6), ROCK)
    pb(m, (-3, 0, 132), (44, 28, 4), TEAL); lathe(m, [(.1, 120), (12, 122), (13, 134), (12, 142), (.1, 146)], P, 14, c=(0, 0, 0), uv=("cell", TEAL)) if False else None
    blob(m, (-3, 0, 144), (22, 15, 12), P, TEAL, 16, 6); pb(m, (-3, 0, 130), (42, 26, 16), TEAL)
    pb(m, (-24.5, 0, 136), (2, 22, 20), CHAR)                                                    # door
    pb(m, (-3, 17, 160), (3, 2.4, 28), RED); pb(m, (-3, 21, 172), (3, 12, 9), RED)               # raised flag
    pb(m, (-26, 4, 140), (1, 14, 9), CREAM)                                                       # letter peeking out
    bolt(m, (-26, -8, 130), (-1, 0, 0), 1.3, 1)


# ================================================================ LIGHTS
@asset("SM_Home_Lantern", "top of the hook; hangs to -Z; lamp centre at (0,0,-18)", "none", .2)
def f(m): lamp(m, (0, 0, 0))


@asset("SM_Home_LanternPost", "base centre; 180 tall; lamp at the top", "simple", .4)
def f(m):
    bx(m, (0, 0, 3), (24, 24, 6), ROCK); wb(m, (0, 0, 80), (7, 7, 160)); beam(m, (0, 0, 130), (20, 0, 162), 5, 5)
    pt(m, [(20, 0, 162), (22, 0, 176)], 1.1, CHAR, 5); lamp(m, (22, 0, 170))
    beam(m, (0, 0, 24), (-14, 0, 6), 5, 5) if False else None


@asset("SM_Home_WallLantern", "wall contact; arm extends +X, lantern hangs at (26,0,-16)", "none", .3)
def f(m):
    pb(m, (1.5, 0, 0), (3, 16, 22), CHAR); beam(m, (3, 0, 4), (26, 0, 4), 3, 4, P, CHAR); beam(m, (6, 0, -8), (22, 0, 3), 2.4, 2.4, P, CHAR); lamp(m, (26, 0, 4))


# ================================================================ LIFT
@asset("SM_Home_LiftFrame", "floor centre of the shaft; open frame 220 x 220, 320 tall. Pulley axle at (0,0,300) along Y. Rope runs up from (0,0,300)", bevel=.5,
       note="Timber headframe with a hand windlass. Pulley wheel is a separate mesh")
def f(m):
    for sx in (-1, 1):
        for sy in (-1, 1):
            beam(m, (sx * 100, sy * 100, 0), (sx * 24, sy * 100, 300), 14, 14); bx(m, (sx * 100, sy * 100, 3), (26, 26, 6), ROCK)
    for sy in (-1, 1): wb(m, (0, sy * 100, 296), (80, 18, 18)); beam(m, (-88, sy * 100, 70), (-30, sy * 100, 270), 7, 7); beam(m, (88, sy * 100, 70), (30, sy * 100, 270), 7, 7)
    for z in (100, 190):
        for sy in (-1, 1): wb(m, (0, sy * 100, z), (200, 10, 10))
        for sx in (-1, 1): wb(m, (sx * 100, 0, z), (10, 200, 10))
    cyl(m, (0, -118, 300), (0, 118, 300), 4.5, M, 10)                                           # axle through the frame
    for sy in (-1, 1): pb(m, (0, sy * 112, 300), (22, 4, 22), CHAR)
    cyl(m, (-86, -70, 120), (-86, 70, 120), 8, W, 12)                                           # windlass drum with coiled rope
    for i in range(6): cyl(m, (-86, -60 + 24 * i, 120), (-86, -52 + 24 * i, 120), 9.2, P, 12, ("cell", CARD))
    pt(m, [(-86, 70, 120), (-86, 90, 120), (-86, 90, 150)], 1.2, CHAR, 6)
    pt(m, [(-86, 96, 120), (-86, 110, 120)], 2, CHAR, 6); pt(m, [(-86, 110, 120), (-86, 110, 150), (-86, 128, 150)], 2, RED, 6)    # crank handle
    pb(m, (100, 100, 150), (6, 16, 40), YELLOW) if False else None
    lamp(m, (0, 118, 340)) if False else None
    for sy in (-1, 1): lamp(m, (-100, sy * 100, 320)) if False else None


@asset("SM_Home_Pulley", "wheel centre; axle along Y; 54 across", "none", .3)
def f(m):
    lathe(m, [(24, -7), (27, -4), (27, 4), (24, 7), (22, 5), (22, -5)], P, 20, R=rot(0, 0, 90), uv=("cell", CHAR)) if False else None
    R = np.column_stack([(1, 0, 0), (0, 0, 1), (0, -1, 0)])
    lathe(m, [(0.1, -6), (26, -6), (27, -3), (23, -1.5), (23, 1.5), (27, 3), (26, 6), (.1, 6)], M, 22, R=R)
    for a in range(0, 180, 30): d = rot(0, 0, 0)[:, 0] * math.cos(math.radians(a)) + np.array([0, 0, math.sin(math.radians(a))]); beam(m, d * -22, d * 22, 3, 2.4, M)
    cyl(m, (0, -10, 0), (0, 10, 0), 4.5, M, 10)


@asset("SM_Home_Rope", "bottom end; unit 100 tall; scale Z to length; r=2", "none", .1)
def f(m): tube(m, [(0, 0, 0), (0, 0, 50), (0, 0, 100)], 2.0, P, 8, ("cell", CARD))


@asset("SM_Home_LiftCage", "base centre; 160 x 160 deck, rails 80 tall; four ropes meet at a ring at z=230", bevel=.5)
def f(m):
    for i in range(8): wb(m, (0, -70 + 20 * i, 6), (160, 19, 6)) if False else wb(m, (-70 + 20 * i, 0, 6), (19, 160, 6))
    for s in (-1, 1): wb(m, (0, s * 76, 4), (160, 8, 8)); wb(m, (s * 76, 0, 4), (8, 160, 8))
    for sx in (-1, 1):
        for sy in (-1, 1):
            wb(m, (sx * 74, sy * 74, 40), (7, 7, 80)); pt(m, [(sx * 74, sy * 74, 80), (sx * 40, sy * 40, 150), (0, 0, 228)], 1.3, CARD, 6)
    for s in (-1, 1): wb(m, (0, s * 74, 60), (150, 5, 6)); wb(m, (s * 74, 0, 60), (5, 150, 6))      # low rails
    wb(m, (-74, 0, 60), (5, 150, 6)) if False else None
    pt(m, arc((0, 0, 232), (1, 0, 0), (0, 0, 1), 5, 0, 360, 17), 1.6, CHAR, 6, caps=False)
    for i in range(3): blob(m, (20 - 20 * i, -30 + 28 * i, 17), (14, 12, 11), P, CARD if i != 1 else CREAM, 10, 5)      # sacks on the deck
    pb(m, (50, 40, 22), (24, 24, 22), CARD); pb(m, (50, 40, 34), (26, 26, 2), W) if False else None


@asset("SM_Home_ShaftTop", "top centre of the opening. Hang it flush under the ceiling hole, 240 x 240 outside, 150 tall; opening 150 x 150", bevel=.8,
       note="Carved stone collar with a timber lintel and mossy lip. The rope goes up through it")
def f(m):
    for s in (-1, 1):
        bx(m, (s * 100, 0, -75), (40, 240, 150), ROCK); bx(m, (0, s * 100, -75), (160, 40, 150), ROCK)
    for i in range(7):                                                                           # stone courses stepped out below
        a = i * 51.4; d = rot(a)[:, 0]; blob(m, (0, 0, -150) + 0 * d, (1, 1, 1), ROCK, None, 4, 2) if False else None
    bx(m, (0, 0, -158), (200, 200, 10), ROCK) if False else None
    for s in (-1, 1):
        bx(m, (s * 90, 0, -150), (30, 220, 12), ROCK); bx(m, (0, s * 90, -150), (150, 30, 12), ROCK)
        wb(m, (s * 74, 0, -126), (10, 150, 12)); wb(m, (0, s * 74, -126), (150, 10, 12))       # timber lining
    for i in range(4): blob(m, (-96 + 64 * i, -108, -6), (28, 10, 9), MOSS, None, 8, 4)
    for i in range(3): blob(m, (108, -60 + 60 * i, -8), (10, 26, 9), MOSS, None, 8, 4)
    for sx in (-1, 1): pb(m, (sx * 74, 76, -4), (10, 4, 36), YELLOW) if False else None
    pt(m, [(0, 0, 4), (0, 0, -10)], 2, CARD, 6)


@asset("SM_Home_LiftHouse", "floor centre of the shaft at town level; 4 posts at +-232 (outside the 400 x 400 hole), stone curb outside the hole edge (open on -X), gable canvas roof 2.8 m, axle at z 185 along Y", bevel=.6,
       note="Small timber lift-house over the shaft in the lift yard; the winch wheel is SM_Home_Pulley turned by code. Hole stays clear")
def f(m):
    for sx in (-1, 1):
        for sy in (-1, 1):
            beam(m, (sx * 232, sy * 232, 0), (sx * 232, sy * 232, 215), 16, 16); bx(m, (sx * 232, sy * 232, 4), (34, 34, 8), ROCK)
    for sy in (-1, 1):
        wb(m, (0, sy * 232, 211), (480, 14, 16)); wb(m, (0, sy * 232, 110), (460, 8, 10))
        for sx in (-1, 1): beam(m, (sx * 232, sy * 232, 140), (sx * 160, sy * 232, 211), 8, 8)
    wb(m, (232, 0, 211), (16, 480, 16)); wb(m, (-232, 0, 211), (16, 480, 16)); wb(m, (232, 0, 110), (8, 460, 10))
    for sy in (-1, 1): bx(m, (0, sy * 224, 16), (440, 40, 32), ROCK)
    bx(m, (224, 0, 16), (40, 380, 32), ROCK)
    for sy in (-1, 1): bx(m, (-224, sy * 150, 16), (40, 120, 32), ROCK)
    cyl(m, (0, -240, 185), (0, 240, 185), 4.5, M, 10)
    for sy in (-1, 1): pb(m, (0, sy * 226, 185), (24, 4, 24), CHAR)
    for s_ in (-1, 1):
        sheet(m, (-270, s_ * 270, 211), (270, s_ * 270, 211), (270, 0, 290), (-270, 0, 290), 10, 6, CV, 4, 2.5)
        for x in (-232, 0, 232): beam(m, (x, s_ * 232, 208), (x, 0, 288), 6, 6)
    wb(m, (0, 0, 288), (546, 10, 10))
    pb(m, (-236, 0, 250), (4, 60, 36), YELLOW)
    lamp(m, (-236, 150, 205))


# ================================================================ SELL CHUTE
@asset("SM_Home_ChuteBin", "origin on the floor at the belt cell's centre, so the bin starts at the cell's +X edge (x=+50) and runs to x=+170. Slot opening faces -X at z 4..34 to catch the fall from SM_Belt_ChuteMouth", bevel=.6,
       note="Receiving bin behind FACTORYART's SM_Belt_ChuteMouth: timber, brass band, till barrel with coins. Replaces SM_Home_ChuteMouth")
def f(m):
    x0, x1 = 56, 176
    for sx in (x0 + 5, x1 - 5):
        for sy in (-48, 48): wb(m, (sx, sy, 45), (9, 9, 90)); bx(m, (sx, sy, 3), (16, 16, 6), ROCK)
    for sy in (-1, 1):
        for i in range(4): wb(m, ((x0 + x1) / 2, sy * 48, 14 + 22 * i), (x1 - x0, 5, 19))                # side planks
    for i in range(4): wb(m, (x1 - 2, 0, 14 + 22 * i), (5, 100, 19))                                      # back planks
    wb(m, ((x0 + x1) / 2, 0, 3), (x1 - x0, 100, 6))                                                       # floor
    for z in (60, 80): wb(m, (x0 + 2, 0, z), (5, 100, 19))                                                  # front above the slot
    wb(m, (x0 + 2, 0, 34), (5, 100, 6))
    sheet(m, (x0 - 6, -56, 92), (x0 - 6, 56, 92), (x1 + 4, 56, 100), (x1 + 4, -56, 100), 1, 1, W, 0, 6) if False else None
    bx(m, ((x0 + x1) / 2, 0, 94), (x1 - x0 + 14, 112, 6), W); bx(m, ((x0 + x1) / 2, 0, 100), (x1 - x0 - 10, 90, 6), W)   # lid
    for sy in (-1, 1): bx(m, ((x0 + x1) / 2, sy * 50, 90), (x1 - x0 + 4, 4, 4), BR)                         # brass bands
    bx(m, (x0 + 2.5, 0, 52), (3, 104, 6), BR)
    pb(m, (x0 + 4, 0, 72), (2, 60, 14), CREAM); text(m, "SOLD UP", (x0 + 2.6, 0, 72), 9, tf((0, 1, 0)), P, RED, .5) if False else None
    lathe(m, [(.1, 0), (22, 0), (24, 6), (24, 30), (22, 34), (14, 36)], P, 18, c=(110, 90, 6), uv=("cell", CARD))   # till barrel beside it
    for z in (14, 26): pt(m, arc((110, 90, z + 6), (1, 0, 0), (0, 1, 0), 24.4, 0, 360, 25), 1.2, ORANGE, 6, caps=False)
    for i in range(7): blob(m, (110 + (i % 3 - 1) * 7, 90 + (i // 3 - 1) * 7, 41), (4, 4, .9), BR, None, 8, 3)
    for i in range(3): blob(m, (r_ := 90 + 14 * i, 0, 8), (3.4, 3.4, 1), BR, None, 8, 3) if False else None


# ================================================================ SPRING
@asset("SM_Home_SpringBasin", "basin centre on the floor. Rock outcrop behind at x=+60..+112; water seeps from a cleft at z~105 and falls over two ledges. Pool surface z=19, irregular, about 120 x 110", bevel=.4,
       note="CRAFT Beta 3: a natural seep, not a tap. Pool slot M_Water (M_DNI_Water: ripples, depth), falling ribbon M_DNI_WaterFall (UV V runs downstream, panned). Rock is M_Hollow_Rock so it matches the cave")
def f(m):
    """A spring the cave made, not a plumber: layered rock with a wet cleft, a ribbon of water stepping down two ledges, a pool in a
    rim of mismatched flat stones with a dark bowl under the water (no gaps to see under), and an overflow notch."""
    HR, FALL = "M_Hollow_Rock", "M_DNI_WaterFall"
    g = rnd(77)
    for i, (x, y, z, rx, ry, rz) in enumerate([(94, -40, 16, 34, 50, 18), (98, 34, 20, 30, 46, 22), (92, 0, 12, 30, 36, 14), (100, -20, 44, 26, 58, 14),
                                               (104, 26, 52, 24, 44, 16), (100, -6, 70, 24, 62, 10), (106, -34, 92, 20, 40, 14), (108, 28, 100, 20, 42, 16),
                                               (110, -4, 118, 18, 58, 12), (112, 20, 138, 16, 44, 12), (112, -24, 146, 15, 38, 10), (84, -66, 10, 22, 22, 12)]):
        blob(m, (x, y, z), (rx, ry, rz), HR, None, 12, 6, rot(g.uniform(-12, 12), g.uniform(-6, 6), g.uniform(-5, 5)))   # bedded rock, layer on layer
    for i in range(5): blob(m, (84 + g.uniform(-4, 4), -6 + g.uniform(-14, 14), 96 + i * 9), (7, 10, 5), MOSS, None, 8, 4)       # moss in the wet cleft
    # the seep: a ribbon from the cleft, over a ledge at z~70, down to the pool
    path = [(84, -2, 104), (79, -1, 99), (76, 0, 88), (75, 1, 76), (73, 1, 71), (66, 2, 69), (61, 2, 62), (59, 3, 44), (58, 3, 30), (57, 3, 19.5)]
    wid = [5, 6, 7, 7.5, 8, 9, 9, 8.5, 8, 9]
    P = np.array(path, float); V, F, U = [], [], []; L = 0
    for i, p in enumerate(P):
        t = P[min(i + 1, len(P) - 1)] - P[max(i - 1, 0)]; t /= np.linalg.norm(t); side = np.cross(t, (1, 0, 0)); side /= max(np.linalg.norm(side), 1e-6)
        nrm = np.cross(side, t); off = nrm * 1.2
        if i: L += np.linalg.norm(P[i] - P[i - 1])
        for k, w in enumerate((-1, 0, 1)): V.append(p + side * w * wid[i] / 2 + off * (1 - abs(w)) * .6); U.append((k / 2, L / 40))
    for i in range(len(P) - 1):
        for k in range(2): F.append([i * 3 + k, i * 3 + k + 1, (i + 1) * 3 + k + 1, (i + 1) * 3 + k])
    m.add(V, F, FALL, [[U[a_] for a_ in f_] for f_ in F], True)
    m.add(V, [f_[::-1] for f_ in F], FALL, [[U[a_] for a_ in f_[::-1]] for f_ in F], True)          # both sides
    # pool: an irregular surface, a dark bowl under it, a rim of mismatched flat stones
    n = 26; R = [58 + 9 * math.sin(3 * a_ + 1) + 6 * math.sin(5 * a_ + 2) for a_ in np.linspace(0, 2 * math.pi, n, endpoint=False)]
    ring = [np.array([r * math.cos(a_), r * math.sin(a_), 19.]) for r, a_ in zip(R, np.linspace(0, 2 * math.pi, n, endpoint=False))]
    m.add([np.array([0, 0, 19.])] + ring, [[0, i + 1, (i + 1) % n + 1] for i in range(n)], WATER, [[(.5, .5), (.5 + .5 * math.cos(2 * math.pi * i / n), .5 + .5 * math.sin(2 * math.pi * i / n)), (.5 + .5 * math.cos(2 * math.pi * (i + 1) / n), .5 + .5 * math.sin(2 * math.pi * (i + 1) / n))] for i in range(n)], False)
    rings = [(0.0, 4.), (.45, 6.), (.8, 11.), (1.0, 16.5), (1.12, 19.5)]                             # the dark bowl the water sits in (open at the top)
    BV = [np.array([R[i] * f_ * math.cos(2 * math.pi * i / n), R[i] * f_ * math.sin(2 * math.pi * i / n), z]) for f_, z in rings for i in range(n)]
    BF = [[j * n + i, j * n + (i + 1) % n, (j + 1) * n + (i + 1) % n, (j + 1) * n + i] for j in range(len(rings) - 1) for i in range(n)]
    m.add(BV, BF, HR, None, True)
    for i in range(7): blob(m, (g.uniform(-30, 30), g.uniform(-30, 30), 8), (g.uniform(5, 9), g.uniform(4, 8), 3), HR, None, 7, 3)   # pebbles under the water
    k = 0
    for i in range(n):
        a_ = 2 * math.pi * i / n
        if 0.42 < a_ < 0.78: continue                                                                   # overflow notch
        if g.random() < .35: continue
        r = R[i] + g.uniform(4, 12); c = (r * math.cos(a_), r * math.sin(a_), 12 + g.uniform(-2, 5))
        blob(m, c, (g.uniform(10, 20), g.uniform(9, 15), g.uniform(5, 10)), HR, None, 9, 5, rot(math.degrees(a_) + g.uniform(-30, 30), g.uniform(-10, 10), 0)); k += 1
        if g.random() < .3: blob(m, (c[0], c[1], c[2] + 6), (8, 7, 3), MOSS, None, 7, 3)
    lathe(m, [(.1, 0), (11, 0), (13, 24), (11, 25), (.1, 24)], P, 14, c=(-18, -92, 0), uv=("cell", TEAL)) if False else None


# ================================================================ THE PERFECT MIRROR
MR_W, MR_H = 800, 560


@asset("SM_Home_PerfectMirror_Panel", "pivot at the glass centre; glass normal is +X (rotate with the sun and tunnel directions). 800 wide (Y) x 560 tall", "simple", .8, 2,
       note="Brass frame with a sunburst crown; glass is a separate slot (M_Glass_Mirror, which the level build swaps for M_DNI_Mirror)")
def f(m):
    hw, hh = MR_W / 2, MR_H / 2
    bx(m, (-4, 0, 0), (3, MR_W - 40, MR_H - 40), "M_Glass_Mirror", None, ("cell", GREY) if False else None)
    bx(m, (-10, 0, 0), (6, MR_W + 10, MR_H + 10), BR)                                            # back plate
    for s in (-1, 1):
        bx(m, (0, 0, s * (hh + 6)), (16, MR_W + 30, 26), BR); bx(m, (0, s * (hw + 6), 0), (16, 26, MR_H + 30), BR)
        bx(m, (4, 0, s * (hh - 14)), (8, MR_W - 10, 8), BR); bx(m, (4, s * (hw - 14), 0), (8, 8, MR_H - 10), BR)
        for t in (-1, 1): blob(m, (4, s * (hw + 6), t * (hh + 6)), (16, 24, 24), BR, None, 12, 6)          # corner bosses
    for i in range(1, 12):                                                                         # studs along the frame
        y = -hw + MR_W / 12 * i; z = -hh + MR_H / 12 * i
        for s in (-1, 1): blob(m, (9, y, s * (hh + 6)), (4, 6, 6), BR, None, 8, 4); blob(m, (9, s * (hw + 6), z), (4, 6, 6), BR, None, 8, 4)
    for k in range(-6, 7):                                                                         # sunburst crown above the frame
        q = math.radians(k * 12); d = np.array([0, math.sin(q), math.cos(q)]); c0 = np.array([2, 0, hh + 24]); L = 70 + 40 * (1 - abs(k) / 6)
        beam(m, c0 + d * 30, c0 + d * (30 + L), 10 if k % 2 == 0 else 6, 6, BR, up=(1, 0, 0))
    blob(m, (6, 0, hh + 24), (14, 40, 22), BR, None, 14, 7)
    blob(m, (10, 0, hh + 24), (8, 22, 14), P, YELLOW, 12, 6)                                       # a golden cabochon
    for s in (-1, 1): cyl(m, (-8, s * (hw + 20), 0), (-8, s * (hw + 52), 0), 15, BR, 14)           # trunnions
    for s in (-1, 1): beam(m, (-6, s * (hw - 40), -hh - 4), (-6, s * (hw - 40), -hh - 26), 12, 12, M)


@asset("SM_Home_MirrorGlint", "centre; a 1200 x 1200 plane in the YZ plane facing +X, for a camera-facing sun flare (M_DNI_Sun). Orient it to the camera in code", "none", .1, 1, kind="fx")
def f(m):
    V = [(0, -600, -600), (0, 600, -600), (0, 600, 600), (0, -600, 600)]
    m.add(V, [[0, 1, 2, 3], [3, 2, 1, 0]], SUNM, [[(0, 0), (1, 0), (1, 1), (0, 1)], [(0, 1), (1, 1), (1, 0), (0, 0)]], False)


@asset("SM_Home_PerfectMirror_Stand", "floor centre of the stand; glass pivot is at (0,0,300). Two brass-capped timber posts on a stone plinth", "simple", .8, 1)
def f(m):
    hw = MR_W / 2
    bx(m, (0, 0, 14), (140, 780, 28), ROCK)                                                       # plinth
    bx(m, (0, 0, 34), (110, 740, 12), ROCK)
    for s in (-1, 1):
        beam(m, (-10, s * (hw + 52), 20), (-10, s * (hw + 52), 296), 40, 40, W)
        beam(m, (-10, s * (hw + 150), 24), (-10, s * (hw + 60), 230), 22, 22, W)
        cyl(m, (-12, s * (hw + 52), 290), (-12, s * (hw + 52), 322), 28, BR, 16); blob(m, (-12, s * (hw + 52), 328), (22, 22, 20), BR, None, 14, 6)
        cyl(m, (-10, s * (hw + 30), 300), (-10, s * (hw + 70), 300), 18, BR, 14)
        for z in (80, 150): cyl(m, (-10, s * (hw + 52), z), (-10, s * (hw + 52), z + 10), 26, BR, 16)
    cyl(m, (60, 0, 38), (60, 0, 80), 14, BR, 12); blob(m, (60, 0, 84), (12, 12, 8), BR, None, 10, 5)      # a little tilt crank on the plinth
    pb(m, (30, 0, 44), (30, 60, 4), YELLOW) if False else None


# ================================================================ OUTSIDE
@asset("SM_Home_Outside_Ground", "centre of the grassy plateau top (z=0). 2600 x 2600, 80 deep; the tunnel mouth is cut by WORLD, so place this beside it", "simple", .5, 1,
       note="Grass, low stone wall, path, flowers, three trees")
def f(m):
    rng = np.random.default_rng(3)
    for i in range(16):
        a = 2 * math.pi * i / 16; d = np.array([math.cos(a), math.sin(a), 0]); blob(m, d * 1180 + [0, 0, -40], (230, 230, 50), GRASS, None, 12, 5)
    bx(m, (0, 0, -36), (2500, 2500, 72), GRASS)
    bx(m, (0, 0, -60), (2400, 2400, 40), "M_Dirt")
    for i in range(40):                                                                           # tufts and flowers
        x, y = rng.uniform(-1100, 1100, 2); h = rng.uniform(8, 22)
        for a in range(3): d = rot(120 * a + rng.uniform(0, 60))[:, 0]; beam(m, (x, y, 0), (x, y, 0) + d * 5 + [0, 0, h], 2.6, 1.2, "M_Leaf")
        if i % 4 == 0: blob(m, (x + 3, y, h + 2), (3, 3, 2.4), P, (YELLOW, PINK, CREAM, RED)[i // 4 % 4], 8, 4)
    for i in range(10):                                                                           # a low stone wall along the back
        bx(m, (-460 + 100 * i if False else 560, -450 + 100 * i, 20), (26, 96, 40), ROCK)
    for i, (x, y) in enumerate(((900, -700), (1000, 600), (-700, 1000))):                          # trees
        cyl(m, (x, y, 0), (x, y, 150), 14, W, 10, r2=9)
        for k in range(5): blob(m, (x + (k % 2 - .5) * 70, y + (k // 2 - 1) * 50, 210 + k * 12), (95, 95, 75), "M_Leaf", None, 12, 6)
    for i in range(18): bx(m, (-100 + 20 * i, 30 * math.sin(i / 3), 1.5), (34, 36, 3), ROCK, rot(i * 17))     # stepping stones


@asset("SM_Home_Outside_Sky", "centre of the sky dome at the mirror stand's height; radius 9000, inside faces visible, upper half", "none", .1, 1, kind="sky",
       note="Gradient plus soft clouds. It reads as bright only when its material is emissive: ask for M_HomeSky -> an unlit emissive material")
def f(m):
    R, n, k = 9000, 24, 8; V, F, U = [], [], []
    for i in range(k + 1):
        a = math.pi / 2 * i / k - .05
        for j in range(n):
            q = 2 * math.pi * j / n; V.append([R * math.cos(a) * math.cos(q), R * math.cos(a) * math.sin(q), R * math.sin(a)])
    for i in range(k):
        for j in range(n):
            j2 = (j + 1) % n; F.append([i * n + j, (i + 1) * n + j, (i + 1) * n + j2, i * n + j2]); U.append([(j / n, i / k * .5), (j / n, (i + 1) / k * .5), ((j + 1) / n, (i + 1) / k * .5), ((j + 1) / n, i / k * .5)])
    m.add(V, F, HSKY, U, True)
    rng = np.random.default_rng(5)
    for i in range(14):                                                                            # clouds
        a = rng.uniform(0, 2 * math.pi); e = rng.uniform(.12, .5); c = np.array([math.cos(a) * math.cos(e), math.sin(a) * math.cos(e), math.sin(e)]) * 8300
        for q in range(4): blob(m, c + rng.uniform(-300, 300, 3) * [1, 1, .25], (rng.uniform(300, 520),) * 2 + (110,), P, CREAM, 8, 4, rot(math.degrees(a)))


@asset("SM_Home_Outside_Town", "centre of the cluster at ground level. Seven little houses, a chimney each, ~40 m away; place beyond the plateau edge, lower", "none", .5, 1,
       note="Just roofs and a church spire seen over the edge: a glimpse of the village")
def f(m):
    rng = np.random.default_rng(9)
    spots = [(0, 0), (1, 700), (-1, 1300), (800, 300), (-700, 600), (900, 1100), (-900, -300), (400, -600)]
    for i, (x, y) in enumerate(spots):
        w, d, h = rng.uniform(380, 520), rng.uniform(300, 420), rng.uniform(260, 340); yaw = rng.uniform(-20, 20); R = rot(yaw); c = np.array([x * 1.0, y * 1.0, 0])
        bx(m, c + [0, 0, h / 2], (w, d, h), VILL, R)
        col = (RED, ORANGE, TEAL, RED, ORANGE, RED, TEAL, ORANGE)[i]
        for s in (-1, 1): beam(m, c + R @ [0, s * (d / 2 + 30), h - 20], c + R @ [0, 0, h + 140], w + 70, 12, P, col, up=(1, 0, 0)) if False else None
        # pitched roof: two slabs
        for s in (-1, 1):
            A = c + R @ np.array([-w / 2 - 25, s * (d / 2 + 25), h - 10]); B = c + R @ np.array([w / 2 + 25, s * (d / 2 + 25), h - 10])
            C2 = c + R @ np.array([w / 2 + 25, 0, h + 130]); D = c + R @ np.array([-w / 2 - 25, 0, h + 130])
            sheet(m, A, B, C2, D, 1, 1, P, 0, 14, uv=col)
        bx(m, c + R @ np.array([w * .25, d * .15, h + 150]), (46, 46, 120), VILL, R); bx(m, c + R @ np.array([w * .25, d * .15, h + 214]), (60, 60, 14), ROCK, R)
        for wy in (-1, 1): pb(m, c + R @ np.array([w / 2 + 1.5, wy * 80, h * .55]), (3, 70, 90), YELLOW, R)
    c = np.array([-300, -1200, 0.])                                                                # church spire
    bx(m, c + [0, 0, 220], (260, 260, 440), VILL); beam(m, c + [0, 0, 440], c + [0, 0, 880], 150, 150, P, RED) if False else None
    lathe(m, [(.1, 880), (150, 440), (.1, 440)], P, 4, c=c, R=rot(45), uv=("cell", RED)); lathe(m, [(.1, 880), (150, 440)], P, 4, c=c, R=rot(45), uv=("cell", RED))
    blob(m, c + [0, 0, 900], (14, 14, 14), BR, None, 8, 4)


# ================================================================ CAT
def cat_fur(m, c, r, n=28, k=16, R=None): blob(m, c, r, FUR, "fur", n, k, R)


def earcone(m, base, r, h, tilt, mat_, uv=None, flat=.55, n=14, k=6):
    """A short, rounded ear: a squashed cone. tilt = (roll about X in degrees, pitch about Y in degrees)."""
    V = []; Rm = rot(0, tilt[1], tilt[0])
    for i in range(k + 1):
        t = i / k; rad = r * (1 - t ** 1.6) + .35 * t * (1 - t)
        for j in range(n):
            q = 2 * math.pi * j / n; V.append([rad * math.cos(q) * flat, rad * math.sin(q), h * t])
    V = np.array(V) @ Rm.T + np.array(base, float); F, U = [], []
    for i in range(k):
        for j in range(n):
            j2 = (j + 1) % n; F.append([i * n + j, i * n + j2, (i + 1) * n + j2, (i + 1) * n + j])
            U.append(cell(uv, 4) if uv is not None else [(j / n, .5 + i / k * .1), ((j + 1) / n, .5 + i / k * .1), ((j + 1) / n, .5 + (i + 1) / k * .1), (j / n, .5 + (i + 1) / k * .1)])
    F.append(list(range(n))[::-1]); U.append(cell(uv, n) if uv is not None else [(0, .5)] * n)
    m.add(V, F, mat_, U, True)


@asset("SM_Home_Cat_Body", "floor under the cat's belly centre; faces +X; chubby loaf 64 long, 40 wide, 34 tall. Head joint (24,0,24), tail joint (-24,0,14)", "none", .1, 1,
       note="Static; ADNICaveCat moves the parts. Cream belly, chest and paws; soft ginger tabby bands")
def f(m):
    cat_fur(m, (0, 0, 17), (28, 20, 17)); cat_fur(m, (-9, 0, 17), (24, 20.5, 17.5))                   # round loaf
    for s in (-1, 1): cat_fur(m, (-13, s * 12, 9.5), (12, 8.5, 9.5), 20, 12)                          # haunches
    blob(m, (19, 0, 11), (10, 11, 10), P, CREAM, 24, 14)                                               # cream bib
    for s in (-1, 1): blob(m, (24, s * 8, 3.4), (8, 5.2, 3.6), P, CREAM, 24, 14)                       # front paws
    for s in (-1, 1): blob(m, (-17, s * 15, 2.6), (7, 4.2, 2.8), P, CREAM, 20, 12)                       # back paws


@asset("SM_Home_Cat_Head", "head centre; faces +X; 30 wide, big and round", "none", .1, 1)
def f(m):
    cat_fur(m, (0, 0, 0), (13.5, 16, 12.5), 28, 16)
    for s in (-1, 1):
        earcone(m, (-3, s * 8.6, 3.2), 8.8, 10.5, (s * 14, -4), FUR, None, .6, 18, 8)                                   # short rounded ears
        earcone(m, (-1.4, s * 8.4, 3.6), 6.0, 8.2, (s * 14, -4), P, PINK, .5, 16, 6)                              # pink insides
    for s in (-1, 1): blob(m, (10.2, s * 4.6, -3.8), (4.8, 5.6, 4.2), P, CREAM, 24, 14)                 # muzzle puffs
    blob(m, (13, 0, -.4), (1.7, 2.4, 1.5), P, PINK, 10, 6)                                             # tiny pink nose
    for s in (-1, 1):
        for a in (-8, 8): pt(m, [(11.5, s * 6, -3.4), (12.6, s * 11, -3.4 + a * .08), (11.8, s * 15, -3.4 + a * .2)], .16, CREAM, 4)    # subtle whiskers


@asset("SM_Home_Cat_Eyes", "head centre (same as the head); scale Z to blink or close", "none", .05, 1)
def f(m):
    for s in (-1, 1):
        blob(m, (11.4, s * 6.4, 2.6), (2.6, 3.5, 4.4), P, RUBBER, 16, 10)                                # big dark eye
        blob(m, (13.4, s * 5.4, 4.5), (.7, 1.2, 1.5), P, CREAM, 8, 5)                                  # white highlight
        blob(m, (13.1, s * 7.4, 1.4), (.45, .7, .7), P, CREAM, 6, 4)


@asset("SM_Home_Cat_Tail", "tail joint; leaves toward -X curling to -Y (nap yaw about 145 wraps it round the body); 42 long, thick and fluffy, cream tip", "none", .1, 1)
def f(m):
    pts = [(0, 0, 0), (-10, -3, 1.5), (-20, -10, 3), (-27, -21, 4.5), (-28, -33, 5.5), (-22, -43, 6), (-10, -50, 6)]
    tube(m, pts, [6.0, 6.5, 6.4, 5.9, 5.2, 4.3, 3.4], FUR, 14, caps=False)
    blob(m, pts[-1], (4.2, 4.2, 4.2), P, CREAM, 16, 10)


@asset("SM_Home_Moth", "centre of the body; wingspan 8 along Y; scale Y 0.3..1 for the flap", "none", .05, 1)
def f(m):
    blob(m, (0, 0, 0), (1.6, .8, .8), P, CREAM, 6, 3)
    for s in (-1, 1): sheet(m, (-1, s * .5, 0), (2.4, s * .5, 0), (1.6, s * 4, 0), (-2.4, s * 4.2, 0), 1, 1, P, 0, .15, uv=CREAM)


# ================================================================ WALL DRESSING (grows along +Z from the wall)
def rnd(seed): return np.random.default_rng(seed)


def moss(m, seed, n, size):
    r = rnd(seed)
    for i in range(n):
        a = r.uniform(0, 2 * math.pi); d = r.uniform(0, size); c = np.array([math.cos(a) * d, math.sin(a) * d, 0])
        blob(m, c + [0, 0, .6], (r.uniform(12, 28) * size / 50, r.uniform(12, 28) * size / 50, r.uniform(1.4, 3.0)), MOSS, None, 10, 4)
    for i in range(n // 2):
        a = r.uniform(0, 2 * math.pi); d = r.uniform(0, size * .8); c = np.array([math.cos(a) * d, math.sin(a) * d, 4])
        for b in range(3): dd = rot(r.uniform(0, 360))[:, 0]; beam(m, c, c + dd * 2 + [0, 0, r.uniform(3, 5)], 1.1, .7, "M_Leaf")


@asset("SM_Home_Moss_A", "wall contact centre; +Z is away from the wall; 90 across, 6 deep", "none", .1, 1)
def f(m): moss(m, 1, 9, 40)
@asset("SM_Home_Moss_B", "wall contact centre; +Z away from the wall; 140 across", "none", .1, 1)
def f(m): moss(m, 2, 14, 62)
@asset("SM_Home_Moss_C", "wall contact centre; +Z away from the wall; 50 across", "none", .1, 1)
def f(m): moss(m, 3, 5, 22)


def roots(m, seed, nst, length):
    r = rnd(seed)
    for i in range(nst):
        a = r.uniform(0, 2 * math.pi); d = r.uniform(0, 14); L = length * r.uniform(.6, 1); s = r.uniform(-1, 1, 2) * 10
        pts = [(math.cos(a) * d + s[0] * (t / 6) ** 2 * 0, math.sin(a) * d, t * L / 6) for t in range(7)]
        pts = [(p[0] + s[0] * (t / 6) ** 2, p[1] + s[1] * (t / 6) ** 2, p[2] + (4 * math.sin(t * .9 + i) if t else 0) * 0) for t, p in enumerate(pts)]
        tube(m, pts, [3.4 - .45 * t * (1.6 / 1.5) + (0 if t else .6) for t in range(7)] if False else [max(.5, 3.2 - .45 * t) for t in range(7)], W, 6, caps=False)
        for q in range(3):
            t = r.integers(2, 5); p = np.array(pts[t]); dd = rot(r.uniform(0, 360))[:, 0]
            tube(m, [p, p + dd * 8 + [0, 0, 6], p + dd * 12 + [0, 0, 14]], [1.0, .7, .35], W, 5, caps=False)
    blob(m, (0, 0, 2), (16, 16, 4), MOSS, None, 8, 3)


@asset("SM_Home_Roots_A", "ceiling contact; hangs along +Z when +Z points down from the ceiling; 150 long", "none", .1, 1)
def f(m): roots(m, 1, 6, 150)
@asset("SM_Home_Roots_B", "ceiling contact; 90 long", "none", .1, 1)
def f(m): roots(m, 2, 4, 90)


def glowcaps(m, seed, n, size):
    r = rnd(seed)
    for i in range(n):
        a = r.uniform(0, 2 * math.pi); d = r.uniform(0, size) * (1 if i else 0); x, y = math.cos(a) * d, math.sin(a) * d
        h = r.uniform(10, 28) * (1.4 if i == 0 else 1); cr = r.uniform(7, 14) * (1.3 if i == 0 else 1); lean = r.uniform(-4, 4, 2)
        tube(m, [(x, y, 0), (x + lean[0] * .4, y + lean[1] * .4, h / 2), (x + lean[0], y + lean[1], h)], [1.9, 1.4, 1.2], P, 7, ("cell", CREAM))
        blob(m, (x + lean[0], y + lean[1], h + cr * .2), (cr, cr, cr * .62), GLOW, None, 12, 6)
        blob(m, (x + lean[0], y + lean[1], h - cr * .08), (cr * .9, cr * .9, cr * .12), P, YELLOW, 10, 3) if False else None
    blob(m, (0, 0, 0), (size * 1.2, size * 1.2, 2.5), MOSS, None, 8, 3)


@asset("SM_Home_Glowcap_A", "wall contact; cluster of five, 40 across, up to 28 tall (+Z out of the wall)", "none", .1, 1)
def f(m): glowcaps(m, 1, 7, 26)
@asset("SM_Home_Glowcap_B", "wall contact; cluster of eight, 70 across", "none", .1, 1)
def f(m): glowcaps(m, 2, 12, 42)
@asset("SM_Home_Glowcap_C", "wall contact; a pair", "none", .1, 1)
def f(m): glowcaps(m, 3, 5, 20)


def crystals(m, seed, n, size):
    r = rnd(seed)
    blob(m, (0, 0, 1), (size * .7, size * .7, 4), ROCK, None, 8, 3)
    for i in range(n):
        a = r.uniform(0, 2 * math.pi); d = r.uniform(0, size * .6) * (1 if i else 0); c = np.array([math.cos(a) * d, math.sin(a) * d, 0])
        tilt = r.uniform(-.55, .55, 2); ax = np.array([tilt[0], tilt[1], 1.]); ax /= np.linalg.norm(ax); h = r.uniform(.5, 1) * size * (1.5 if i == 0 else 1); w = h * .17
        u, v, t = frame(ax); V = []
        for q in range(6): ang = math.pi / 3 * q; V.append(c + w * (math.cos(ang) * u + math.sin(ang) * v))
        for q in range(6): ang = math.pi / 3 * q; V.append(c + t * h * .72 + w * (math.cos(ang) * u + math.sin(ang) * v))
        V.append(c + t * h)
        F = [[q, (q + 1) % 6, 6 + (q + 1) % 6, 6 + q] for q in range(6)] + [[6 + q, 6 + (q + 1) % 6, 12] for q in range(6)] + [[5, 4, 3, 2, 1, 0]]
        m.add(V, F, CRY, [[(.1 * q, .1), (.1 * q + .1, .1), (.1 * q + .1, .9), (.1 * q, .9)] for q in range(6)] + [[(.3, .9), (.7, .9), (.5, 1)] for q in range(6)] + [[(.1, .1)] * 6], False)


@asset("SM_Home_Crystal_A", "wall contact; cluster of five crystals, 60 tall (+Z out of the wall)", "none", .1, 1)
def f(m): crystals(m, 1, 6, 44)
@asset("SM_Home_Crystal_B", "wall contact; cluster of three, 36 tall", "none", .1, 1)
def f(m): crystals(m, 2, 4, 30)
@asset("SM_Home_Crystal_C", "wall contact; one vein of seven, 90 tall", "none", .1, 1)
def f(m): crystals(m, 3, 8, 64)


# ================================================================ TUNNEL, RAMP, COZY TOUCHES
@asset("SM_Home_TunnelFrame", "middle of the tunnel floor; the frame stands in the YZ plane (depth along X, 36 thick), spans y +-300, 560 high at the crown. Place with the layout's pitch -30, yaw 180", "none", .8, 1,
       note="Old timber arch frame with a hung lantern at the crown; the glass slot is M_Hollow_Lantern")
def f(m):
    for s in (-1, 1):
        wb(m, (0, s * 288, 190), (34, 26, 380)); bx(m, (0, s * 288, 3), (46, 38, 6), ROCK)       # posts
        beam(m, (0, s * 288, 40), (0, s * 255, 150), 22, 12, W) if False else None
        beam(m, (0, s * 270, 90), (0, s * 190, 210), 14, 12, W)                                    # knee braces
    R = 296; zc = 560 - R * 1.0                                                                    # crown arc: radius ~ half span, centred below
    pts = [(0, 288 * math.sin(math.radians(a_)), 380 + (560 - 380) * math.cos(math.radians(a_)) ** 1.3 if False else 0) for a_ in ()]
    arc_pts = [np.array([0, -288 + 576 * t / 10, 376 + 184 * math.sin(math.pi * t / 10) ** .9]) for t in range(11)]
    for p0, p1 in zip(arc_pts[:-1], arc_pts[1:]): beam(m, p0, p1, 30, 24, W)                       # arch segments
    wb(m, (0, 0, 470), (24, 380, 18))                                                              # collar beam
    for s in (-1, 1): bx(m, (0, s * 120, 470), (28, 10, 24), W) if False else None
    for t in (2, 5, 8): pb(m, tuple(arc_pts[t] + [0, 0, 14]), (38, 6, 5), CHAR) if False else None
    for s in (-1, 1): pb(m, (0, s * 288, 120), (38, 28, 6), CHAR); pb(m, (0, s * 288, 300), (38, 28, 6), CHAR)   # iron straps
    pt(m, [(0, 0, 470), (0, 0, 455)], 1.3, CHAR, 5); lamp(m, (0, 0, 456))


@asset("SM_Home_ParapetLamp", "base centre; stands on the top of a ramp parapet post; 46 tall; glass is M_Hollow_Lantern", "none", .4, 1)
def f(m):
    cyl(m, (0, 0, 0), (0, 0, 8), 9, ROCK, 12); cyl(m, (0, 0, 8), (0, 0, 16), 6, P, 10, ("cell", CHAR))
    pt(m, arc((0, 0, 16), (1, 0, 0), (0, 0, 1), 0.1, 0, 360, 4), .1, CHAR, 4) if False else None
    lathe(m, [(7, 16), (8, 17), (5, 20)], P, 10, uv=("cell", CHAR))
    for a in (45, 135, 225, 315): d = rot(a)[:, 0]; pt(m, [d * 6 + [0, 0, 20], d * 6.4 + [0, 0, 36]], .8, CHAR, 6)
    lathe(m, [(6.2, 20), (6.6, 28), (6.0, 36)], LANTG, 10)
    lathe(m, [(5, 36), (6.8, 36), (3, 41), (.1, 43)], P, 10, uv=("cell", CHAR)); blob(m, (0, 0, 28), (2.6, 2.6, 4.2), P, YELLOW, 8, 5)


@asset("SM_Home_Woodpile", "floor centre; stacked firewood leaning on a wall at local +X; 100 long (Y), 44 deep, 70 tall", "simple", .3, 1)
def f(m):
    r = 6.6; rows = ((0, 7), (1, 6), (2, 5), (3, 4), (4, 3))
    for zi, nlog in rows:
        for i in range(nlog):
            y = (i - (nlog - 1) / 2) * 14.2; z = r + zi * 12.2
            cyl(m, (-16, y, z), (16, y, z), r - .3 + (i % 2) * .3, W, 12)
            cyl(m, (-16.3, y, z), (-15.6, y, z), r - 1.3, P, 12, ("cell", CREAM)) if False else None
    for s in (-1, 1): wb(m, (-20, s * 50, 24), (5, 5, 48)); wb(m, (20, s * 50, 24), (5, 5, 48))      # stakes
    for i in range(5): wb(m, (-8 - 4 * i, 40 + 0 * i, 8), (3, 3, 3)) if False else None
    cyl(m, (-30, 30, 5), (-26, 30, 5), 4, W, 8); bx(m, (-26, 40, 6), (10, 3, 3), M) if False else None


@asset("SM_Home_WashingLine", "floor centre between two poles; the line runs along Y, 240 long; cloths hang from it; poles 190 tall", "none", .3, 1)
def f(m):
    for s in (-1, 1): wb(m, (0, s * 120, 95), (8, 8, 190)); bx(m, (0, s * 120, 3), (18, 18, 6), ROCK); blob(m, (0, s * 120, 191), (5, 5, 3), W, None, 6, 3)
    sag = [(0, -120 + 240 * t / 12, 182 - 14 * math.sin(math.pi * t / 12)) for t in range(13)]
    pt(m, sag, .6, CARD, 5)
    cols = (RED, CREAM, TEAL, YELLOW, PINK)
    for i, y in enumerate((-85, -48, -8, 34, 76)):
        z = 182 - 14 * math.sin(math.pi * (y + 120) / 240); w = (26, 20, 30, 18, 24)[i]; h = (34, 26, 40, 22, 30)[i]
        sheet(m, (0, y - w / 2, z), (0, y + w / 2, z), (0, y + w / 2, z - h), (0, y - w / 2, z - h), 3, 3, P, 2.5, 1.2, uv=cols[i])
        pb(m, (0, y - w / 3, z + .6), (3, 3.2, 3.2), CHAR); pb(m, (0, y + w / 3, z + .6), (3, 3.2, 3.2), CHAR)


@asset("SM_Home_Doormat", "floor centre; 90 x 55, 3 tall, faces -X. Coir mat with a red border", "none", .3, 1)
def f(m):
    bx(m, (0, 0, 1.2), (55, 90, 2.4), P, None, ("cell", CARD)); bx(m, (0, 0, 2.6), (47, 82, 1.2), P, None, ("cell", RED)); bx(m, (0, 0, 3.0), (40, 74, 1), P, None, ("cell", CARD))
    for i in range(5): bx(m, (-12 + 6 * i, 0, 3.7), (1.4, 60, .6), P, None, ("cell", CREAM))


@asset("SM_Home_FernPot", "floor centre; clay pot 34 tall with a fern 70 tall", "simple", .3, 1)
def f(m):
    lathe(m, [(.1, 0), (10, 0), (12, 3), (15, 26), (17, 32), (15, 34), (12, 31), (.1, 31)], P, 16, uv=("cell", ORANGE))
    lathe(m, [(15.2, 31), (17.2, 32), (17.4, 35), (15, 36)], P, 16, uv=("cell", RED)); blob(m, (0, 0, 31), (13, 13, 3), "M_Dirt", None, 10, 4)
    rng = np.random.default_rng(4)
    for i in range(14):
        a = i * 25.7; d = rot(a)[:, 0]; L = rng.uniform(34, 52)
        p = [np.array([0, 0, 32]) + d * 2, np.array([0, 0, 32]) + d * (L * .45) + [0, 0, L * .45], np.array([0, 0, 32]) + d * (L * .85) + [0, 0, L * .5 - 6]]
        tube(m, p, [1.3, .9, .35], "M_Leaf", 5, caps=False)
        for q in range(5): blob(m, p[1] + (p[2] - p[1]) * q / 4.5 + [0, 0, 0], (3.4, 1.2, .35), "M_Leaf", None, 6, 3, rot(a))


@asset("SM_Home_Deck", "floor centre; 770 (X) x 780 (Y), top at z=6. A warm plank deck under the hut and its yard", "simple", .4, 1)
def f(m):
    for i in range(39): wb(m, (0, -390 + 10 + 20 * i, 3 - .2 * (i % 3)), (770, 19.2, 6))
    for s_ in (-1, 1): wb(m, (s_ * 380, 0, 5), (12, 780, 8)); wb(m, (0, s_ * 385, 5), (770, 12, 8))
    for x in (-260, 0, 260): wb(m, (x, 0, -1), (14, 780, 4))


@asset("SM_Home_Crate", "floor centre; 60 cube slatted crate with a rope handle", "simple", .4, 1)
def f(m):
    for sx in (-1, 1):
        for sy in (-1, 1): wb(m, (sx * 27, sy * 27, 30), (6, 6, 60))
    for z in (10, 30, 50):
        for s_ in (-1, 1): wb(m, (0, s_ * 29, z), (54, 3, 16)); wb(m, (s_ * 29, 0, z), (3, 54, 16))
    wb(m, (0, 0, 2), (54, 54, 4)); pt(m, [(30, -10, 38), (36, 0, 40), (30, 10, 38)], 1.2, CARD, 5)
    pb(m, (30.2, 0, 22), (.8, 16, 12), CREAM)


@asset("SM_Home_Barrel", "floor centre; barrel 82 tall, 56 across", "simple", .4, 1)
def f(m):
    lathe(m, [(.1, 0), (22, 0), (27, 16), (28, 41), (27, 66), (22, 82), (.1, 82)], W, 18)
    for z in (10, 30, 52, 72):
        r_ = 22.5 + 5.2 * math.sin(math.pi * z / 82); pt(m, arc((0, 0, z), (1, 0, 0), (0, 1, 0), r_ + .6, 0, 360, 25), 1.3, CHAR, 6, caps=False)
    lathe(m, [(.1, 82), (21, 82), (21, 83.4), (.1, 83.4)], W, 18)


# ================================================================ FENCE
@asset("SM_Home_FenceSeg", "segment centre on the floor; runs along Y, 100 long, 62 tall; both end posts are inside the segment", "simple", .5, 1,
       note="The home zone's visible edge. Instance it round the zone rectangle (ADNIHome does)")
def f(m):
    for s in (-1, 1): wb(m, (0, s * 46, 31), (9, 9, 62)); blob(m, (0, s * 46, 63), (6, 6, 3), W, None, 6, 3)
    for z in (22, 46): beam(m, (0, -46, z), (0, 46, z), 5, 4, W)
    pt(m, [(5, -46, 54), (6, -20, 48), (6, 20, 48), (5, 46, 54)], 1.1, CARD, 6)                      # sagging rope
    blob(m, (0, 0, 56), (4, 3, 3), P, RED, 6, 3) if False else None
    pb(m, (0, 30, 36), (3, 10, 6), YELLOW) if False else None


@asset("SM_Home_FenceCurb", "segment centre; 100 long (Y), 18 wide, 10 tall; a flat stone curb for edges where a fence would block belts", "simple", .5, 1)
def f(m):
    bx(m, (0, 0, 5), (98, 18, 10), ROCK); bx(m, (0, 0, 10.4), (60, 8, 1.6), P if False else MOSS)


# ================================================================ main
def main():
    reset()
    for n, (fn, piv, colr, bev, seg, kind, note) in HREG.items():
        if A and not any(a.lower() in n.lower() for a in A): continue
        if n == "SM_Home_Hut":                                                    # CRAFT: the timber hut has its own builder (hut.py)
            sys.path.insert(0, HERE); import hut; export(hut.build(n), kind, piv, colr, note); continue
        m = MB(); fn(m); ob = m.build(n, weighted=False); import bmesh
        bm = bmesh.new(); bm.from_mesh(ob.data); bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=.00005); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(ob.data); bm.free()
        finish(ob, bev, seg)
        if m.late: lt = m.late.build(n + "_text", weighted=False); outward(lt); join(ob, lt)
        export(ob, kind, piv, colr, note)


if __name__ == "__main__":
    main()
