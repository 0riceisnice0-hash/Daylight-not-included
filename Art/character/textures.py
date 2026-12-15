"""Tiling relief for the farmer's clay, cloth and wool, painted with numpy. 1 tile = 10 cm. blender -b --python textures.py
T_<kind>_N: tangent normals, green down (Unreal). T_<kind>_D: R colour variation, G roughness variation, B where dirt settles first."""
import bpy, os, numpy as np
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "export", "character", "relief"); os.makedirs(OUT, exist_ok=True)
N = 1024; rng = np.random.default_rng(11); U, V = np.meshgrid(np.arange(N) / N, np.arange(N) / N)


def fbm(lo, hi, slope=1.0):
    """Periodic noise between two frequencies, unit range."""
    f = np.fft.fftfreq(N, 1 / N); r = np.hypot(*np.meshgrid(f, f)); s = np.where((r >= lo) & (r <= hi), 1 / np.maximum(r, 1) ** slope, 0)
    a = np.real(np.fft.ifft2(np.fft.fft2(rng.normal(size=(N, N))) * s)); return a / (np.abs(a).max() + 1e-9)


def save(name, a):
    im = bpy.data.images.new(name, N, N); px = np.ones((N, N, 4), np.float32); px[..., :3] = np.clip(a, 0, 1)
    im.colorspace_settings.name = "Non-Color"; im.pixels.foreach_set(px.ravel()); im.filepath_raw = os.path.join(OUT, name + ".png"); im.file_format = "PNG"; im.save()


def finish(kind, h, strength, colour, rough):
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * strength; gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * strength
    n = np.stack([-gx, gy, np.ones_like(h)], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True); save(f"T_{kind}_N", n * .5 + .5)
    m = fbm(2, 60, 1.1).ravel(); z = np.empty(N * N); z[m.argsort()] = np.linspace(0, 1, N * N); z = z.reshape(N, N)      # evenly spread, so a dirt level of .3 covers about a third
    save(f"T_{kind}_D", np.stack([colour, rough, z], -1))


# clay: soft dents, a few fingerprints, fine grit
h = fbm(2, 9, 1.2) * .9 + fbm(10, 60, 1.0) * .35
for _ in range(9):
    cx, cy, r, t, f = rng.random(), rng.random(), rng.uniform(.06, .1), rng.uniform(0, np.pi), rng.uniform(95, 120)
    dx = (U - cx + .5) % 1 - .5; dy = (V - cy + .5) % 1 - .5; x = dx * np.cos(t) + dy * np.sin(t); y = -dx * np.sin(t) + dy * np.cos(t)
    q = np.sqrt((x * 1.35) ** 2 + (y + .35 * r) ** 2); m = np.clip(1 - np.sqrt((x / r * 1.3) ** 2 + (y / r) ** 2), 0, 1) ** .6
    h += m * (np.sin(q * f * 2 * np.pi + 3 * fbm(2, 5)) * .10 - .22)
h += fbm(80, 240, .3) * .07
finish("Clay", h, 7.5, .5 + .5 * fbm(2, 24, .9), .5 + .5 * fbm(6, 80, .6))
# cloth: coarse plain weave with uneven threads
n = 16; w1 = fbm(1, 8) * .006; w2 = fbm(1, 8) * .006; u = (U + w1) * n; v = (V + w2) * n; iu, iv = np.floor(u).astype(int) % n, np.floor(v).astype(int) % n
over = (iu + iv) % 2 == 0; fu, fv = u % 1 - .5, v % 1 - .5; tu, tv = rng.uniform(.8, 1.1, n)[iu], rng.uniform(.8, 1.1, n)[iv]
warp = np.sqrt(np.clip(1 - (2 * fu / tu) ** 2, 0, 1)) * (.55 + .45 * np.cos(fv * np.pi)); weft = np.sqrt(np.clip(1 - (2 * fv / tv) ** 2, 0, 1)) * (.55 + .45 * np.cos(fu * np.pi))
h = np.where(over, np.maximum(warp, weft * .45), np.maximum(weft, warp * .45)); h = h + .12 * np.sin((np.where(over, v, u) * 3 + np.where(over, u, v)) * 2 * np.pi) * h + .25 * fbm(40, 300, .4)
thread = np.where(over, rng.normal(0, 1, (n, n))[iu, 0], rng.normal(0, 1, (n, n))[iv, 1])
finish("Cloth", h, 4.6, np.clip(.5 + .10 * thread + .28 * fbm(1, 12, .8) + .5 * (h - .55), 0, 1), .5 + .4 * fbm(6, 80, .6))
# wool: fluffy fibres and small stitches
n = 11; u = U * n; v = V * n * 1.5; s = np.abs((u % 1) - .5); h = np.sqrt(np.clip(1 - ((s - .25) / .25) ** 2, 0, 1)) * (.75 + .25 * np.sin((v + s * 2.2) * 2 * np.pi)) + .5 * fbm(60, 400, .3) + .2 * fbm(3, 14)
finish("Wool", h, 5.0, np.clip(.5 + .45 * (h - .6) + .3 * fbm(1, 20, .7) + .25 * fbm(80, 300, .2), 0, 1), .6 + .3 * fbm(6, 80, .6))
