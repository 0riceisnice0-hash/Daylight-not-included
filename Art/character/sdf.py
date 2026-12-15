"""Small numpy SDF toolkit: grid, noise, primitives, surface nets."""
import numpy as np


class Grid:
    def __init__(s, lo, hi, h):
        s.lo, s.h = np.array(lo, float), float(h)
        s.n = np.ceil((np.array(hi) - s.lo) / h).astype(int) + 1
        s.ax = [(s.lo[i] + np.arange(s.n[i]) * h).astype(np.float32) for i in range(3)]
        s.X, s.Y, s.Z = np.meshgrid(*s.ax, indexing="ij", sparse=True)

    def window(s, c, r):
        a = np.maximum(np.floor((np.asarray(c) - r - s.lo) / s.h).astype(int), 0)
        b = np.minimum(np.ceil((np.asarray(c) + r - s.lo) / s.h).astype(int) + 1, s.n)
        return (None if np.any(a >= b) else tuple(slice(i, j) for i, j in zip(a, b)))

    def sample(s, F, P):
        q = np.clip((np.asarray(P, float) - s.lo) / s.h, 0, s.n - 1.001)
        i = q.astype(int); f = q - i; out = 0
        for a in (0, 1):
            for b in (0, 1):
                for c in (0, 1):
                    w = (f[:, 0] if a else 1 - f[:, 0]) * (f[:, 1] if b else 1 - f[:, 1]) * (f[:, 2] if c else 1 - f[:, 2])
                    out = out + w * F[i[:, 0] + a, i[:, 1] + b, i[:, 2] + c]
        return out

    def grad(s, F, P, e=None):
        e = e or s.h
        g = np.column_stack([s.sample(F, P + e * d) - s.sample(F, P - e * d) for d in np.eye(3)])
        return g / (np.linalg.norm(g, axis=1, keepdims=True) + 1e-9)


def smin(a, b, k):
    h = np.maximum(k - np.abs(a - b), 0) / k
    return np.minimum(a, b) - h * h * k * .25


def smax(a, b, k):
    return -smin(-a, -b, k)


def ell(g, c, r, w=None):
    x, y, z = ((A - ci) for A, ci in zip((g.X, g.Y, g.Z), c))
    k0 = np.sqrt((x / r[0]) ** 2 + (y / r[1]) ** 2 + (z / r[2]) ** 2)
    k1 = np.sqrt((x / r[0] ** 2) ** 2 + (y / r[1] ** 2) ** 2 + (z / r[2] ** 2) ** 2) + 1e-6
    return (k0 * (k0 - 1) / k1).astype(np.float32)


def capsule(g, a, b, ra, rb=None):
    a, b = np.array(a, float), np.array(b, float); rb = ra if rb is None else rb
    d = b - a; L = d @ d
    t = np.clip(((g.X - a[0]) * d[0] + (g.Y - a[1]) * d[1] + (g.Z - a[2]) * d[2]) / L, 0, 1)
    D = np.sqrt((g.X - a[0] - t * d[0]) ** 2 + (g.Y - a[1] - t * d[1]) ** 2 + (g.Z - a[2] - t * d[2]) ** 2)
    return (D - (ra + (rb - ra) * t)).astype(np.float32)


def rbox(g, c, s, r):
    q = [np.abs(A - ci) - (si / 2 - r) for A, ci, si in zip((g.X, g.Y, g.Z), c, s)]
    o = np.sqrt(sum(np.maximum(v, 0) ** 2 for v in q))
    return (o + np.minimum(np.maximum(np.maximum(q[0], q[1]), q[2]), 0) - r).astype(np.float32)


def noise(g, period, rng):
    """Smooth lattice noise, roughly -1..1."""
    M = []
    dims = [int(np.ceil((g.n[i] - 1) * g.h / period)) + 4 for i in range(3)]
    for i in range(3):
        t = np.arange(g.n[i]) * g.h / period; j = t.astype(int); f = t - j
        m = np.zeros((g.n[i], dims[i]), np.float32); r = np.arange(g.n[i])
        m[r, j] = (1 - f) ** 3 / 6; m[r, j + 1] = (3 * f ** 3 - 6 * f ** 2 + 4) / 6
        m[r, j + 2] = (-3 * f ** 3 + 3 * f ** 2 + 3 * f + 1) / 6; m[r, j + 3] = f ** 3 / 6
        M.append(m)
    L = rng.uniform(-1, 1, dims).astype(np.float32) * 1.9
    L = np.tensordot(M[2], L, (1, 2)).transpose(1, 2, 0)
    L = np.tensordot(M[1], L, (1, 1)).transpose(1, 0, 2)
    return np.tensordot(M[0], L, (1, 0))


def nets(F, g):
    """Surface nets. Returns verts (cm) and quads whose winding faces the positive side of F."""
    S = F < 0; n = F.shape
    c = np.zeros(tuple(k - 1 for k in n), np.uint8)
    for a in (0, 1):
        for b in (0, 1):
            for d in (0, 1):
                c += S[a:n[0] - 1 + a, b:n[1] - 1 + b, d:n[2] - 1 + d]
    I = np.argwhere((c > 0) & (c < 8)); idx = np.full(c.shape, -1, np.int32); idx[tuple(I.T)] = np.arange(len(I))
    P = np.zeros((len(I), 3)); W = np.zeros(len(I))
    for ax in range(3):
        o = [i for i in range(3) if i != ax]
        for a in (0, 1):
            for b in (0, 1):
                A = I.copy(); A[:, o[0]] += a; A[:, o[1]] += b; B = A.copy(); B[:, ax] += 1
                fa, fb = F[tuple(A.T)].astype(float), F[tuple(B.T)].astype(float); m = (fa < 0) != (fb < 0)
                p = A[m].astype(float); p[:, ax] += fa[m] / (fa[m] - fb[m]); P[m] += p; W[m] += 1
    V = P / W[:, None] * g.h + g.lo
    Q = []
    for ax in range(3):
        o1, o2 = (ax + 1) % 3, (ax + 2) % 3
        sl = [slice(None)] * 3; sl[ax] = slice(0, -1); A = S[tuple(sl)]; sl[ax] = slice(1, None); B = S[tuple(sl)]
        E = np.argwhere(A != B); E = E[(E[:, o1] > 0) & (E[:, o2] > 0) & (E[:, o1] < n[o1] - 1) & (E[:, o2] < n[o2] - 1)]
        s = A[tuple(E.T)]
        def v(da, db):
            T = E.copy(); T[:, o1] -= da; T[:, o2] -= db; return idx[tuple(T.T)]
        q = np.column_stack([v(1, 1), v(0, 1), v(0, 0), v(1, 0)])
        q[~s] = q[~s][:, ::-1]; Q.append(q)
    return V, np.concatenate(Q)
