"""All factory sounds, synthesised here: nothing recorded, nothing downloaded. 44.1 kHz mono 16 bit.
usage: blender -b -P sounds.py      (Blender only for its numpy)"""
import os, wave, numpy as np
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sounds"); os.makedirs(OUT, exist_ok=True)
SR = 44100; R = np.random.default_rng(11)
T = lambda s: np.arange(int(SR * s)) / SR
env = lambda t, a, d: np.minimum(t / a, 1) * np.exp(-t / d)


def band(x, lo, hi):
    X = np.fft.rfft(x); f = np.fft.rfftfreq(len(x), 1 / SR); X *= 1 / (1 + (lo / np.maximum(f, 1)) ** 4) / (1 + (f / hi) ** 4); return np.fft.irfft(X, len(x))


noise = lambda s, lo, hi: (lambda n: n / np.abs(n).max())(band(R.standard_normal(int(SR * s)), lo, hi))
modes = lambda t, f: sum(a * np.sin(2 * np.pi * h * t + i) * np.exp(-t / d) for i, (h, a, d) in enumerate(f))


def mix(total, *bits):
    y = np.zeros(int(SR * total))
    for at, x, g in bits:
        i = int(at * SR); x = x[:max(0, len(y) - i)]; y[i:i + len(x)] += x * g
    return y


def save(name, y, peak=.8, loop=False):
    if not loop: k = min(len(y), int(SR * .02)); y[-k:] *= np.linspace(1, 0, k)
    y = np.tanh(y / np.abs(y).max() * 1.15) / np.tanh(1.15) * peak
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((y * 32767).astype("<i2").tobytes())
    print("SOUND", name, round(len(y) / SR, 2))


def thump(f=78, d=.09, s=.35): t = T(s); return np.sin(2 * np.pi * (f * t + f * .5 * .03 * (1 - np.exp(-t / .03)))) * env(t, .002, d)
def click(s=.05, lo=1500, hi=7000, d=.006): t = T(s); return noise(s, lo, hi) * env(t, .0005, d)
def steel(f=420, s=.5, d=.1): t = T(s); return modes(t, [(f, 1, d), (f * 1.83, .6, d * .7), (f * 2.71, .45, d * .5), (f * 4.2, .25, d * .3), (f * 5.9, .15, d * .2)])
def ding(f, s=1.4): t = T(s); return modes(t, [(f, 1, .5), (f * 2.01, .5, .32), (f * 2.98, .35, .2), (f * 4.16, .2, .12), (f * 5.43, .1, .07)]) * np.minimum(t / .001, 1)


save("S_Fac_Place", mix(.5, (0, thump(70, .1), 1), (0, steel(330, .45, .06), .35), (0, click(), .5), (.07, click(d=.004), .25), (.075, steel(520, .3, .03), .15)))
save("S_Fac_PlaceBelt", mix(.35, (0, thump(105, .05, .2), .8), (0, click(), .4), (.05, steel(640, .25, .03), .22), (.05, click(), .35)))
save("S_Fac_PickUp", mix(.4, (0, click(), .5), (0, steel(560, .3, .035), .3), (.06, thump(130, .05, .2), .6), (.12, steel(760, .25, .03), .2)))
save("S_Fac_No", mix(.32, (0, thump(120, .05, .2), .9), (.11, thump(95, .07, .2), 1), (0, click(lo=300, hi=1500), .3), (.11, click(lo=300, hi=1500), .3)), .55)
save("S_Fac_Turn", mix(.16, (0, click(), .6), (.035, click(), .45), (.07, click(d=.009), .7), (.07, steel(900, .09, .015), .15)), .5)
t = T(.16); save("S_Fac_PopOut", np.sin(2 * np.pi * (300 * t - 520 * t ** 2 * .8)) * env(t, .003, .03) + .25 * noise(.16, 300, 1800) * env(t, .002, .015), .6)
save("S_Fac_Thud", mix(.28, (0, thump(150, .035, .2), 1), (0, noise(.2, 120, 900) * env(T(.2), .002, .03), .5), (.07, thump(190, .02, .1), .25)), .6)
save("S_Fac_Tumble", mix(.95, *[(k * .052 + R.random() * .03, thump(120 + 90 * R.random(), .03, .12), .5 + .5 * R.random()) for k in range(14)], *[(k * .06, noise(.1, 150, 1300) * env(T(.1), .002, .02), .25) for k in range(13)]), .7)
t = T(.9); f = 60 + 130 * (1 - np.exp(-t / .3)); ph = 2 * np.pi * np.cumsum(f) / SR
save("S_Fac_PowerUp", mix(1., (0, click(), .4), (0, (np.sin(ph) + .5 * np.sin(2 * ph) + .3 * np.sin(5 * ph)) * np.minimum(t / .05, 1) * np.clip((.9 - t) / .4, 0, 1), .55), (.42, steel(880, .4, .09), .12)), .55)
f = 180 * np.exp(-t / .38) + 25; ph = 2 * np.pi * np.cumsum(f) / SR
save("S_Fac_PowerDown", (np.sin(ph) + .5 * np.sin(2 * ph) + .3 * np.sin(5 * ph)) * np.minimum(t / .01, 1) * np.exp(-t / .35), .55)
save("S_Fac_Bell", mix(1.6, (0, ding(1320, 1.5), 1), (0, click(), .25), (.11, ding(1320, 1.4), .45)), .6)
save("S_Fac_Coins", mix(.8, *[(.0 + k * .055 + R.random() * .02, modes(T(.3), [(f0 := 2600 + 1500 * R.random(), 1, .05), (f0 * 1.52, .6, .04), (f0 * 2.3, .3, .02)]), .5 + .4 * R.random()) for k in range(8)]), .45)
save("S_Fac_Clank", mix(.9, (0, thump(62, .14, .5), 1), (0, steel(240, .8, .16), .55), (0, click(d=.01), .5), (.09, steel(310, .6, .1), .3), (.17, steel(270, .5, .08), .15)), .85)


def wrap(y, fade=.25):
    """Seamless loop: the tail is blended into the head."""
    k = int(SR * fade); a = np.linspace(0, 1, k); y = y.copy(); y[:k] = y[:k] * np.sqrt(a) + y[-k:] * np.sqrt(1 - a); return y[:-k]


L = 4.; t = T(L + .25)                                                     # belt: low motor, rubber hiss, rollers ticking over
hum = .5 * np.sin(2 * np.pi * 52 * t) + .3 * np.sin(2 * np.pi * 104 * t + .5) + .12 * np.sin(2 * np.pi * 208 * t); hum *= 1 + .12 * np.sin(2 * np.pi * 2 * t)
y = hum * .55 + noise(L + .25, 250, 1400) * .16 * (1 + .4 * np.sin(2 * np.pi * 3.5 * t))
for k in range(15): i = int((k * .28 + .02 * R.random()) * SR); x = thump(170 + 30 * R.random(), .018, .08) * .3 + click(.08, 700, 3500, .005)[:int(SR * .08)] * .12; x = x[:max(0, len(y) - i)]; y[i:i + len(x)] += x
save("S_Fac_BeltLoop", wrap(y), .5, True)
L = 3.; t = T(L + .25)                                                     # lift: winch growl, cage chattering on its rails
y = .45 * np.sin(2 * np.pi * 74 * t + .8 * np.sin(2 * np.pi * 11 * t)) + .25 * np.sin(2 * np.pi * 148 * t) + noise(L + .25, 200, 2200) * .14
for k in range(32): i = int((k * .1 + .03 * R.random()) * SR); x = steel(330 + 200 * R.random(), .2, .03) * (.12 + .22 * R.random()) + click(.2, 900, 5000, .006) * .12; x = x[:max(0, len(y) - i)]; y[i:i + len(x)] += x
save("S_Fac_LiftLoop", wrap(y), .65, True)
