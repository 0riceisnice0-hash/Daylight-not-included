"""Small hand-made textures for the home set: brass, canvas, moss, water, glow, crystal, cat fur, sky.
Every one is generated here (no outside assets). Written to Art/export/home/textures (build_level reads area texture folders).
usage: blender -b -P textures.py"""
import os, bpy, numpy as np
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "export", "home", "textures")
os.makedirs(OUT, exist_ok=True)
S = 256
rng = np.random.default_rng(11)


def noise(scale, seed=0):
    """Tileable value noise at size S, `scale` cells across."""
    r = np.random.default_rng(seed)
    g = r.random((scale, scale))
    x = np.linspace(0, scale, S, endpoint=False)
    i = x.astype(int); f = x - i; f = f * f * (3 - 2 * f)
    i1 = (i + 1) % scale
    a = g[np.ix_(i, i)] * (1 - f)[None, :] + g[np.ix_(i, i1)] * f[None, :]
    b = g[np.ix_(i1, i)] * (1 - f)[None, :] + g[np.ix_(i1, i1)] * f[None, :]
    return a * (1 - f)[:, None] + b * f[:, None]


def fbm(seed=0, octaves=(4, 8, 16, 32), w=(.5, .25, .15, .1)):
    return sum(wi * noise(o, seed + k) for k, (o, wi) in enumerate(zip(octaves, w)))


def save(name, rgb):
    a = np.clip(np.asarray(rgb, float), 0, 1)
    img = bpy.data.images.new(name, S, S, alpha=True)
    px = np.ones((S, S, 4)); px[..., :3] = a
    img.pixels = px.ravel().tolist()
    img.filepath_raw = os.path.join(OUT, name + ".png"); img.file_format = "PNG"; img.save()
    print("TEXTURE", name)


def col(c): return np.array(c, float)[None, None, :]


n1, n2 = fbm(1), fbm(2)
# brass: warm gold, brushed streaks; ORM = AO, roughness, metal
streak = noise(64, 5)[:, :1] * np.ones((1, S))
save("T_Brass_BC", col((.78, .56, .2)) * (.75 + .35 * n1[..., None]) * (.92 + .1 * streak[..., None]))
save("T_Brass_ORM", np.dstack([np.ones((S, S)), .28 + .25 * n2, np.ones((S, S))]))
# canvas: cream weave with faint patches
y, x = np.mgrid[0:S, 0:S]; weave = .5 + .25 * np.sin(x * .8) * np.sin(y * .8)
save("T_Canvas_BC", col((.86, .76, .56)) * (.82 + .14 * weave[..., None] + .12 * n1[..., None] - .06))
# moss: layered greens
save("T_Moss_BC", col((.07, .2, .06)) * (.55 + .8 * n1[..., None]) + col((.02, .04, 0)) * n2[..., None])
# water: clear blue-green
save("T_Water_BC", col((.2, .52, .62)) * (.8 + .4 * n1[..., None]))
# glow: warm cyan-green mushroom light
save("T_HomeGlow_BC", col((.45, 1.0, .85)) * (.8 + .25 * n1[..., None]))
# crystal: pale violet-blue with bright veins
save("T_Crystal_BC", col((.5, .62, 1.0)) * (.75 + .5 * n2[..., None]))
# cat fur: u runs round the body, v from belly (0) to back (1). Cream belly, ginger above, soft broad tabby bands round the body.
uu = np.linspace(0, 1, S, endpoint=False)[None, :]; vv = np.linspace(0, 1, S)[:, None]
band = .5 + .5 * np.sin(2 * np.pi * 6 * uu + .8 * np.sin(2 * np.pi * vv * 2))
band = np.clip((band - .5) * 2.4, 0, 1) * np.clip((vv - .3) * 5, 0, 1)
belly = np.clip((.36 - vv) * 8, 0, 1)
ginger = col((.95, .52, .16)); dark = col((.74, .33, .08)); cream = col((1., .9, .72))
fur = ginger * (1 - .9 * band[..., None] * 0) + (dark - ginger) * (.55 * band[..., None])
fur = fur * (1 - belly[..., None]) + cream * belly[..., None]
save("T_CatFur_BC", fur * (.96 + .08 * n2[..., None]))
# sky: blue to warm horizon (v is up)
v = np.linspace(0, 1, S)[:, None, None]
save("T_HomeSky_BC", col((.95, .85, .62)) * (1 - v) ** 1.5 + col((.35, .6, .95)) * (1 - (1 - v) ** 1.5) + (.05 * n1[..., None]))
