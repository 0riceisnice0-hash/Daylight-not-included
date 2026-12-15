"""Ravine slope and village seen through the opening. Forced perspective: ridge about 100 m out, houses at about 2/3 size.
The skyline climbs from left to right, so the start sees the low houses and the mirror sees the ridge, with the sun line clear between."""
import os, sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
V_ = "M_Village"; RIDGE = 10000.
SKY_AZ, SKY_EL = [-60, -38, -27.5, -24.6, -22, -20, -17, -14, -12, -9, 0, 12, 40], [9, 20, 25.2, 24.6, 14.6, 15.8, 18.2, 22.4, 24.8, 28.0, 33, 35, 36]
CREAMW, WHITE, PINKW, TERRA, REDR, SLATE, GLASSW, TEALD, WOODV, STONE, PATH, TRUNK, LEAF1, LEAF2, CLOCK, YELW = range(16)


def ground(az, r):
    """Terrain height in Unreal cm at azimuth az (deg) and distance r (cm) from the opening."""
    top = 560 + RIDGE * math.tan(math.radians(np.interp(az, SKY_AZ, SKY_EL))); t = (r - 1300) / (RIDGE - 1300)
    if t < 0: return 60 + 290 * max(0, 1 - (r - 220) / 900) ** 1.5
    if t > 1: return top - 250 * (t - 1) * 4
    s = t * 7 + .3 * math.sin(az * .5); f = s - math.floor(s); ter = (math.floor(s) + np.clip((f - .62) / .38, 0, 1) - .3 * math.sin(az * .5)) / 7      # terraces
    return 60 + (top - 60) * min(1, max(0, .55 * t + .45 * ter))


def pos(az, r, dz=0): a = math.radians(az); return np.array([OPENING[0] + r * math.cos(a), OPENING[1] + r * math.sin(a), ground(az, r) + dz])


def terrain(m):
    az = np.concatenate([np.arange(-60, -30, 4), np.arange(-30, -4, .9), np.arange(-4, 41, 4)]); rr = np.concatenate([np.linspace(220, 1300, 8), np.linspace(1500, RIDGE, 54), [RIDGE * 1.04, RIDGE * 1.12, RIDGE * 1.25]]); rng = np.random.default_rng(8)
    V = np.array([pos(a, r) + [0, 0, rng.uniform(-1, 1) * min(45, r * .007)] for a in az for r in rr]); n = len(rr); F, G = [], []
    for i in range(len(az) - 1):
        for j in range(n - 1):
            f = [i * n + j, i * n + j + 1, (i + 1) * n + j + 1, (i + 1) * n + j][::-1]; e1, e2 = V[f[1]] - V[f[0]], V[f[2]] - V[f[0]]; N = np.cross(e1, e2); steep = abs(N[2]) / np.linalg.norm(N); (G if steep < .70 and rng.random() < .85 else F).append(f)
    for L, mt, s in ((F, "M_Grass", 900), (G, "M_Rock", 900)):
        m.add(V, L, mt, [[(V[k][0] / s, V[k][1] / s) if mt == "M_Grass" else (V[k][1] / s, V[k][2] / s) for k in f] for f in L], True)


def house(m, az, r, w, d, h, rh, wall, roof, turn=0, chimney=True, rng=None):
    c = pos(az, r); R = rot(az + 180 + turn); b = lambda p: np.array(p, float) @ R.T + c                # local +X faces the cave
    box(m, b((0, 0, h / 2 - 100)), (d, w, h + 200), V_, R, ("cell", wall)); o = 38
    gable = bool(int(abs(az) * 10) % 2)
    P = [[d / 2, -w / 2, h], [d / 2, w / 2, h], [d / 2, 0, h + rh], [-d / 2, -w / 2, h], [-d / 2, w / 2, h], [-d / 2, 0, h + rh]]
    if not gable: P = [[-p[1] * d / w, p[0] * w / d, p[2]] for p in P]
    m.add([b(p) for p in P], [[0, 1, 2], [5, 4, 3], [0, 3, 4, 1]], V_, [cell(wall, 3), cell(wall, 3), cell(wall, 4)])
    L, S = (d, w) if gable else (w, d); Rr = R if gable else R @ rot(90)
    for s in (-1, 1):
        sl = math.hypot(S / 2, rh); ang = math.degrees(math.atan2(rh, S / 2)); n = sl + o
        cc = Rr @ np.array([0, s * (S / 4 + o / 2 * math.cos(math.radians(ang)) * .5), h + rh / 2 - o / 2 * math.sin(math.radians(ang)) * .5 + 16]); box(m, cc + c, (L + 2 * o, n, 26), V_, Rr @ rot(0, 0, -s * ang), ("cell", roof))
    if chimney: box(m, b((-d * .12, w * .24, h + rh * .9)), (55, 55, rh * 1.1), V_, R, ("cell", STONE)); box(m, b((-d * .12, w * .24, h + rh * 1.45)), (72, 72, 18), V_, R, ("cell", TERRA))
    k = 3 if w > 430 else 2
    for row in range(1 if h < 330 else 2):
        for i in range(k):
            y = (i - (k - 1) / 2) * w / k; z = h * (.62 if h < 330 else .30 + .45 * row)
            if row == 0 and i == k // 2: box(m, b((d / 2 + 4, y, 95)), (16, 84, 190), V_, R, ("cell", TEALD if wall != PINKW else WOODV)); continue
            box(m, b((d / 2 + 3, y, z)), (14, 88, 100), V_, R, ("cell", WHITE)); box(m, b((d / 2 + 8, y, z)), (14, 64, 76), V_, R, ("cell", GLASSW))
    for s in (-1, 1): box(m, b((0, s * (w / 2 + 3), h * .6)), (74, 14, 90), V_, R, ("cell", GLASSW))


def scaled(fn):
    def g(m, az, r, k):
        t = MB(); fn(t, az, r); c = pos(az, r)
        for v in t.v: v[:] = (c + (np.array(v) - c) * k).tolist()
        for f, mi, u, s in zip(t.f, t.m, t.uv, t.sm): m.f.append([q + len(m.v) for q in f]); m.m.append(m.slot(t.slots[mi])); m.uv.append(u); m.sm.append(s)
        m.v.extend(t.v)
    return g


@scaled
def windmill(m, az, r):
    c = pos(az, r); R = rot(az + 180 + 14); d = R[:, 0]
    lathe(m, [(170, -100), (150, 60), (105, 560), (118, 566), (118, 590)], V_, 10, c, R, ("cell", WHITE)); lathe(m, [(128, 588), (90, 680), (3, 760)], V_, 10, c, R, ("cell", REDR))
    box(m, c + d * 150 + [0, 0, 90], (14, 90, 190), V_, R, ("cell", TEALD)); h = c + d * 170 + [0, 0, 600]; cyl(m, c + [0, 0, 600], h + d * 12, 22, V_, 8, ("cell", WOODV))
    for a in (22, 112, 202, 292): S = R @ rot(0, 0, a); box(m, h + S[:, 2] * 190, (10, 12, 380), V_, S, ("cell", WOODV)); box(m, h + S[:, 2] * 215 + S[:, 1] * 34, (6, 62, 300), V_, S, ("cell", CREAMW))


@scaled
def church(m, az, r):
    house(m, az - 1.6, r, 420, 620, 340, 300, WHITE, SLATE, 24, False); c = pos(az, r); R = rot(az + 180 + 8)
    box(m, c + [0, 0, 250], (270, 270, 800), V_, R, ("cell", WHITE)); box(m, c + [0, 0, 655], (310, 310, 30), V_, R, ("cell", STONE)); lathe(m, [(205, 668), (120, 800), (48, 1040), (2, 1200)], V_, 8, c, R, ("cell", SLATE))
    d = R[:, 0]; cyl(m, c + d * 130 + [0, 0, 520], c + d * 146 + [0, 0, 520], 86, V_, 14, ("cell", WOODV)); cyl(m, c + d * 140 + [0, 0, 520], c + d * 152 + [0, 0, 520], 70, V_, 14, ("cell", CLOCK))
    for q, l in ((90, 50), (30, 36)): s = R @ rot(0, 0, q); box(m, c + d * 156 + [0, 0, 520] + s[:, 2] * l / 2, (6, 12, l), V_, s, ("cell", GLASSW))
    box(m, c + d * 138 + [0, 0, 95], (14, 110, 200), V_, R, ("cell", WOODV))


def tree(m, az, r, s, rng, kind=0):
    c = pos(az, r); cyl(m, c - [0, 0, 60], c + [0, 0, 150 * s], 22 * s, V_, 6, ("cell", TRUNK))
    if kind: 
        for k in range(3): lathe(m, [((125 - 32 * k) * s, (90 + 105 * k) * s), ((118 - 32 * k) * s, (110 + 105 * k) * s), (6 * s, (290 + 105 * k) * s)], V_, 8, c, None, ("cell", LEAF2))
        return
    for dx, dy, dz, q in ((0, 0, 250, 135), (60, 70, 200, 95), (-40, -85, 205, 100)):
        lathe(m, [(q * s * math.sin(t), q * s * -math.cos(t) * .92) for t in np.linspace(.05, math.pi - .05, 6)], V_, 9, c + np.array([dx, dy, dz]) * s, None, ("cell", LEAF1 if rng.random() < .55 else LEAF2))


def main():
    reset(); m = MB(); rng = np.random.default_rng(12); terrain(m)
    K = .62; cols = ((CREAMW, TERRA), (WHITE, REDR), (YELW, SLATE), (PINKW, TERRA), (WHITE, SLATE), (CREAMW, REDR)); i = 0
    for r, azs in ((5200, (-17.2,)), (6400, (-21.7, -18.9, -8.5)), (7900, (-20.1, -16.6, -12.6, -9.8)), (9300, (-18.4, -14.0, -11.9, -8.2)), (9800, (-16.9, -9.6, -6.2))):
        for a in azs:
            w, rf = cols[(i * 5 + 1) % 6]; tall = i % 3 == 2; i += 1
            house(m, a + rng.uniform(-.2, .2), r, K * rng.uniform(430, 540), K * 420, K * (420 if tall else 270), K * rng.uniform(220, 270), w, rf, rng.uniform(-22, 22))
    church(m, -20.6, 9500, .62); church(m, -11.2, 9500, .5); windmill(m, -23.9, 9700, .8)
    for a, r, t in ((-22.95, 9750, 0), (-25.4, 9500, 1), (-23.8, 8300, 0), (-26.9, 9700, 0), (-25.2, 7600, 0), (-23.1, 7000, 0)): house(m, a, r, K * 500, K * 420, K * (430 if t else 280), K * 250, *cols[(int(-a * 3)) % 6], 10)
    for az, r, s, k in tuple((a, b, .72 * c, d) for a, b, c, d in ((-22.5, 9300, .9, 0), (-20.3, 9500, .8, 1), (-20.1, 6500, .8, 0), (-17.9, 9300, .75, 0), (-15.6, 8300, .6, 0), (-16.2, 6600, .7, 1), (-14.6, 7300, .6, 0), (-11.8, 8700, .6, 0), (-8.2, 9000, 1, 1), (-24.6, 8000, 1, 1), (-13.9, 8500, .5, 1), (-23.2, 6100, .8, 0), (-19.6, 5200, .7, 0), (-6, 9000, 1.1, 0), (-21.9, 8700, .8, 0), (-19.2, 8800, .8, 1), (-18.4, 6500, .8, 0), (-12.5, 9300, .8, 0), (-10.8, 8600, .8, 1))): tree(m, az, r, s, rng, k)
    for a0, a1, r in ((-24.5, -19.6, 8250), (-19.4, -16, 7500), (-14, -11.2, 7300), (-13.2, -9, 9050)):                                                              # stone terrace walls and fences
        for a in np.arange(a0, a1, .55): box(m, pos(a, r, 20), (45, r * math.radians(.56), 110), V_, rot(a), ("cell", STONE))
    ob = m.build("SM_Outside", weighted=False); import bmesh
    bm = bmesh.new(); bm.from_mesh(ob.data); gi = [i for i, s in enumerate(ob.data.materials) if s.name == V_][0]; bmesh.ops.recalc_face_normals(bm, faces=[f for f in bm.faces if f.material_index == gi])
    for f in bm.faces:
        if f.material_index != gi and f.normal.z < 0: f.normal_flip()
    bm.to_mesh(ob.data); bm.free(); finish(ob); export(ob, "room", "world origin", "none", "Background only. Movable/sky lit like everything else; no collision")


if __name__ == "__main__":
    main()
