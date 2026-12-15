"""Plant, water and mirror sounds, synthesised here: nothing recorded, nothing downloaded. 44.1 kHz mono 16 bit.
usage: blender -b -P Art/tools/sounds.py      (Blender only for its numpy)"""
import os, wave, numpy as np
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sounds"); os.makedirs(OUT, exist_ok=True)
SR = 44100; R = np.random.default_rng(5)
T = lambda s: np.arange(int(SR * s)) / SR
env = lambda t, a, d: np.minimum(t / a, 1) * np.exp(-t / d)


def noise(s, lo, hi):
    X = np.fft.rfft(R.standard_normal(int(SR * s))); f = np.fft.rfftfreq(int(SR * s), 1 / SR)
    y = np.fft.irfft(X / (1 + (lo / np.maximum(f, 1)) ** 4) / (1 + (f / hi) ** 4), int(SR * s)); return y / np.abs(y).max()


def mix(total, *bits):
    y = np.zeros(int(SR * total))
    for at, x, g in bits: i = int(at * SR); x = x[:max(0, len(y) - i)]; y[i:i + len(x)] += x * g
    return y


def save(name, y, peak, loop=False):
    if not loop: k = int(SR * .02); y[-k:] *= np.linspace(1, 0, k)
    y = y / np.abs(y).max() * peak
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((y * 32767).astype("<i2").tobytes())
    print("SOUND", name, round(len(y) / SR, 2))


def pluck(f, s=.6, d=.16): t = T(s); return (np.sin(2 * np.pi * f * t) + .35 * np.sin(4 * np.pi * f * t) * np.exp(-t / .05) + .12 * np.sin(6.01 * np.pi * f * t) * np.exp(-t / .03)) * env(t, .004, d)
def rustle(s=.3, d=.08): return noise(s, 1800, 6500) * env(T(s), .03, d)
def drop(f, s=.12): t = T(s); return np.sin(2 * np.pi * (f * t + f * 2.2 * t ** 2)) * env(t, .002, .028)
def knock(f, s=.2, d=.03): t = T(s); return (np.sin(2 * np.pi * f * t) + .5 * np.sin(2 * np.pi * f * 2.7 * t) * np.exp(-t / .012)) * env(t, .001, d)


save("S_Plant_Wake", mix(.75, (0, rustle(), .35), (.02, pluck(523), .7), (.10, pluck(784), .8)), .5)
save("S_Plant_Grow", mix(.4, (0, rustle(.25, .06), .4), (0, pluck(392, .35, .07), .8)), .32)
save("S_Plant_Ripe", mix(1.1, (0, pluck(659), .7), (.09, pluck(784), .7), (.18, pluck(1047, .9, .26), .9)), .55)
save("S_Plant_Pick", mix(.3, (0, rustle(.2, .04), .5), (.015, knock(310), .9), (.03, drop(420), .5)), .55)
save("S_Plant_Seed", mix(.35, (0, knock(150, .2, .04), .9), (.02, noise(.25, 300, 1700) * env(T(.25), .01, .05), .5)), .5)
save("S_Water_Fill", mix(1.1, (0, noise(1.05, 350, 1900) * np.sin(np.pi * np.linspace(0, 1, int(SR * 1.05))) ** .6, .45), *[(.05 + k * .062 + R.random() * .03, drop(380 + 34 * k + 120 * R.random()), .5) for k in range(14)]), .5)
L = 1.6; n = int(SR * L); x = np.fft.rfft(R.standard_normal(n)); f = np.fft.rfftfreq(n, 1 / SR); t = T(L)   # whole periods only, so it loops without a seam
x = np.fft.irfft(x / (1 + (900 / np.maximum(f, 1)) ** 4) / (1 + (f / 5200) ** 4), n); x *= .72 + .28 * np.sin(2 * np.pi * t * 3 / L) ** 2
save("S_Sprinkler_Loop", x, .3, True)
save("S_Mirror_Grab", mix(.28, (0, knock(240), .8), (.05, knock(520, .15, .02), .4)), .45)
save("S_Mirror_Set", mix(.3, (0, knock(180, .2, .04), .9), (.04, knock(390, .15, .02), .35)), .45)
