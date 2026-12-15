"""T_Cavern_M (neutral, 0.5 = no change), T_Cavern_N from ref/rock_neutral.png: evened out, contrast raised, seams blended. blender -b -P rock_texture.py"""
import bpy, os, numpy as np
H = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(os.path.dirname(H), "textures"); N = 1024
im = bpy.data.images.load(os.path.join(H, "ref", "rock_neutral.png")); im.scale(1280, 1280); a = np.empty(1280 * 1280 * 4, np.float32); im.pixels.foreach_get(a); a = a.reshape(1280, 1280, 4)[:, :, 1].astype(float)
def save(x, p):
    if x.ndim == 2: x = np.repeat(x[:, :, None], 3, 2)
    o = bpy.data.images.new("o", x.shape[1], x.shape[0]); o.colorspace_settings.name = "Non-Color"; o.pixels.foreach_set(np.concatenate([x, np.ones((*x.shape[:2], 1))], 2).astype(np.float32).ravel()); o.filepath_raw = p; o.file_format = "PNG"; o.save()
def blur(x, s, per=True):
    f = np.fft.fftfreq(len(x)); g = np.exp(-2 * (np.pi * s) ** 2 * (f[:, None] ** 2 + f[None] ** 2)); return np.fft.ifft2(np.fft.fft2(x) * g).real
def wrap(x):
    """Cross-fade the spare 256 px border over the opposite edge."""
    b = 1280 - N; w = np.clip(np.arange(b) / (b - 1), 0, 1); w = w * w * (3 - 2 * w); y = x[:N].copy(); y[:b] = x[N:] * (1 - w[:, None]) + x[:b] * w[:, None]; z = y[:, :N].copy(); z[:, :b] = y[:, N:] * (1 - w) + y[:, :b] * w; return z
t = wrap(a); d = t - blur(t, 120); d /= d.std(); d = np.tanh(d / 3.2) * 3.2; bc = np.clip(.5 + d * .085, .12, .9)
save(bc, os.path.join(OUT, "T_Cavern_M.png"))
h = blur(d, 1.6) * .6 + blur(d, 7) * 2.2; gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)); gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)); k = 2.6; n = np.stack([-gx * k, gy * k, np.ones_like(h)], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True)
save(n * .5 + .5, os.path.join(OUT, "T_Cavern_N.png")); print("std slope", gx.std() * k)
save(np.tile(bc, (2, 2)), os.path.join(os.path.dirname(H), "previews", "cavern", "tile.png"))
