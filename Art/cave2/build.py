"""Builds the Beta 2 hall: skin tiles, backing, river, glow-worms, outside, manifest in Art/export/cave_beta2.
usage: blender -b -P build.py -- [grey] [tag]      grey = quick walkable block-out from the same field"""
import os, sys; sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "scripts")]
import time, common
from common import *
from sdf import nets
from field import *
import field, bmesh
from mathutils.bvhtree import BVHTree
common.EXPORT = os.path.join(ART, "export", ".cave2_stage"); os.makedirs(common.EXPORT, exist_ok=True)
for n, c in (("M_Cavern", (.2, .23, .31)), ("M_Water", (.03, .09, .12)), ("M_Glow", (.1, .9, .8))):
    if n not in common.MATS: common.MATS.append(n); common.FALLBACK[n] = c
GREY = "grey" in sys.argv; T0 = time.time()


def log(*a): print(f"[{time.time() - T0:5.0f}s]", *a, flush=True)


# ---------------------------------------------------------------- dressing: faceted boulders, slabs, blocks at the wall foot. Nothing hangs from the roof or stands on the floor
def polytope(w, c, r, flat, M, D, O):
    x, y, z = w.X - c[0], w.Y - c[1], w.Z - c[2]; f = None; k = max(6, r * .09)
    for n, o in zip(D, O):
        n = n * [1, 1, 1 / flat]; L = np.linalg.norm(n); n = M @ (n / L); e = x * n[0] + y * n[1] + z * n[2] - r * o / L; f = e if f is None else smax(f, e, k)
    return f.astype(np.float32)


def rotm(yaw, a, b): return rot(yaw, a, b)


def make_dressing(g, rock):
    rng = np.random.default_rng(21); V, _ = nets(rock, g); V = V[rng.permutation(len(V))]; keep = []; S = 480.; cells = {}
    dens = np.interp(g.sample(noise(g, 620, 11), V), [-.6, .6], [150, 290]); high = np.clip((V[:, 2] - 300) / 1800, 0, 1); sp = np.minimum(dens * (1.15 + 1.1 * high), 330)
    broken = g.sample(noise(g, 900, 19), V) + .35 * g.sample(noise(g, 380, 20), V); ok = (broken > .12 + .25 * high) | ((V[:, 2] < 170) & (broken > -.25)); V, sp = V[ok], sp[ok]     # broken rock gathers in patches, calm planes between
    q = 1.25 ** np.round(np.log(sp) / math.log(1.25)); _, one = np.unique(np.column_stack([q, np.floor(V / (q * .6)[:, None])]).round(3), axis=0, return_index=True); one.sort(); V, sp = V[one], sp[one]; log("candidates", len(V))   # thin out first: the loop below is plain Python
    for p, s in zip(V.tolist(), sp.tolist()):
        if p[2] > 3350: continue
        k = (int(p[0] // S), int(p[1] // S), int(p[2] // S)); ok = True
        for i in (-1, 0, 1):
            for j in (-1, 0, 1):
                for l in (-1, 0, 1):
                    for q, t in cells.get((k[0] + i, k[1] + j, k[2] + l), ()):
                        m = min(s, t)
                        if (p[0] - q[0]) ** 2 + (p[1] - q[1]) ** 2 + (p[2] - q[2]) ** 2 < m * m: ok = False; break
                    if not ok: break
                if not ok: break
            if not ok: break
        if ok: cells.setdefault(k, []).append((p, s)); keep.append((p, s))
    P = np.array([p for p, _ in keep]); N = g.grad(rock, P, 40); out = []; bed = rot(35, 9, 5)
    for (p, s), n in zip(keep, N):
        if n[2] > .8 and (p[2] < 60 or (p[0] < -1500 and p[2] < 420)): continue                # leave the ground alone
        if np.linalg.norm(np.cross(np.array(p) - POOL, OUT)) < 480 and p[2] > 1500: continue           # the opening has its own lip
        slab = rng.random() < .6; r = s * rng.uniform(.75, 1.2) * (1.15 if slab else .9); flat = rng.uniform(.26, .42) if slab else rng.uniform(.6, .95)
        M = bed @ rot(rng.uniform(0, 360), rng.normal(0, 4), rng.normal(0, 4)) if slab else rot(rng.uniform(0, 360), rng.normal(0, 24), rng.normal(0, 24))
        D = np.array([(1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)] + list(rng.normal(size=(6, 3))), float); D /= np.linalg.norm(D, axis=1, keepdims=True); O = np.concatenate([rng.uniform(.72, 1, 6), rng.uniform(.78, .98, 6)])
        ext = np.linalg.norm((M.T @ n) * [1, 1, flat]) * r * .85; c = p - n * (ext - rng.uniform(.10, .40) * r * .55); out.append(("rock", c, r, flat, M, D, O))
    log("boulders", len(out)); return out


def small_dressing(g, rock):
    """Second pass round the terrace: patches of smaller broken rock."""
    rng = np.random.default_rng(22); V, _ = nets(rock, g); V = V[(g.sample(noise(g, 300, 13), V) > .30)]; V = V[rng.permutation(len(V))]; seen = set(); P = []
    for p in V:
        k = tuple((p // 46).astype(int))
        if any((k[0] + i, k[1] + j, k[2] + l) in seen for i in (-1, 0, 1) for j in (-1, 0, 1) for l in (-1, 0, 1)): continue
        seen.add(k); P.append(p)
    P = np.array(P); N = g.grad(rock, P, 16); bed = rot(35, 9, 5); out = []
    for p, n in zip(P, N):
        if n[2] > .7: continue
        r = rng.uniform(22, 52); flat = rng.uniform(.4, .9); M = bed @ rot(rng.uniform(0, 360), rng.normal(0, 12), rng.normal(0, 12)); D = np.array([(1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)] + list(rng.normal(size=(5, 3))), float); D /= np.linalg.norm(D, axis=1, keepdims=True)
        out.append(("rock", p - n * (np.linalg.norm((M.T @ n) * [1, 1, flat]) * r * .85 - rng.uniform(4, 15)), r, flat, M, D, np.concatenate([rng.uniform(.72, 1, 6), rng.uniform(.78, .98, 5)])))
    log("small rocks", len(out)); return out


def apply(g, rock, L):
    for e in L:
        if e[0] == "rock":
            _, c, r, flat, M, D, O = e; sl, w = window(g, c - r * 1.5, c + r * 1.5)
            if sl is not None: rock[sl] = smin(rock[sl], polytope(w, c, r, flat, M, D, O), max(5, r * .07))
        else:
            _, a, b, r0, r1 = e; m = r0 + 30; sl, w = window(g, np.minimum(a, b) - m, np.maximum(a, b) + m)
            if sl is not None: rock[sl] = smin(rock[sl], capsule(w, a, b, r0, r1), r0 * .5)


def rock_field(g, L=()):
    rock = shape(g); apply(g, rock, L)
    if not GREY: rock += noise(g, 90, 14) * 4 * np.clip((g.Z - 20) / 60, 0, 1)
    sl, w = window(g, CRACK - 1400, CRACK + 1600); has_crack = sl is not None
    if has_crack: rock[sl] = smax(rock[sl], -crack(w), 1 if GREY else 14)
    keep_clear(g, rock)
    if not GREY and has_crack: rim(g, rock)
    return rock


def rim(g, rock):
    """Broken lip round the crack, outside the clear shaft."""
    rng = np.random.default_rng(31); u, w0, _ = frame(OUT); from_c = []
    for k in range(34):
        q = rng.uniform(0, 2 * math.pi); t = rng.uniform(-90, 330); r = rng.uniform(40, 95); d = u * math.cos(q) + w0 * math.sin(q); s = 100.
        while s < 620:                                                                   # march out to the slit wall
            p = CRACK + OUT * t + d * s; _, w = window(g, p - 1, p + 1)
            if crack(w).min() > 0: break
            s += 12
        c = p + d * r * rng.uniform(.1, .5)
        if np.linalg.norm(np.cross(c - CRACK, OUT)) - r < 112: continue
        from_c.append(("rock", c, r, rng.uniform(.5, .9), rot(rng.uniform(0, 360), rng.normal(0, 20), rng.normal(0, 20)), *(lambda D: (D / np.linalg.norm(D, axis=1, keepdims=True), rng.uniform(.75, 1, len(D))))(np.concatenate([np.eye(3), -np.eye(3), rng.normal(size=(5, 3))]))))
    apply(g, rock, from_c); sl, w = window(g, (200, -2200, 1500), (3000, 100, 3500)); rock[sl] = smax(rock[sl], -capsule(w, POOL, CRACK + OUT * 900, 142), 6)


# ---------------------------------------------------------------- meshing
def largest(Q, nv):
    lab = np.arange(nv)
    while True:
        m = lab[Q].min(1); new = lab.copy(); np.minimum.at(new, Q.ravel(), np.repeat(m, Q.shape[1])); new = new[new]; new = new[new]
        if (new == lab).all(): break
        lab = new
    u, c = np.unique(lab[Q[:, 0]], return_counts=True); log("components", len(c), sorted(c)[-4:]); return Q[lab[Q[:, 0]] == u[c.argmax()]]


def compact(V, T):
    u, i = np.unique(T, return_inverse=True); return V[u], i.reshape(T.shape), u


def tri(V, Q):
    """Quads to triangles along the shorter diagonal."""
    a = np.linalg.norm(V[Q[:, 0]] - V[Q[:, 2]], axis=1) <= np.linalg.norm(V[Q[:, 1]] - V[Q[:, 3]], axis=1)
    return np.concatenate([Q[a][:, [0, 1, 2]], Q[a][:, [0, 2, 3]], Q[~a][:, [0, 1, 3]], Q[~a][:, [1, 2, 3]]])


def refine(V, T, mark):
    """Split marked triangles in four and stitch their neighbours, so no cracks appear at the border."""
    E = np.sort(np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), 1); key = E[:, 0].astype(np.int64) * len(V) + E[:, 1]; n = len(T); uq, inv = np.unique(key, return_inverse=True); inv = inv.reshape(3, n).T
    sp = np.zeros(len(uq), bool); sp[inv[mark].ravel()] = True; mid = np.full(len(uq), -1); mid[sp] = len(V) + np.arange(sp.sum()); ue = np.column_stack([uq // len(V), uq % len(V)])[sp]; V2 = np.concatenate([V, (V[ue[:, 0]] + V[ue[:, 1]]) / 2])
    M = mid[inv]; c = (M >= 0).sum(1); out = [T[c == 0]]; A = T[c == 3]; m = M[c == 3]; out += [np.column_stack([A[:, 0], m[:, 0], m[:, 2]]), np.column_stack([m[:, 0], A[:, 1], m[:, 1]]), np.column_stack([m[:, 2], m[:, 1], A[:, 2]]), m]
    for k in range(3):
        s = (c == 1) & (M[:, k] >= 0); A = np.roll(T[s], -k, 1); e = M[s, k]; out += [np.column_stack([A[:, 0], e, A[:, 2]]), np.column_stack([e, A[:, 1], A[:, 2]])]
        s = (c == 2) & (M[:, k] < 0); A = np.roll(T[s], -k, 1); r = np.roll(M[s], -k, 1); out += [np.column_stack([A[:, 0], A[:, 1], r[:, 1]]), np.column_stack([A[:, 0], r[:, 1], r[:, 2]]), np.column_stack([r[:, 1], A[:, 2], r[:, 2]])]
    return V2, np.concatenate(out)


def vnormals(V, T):
    n = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); N = np.zeros_like(V)
    for k in range(3): np.add.at(N, T[:, k], n)
    return N / (np.linalg.norm(N, axis=1, keepdims=True) + 1e-9)


def boxblur(A, r):
    for ax in range(3):
        c = np.cumsum(A, ax, dtype=np.float32 if ax else np.float32); n = A.shape[ax]; hi = np.minimum(np.arange(n) + r, n - 1); lo = np.arange(n) - r - 1; H = np.take(c, hi, ax); Lw = np.take(c, np.maximum(lo, 0), ax); sh = [1, 1, 1]; sh[ax] = n; Lw = Lw * (lo >= 0).reshape(sh); A = (H - Lw) / (2 * r + 1)
    return A


TILES = None


def tile_of(C):
    """Floor and lower walls in 18 m squares, roof in 30 m ones, so each streams and lights sensibly."""
    x, y, z = C.T; up = z > 1250; out = np.empty(len(C), object); s = np.where(up, 3000, 1800); a = np.clip((x - LO[0]) // s, 0, 9).astype(int); b = np.clip((y - LO[1]) // s, 0, 9).astype(int)
    for i in range(len(C)): out[i] = f"{'Roof' if up[i] else 'Hall'}_{a[i]}{b[i]}"
    return out


def mesh_tile(name, V, T, N, col, target, matname="M_Cavern"):
    me = bpy.data.meshes.new(name); me.vertices.add(len(V)); me.vertices.foreach_set("co", (V * [.01, -.01, .01]).ravel()); F = T[:, ::-1]
    me.loops.add(F.size); me.loops.foreach_set("vertex_index", F.ravel().astype(np.int32)); me.polygons.add(len(F)); me.polygons.foreach_set("loop_start", np.arange(len(F), dtype=np.int32) * 3); me.update()
    ca = me.color_attributes.new(name="Col", type="BYTE_COLOR", domain="POINT"); ca.data.foreach_set("color", col.ravel()); na = me.attributes.new("n0", "FLOAT_VECTOR", "POINT"); na.data.foreach_set("vector", (N * [1, -1, 1]).ravel()); ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); me.materials.append(mat(matname))
    E = np.sort(np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), 1); u, c = np.unique(E[:, 0].astype(np.int64) * len(V) + E[:, 1], return_counts=True); bd = np.zeros(len(V), bool); ue = u[c == 1]; bd[ue // len(V)] = True; bd[ue % len(V)] = True; lock = bd.copy(); lock[T[bd[T].any(1)].ravel()] = True; ba = me.attributes.new("bd", "FLOAT", "POINT"); ba.data.foreach_set("value", bd.astype(np.float32))
    if target < len(T):
        vg = ob.vertex_groups.new(name="w"); vg.add(np.nonzero(~lock)[0].tolist(), 1., "REPLACE"); vg.add(np.nonzero(lock)[0].tolist(), 0., "REPLACE"); m = ob.modifiers.new("d", "DECIMATE"); m.ratio = target / len(T); m.vertex_group = "w"; m.vertex_group_factor = 1000; apply_mods(ob); ob.vertex_groups.clear(); me = ob.data
    nv = len(me.vertices); co = np.empty(nv * 3, np.float32); me.vertices.foreach_get("co", co); nt = len(me.polygons); vi = np.empty(nt * 3, np.int32); me.loops.foreach_get("vertex_index", vi); vi = vi.reshape(-1, 3); co = co.reshape(-1, 3)
    lost = {tuple(q) for q in np.round(V[bd] * [1, -1, 1]).astype(int)} - {tuple(q) for q in np.round(co * 100).astype(int)}
    if len(lost) > 0: log("BORDER", name, "vertices moved or lost:", len(lost), "of", int(bd.sum()))
    NN = vnormals(co, vi); n0 = np.empty(nv * 3, np.float32); me.attributes["n0"].data.foreach_get("vector", n0); b0 = np.empty(nv, np.float32); me.attributes["bd"].data.foreach_get("value", b0); fix = b0 > .999; NN[fix] = n0.reshape(-1, 3)[fix]; NN /= np.linalg.norm(NN, axis=1, keepdims=True) + 1e-9
    FN = np.cross(co[vi[:, 1]] - co[vi[:, 0]], co[vi[:, 2]] - co[vi[:, 0]]); ax = np.abs(FN).argmax(1); P = co[vi.ravel()] * 100 / 400; A = np.repeat(ax, 3); uv = me.uv_layers.new(name="UVMap"); uv.data.foreach_set("uv", np.column_stack([np.where(A == 0, P[:, 1], P[:, 0]), np.where(A == 2, P[:, 1], P[:, 2])]).ravel())
    me.attributes.remove(me.attributes["n0"]); me.attributes.remove(me.attributes["bd"]); me.polygons.foreach_set("use_smooth", [True] * nt); me.normals_split_custom_set_from_vertices(NN.tolist()); return ob


def skin():
    h = 44 if GREY else 22; g = Grid(LO, HI, h); L = [] 
    if not GREY: base = shape(g); L = make_dressing(g, base); del base
    F = rock_field(g, L); log("field", F.shape); V, Q = nets(F, g); V, Q, _ = compact(V, largest(Q, len(V))); T = tri(V, Q); log("raw tris", len(T))
    up = (V[T].mean(1) - CRACK) @ OUT; off = np.linalg.norm(np.cross(V[T].mean(1) - CRACK, OUT), axis=1); T = T[~((up > 560) & (off < 900))]
    LN = []
    if not GREY:
        lo, hi = np.array((-2300., -2350., -110.)), np.array((2500., 1500., 1050.)); gn = Grid(lo, hi, 8); base = shape(gn); apply(gn, base, L); keep_clear(gn, base); LN = small_dressing(gn, base); del base; Fn = rock_field(gn, L + LN); Fn += noise(gn, 42, 15) * 1.8 * np.clip((gn.Z - 15) / 50, 0, 1); keep_clear(gn, Fn); log("near field", Fn.shape)
        for rnd in (0, 1):
            C = V[T].mean(1); e = 120 + 60 * rnd; mk = np.all((C > lo + e) & (C < hi - e), 1)
            if rnd: mk &= (C[:, 2] < 520)
            V, T = refine(V, T, mk); ins = np.all((V > lo + 60) & (V < hi - 60), 1); I = np.nonzero(ins)[0]; W = np.clip(np.min(np.minimum(V[I] - lo, hi - V[I]), 1) / 90 - .7, 0, 1)[:, None]
            for _ in range(7):
                f = gn.sample(Fn, V[I]); G = np.column_stack([gn.sample(Fn, V[I] + d) - gn.sample(Fn, V[I] - d) for d in np.eye(3) * 8]) / 16; g2 = (G * G).sum(1).clip(.15); st = -(f / g2)[:, None] * G; ln = np.linalg.norm(st, axis=1, keepdims=True); V[I] += st * np.minimum(1, 14 / np.maximum(ln, 1e-6)) * W
            log("refined", len(T))
        del Fn
    V, T, _ = compact(V, T); N = vnormals(V, T); N *= np.sign(np.sum(N[:2000] * g.grad(F, V[:2000], h), 1).mean())
    S = (F < 0).astype(np.float32); a1 = g.sample(boxblur(S, max(1, round(55 / h))), V); a2 = g.sample(boxblur(S, max(2, round(230 / h))), V); ao = np.clip(1 - np.maximum(a1 - .5, 0) * 1.3 - np.maximum(a2 - .5, 0) * 1.25, .22, 1); edge = np.clip((.5 - a1) * 3.2, 0, 1); del S
    z = V[:, 2]; flat = np.clip((N[:, 2] - .80) / .15, 0, 1); gp = type("G", (), {})(); gp.X, gp.Y, gp.Z = V[:, 0], V[:, 1], z; t, s, RL, rz = ramp(gp); onr = (s < 200) & (t > -60) & (t < RL + 60)
    dirt = flat * np.maximum(np.clip(1 - np.abs(z) / 24, 0, 1), np.maximum(np.clip(1 - np.abs(z - 320) / 30, 0, 1) * (V[:, 0] < -1500), np.clip(1 - np.abs(z - rz) / 40, 0, 1) * onr)); dirt *= np.clip((ao - .30) / .35, .15, 1)
    nz = g.sample(noise(g, 300, 16), V); big = g.sample(noise(g, 1100, 17), V); shore = V[:, 1] + 1500; wet = np.clip(1 - shore / 170, 0, 1) * np.clip((260 - z) / 200, 0, 1)
    wet = np.maximum(wet, np.clip((V[:, 1] < -1500) * (1.1 - np.abs(N[:, 2])), 0, 1) * np.clip(.35 + big * .9, 0, 1)); wet = np.maximum(wet, np.clip((nz * .5 + big * .8 - .30) * 2.6, 0, 1) * np.clip(1.1 - np.abs(N[:, 2]), 0, 1))
    col = np.column_stack([ao, dirt, wet, edge]).astype(np.float32); log("attributes")
    lab = tile_of(V[T].mean(1)); names = sorted(set(lab)); cnt = {n: (lab == n).sum() for n in names}; merge = {}
    for n in names:
        if cnt[n] < (300 if GREY else 3000):                                              # fold crumbs into the nearest big tile
            c = V[T[lab == n]].mean((0, 1)); big = [m for m in names if cnt[m] >= (300 if GREY else 3000)]; merge[n] = min(big, key=lambda m: np.linalg.norm(V[T[lab == m]].mean((0, 1)) - c))
    for a, b in merge.items(): lab[lab == a] = b
    out = []; tot = 0
    for n in sorted(set(lab)):
        v, t_, u = compact(V, T[lab == n]); r = 1. if GREY else (.40 if n.startswith("Hall") else .34); out.append(mesh_tile("SM_Cavern_" + n, v, t_, N[u], col[u], int(len(t_) * r))); k = tris(out[-1]); tot += k; log(n, len(t_), "->", k)
    log("skin total", tot); return out, F, g, L


def backing(F, g):
    """Closed slab wrapped round the real hollow: grown from the finished field, so it can never show inside."""
    k = max(1, round(88 / g.h)); m = [n // k * k for n in F.shape]; air = (F[:m[0], :m[1], :m[2]] > 0).reshape(m[0] // k, k, m[1] // k, k, m[2] // k, k).any((1, 3, 5)); air = np.pad(air, 5)

    def grow(A, n):
        for _ in range(n):
            B = A.copy()
            for ax in range(3): B[tuple(slice(1, None) if i == ax else slice(None) for i in range(3))] |= A[tuple(slice(0, -1) if i == ax else slice(None) for i in range(3))]; B[tuple(slice(0, -1) if i == ax else slice(None) for i in range(3))] |= A[tuple(slice(1, None) if i == ax else slice(None) for i in range(3))]
            A = B
        return A
    inner = grow(air, 2); outer = grow(inner, 2); S = np.where(outer & ~inner, -1., 1.).astype(np.float32); hh = k * g.h; lo = g.lo + (k - 1) * g.h / 2 - 5 * hh; gg = Grid(lo, lo + hh * (np.array(S.shape) - 1), hh); gg.n = np.array(S.shape); gg.ax = [lo[i] + np.arange(S.shape[i]) * hh for i in range(3)]; gg.X, gg.Y, gg.Z = np.meshgrid(*gg.ax, indexing="ij", sparse=True)
    rel = [A - c for A, c in zip((gg.X, gg.Y, gg.Z), CRACK)]; t = sum(a * b for a, b in zip(rel, OUT)); r = np.sqrt(sum(a * a for a in rel) - t * t); S = np.where((r < 760 + .9 * np.maximum(t, 0)) & (t > 150), 1, S); V, Q = nets(S, gg)
    me = mesh_tile("SM_Cavern_Backing", V, tri(V, Q), vnormals(V, tri(V, Q)), np.ones((len(V), 4), np.float32), 26000); return me


# ---------------------------------------------------------------- the rest
def river_water(F, g):
    """One sheet just under the floor's level. Its edges always end inside the bank. U runs downstream, V across, both in metres."""
    xs, ys = np.arange(-2500, 8201, 100.), np.arange(-2260, -1439, 41.); X, Y = np.meshgrid(xs, ys, indexing="ij"); V = np.column_stack([X.ravel(), Y.ravel(), np.full(X.size, WATER)]); I = np.arange(X.size).reshape(X.shape); Q = np.stack([I[:-1, :-1], I[1:, :-1], I[1:, 1:], I[:-1, 1:]], -1).reshape(-1, 4)
    f = g.sample(F, V); Q = Q[f[Q].max(1) > -14]; V, Q, _ = compact(V, Q); m = MB(); m.add(V, [q[::-1].tolist() for q in Q], "M_Water", [[(V[i][0] / 100, V[i][1] / 100) for i in q[::-1]] for q in Q], True); ob = m.build("SM_Cavern_River", weighted=False)
    if sum(p.normal.z for p in ob.data.polygons) < 0: ob.data.flip_normals()
    return ob


def glow_worms(F, g):
    """Tiny points of cold light on the far roof, like glow-worms: scale and depth for almost nothing."""
    rng = np.random.default_rng(5); V, Q = nets(F, g); N = g.grad(F, V, 40); K = g.sample(noise(g, 620, 18), V); far = np.linalg.norm(V[:, :2] - (300, 0), axis=1); ok = (N[:, 2] < -.25) & (V[:, 2] > 1500) & (far > 3200) & (K > .72); P = V[ok]; Np = N[ok]; I = rng.permutation(len(P))[:110]; m = MB()
    O = np.array([(1, 0, 0), (0, 1, 0), (-1, 0, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)], float); T = [[0, 1, 4], [1, 2, 4], [2, 3, 4], [3, 0, 4], [1, 0, 5], [2, 1, 5], [3, 2, 5], [0, 3, 5]]
    for i in I: s = rng.choice([1.8, 2.6, 3.8], p=[.6, .3, .1]) * (1 + np.linalg.norm(P[i][:2]) / 7000); m.add(O * [s, s, s * 1.7] + P[i] - Np[i] * -s * .6, T, "M_Glow", [[(0, 0), (1, 0), (.5, 1)]] * 8)
    ob = m.build("SM_Cavern_GlowWorms", weighted=False); outward(ob); return ob


def outside():
    """Seen only as a sliver through the crack: the ravine rim, a church and a few roofs, high above. Keeps clear of the sun line."""
    sys.path.insert(0, os.path.join(ART, "scripts")); import outside as v1; m = MB(); rng = np.random.default_rng(12); d0 = CRACK - (-300, 100, 165); d0 = d0 / np.linalg.norm(d0); far = 5200.; C = CRACK + d0 * far; az = math.degrees(math.atan2(d0[1], d0[0]))
    h = d0.copy(); h[2] = 0; h /= np.linalg.norm(h); side = np.array((-h[1], h[0], 0)); base = C - (0, 0, 520)
    def at(s, u, dz=0): return base + side * s + h * u + (0, 0, dz + 60 * math.sin(s / 300) + u * .25)
    S = np.linspace(-3200, 3200, 26); U = [-160, -60, 120, 700, 1500]; V = [at(s, u, (-1900 if k == 0 else 0) + rng.uniform(-30, 30)) for s in S for k, u in enumerate(U)]; nu = len(U)
    for j in range(nu - 1): m.add(V, [[i * nu + j, (i + 1) * nu + j, (i + 1) * nu + j + 1, i * nu + j + 1] for i in range(len(S) - 1)], "M_Rock" if j == 0 else "M_Grass", [[(V[q][1] / 900, V[q][2] / 900) for q in (i * nu + j, (i + 1) * nu + j, (i + 1) * nu + j + 1, i * nu + j + 1)] for i in range(len(S) - 1)], True)
    keep = v1.pos; cols = ((0, 3), (1, 4), (15, 5), (2, 3), (1, 5), (0, 4))
    for k, s in enumerate((-1250, -860, -430, -60, 330, 700, 1150)):
        p = at(s, 130 + 90 * (k % 2)); v1.pos = lambda a, r, dz=0, p=p: p + (0, 0, dz); v1.house(m, az, 0, 330, 270, 190 + 60 * (k % 3 == 1), 160, *cols[k % 6], rng.uniform(-18, 18))
    p = at(150, 620); v1.pos = lambda a, r, dz=0, p=p: p + (0, 0, dz); v1.church(m, az, 0, .75); v1.pos = keep; ob = m.build("SM_Cavern_Outside", weighted=False); bm = bmesh.new(); bm.from_mesh(ob.data); gi = [i for i, s in enumerate(ob.data.materials) if s.name.startswith("M_Village")][0]; bmesh.ops.recalc_face_normals(bm, faces=[f for f in bm.faces if f.material_index == gi])
    c = Vector((START[0] / 100, -START[1] / 100, 0))
    for f in bm.faces:
        if f.material_index != gi and f.normal.dot(c - f.calc_center_median()) < 0 and f.normal.z < .5: f.normal_flip()
        elif f.material_index != gi and f.normal.z < 0 and abs(f.normal.z) >= .5: f.normal_flip()
    bm.to_mesh(ob.data); bm.free(); finish(ob); return ob


def main():
    reset(); [os.remove(os.path.join(common.EXPORT, f)) for f in os.listdir(common.EXPORT) if os.path.isfile(os.path.join(common.EXPORT, f))]
    obs, F, g, L = skin(); names = []; np.savez_compressed(os.path.join(HERE, "field_cache.npz"), F=F[::2, ::2, ::2].astype(np.float16), lo=g.lo, h=g.h * 2)
    A = "World origin. Triplanar material; vertex colour R=AO G=dirt B=wet A=edge. Nanite on."
    for ob in obs: export(ob, "room", "world origin", "complex", A, nanite=True, fallback_percent=100 if GREY or "Hall" in ob.name else 40); names.append(ob.name)
    b = backing(F, g); export(b, "room", "world origin", "none", "Light blocker behind the skin, never seen. Cast shadows, keep out of Lumen and distance fields.", nanite=False, two_sided_shadow=True); names.append(b.name); log("backing")
    for ob, col, note in [(river_water(F, g), "none", "River water. No collision: the bed below is shallow."), (glow_worms(F, g), "none", "Emissive. No shadows."), (outside(), "none", "Lighting channel 1 only")]:
        x = dict(lighting_channels=[1], cast_shadow=False, nanite=False) if ob.name.endswith("Outside") else dict(nanite=True, fallback_percent=60) if "Rubble" in ob.name else dict(nanite=False, cast_shadow=False)
        export(ob, "room", "world origin", col, note, **x); names.append(ob.name)
    write_extra(F, g); import golive; golive.swap(names); log("done")


def write_extra(F, g):
    write_json({"units": "Unreal cm", "floor": FLOOR, "river": dict(y=RIVER_Y, x=[FLOOR[0][0], FLOOR[1][0]], water_z=WATER, bed_z=BEDZ), "lookout": LOOK.tolist(), "ramp": [v.tolist() for v in RAMP], "pillars": [dict(at=p, radius=r + 60) for p, r in PILLARS], "alcoves": [dict(centre=c, half=h) for c, h, _ in ALCOVES],
                "keep_solid": dict(wall="-X", y=TUNNEL[0], half_width=TUNNEL[1], use="village stairs"), "safe_respawn": [-700, 150, 0], "crack_direction_up": OUT.round(4).tolist()}, "layout_notes.json")


if __name__ == "__main__": main()
