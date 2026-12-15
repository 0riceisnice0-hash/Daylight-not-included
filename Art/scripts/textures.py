"""All textures are painted procedurally in numpy; nothing is downloaded.
BC is authored in sRGB, N is DirectX (green down), ORM = occlusion, roughness, metallic."""
import os, sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *


def save(name, a):
    h, w = a.shape[:2]; im = bpy.data.images.new(name, w, h, alpha=False)
    if not name.endswith("_BC"): im.colorspace_settings.name = "Non-Color"
    px = np.ones((h, w, 4), np.float32); px[..., :3] = np.clip(a, 0, 1); im.pixels.foreach_set(px.ravel())
    tmp = os.path.join(TEX, name + ".part"); im.filepath_raw = tmp; im.file_format = "PNG"; im.save(); swap(tmp, os.path.join(TEX, name + ".png")); bpy.data.images.remove(im); print("TEX", name, w)


def fft_noise(n, lo, hi, seed, stretch=(1, 1)):
    """Tileable band noise, frequencies lo..hi cycles per tile, unit std."""
    r = np.random.default_rng(seed); f = np.fft.fftfreq(n) * n
    k = np.hypot(f[None, :] * stretch[0], f[:, None] * stretch[1])
    A = np.where((k >= lo) & (k <= hi), 1 / np.maximum(k, 1), 0)
    x = np.fft.ifft2(np.fft.fft2(r.normal(size=(n, n))) * A).real
    return ((x - x.mean()) / x.std()).astype(np.float32)


def blur(a, s):
    n = a.shape[0]; f = np.fft.fftfreq(n); g = np.exp(-2 * (np.pi * s) ** 2 * (f[None, :] ** 2 + f[:, None] ** 2)); return np.fft.ifft2(np.fft.fft2(a) * g).real.astype(np.float32)


def voronoi(n, k, seed, warp=None, jitter=.9):
    """Tileable Voronoi with k cells across. Returns F1, F2-F1 edge distance, id random, offset to the seed."""
    r = np.random.default_rng(seed); S = .5 + jitter * (r.random((k, k, 2)) - .5); ID = r.random((k, k)).astype(np.float32)
    c = (np.arange(n) + .5) / n * k; X, Y = np.meshgrid(c, c)
    if warp is not None: X = X + warp[0]; Y = Y + warp[1]
    ix, iy = np.floor(X).astype(int), np.floor(Y).astype(int)
    F1 = np.full((n, n), 9., np.float32); F2 = F1.copy(); I = np.zeros((n, n), np.float32); ox = I.copy(); oy = I.copy()
    for dx in range(-2, 3):
        for dy in range(-2, 3):
            jx, jy = ix + dx, iy + dy; s = S[jy % k, jx % k]
            ux = X - jx - s[..., 0]; uy = Y - jy - s[..., 1]; d = np.hypot(ux, uy); m = d < F1
            F2 = np.where(m, F1, np.minimum(F2, d)); F1 = np.where(m, d, F1); I = np.where(m, ID[jy % k, jx % k], I); ox = np.where(m, ux, ox); oy = np.where(m, uy, oy)
    return F1, F2 - F1, I, ox, oy


def normal(h, strength):
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * strength; dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * strength
    n = np.stack([-dx, dy, np.ones_like(h)], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True); return n * .5 + .5


def cav(h, s):
    d = h - blur(h, s); return d / (d.std() + 1e-9)


def mix(a, b, t):
    t = np.clip(t, 0, 1)[..., None]; return np.asarray(a) * (1 - t) + np.asarray(b) * t


def orm(ao, r, m=0.):
    return np.stack([np.broadcast_to(np.clip(ao, 0, 1), r.shape), r, np.full_like(r, m) if np.isscalar(m) else m], -1)


def put(mat, bc, h, ns, ao, r, m=0.):
    save(f"T_{mat}_BC", bc); save(f"T_{mat}_N", normal(h, ns)); save(f"T_{mat}_ORM", orm(ao, r, m))


def facets(n, k, seed, tilt, wamp=.12):
    """Chisel-cut planes: every Voronoi cell is a tilted plane."""
    w = [fft_noise(n, 2, 14, seed + i) * wamp for i in (1, 2)]; F1, E, I, ox, oy = voronoi(n, k, seed, w)
    a = I * 40; return (np.cos(a) * ox + np.sin(a) * oy) * tilt + (I - .5) * tilt * .6, E, I


def rock(n=2048):
    h1, e1, i1 = facets(n, 4, 1, .5, .05); h2, e2, i2 = facets(n, 11, 5, .28, .05); soft = fft_noise(n, 1, 5, 9); grain = fft_noise(n, 60, 400, 10); med = fft_noise(n, 8, 40, 11)
    h1, h2 = blur(h1, 7), blur(h2, 4)
    gate = np.clip(soft * .9 - .15, 0, 1)
    h = h1 * .30 + h2 * .42 * gate + med * .022 + fft_noise(n, 3, 12, 15) * .05 + grain * .003
    edge = cav(h, 10); c = mix((.36, .405, .50), (.50, .545, .62), .5 + soft * .28 + blur(i1 - .5, 6) * .7 + blur(i2 - .5, 4) * .45 * gate + med * .05)
    c = mix(c, (.47, .43, .52), np.clip(fft_noise(n, 1, 4, 12) * .5 - .1, 0, .45))                # violet patches
    c = mix(c, (.40, .50, .50), np.clip(fft_noise(n, 1, 6, 13) * .5 - .25, 0, .5))                # mineral teal
    c = mix(c, (.72, .75, .78), np.clip(edge - 1.3, 0, 1) * .4); c = mix(c, (.20, .22, .31), np.clip(-edge - 1.3, 0, 1) * .4)
    sp = fft_noise(n, 80, 200, 14); c = mix(c, (.62, .65, .70), np.clip(sp - 3.1, 0, 1) * .35)
    c = c * (1 + .025 * med + .012 * grain)[..., None]
    put("Rock", c, h, n / 55, 1 - np.clip(-edge - .4, 0, 1.5) * .3, np.clip(.78 + .05 * med - .06 * np.clip(edge, 0, 2), .5, .95))


def dirt(n=2048):
    lump = fft_noise(n, 3, 20, 20); fine = fft_noise(n, 30, 160, 21); w = [fft_noise(n, 4, 20, 22 + i) * .1 for i in (0, 1)]
    F1, E, I, ox, oy = voronoi(n, 22, 24, w); big = (I > .88); peb = np.where(big, np.clip(1 - (F1 / (.22 + .25 * (I - .88) * 8)) ** 2, 0, 1), 0); peb = blur(np.sqrt(peb), 1.5)
    F1b, _, Ib, _, _ = voronoi(n, 60, 25, None); p2 = blur(np.where(Ib > .88, np.clip(1 - (F1b / .33) ** 2, 0, 1), 0) ** .5, 1)
    h = lump * .10 + fine * .016 + peb * .30 + p2 * .08
    c = mix((.34, .245, .185), (.50, .375, .275), .5 + lump * .22 + fine * .05); c = mix(c, (.42, .35, .33), np.clip(fft_noise(n, 1, 4, 26) * .4, 0, .6))
    c = mix(c, mix((.47, .48, .54), (.60, .56, .52), I), np.clip(peb * 2.2, 0, 1)); c = mix(c, (.55, .47, .40), np.clip(p2 * 1.6, 0, 1) * .8)
    e = cav(h, 9); c = mix(c, (.2, .14, .12), np.clip(-e - .6, 0, 1) * .5)
    put("Dirt", c, h, n / 60, 1 - np.clip(-e, 0, 1.5) * .25, np.clip(.9 - .1 * peb, 0, 1))


def soil(n=1024):
    w = [fft_noise(n, 4, 24, 30 + i) * .18 for i in (0, 1)]; F1, E, I, _, _ = voronoi(n, 15, 32, w); F2, _, I2, _, _ = voronoi(n, 34, 33, w)
    h = np.sqrt(np.clip(1 - (F1 / .75) ** 2, 0, 1)) * (.4 + .6 * I) * .6 + np.sqrt(np.clip(1 - (F2 / .7) ** 2, 0, 1)) * .25 * I2; h = blur(h, 1.2)
    e = cav(h, 8); c = mix((.21, .135, .10), (.36, .235, .165), h * .9 + .1); c = mix(c, (.11, .065, .055), np.clip(-e, 0, 1) * .6); c = mix(c, (.86, .84, .78), (np.where(I2 > .965, np.clip(1 - F2 / .3, 0, 1), 0) * 3))
    put("Soil", c, h, n / 45, 1 - np.clip(-e, 0, 1.5) * .35, np.full((n, n), .93, np.float32))


def wood(n=1024):
    """Grain runs along V; four boards across U so neighbours differ."""
    g = fft_noise(n, 2, 90, 40, (1, 9)); f = fft_noise(n, 20, 300, 41, (1, 14)); wv = fft_noise(n, 1, 6, 42)
    u = (np.arange(n) + .5) / n; U, V = np.meshgrid(u, u)
    ring = np.sin((U * 16 + wv * .32 + .10 * np.sin(V * 2 * np.pi * 2 + U * 2 * np.pi)) * 2 * np.pi * 1.0)
    r = np.random.default_rng(4); kn = np.zeros((n, n))
    for _ in range(7):
        x, y = r.random(2); dx = (U - x + .5) % 1 - .5; dy = ((V - y + .5) % 1 - .5) * .55; d = np.hypot(dx, dy); kn = np.maximum(kn, np.exp(-(d / .016) ** 2)); ring = np.where(d < .05, np.sin(d * 900) * .8, ring)
    h = ring * .07 + f * .03 + g * .03 - kn * .1
    c = mix((.60, .385, .205), (.80, .575, .34), .5 + ring * .22 + g * .12 + f * .06); c = mix(c, (.36, .20, .11), kn * .85); c = mix(c, (.48, .29, .16), np.clip(-f - 1.2, 0, 1) * .6)
    put("Wood", c, h, n / 130, 1 - np.clip(-f - 1, 0, 1) * .2, np.clip(.62 + .05 * f, 0, 1))


def metal(n=1024):
    w = [fft_noise(n, 3, 20, 50 + i) * .25 for i in (0, 1)]; _, E, I, _, _ = voronoi(n, 14, 52, w); b = fft_noise(n, 20, 300, 53, (1, 10)); s = fft_noise(n, 1, 6, 54)
    sc = np.clip(fft_noise(n, 40, 220, 55, (6, 1)) - 2.2, 0, 1)
    c = mix((.60, .63, .67), (.76, .78, .80), .5 + (I - .5) * .5 + s * .12 + b * .03); c = mix(c, (.42, .36, .33), np.clip(s * .6 - .9, 0, .6))
    put("Metal", c, b * .012 - sc * .05, n / 200, np.ones((n, n), np.float32), np.clip(.40 + (I - .5) * .12 + s * .04 + .2 * sc, .2, .8), .9)


PAINT = [(.93, .41, .10), (.99, .80, .14), (.08, .54, .55), (.93, .88, .76), (.82, .17, .13), (.15, .23, .39), (.34, .63, .26), (.18, .19, .22),
         (1, .96, .82), (.93, .50, .54), (.42, .71, .91), (.085, .085, .10), (.62, .43, .26), (.46, .33, .62), (.70, .80, .22), (.52, .55, .58)]
VILL = [(.96, .90, .77), (.97, .95, .91), (.94, .74, .62), (.83, .36, .19), (.73, .20, .16), (.30, .42, .60), (.24, .33, .46), (.20, .48, .52),
        (.48, .31, .20), (.66, .63, .60), (.83, .72, .53), (.40, .27, .19), (.42, .66, .25), (.22, .47, .26), (.99, .93, .72), (.96, .78, .38)]


def atlas(mat, cols, rough, n=1024):
    m = n // 4; c = np.zeros((n, n, 3)); R = np.full((n, n), rough, np.float32); s = fft_noise(n, 3, 24, 60); f = fft_noise(n, 30, 200, 61)
    v = np.tile(np.linspace(-1, 1, m)[:, None], (1, m))
    for i, k in enumerate(cols):
        x, y = (i % 4) * m, (3 - i // 4) * m; c[y:y + m, x:x + m] = np.array(k) * (1 + .05 * v)[..., None]
        if mat == "MetalPainted" and i in (11, 12): R[y:y + m, x:x + m] = .85
    c *= (1 + .03 * s + .012 * f)[..., None]
    put(mat, c, s * .01 + f * .006, n / 260, np.ones((n, n), np.float32), np.clip(R + .04 * s, 0, 1))


def leaf(n=1024):
    """One leaflet per tile: midrib up the middle, tip at V=1."""
    u = (np.arange(n) + .5) / n; U, V = np.meshgrid(u, u); a = np.abs(U - .5) * 2
    side = np.abs(((V - a * .34) * 7.5) % 1 - .5) * 2; vein = np.clip((side - .86) / .14, 0, 1) * np.clip(1.1 - a, 0, 1); rib = np.exp(-(a / .035) ** 2); s = fft_noise(n, 2, 12, 70); f = fft_noise(n, 30, 200, 71)
    puff = np.cos((side) * np.pi) * -.5 * np.clip(1 - a * .5, 0, 1)
    c = mix((.145, .40, .115), (.40, .66, .17), .32 + .30 * a + .18 * V + s * .08 + f * .02 - puff * .0); c = mix(c, (.60, .80, .33), np.clip(vein * .55 + rib * .8, 0, 1)); c = mix(c, (.09, .29, .11), np.clip(.5 - V * 1.4, 0, .4) * (1 - rib))
    put("Leaf", c, -vein * .25 - rib * .4 + s * .02 - .22 * np.clip(side, 0, .86) ** 3, n / 70, np.ones((n, n), np.float32), np.clip(.52 + .04 * s, 0, 1))


def stem(n=1024):
    g = fft_noise(n, 3, 60, 80, (1, 8)); s = fft_noise(n, 1, 8, 81); c = mix((.27, .46, .13), (.53, .70, .26), .5 + g * .18 + s * .12)
    put("Stem", c, g * .03, n / 200, np.ones((n, n), np.float32), np.full((n, n), .6, np.float32))


def tomato(n=1024):
    """Ripe colour, V=1 at the calyx. Ripeness blending is done in the material."""
    u = (np.arange(n) + .5) / n; U, V = np.meshgrid(u, u); s = fft_noise(n, 1, 8, 90); f = fft_noise(n, 60, 250, 91)
    c = mix((.80, .075, .045), (.93, .17, .07), .45 + s * .16); sh = np.clip((V - .80 + s * .02 + .02 * np.sin(U * 2 * np.pi * 10)) * 6, 0, 1); c = mix(c, (.97, .46, .12), sh * .6); c = mix(c, (1, .5, .3), np.clip(f - 2.9, 0, 1) * .5)
    put("Tomato", c, s * .01, n / 300, np.ones((n, n), np.float32), np.clip(.18 + .03 * s, .1, .4))


def grass(n=1024):
    g = fft_noise(n, 10, 120, 100, (1, 5)); s = fft_noise(n, 1, 7, 101); m = fft_noise(n, 5, 25, 102); c = mix((.26, .47, .14), (.60, .76, .26), .5 + s * .2 + g * .12 + m * .1); c = mix(c, (.80, .80, .34), np.clip(s * .4 - .3, 0, .4))
    put("Grass", c, g * .05 + m * .04, n / 160, 1 - np.clip(-g - .8, 0, 1) * .3, np.full((n, n), .85, np.float32))


def glass(n=1024):
    s = fft_noise(n, 1, 5, 110); sm = np.clip(fft_noise(n, 3, 30, 111, (1, 3)) - 1.6, 0, 1)
    put("Glass_Mirror", mix((.90, .95, .97), (.86, .93, .96), .5 + s * .3), s * 0, 1, np.ones((n, n), np.float32), np.clip(.03 + sm * .08, 0, 1), 1.)


reset()
only = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
JOBS = dict(rock=rock, dirt=dirt, soil=soil, wood=wood, metal=metal, paint=lambda: atlas("MetalPainted", PAINT, .42), village=lambda: atlas("Village", VILL, .8), leaf=leaf, stem=stem, tomato=tomato, grass=grass, glass=glass)
for k, fn in JOBS.items():
    if not only or k in only: fn()
