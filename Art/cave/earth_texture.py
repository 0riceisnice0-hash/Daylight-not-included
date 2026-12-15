"""T_Earth_BC from ref/earth.png: evened out and seams blended. blender -b -P earth_texture.py"""
import bpy, os, numpy as np
H = os.path.dirname(os.path.abspath(__file__)); N, M = 1024, 1280; im = bpy.data.images.load(os.path.join(H, "ref", "earth.png")); im.scale(M, M); a = np.empty(M * M * 4, np.float32); im.pixels.foreach_get(a); a = a.reshape(M, M, 4)[:, :, :3].astype(float)
b = M - N; w = np.arange(b) / (b - 1); w = (w * w * (3 - 2 * w))[:, None, None]; y = a[:N].copy(); y[:b] = a[N:] * (1 - w) + a[:b] * w; w = w.transpose(1, 0, 2); z = y[:, :N].copy(); z[:, :b] = y[:, N:] * (1 - w) + y[:, :b] * w
f = np.fft.fftfreq(N); g = np.exp(-2 * (np.pi * 130) ** 2 * (f[:, None] ** 2 + f[None] ** 2)); low = np.stack([np.fft.ifft2(np.fft.fft2(z[:, :, c]) * g).real for c in range(3)], -1); z = np.clip(z - .8 * (low - low.mean((0, 1))), 0, 1)
def save(x, p):
    o = bpy.data.images.new("o", x.shape[1], x.shape[0]); o.pixels.foreach_set(np.concatenate([x, np.ones((*x.shape[:2], 1))], 2).astype(np.float32).ravel()); o.filepath_raw = p; o.file_format = "PNG"; o.save()
save(z, os.path.join(os.path.dirname(H), "textures", "T_Earth_BC.png")); save(np.tile(z, (2, 2, 1))[::2, ::2], os.path.join(os.path.dirname(H), "previews", "cavern", "tile.png")); print("mean", z.mean((0, 1)))
