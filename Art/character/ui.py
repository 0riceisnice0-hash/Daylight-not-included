"""Nine-slice plates for the screens: painted steel, enamel sign, paper, pressed tin. Light greys, tinted by the game.
blender -b --python ui.py   ->  Art/export/character/ui/T_UI_*.png"""
import bpy, os, numpy as np
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "export", "character", "ui"); os.makedirs(OUT, exist_ok=True)
N = 256; y, x = np.mgrid[0:N, 0:N] + .5


def noise(seed, lo, hi, slope=1.0):
    r = np.random.default_rng(seed); f = np.fft.fftfreq(N, 1 / N); q = np.hypot(*np.meshgrid(f, f))
    a = np.real(np.fft.ifft2(np.fft.fft2(r.normal(size=(N, N))) * np.where((q >= lo) & (q <= hi), 1 / np.maximum(q, 1) ** slope, 0))); return a / np.abs(a).max()


def plate(r, inset=3):
    """Signed distance to a rounded square, negative inside."""
    h = N / 2 - inset - r; a, b = np.abs(x - N / 2) - h, np.abs(y - N / 2) - h
    return np.hypot(np.maximum(a, 0), np.maximum(b, 0)) + np.minimum(np.maximum(a, b), 0) - r


step = lambda d, w=1.2: np.clip(.5 - d / w, 0, 1)
light = lambda d: ((np.roll(d, 1, 0) - np.roll(d, -1, 0)) + (np.roll(d, 1, 1) - np.roll(d, -1, 1))) / 2.8      # lit from the top left
MID = np.clip((np.minimum(np.minimum(x, N - x), np.minimum(y, N - y)) - 60) / 6, 0, 1)                           # the stretched middle: keep it plain


def save(name, v, a, warm=(1, 1, 1)):
    v = v * (1 - MID) + (v * (1 - MID) + np.mean(v[110:146, 110:146]) * MID) * MID if MID is not None else v
    px = np.ones((N, N, 4), np.float32); px[..., :3] = np.clip(v, 0, 1)[..., None] * np.array(warm); px[..., 3] = np.clip(a, 0, 1)
    im = bpy.data.images.new(name, N, N, alpha=True); im.alpha_mode = "STRAIGHT"; im.pixels.foreach_set(px[::-1].ravel()); im.filepath_raw = os.path.join(OUT, name + ".png"); im.file_format = "PNG"; im.save()


# painted steel: bevelled lip, four rivets, paint worn off the edge
d = plate(13); v = .80 + .03 * noise(1, 3, 30); lip = np.exp(-((d + 5) / 3.2) ** 2); v += lip * light(d) * .34; v *= 1 - .45 * step(-d - 1.6, 3)
wear = np.clip(noise(2, 6, 60, .7) * 2.4 - .35, 0, 1) * np.clip(1 + (d + 4) / 5, 0, 1); v += wear * .5
for cx in (27, N - 27):
    for cy in (27, N - 27):
        q = np.hypot(x - cx, y - cy); v *= 1 - .4 * np.exp(-((np.hypot(x - cx - 1.5, y - cy - 1.8) - 7) / 2.5) ** 2); m = step(q - 6.5); v = v * (1 - m) + m * (.86 + .22 * ((cx - x) + (cy - y)) / 9)
save("T_UI_Plate", v, step(d))
# enamel: domed edge, an inset line, chips down to dark iron
d = plate(30); v = .95 + .015 * noise(3, 2, 12); v += np.exp(-((d + 7) / 5.5) ** 2) * light(d) * .20
v *= 1 - .62 * np.exp(-((d + 19) / 1.9) ** 2)
chip = step(-(noise(4, 5, 40, .9) * 2.2 - .62) * 14 - 1, 3) * np.clip(1 + (d + 3) / 7, 0, 1) > .3; soft = chip.astype(float)
for _ in range(2): soft = (soft + np.roll(soft, 1, 0) + np.roll(soft, -1, 0) + np.roll(soft, 1, 1) + np.roll(soft, -1, 1)) / 5
v = v * (1 - soft) + soft * .16; v *= 1 - .35 * step(-d - 1.4, 2.4)
save("T_UI_Sign", v, step(d))
# paper: hand-torn edge, a fold, a grubby rim
d = plate(5, 7) + 2.6 * noise(5, 4, 50, .7); v = .97 + .035 * noise(6, 3, 100, .5) - .14 * np.exp(d / 9) ; v += np.exp(-((d + 2) / 1.6) ** 2) * .10
v = np.where(d < 0, v, .7); save("T_UI_Paper", v, step(d, 1.8), (1, .985, .95))
# pressed tin: a shallow tray, dark at the top left where it dips
d = plate(17); v = .74 + .03 * noise(7, 3, 40); v -= np.exp(-((d + 9) / 4.5) ** 2) * light(d) * .42; v += np.exp(-((d + 2) / 2.0) ** 2) * .20; v *= 1 - .18 * step(d + 13, 10)
save("T_UI_Slot", v, step(d))
