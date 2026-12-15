"""Belt rubber: ribbed, scuffed, one stitched joint and two faded arrows to the metre, so that the movement can be seen.
v runs along the belt, 1 tile = 100 cm; u is the belt's width. usage: blender -b -P textures.py"""
import bpy, os, numpy as np
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "textures"); os.makedirs(OUT, exist_ok=True)
W, H = 512, 1024; R = np.random.default_rng(5)
v, u = np.mgrid[0:H, 0:W]; u = (u + .5) / W; v = (v + .5) / H               # row 0 = bottom = start of the belt


def noise(nx, ny):
    """Tileable smooth noise, 0..1."""
    g = R.random((ny, nx)); x, y = u * nx, v * ny; i, j = x.astype(int), y.astype(int); a, b = x - i, y - j; a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)
    f = lambda di, dj: g[(j + dj) % ny, (i + di) % nx]
    return (f(0, 0) * (1 - a) + f(1, 0) * a) * (1 - b) + (f(0, 1) * (1 - a) + f(1, 1) * a) * b


cloud = .5 * noise(5, 9) + .3 * noise(12, 21) + .2 * noise(40, 70); grain = noise(170, 340); streak = noise(60, 5) * noise(7, 4)
edge = np.abs(u - .5) * 2
t = (v * 20) % 1; rib = np.clip((np.cos(2 * np.pi * (t - .5)) + .25) * 1.6, 0, 1) * (edge < .9)          # a rib every 5 cm
height = rib * 1. + .25 * grain + .25 * cloud
height = np.where(edge > .9, .75 + .2 * grain, height)


def arrow(v0):
    d = v - v0 + np.abs(u - .5) * .24; return np.clip(1 - np.abs(d) / .016, 0, 1) ** .4 * (edge < .46)
paint = np.maximum(arrow(.3), arrow(.8)) * np.clip((cloud * 1.5 + grain * .8 + rib * .25) - .62, 0, 1) * 1.5; paint = np.clip(paint, 0, .85)
joint = np.abs(v - .05) < .012; staple = (np.abs(v - .05) < .0095) * (np.abs(((u * 13) % 1) - .5) < .2) * (edge < .88)
scuff = np.clip(streak * 1.7 - .55, 0, 1) * (.4 + .6 * rib) + np.clip(edge - .82, 0, 1) * 1.4 * cloud

base = np.array([.042, .043, .05])[None, None] * (.62 + .5 * cloud + .42 * rib)[..., None]
base = base + scuff[..., None] * np.array([.10, .095, .09]); base = base * (1 - paint[..., None]) + paint[..., None] * np.array([.62, .55, .40])
base = np.where(joint[..., None], base * .45, base); base = np.where(staple[..., None] > 0, np.array([.36, .37, .39]), base)
height = np.where(joint, .2, height) + staple * .9
gx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * 2.2; gy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * 3.4
n = np.dstack([-gx, gy, np.ones_like(gx) * 1.4]); n /= np.linalg.norm(n, axis=2, keepdims=True)           # green points down, as Unreal wants
ao = np.clip(.55 + .45 * rib + .3 * (edge > .9), 0, 1); rough = np.clip(.84 - .16 * rib - .1 * scuff + .1 * (grain - .5), .4, 1); rough = np.where(staple > 0, .38, rough)


def save(name, rgb, srgb):
    c = np.clip(rgb, 0, 1); c = np.where(c <= .0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - .055) if srgb else c
    im = bpy.data.images.new(name, W, H, float_buffer=False); im.colorspace_settings.name = "Non-Color"
    im.pixels.foreach_set(np.dstack([c, np.ones((H, W))]).astype("f4").ravel()); im.filepath_raw = os.path.join(OUT, name + ".png"); im.file_format = "PNG"; im.save(); print("TEXTURE", name)


save("T_Fac_Rubber_BC", base, True); save("T_Fac_Rubber_N", n * .5 + .5, False); save("T_Fac_Rubber_ORM", np.dstack([ao, rough, (staple > 0) * 1.]), False)
