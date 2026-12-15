"""Tomato plants in four stages plus the fruit. Leaves carry a reversed copy of every face, so no two-sided material is needed."""
import os, sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
P = "M_MetalPainted"; ORANGE, YELLOW = 0, 1
FRUIT = [(-17, -10, 69), (-22, 6, 57), (-15, -18, 45), (-18, 14, 38), (15, 14, 62)]
OUTLINE = [(0, .03), (.10, .20), (.20, .33), (.22, .22), (.36, .47), (.50, .52), (.49, .33), (.66, .38), (.76, .33), (.75, .20), (.90, .12), (1, 0)]


def leaflet(m, base, d, up, L, curl, fold, width=1.):
    """Bold lobed leaflet from base along d, normal up."""
    d = d / np.linalg.norm(d); s = np.cross(d, up); s /= np.linalg.norm(s); n = np.cross(s, d); V, UV = [], []
    for t, w in OUTLINE:
        for k in (-1, 0, 1):
            x = w * k * width; tt = t * .97 if k == 0 else t
            z = -curl * tt * tt + fold * (abs(x) - 1.4 * x * x) ; V.append(base + L * (d * (tt - .12 * curl * tt ** 2) + s * x + n * z)); UV.append((.5 + .47 * k * w / .52, .02 + .96 * tt))
    F = []
    for i in range(len(OUTLINE) - 1):
        a = 3 * i; F += [[a, a + 1, a + 4, a + 3], [a + 1, a + 2, a + 5, a + 4]]
    F[-2], F[-1] = [a, a + 1, a + 4], [a + 1, a + 2, a + 4]
    F[0], F[1] = [0, 1, 4, 3], [1, 2, 5, 4]
    U = [[UV[i] for i in f] for f in F]
    m.add(V, F, "M_Leaf", U, True); m.add(np.array(V) - n * .12, [f[::-1] for f in F], "M_Leaf", [u[::-1] for u in U], True)


def leaf(m, base, az, length, size, rise, droop, pairs, rng, r=.55):
    """Compound tomato leaf: arching rachis, paired leaflets, large terminal one."""
    h = np.array([math.cos(az), math.sin(az), 0]); Z = np.array([0, 0, 1.]); pts = [base + length * (h * t * (1 - .08 * t) + Z * (rise * t - droop * t * t)) for t in np.linspace(0, 1, 6)]
    tube(m, pts, np.linspace(r, r * .55, 6), "M_Stem", 5, vscale=12); pts = np.array(pts)
    def at(t): i = min(int(t * 5), 4); f = t * 5 - i; return pts[i] * (1 - f) + pts[i + 1] * f, (pts[i + 1] - pts[i]) / np.linalg.norm(pts[i + 1] - pts[i])
    for k in range(pairs):
        t = .42 + .42 * k / max(1, pairs - 1) if pairs > 1 else .6; c, d = at(t)
        for s in (-1, 1):
            side = np.cross(d, Z); side /= np.linalg.norm(side); q = side * s * .92 + d * .5 + Z * rng.uniform(-.12, .16)
            leaflet(m, c, q, np.cross(side, d) + q * 0 + side * s * -.15, size * rng.uniform(.78, .92) * (1 - .08 * k), rng.uniform(.18, .38), .35)
    c, d = at(1); leaflet(m, c - d * .5, d + Z * .05, np.cross(np.cross(d, Z), d), size * 1.18, rng.uniform(.25, .42), .3)


def stake(m, h=92):
    x, y = 3.2, 1.6; tube(m, [(x, y, -10), (x, y, h)], 1.25, "M_Wood", 8, smooth=True); tube(m, [(x, y, h - 4), (x, y, h + 1.2), (x, y, h + 2)], [1.75, 1.75, 1.2], P, 8, ("cell", ORANGE))


def tie(m, z, c):
    a = np.linspace(0, 2 * np.pi, 13); mid = (np.array([3.2, 1.6]) + c) / 2; u = np.array([3.2, 1.6]) - c; L = np.linalg.norm(u); u /= L; w = np.array([-u[1], u[0]])
    tube(m, [(*(mid + u * math.cos(t) * (L / 2 + 1.7) + w * math.sin(t) * 1.9), z + .5 * math.sin(t)) for t in a], .42, P, 5, ("cell", YELLOW), caps=False)


def stem_at(z, H):
    return np.array([.9 * math.sin(z / 11) - .3, .8 * math.cos(z / 14) - .8, z])


def truss(m, pts, H, kind):
    """Peduncle from the stem to each fruit point; flowers or bare pedicels."""
    for p in pts:
        p = np.array(p, float); z0 = min(p[2] + 1, H - 3); a = stem_at(z0, H); b = p + [0, 0, 3.2]; mid = (a + b) / 2 + [0, 0, 5]
        tube(m, [a, a * .6 + mid * .4 + [0, 0, 1], mid, b + [0, 0, .8], p + (p - a) * [.04, .04, 0] + [0, 0, 1.4], p], [.62, .55, .5, .5, .5, .5], "M_Stem", 6, vscale=12)
        if kind == "flower":
            h = p - a; h[2] = 0; h /= np.linalg.norm(h); n = h * .75 + [0, 0, -.5]; n /= np.linalg.norm(n); flower(m, p, n, 4.6)


def flower(m, c, n, r):
    u, w, n = frame(n)
    for k in range(5):
        a = 2 * np.pi * k / 5; d = u * math.cos(a) + w * math.sin(a); s = np.cross(n, d)
        V = [c, c + d * r * .5 + s * r * .34 + n * .5, c + d * r * 1.05 - n * .9, c + d * r * .5 - s * r * .34 + n * .5, c + d * r * .5 + n * .1]; F = [[0, 1, 4], [1, 2, 4], [2, 3, 4], [3, 0, 4]]
        m.add(V, F + [f[::-1] for f in F], P, [cell(YELLOW, 3)] * 8, False)
    tube(m, [c, c + n * 2.2, c + n * 3], [1.25, .9, .2], P, 7, ("cell", ORANGE))


def grow(m, H, nleaf, z0, lmax, smax, pairs, rng, avoid=()):
    zs = np.linspace(0, H, 12); tube(m, [stem_at(z, H) if z else np.array([stem_at(0, H)[0], stem_at(0, H)[1], -3.]) for z in zs], np.linspace(.55 + H * .013, .6, 12), "M_Stem", 8, vscale=16)
    az = .9
    for i in range(nleaf):
        t = i / max(1, nleaf - 1); z = z0 + (H - z0) * t; az += math.radians(137.5); k = 1 - .52 * t ** 1.8; a = az
        for p in avoid:                                                             # leave a window in the foliage in front of each fruit
            if -6 < z - p[2] < 22:
                d = (a - math.atan2(p[1], p[0]) + math.pi) % (2 * math.pi) - math.pi
                if abs(d) < .62: a += math.copysign(.62 - abs(d), d) * .75
        leaf(m, stem_at(z, H), a, lmax * k * rng.uniform(.92, 1.05), smax * (.35 + .65 * k), .62 + .75 * t, .50 + .12 * rng.random(), pairs if t < .75 else max(1, pairs - 1), rng, .62)


def s0(m, rng):
    c = stem_at(0, 12); tube(m, [c - [0, 0, 2], c + [0, 0, 5], c + [.3, 0, 10]], [.75, .6, .5], "M_Stem", 8, vscale=10); t = c + [.3, 0, 10]
    for a in (.5, .5 + math.pi): leaflet(m, t - [0, 0, 1.5], np.array([math.cos(a), math.sin(a), .45]), np.array([0, 0, 1.]), 8.5, .25, .2, .62)
    for k, a in enumerate((2.1, 5.3, 3.7)): leaflet(m, t, np.array([math.cos(a), math.sin(a), .95 - .1 * k]), np.array([-math.cos(a), -math.sin(a), 1.]), 12 - k, .35, .3, 1.)


def s1(m, rng): grow(m, 34, 8, 7, 17, 11.5, 2, rng)
def s2(m, rng): grow(m, 66, 13, 9, 23, 15, 2, rng, FRUIT); truss(m, [p for p in FRUIT if p[2] < 66], 66, "flower")


def s3(m, rng):
    grow(m, 86, 17, 9, 25, 17, 2, rng, FRUIT); truss(m, FRUIT, 85, "fruit")


def fruit(m, rng):
    """Origin at the stem tip, fruit hangs to -Z."""
    n = 24; prof = [(.02, 0), (1.8, .12), (3.6, .9), (4.9, 2.5), (5.35, 4.4), (5.1, 6.2), (4.1, 7.7), (2.6, 8.35), (1.2, 8.2), (.02, 7.7)]; V, UV = [], []
    for r, z in prof:
        for j in range(n + 1):
            a = 2 * np.pi * j / n; k = 1 + .045 * math.cos(6 * a) * (z / 8) ** 1.5; V.append([r * k * math.cos(a), r * k * math.sin(a), z - 10.2]); UV.append((j / n, z / 8.35 if r > 2.7 or z < 5 else 1))
    F = [[i * (n + 1) + j, (i + 1) * (n + 1) + j, (i + 1) * (n + 1) + j + 1, i * (n + 1) + j + 1] for i in range(len(prof) - 1) for j in range(n)]
    m.add(V, F, "M_Tomato", [[UV[i] for i in f] for f in F], True)
    tube(m, [(0, 0, -2.6), (0, 0, -1.2), (0, 0, 0)], [.75, .55, .62], "M_Stem", 8, vscale=8)
    for k in range(6):
        a = 2 * np.pi * k / 6 + .2; d = np.array([math.cos(a), math.sin(a), 0]); s = np.array([-math.sin(a), math.cos(a), 0]); Q = []
        for t, w, z in ((0, .5, -1.95), (.35, .95, -1.55), (.7, .65, -1.75), (1, .05, -.9 - .9 * (k % 2))): Q += [d * 4.6 * t - s * w + [0, 0, z], d * 4.6 * t + [0, 0, z + .28], d * 4.6 * t + s * w + [0, 0, z]]
        F = [[3 * i + j, 3 * i + 3 + j, 3 * i + 4 + j, 3 * i + 1 + j] for i in range(3) for j in (0, 1)]; U = [[(.1 * (q % 3), q / 12) for q in f] for f in F]
        m.add(Q, F, "M_Stem", U, True); m.add(np.array(Q) - [0, 0, .15], [f[::-1] for f in F], "M_Stem", [u[::-1] for u in U], True)


def main():
    reset()
    for i, fn in enumerate((s0, s1, s2, s3)):
        m = MB(); fn(m, np.random.default_rng(40 + i)); ob = m.build(f"SM_Tomato_S{i}", weighted=False); fix(ob)
        export(ob, "plant", "soil level at the main stem", "none", "Leaf backs are real faces")
    m = MB(); stake(m); [tie(m, z, stem_at(z, 86)[:2]) for z in (30, 56, 78)]; ob = m.build("SM_Tomato_Stake", weighted=False); fix(ob); export(ob, "plant", "soil level at the main stem", "none", "Fixed stake and ties, one per plant, never scaled")
    m = MB(); fruit(m, None); ob = m.build("SM_Tomato_Fruit", weighted=False); fix(ob); export(ob, "plant", "stem tip, fruit hangs to -Z", "none")
    write_json({"units": "plant-local Unreal cm", "plant": "SM_Tomato_S3", "note": "stem tip of SM_Tomato_Fruit goes here; -X faces the approach from the player start", "points": [list(p) for p in FRUIT]}, "tomato_fruit_points.json")


def fix(ob):
    """Closed parts outward; leaf sheets and petals keep their paired winding."""
    import bmesh
    bm = bmesh.new(); bm.from_mesh(ob.data); bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=.00002)
    seen = set(); closed = []
    for f in bm.faces:
        if f in seen: continue
        st, isl = [f], []; seen.add(f)
        while st:
            x = st.pop(); isl.append(x)
            for e in x.edges:
                for y in e.link_faces:
                    if y not in seen: seen.add(y); st.append(y)
        if ob.data.materials[isl[0].material_index].name in ("M_Wood",) or all(len(e.link_faces) == 2 for x in isl for e in x.edges): closed += isl
    bmesh.ops.recalc_face_normals(bm, faces=closed); bm.to_mesh(ob.data); bm.free(); ob.data.update()


if __name__ == "__main__":
    main()
