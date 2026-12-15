"""Cave: an SDF carved out of rock, dressed with faceted boulders, meshed with surface nets.
usage: blender -b -P cave.py [-- coarse]"""
import os, sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
from sdf import *
from mathutils.bvhtree import BVHTree
import bmesh

COARSE = "coarse" in sys.argv
LO, HI = (-960, -760, -70), (960, 700, 900)
OUT = np.array([.88, -.28, .39]); OUT /= np.linalg.norm(OUT)          # tunnel axis, out of the cave
ROUTE = [START[:2], (-420, 20), (-330, -95), (-255, -165), (-200, -70), (-60, -20), (60, -60), (125, -165), (250, -170), (378, -165), (380, 80),
         (378, 328), (250, 330), (122, 328), (120, 80), (60, -60)]
COLUMNS = [((-95, 325), 44), ((515, 175), 42), ((-345, -315), 40)]


def base(g, rng):
    """Signed distance to the smooth cave void (negative in air). Returns (void, void with opening)."""
    rooms = [((-500, 50, 60), (225, 235, 232)), ((-180, -130, 80), (300, 310, 262)), ((235, 75, 60), (330, 335, 300)),
             ((430, -315, 190), (215, 200, 435)), ((-110, 395, 40), (185, 95, 170)), ((505, 320, 55), (135, 135, 170)),
             ((-450, -330, 50), (185, 150, 175)), ((390, -455, 50), (190, 80, 130)), ((90, 400, 40), (150, 75, 135))]
    d = None
    for c, r in rooms:
        e = ell(g, c, r); d = e if d is None else smin(d, e, 45)
    d = smin(d, capsule(g, (-600, 110, 90), (-700, 215, 70), 115, 85), 40)
    d = smin(d, capsule(g, (-380, -30, 215), OPENING - OUT * 40, 45, 95), 50)      # sight line from the start
    d = smin(d, capsule(g, MIRROR, OPENING - OUT * 40, 70, 90), 40)                # sun gully
    d = smin(d, capsule(g, (-430, 90, 110), (150, 265, 110), 95, 120), 45)         # widens the view of the bed
    d = d + noise(g, 230, rng) * 34 + noise(g, 110, rng) * 15
    # opening: an irregular hole, flaring both ways
    rel = [A - c for A, c in zip((g.X, g.Y, g.Z), OPENING)]
    t = sum(a * b for a, b in zip(rel, OUT)); u0, w0, _ = frame(OUT)
    u = sum(a * b for a, b in zip(rel, u0)); w = sum(a * b for a, b in zip(rel, w0))
    ang = np.arctan2(w, u)
    R = 1.08 + .13 * np.sin(2 * ang + .6) + .12 * np.sin(3 * ang + 2.1) + .06 * np.sin(5 * ang)
    rad = np.where(t > 0, 84 + .42 * t, 84 - .35 * t)
    hole = np.sqrt(u * u + (w * 1.12) ** 2) - rad * R
    hole = np.maximum(hole, -(t + 160)).astype(np.float32)
    return d, hole


def polytope(g, win, c, r, flat, M, rng):
    x, y, z = g.X[win[0]] - c[0], g.Y[:, win[1]] - c[1], g.Z[:, :, win[2]] - c[2]
    D = [(1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)] + list(rng.normal(size=(7, 3)))
    f = None
    for i, n in enumerate(D):
        n = np.array(n, float); n /= np.linalg.norm(n)
        o = r * (rng.uniform(.72, 1.) if i < 6 else rng.uniform(.78, .98))
        n = n * [1, 1, 1 / flat]; L = np.linalg.norm(n); n = M @ (n / L)
        e = x * n[0] + y * n[1] + z * n[2] - o / L
        f = e if f is None else smax(f, e, 7)
    return f


def carve_low(g):
    """Walking space, the mirror's swing, the fan to the bed and the first view of the bed."""
    d = capsule(g, EYE, (250, 300, 115), 24, 45)
    for y in (-100, -10, 80, 170, 260):
        for x in (195, 305):
            d = np.minimum(d, capsule(g, MIRROR, (x, y, 60), 66))
    for a, b in zip(ROUTE[:-1], ROUTE[1:]):
        d = np.minimum(d, np.maximum(capsule_xy(g, a, b, 74), g.Z - 205))
    d = np.minimum(d, np.maximum(capsule_xy(g, MIRROR[:2], MIRROR[:2] + [1, 0], 100), g.Z - 225))
    return np.minimum(d, np.maximum(capsule_xy(g, BED[:2] + [0, -130], BED[:2] + [0, 130], 120), g.Z - 215))


def carve(g):
    """Everything the contract keeps empty: the above plus the sun cylinder and the sight lines to the opening."""
    d = np.minimum(carve_low(g), capsule(g, OPENING + OUT * 5, MIRROR, 52))
    d = np.minimum(d, capsule(g, EYE, OPENING, 26, 70))
    for e in ((-190, -75, 165), (-255, -195, 165), (-170, -275, 165)): d = np.minimum(d, capsule(g, e, OPENING, 20, 57))
    return d


def capsule_xy(g, a, b, r):
    a, b = np.array(a, float), np.array(b, float); d = b - a
    t = np.clip(((g.X - a[0]) * d[0] + (g.Y - a[1]) * d[1]) / (d @ d), 0, 1)
    return (np.sqrt((g.X - a[0] - t * d[0]) ** 2 + (g.Y - a[1] - t * d[1]) ** 2) - r).astype(np.float32)


def solid(g, chunks=True):
    rng = np.random.default_rng(21)
    d, hole = base(g, rng)
    void = d - (12 if chunks else 0)
    rock = -void
    for (x, y), r in COLUMNS:
        c = capsule_xy(g, (x, y), (x + 1, y), r) - .00055 * (g.Z - 150) ** 2
        rock = smin(rock, c.astype(np.float32), 30)
    for c, s in (((250, -490, 55), (420, 150, 150)), ((600, 60, 40), (150, 260, 130)), ((-640, -120, 30), (160, 170, 100)), ((250, 480, 45), (260, 130, 120))):
        rock = smin(rock, rbox(g, c, s, 20), 25)                                    # ledges
    if chunks:
        V, _ = nets(rock, g); V = V[rng.permutation(len(V))]
        V = V[(V[:, 2] > -10)]
        dens = np.interp(g.sample(noise(g, 200, rng), V), [-.6, .6], [44, 104])
        keep = []; S = 128; cellmap = {}
        for p, s in zip(V, dens):                                                  # spacing varies a lot, so the wall never reads as masonry
            k = tuple((p // S).astype(int))
            if any(np.linalg.norm(p - q) < min(s, t) for i in (-1, 0, 1) for j in (-1, 0, 1) for l in (-1, 0, 1) for q, t in cellmap.get((k[0] + i, k[1] + j, k[2] + l), ())):
                continue
            cellmap.setdefault(k, []).append((p, s)); keep.append((p, s))
        N = g.grad(rock, np.array([p for p, _ in keep]), 12)                        # towards air
        print("boulders", len(keep)); bed = rot(35, 13, 6)                          # shared bedding plane for slabs
        for (p, s), n in zip(keep, N):
            slab = rng.random() < .55
            r = s * rng.uniform(.75, 1.15) * (1.12 if slab else .9); flat = rng.uniform(.26, .42) if slab else rng.uniform(.6, .95)
            M = bed @ rot(rng.uniform(0, 360), rng.normal(0, 4), rng.normal(0, 4)) if slab else rot(rng.uniform(0, 360), rng.normal(0, 25), rng.normal(0, 25))
            ext = np.linalg.norm((M.T @ n) * [1, 1, flat]) * r * .85                # reach towards the air
            c = p - n * (ext - rng.uniform(5, 30) * min(1, r / 60))
            win = g.window(c, r * 1.5)
            if win is None: continue
            rock[win] = smin(rock[win], polytope(g, win, c, r, flat, M, rng).astype(np.float32), 6)
        V, _ = nets(rock, g); V = V[(V[:, 2] > -8) & (g.sample(noise(g, 150, rng), V) > .12)]; V = V[rng.permutation(len(V))]
        small = []; cm = {}
        for p in V:                                                                # second pass: patches of smaller broken rock
            k = tuple((p // 34).astype(int))
            if any((k[0] + i, k[1] + j, k[2] + l) in cm for i in (-1, 0, 1) for j in (-1, 0, 1) for l in (-1, 0, 1)): continue
            cm[k] = 1; small.append(p)
        N = g.grad(rock, np.array(small), 8); print("small rocks", len(small))
        for p, n in zip(small, N):
            r = rng.uniform(17, 36); flat = rng.uniform(.45, .9); M = bed @ rot(rng.uniform(0, 360), rng.normal(0, 14), rng.normal(0, 14))
            c = p - n * (np.linalg.norm((M.T @ n) * [1, 1, flat]) * r * .85 - rng.uniform(3, 11)); win = g.window(c, r * 1.5)
            if win is not None: rock[win] = smin(rock[win], polytope(g, win, c, r, flat, M, rng).astype(np.float32), 4)
        rock += noise(g, 34, rng) * 2.2
    rock = smax(rock, -hole, 10 if chunks else 1)
    if chunks:                                                                     # knobbly rim stones round the opening
        u0, w0, _ = frame(OUT)
        for a in np.arange(0, 360, 27):
            q = math.radians(a + rng.uniform(-7, 7)); r = rng.uniform(30, 62)
            c = OPENING + OUT * rng.uniform(-30, 45) + (u0 * math.cos(q) + w0 * math.sin(q) / 1.12) * (90 + r * rng.uniform(.28, .62))
            win = g.window(c, r * 1.5)
            rock[win] = smin(rock[win], polytope(g, win, c, r, .8, rot(rng.uniform(0, 360), rng.normal(0, 20), rng.normal(0, 20)), rng).astype(np.float32), 5)
    rock = smax(rock, -carve(g), 9); d = np.minimum(d, carve_low(g))               # the outer skin and backing wrap carved space too
    return smax(rock, d - 150, 12), d


def mesh_obj(name, V, Q):
    me = bpy.data.meshes.new(name)
    me.vertices.add(len(V)); me.vertices.foreach_set("co", (V * [.01, -.01, .01]).ravel())
    Q = Q[:, ::-1]                                                                  # mirrored Y flips winding
    me.loops.add(Q.size); me.loops.foreach_set("vertex_index", Q.ravel().astype(np.int32))
    me.polygons.add(len(Q)); me.polygons.foreach_set("loop_start", np.arange(len(Q), dtype=np.int32) * Q.shape[1])
    me.update(); me.validate()
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob)
    return ob


def compact(V, Q):
    u, i = np.unique(Q, return_inverse=True)
    return V[u], i.reshape(Q.shape)


def biggest(Q, nv, keep_min):
    """Drop floating crumbs: keep connected components above keep_min faces."""
    lab = np.arange(nv)
    while True:
        m = lab[Q].min(1); new = lab.copy()
        np.minimum.at(new, Q.ravel(), np.repeat(m, Q.shape[1])); new = new[new]
        if (new == lab).all(): break
        lab = new
    L = lab[Q[:, 0]]; u, c = np.unique(L, return_counts=True)
    return Q[np.isin(L, u[c >= keep_min])]


def decimate(ob, target):
    m = ob.modifiers.new("d", "DECIMATE"); m.ratio = min(1, target / tris(ob)); apply_mods(ob)


def rock_uv(ob, scale=200.):
    """World-scale box projection: 1 tile = 2 m. Axis choice is smoothed over neighbours so seams stay few and long."""
    me = ob.data; bm = bmesh.new(); bm.from_mesh(me); bm.faces.ensure_lookup_table()
    N = np.array([f.normal for f in bm.faces]); W = np.abs(N) ** 3 * np.array([f.calc_area() for f in bm.faces])[:, None]
    e = np.array([(ed.link_faces[0].index, ed.link_faces[1].index) for ed in bm.edges if len(ed.link_faces) == 2])
    bm.free()
    S = W.copy()
    for _ in range(6):
        T = S.copy(); np.add.at(T, e[:, 0], .6 * S[e[:, 1]]); np.add.at(T, e[:, 1], .6 * S[e[:, 0]]); S = T / T.sum(1, keepdims=True).clip(1e-9) + .25 * np.abs(N) ** 3
    S[np.abs(N) < .52] *= .02
    ax = S.argmax(1)
    uv = me.uv_layers.new(name="UVMap")
    P = np.empty(len(me.vertices) * 3); me.vertices.foreach_get("co", P); P = P.reshape(-1, 3) * 100 / scale
    vi = np.empty(len(me.loops), np.int32); me.loops.foreach_get("vertex_index", vi)
    fa = np.repeat(ax, 3) if len(vi) == 3 * len(ax) else np.concatenate([[a] * len(p.vertices) for a, p in zip(ax, me.polygons)])
    Q = P[vi]; sgn = np.sign(np.repeat(N, 3, 0)) if len(vi) == 3 * len(ax) else np.ones_like(Q)
    u = np.where(fa == 0, Q[:, 1] * sgn[:, 0], np.where(fa == 1, -Q[:, 0] * sgn[:, 1], Q[:, 0]))
    v = np.where(fa == 2, Q[:, 1], Q[:, 2])
    uv.data.foreach_set("uv", np.column_stack([u, v]).ravel())


def ao(obs, target, rays=28, reach=1.6):
    """Vertex colour: R = ambient occlusion, G = up-facing amount (moss/dust mask), B = convex edges."""
    T = []; V = []; o = 0
    for ob in obs:
        me = ob.data; V += [tuple(v.co) for v in me.vertices]; T += [tuple(i + o for i in p.vertices) for p in me.polygons]; o += len(me.vertices)
    bvh = BVHTree.FromPolygons(V, T); rng = np.random.default_rng(3)
    for ob in target:
        me = ob.data; col = me.color_attributes.new(name="Col", type="BYTE_COLOR", domain="POINT"); buf = np.ones((len(me.vertices), 4))
        for i, v in enumerate(me.vertices):
            n = v.normal; D = rng.normal(size=(rays, 3)); D /= np.linalg.norm(D, axis=1, keepdims=True); D += np.array(n) * 1.02
            q = v.co + n * .012; h = 0.
            for d in D:
                hit = bvh.ray_cast(q, Vector(d).normalized(), reach)
                if hit[0] is not None: h += 1 - (hit[3] / reach) ** .8
            a = 1 - h / rays
            buf[i, 0] = .25 + .75 * a ** 1.1; buf[i, 1] = max(0, n.z) ** 2
        ed = np.empty(len(me.edges) * 2, np.int32); me.edges.foreach_get("vertices", ed); ed = ed.reshape(-1, 2)
        P = np.array([v.co for v in me.vertices]); Nn = np.array([v.normal for v in me.vertices])
        cv = np.zeros(len(P)); ct = np.zeros(len(P)) + 1e-6
        for a, b in ((0, 1), (1, 0)):
            dd = P[ed[:, b]] - P[ed[:, a]]; dd /= np.linalg.norm(dd, axis=1, keepdims=True) + 1e-9
            np.add.at(cv, ed[:, a], -(dd * Nn[ed[:, a]]).sum(1)); np.add.at(ct, ed[:, a], 1)
        buf[:, 2] = np.clip(cv / ct * 2.2, 0, 1)
        col.data.foreach_set("color", buf.ravel())


def main():
    reset()
    g = Grid(LO, HI, 22 if COARSE else 5)
    F, d = solid(g, not COARSE)
    V, Q = nets(F, g)
    C = V[Q].mean(1); dd = g.sample(d, C)
    u = (C - OPENING) @ OUT; near = np.linalg.norm(C - OPENING, axis=1)
    keep = ((dd < 70) & (u < 60)) | (near < 290) & (u > -60)
    keep &= C[:, 2] > -38
    Q = biggest(Q[keep], len(V), 5000 if not COARSE else 500)
    skin = mesh_obj("SM_Cave_Shell", *compact(V, Q))
    if not COARSE:
        print("raw skin", tris(skin)); m = skin.modifiers.new("s", "SMOOTH"); m.factor = .35; m.iterations = 1; apply_mods(skin)
        decimate(skin, 165000)
    # backing shell: a closed, coarse, 70 cm+ slab that wraps the skin so no directional light can leak
    g2 = Grid((-1000, -800, -360), (1000, 740, 960), 20)
    d2, hole2 = base(g2, np.random.default_rng(21))
    d2 = np.minimum(d2, carve_low(g2)); S = np.maximum(-(d2 - 48), d2 - 118); S = np.maximum(S, -(hole2 - 26))
    V2, Q2 = nets(S, g2); Q2 = biggest(Q2, len(V2), 200); back = mesh_obj("SM_Cave_Backing", *compact(V2, Q2)); decimate(back, 10000)
    floor = make_floor(g, F)
    rub = make_rubble(g, F)
    for ob, mt in ((skin, "M_Rock"), (back, "M_Rock"), (floor, "M_Dirt"), (rub, "M_Rock")):
        if not ob.data.materials: ob.data.materials.append(mat(mt))
        tm = ob.modifiers.new("t", "TRIANGULATE"); apply_mods(ob)
        if ob is not rub: rock_uv(ob)
        finish(ob, weighted=ob is not back)
    if not COARSE: ao([skin, floor, rub], [skin, floor, rub])
    notes = {"SM_Cave_Shell": "Visible rock skin, single sided. World-scale tiling UVs, 1 tile = 200 cm. Vertex colour R=AO G=up-facing B=convex edge.",
             "SM_Cave_Backing": "Closed thick slab behind the skin: light blocker, never seen from inside. Cast shadows, no collision needed.",
             "SM_Cave_Floor": "World-scale tiling UVs, 1 tile = 200 cm.", "SM_Cave_Rubble": "Loose stones where floor meets wall."}
    for ob in split(skin): export(ob, "room", "world origin", "complex", notes["SM_Cave_Shell"] + " Cut from one skin; edge vertices and normals match its neighbours.")
    for ob in (back, floor, rub): export(ob, "room", "world origin", "complex" if ob is not back else "none", notes[ob.name])
    update_manifest([], ["SM_Cave_Shell"])


def split(skin):
    """Cut the skin into wall and ceiling pieces (Lumen cards), carrying the whole-skin normals so the cuts stay invisible."""
    me = skin.data; n = len(me.polygons); C = np.empty(n * 3, np.float32); me.polygons.foreach_get("center", C); x, y, z = (C.reshape(-1, 3) * [100, -100, 100]).T
    N = np.empty(len(me.loops) * 3, np.float32); me.corner_normals.foreach_get("vector", N); N = N.reshape(-1, 3, 3)
    lab = np.select([(x > 230) & (y < -130) & (z > 300) | (x > 660) & (z > 250), (z > 200) & (x < -330), (z > 200) & (x < 40), z > 200, x < -330, (x > 410) & (y > -330), y < 20], [0, 1, 2, 3, 4, 7, 5], 6); out = []
    me.attributes.new("fid", "INT", "FACE").data.foreach_set("value", np.arange(n, dtype=np.int32))
    for k, name in enumerate(SHELL):
        ob = skin.copy(); ob.data = me.copy(); ob.name = ob.data.name = name; bpy.context.scene.collection.objects.link(ob); bm = bmesh.new(); bm.from_mesh(ob.data); bm.faces.ensure_lookup_table()
        bmesh.ops.delete(bm, geom=[f for f, l in zip(bm.faces, lab) if l != k], context="FACES"); bm.to_mesh(ob.data); bm.free(); m = len(ob.data.polygons); fid = np.empty(m, np.int32); ob.data.attributes["fid"].data.foreach_get("value", fid)
        ob.data.normals_split_custom_set(N[fid].reshape(-1, 3).tolist()); ob.data.attributes.remove(ob.data.attributes["fid"]); out.append(ob)
    return out


def make_floor(g, F):
    """Trodden dirt: nearly flat on the route, banked up against the rock."""
    h = 40 if COARSE else 14
    gg = Grid((-800, -640, 0), (760, 580, 10), h); X, Y = np.meshgrid(gg.ax[0], gg.ax[1], indexing="ij")
    P = np.column_stack([X.ravel(), Y.ravel(), np.full(X.size, 12.)]); f = g.sample(F, P).reshape(X.shape)
    rng = np.random.default_rng(5)
    n = noise(gg, 170, rng)[:, :, 0]; n2 = noise(gg, 60, rng)[:, :, 0]
    bank = np.clip(1 - f / 60, 0, 1) ** 2 * 20
    r = np.min([np.asarray(capsule_xy(gg, a, b, 60))[:, :, 0] for a, b in zip(ROUTE[:-1], ROUTE[1:])], 0)
    r = np.minimum(r, np.maximum(np.abs(gg.X[:, :, 0] - 250) - 60, np.abs(gg.Y[:, :, 0] - 80) - 185)); k = np.clip(r / 45, 0, 1)
    Z = bank * k + (n * 3 + n2 * 1.2) * (.35 + .65 * k) - .4
    V = np.column_stack([X.ravel(), Y.ravel(), Z.ravel()]); I = np.arange(X.size).reshape(X.shape)
    Q = np.stack([I[:-1, :-1], I[1:, :-1], I[1:, 1:], I[:-1, 1:]], -1).reshape(-1, 4)
    Q = Q[(f.ravel()[Q].max(1) > -40)]
    ob = mesh_obj("SM_Cave_Floor", *compact(V, Q))
    if not COARSE: decimate(ob, 9000)
    return ob


def hull_rock(rng, r, flat=.7, n=13):
    D = rng.normal(size=(n, 3)); D /= np.linalg.norm(D, axis=1, keepdims=True); D *= [1, rng.uniform(.7, 1), flat]
    D *= r * rng.uniform(.82, 1.08, (n, 1))
    bm = bmesh.new()
    for p in D: bm.verts.new(p)
    r_ = bmesh.ops.convex_hull(bm, input=bm.verts)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    bmesh.ops.dissolve_limit(bm, angle_limit=.3, verts=bm.verts, edges=bm.edges)
    bmesh.ops.bevel(bm, geom=bm.edges[:], offset=r * .09, segments=1, affect="EDGES", clamp_overlap=True)
    bm.verts.index_update(); bm.normal_update()
    V = np.array([v.co for v in bm.verts]); Fc = [[v.index for v in f.verts] for f in bm.faces]; N = [np.array(f.normal) for f in bm.faces]; bm.free()
    return V, Fc, N


def make_rubble(g, F):
    rng = np.random.default_rng(11); mb = MB()
    P = np.column_stack([rng.uniform(-700, 640, 9000), rng.uniform(-520, 460, 9000), np.full(9000, 14.)]); f = g.sample(F, P)
    gr = np.min([np.hypot(*(P[:, :2] - (np.array(a) + np.clip(((P[:, :2] - a) @ (np.array(b) - a)) / ((np.array(b) - a) @ (np.array(b) - a)), 0, 1)[:, None] * (np.array(b) - a))).T) for a, b in zip(map(np.array, ROUTE[:-1]), map(np.array, ROUTE[1:]))], 0)
    bedd = np.maximum(np.abs(P[:, 0] - 250) - 55, np.abs(P[:, 1] - 80) - 180)
    used = []; cnt = 0
    for p, ff, rt, bd in zip(P, f, gr, bedd):
        r = float(rng.choice([7, 11, 17, 26], p=[.36, .34, .2, .1]) * rng.uniform(.8, 1.2))
        if not (-6 < ff < 8 + r * 1.3) or rt < 72 + r or bd < 70 + r: continue
        if any(math.hypot(p[0] - q[0], p[1] - q[1]) < (r + q[2]) * .75 for q in used): continue
        if rng.random() > .5 + .5 * math.sin(p[0] / 90) * math.cos(p[1] / 80): continue
        used.append((p[0], p[1], r)); cnt += 1
        V, Fc, N = hull_rock(rng, r); V = V @ rot(rng.uniform(0, 360)).T * [1, -1, 1]
        V = V + [p[0], p[1], r * .3 + max(0, 12 * (1 - ff / 50))]
        uvs = []
        for fc, n in zip(Fc, N):
            a = int(np.argmax(np.abs(n))); o = [i for i in range(3) if i != a]; uvs.append([(V[k][o[0]] / 200, V[k][o[1]] / 200) for k in fc])
        mb.add(V, Fc, "M_Rock", uvs)
        if cnt > (40 if COARSE else 190): break
    print("rubble stones", cnt)
    ob = mb.build("SM_Cave_Rubble", weighted=False); outward(ob); return ob


if __name__ == "__main__":
    main()
