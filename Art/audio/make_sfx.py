"""All new Beta 2 sound effects, synthesised (numpy + scipy). Writes Art/audio/sfx/*.wav, mono 44.1 kHz 16 bit.
Run:  python Art/audio/make_sfx.py [name-prefix]     Nothing recorded, nothing downloaded.
The sounds from Beta 1 (S_Plant_*, S_Water_Fill, S_Mirror_*, S_Fac_*) are NOT remade here; they keep their own scripts."""
import sys
import numpy as np
from dsp import *

ONLY = sys.argv[1] if len(sys.argv) > 1 else ""
OUT = "sfx"


def target(name, loop):
    """Loudness targets (momentary LUFS): effects -18, loops -26, ambience -28..-30; PlaySfx volumes then balance the mix."""
    if name.startswith("S_Amb_Bed"): return -30
    if name.startswith("S_Amb_Reson"): return -30
    if name.startswith("S_Amb_Wind"): return -28
    if name.startswith("S_Amb_Drip"): return -26
    if loop: return -26
    if name.startswith(("S_Step_", "S_Build_Tick", "S_UI_Hover")): return -24
    return -18


def out(name, y, peak=0.8, loop=False, cave=0.0):
    if ONLY and not name.startswith(ONLY): return
    if cave > 0: y = reverb(y, rt60=0.9, wet=cave, r=rng(name + "rv"), damp=3000, tail=0.25)
    save(OUT, name, soft(y / (np.abs(y).max() + 1e-9), 1.1), peak, loop, lufs=target(name, loop), highcut=7500 if name.startswith("S_UI_") else None)


# ---- impacts per material -------------------------------------------------------------------------------------------
def thump(t, f, d, drop=0.45):
    return np.sin(2 * np.pi * f * t * (1 - drop * (1 - np.exp(-t / 0.03)))) * env(t, 0.002, d)


def hit(kind, v, lift=False):
    r = rng(f"{kind}{v}{lift}")
    s = 1 + 0.08 * (v - 1) + (0.12 if lift else 0)     # variants differ in tuning; pick-ups sit a little higher
    t = T(0.5)
    n = lambda lo, hi: noise(len(t), r, lo, hi)
    if kind == "Wood":
        y = modal(t, [(190 * s, 1, .07), (330 * s, .6, .05), (560 * s, .35, .035), (910 * s, .15, .02)]) + .35 * n(900, 4500) * env(t, .0006, .008) + .4 * thump(t, 95 * s, .06)
        y += place(.5, (.085 + .01 * v, (modal(t, [(210 * s, 1, .04), (430 * s, .4, .025)]) * .22)[:int(SR * .2)], 1))
    elif kind == "Stone":
        y = thump(t, 70 * s, .13) * 1.0 + modal(t, [(420 * s, .35, .05), (780 * s, .2, .03)]) + .55 * n(300, 2800) * env(t, .001, .028)
        g = np.zeros(len(t))
        for k in range(7):
            i = int((.012 + r.random() * .09) * SR); g[i:i + 80] += r.standard_normal(80) * np.hanning(80) * (.25 + .35 * r.random())   # settling grit
        y += hp(g, 1500)
    elif kind == "Metal":
        f = 330 * s
        y = modal(t, [(f, 1, .28), (f * 1.52, .55, .2), (f * 2.41, .4, .14), (f * 3.7, .25, .08), (f * 5.1, .12, .05)]) * .6 + .5 * thump(t, 80 * s, .05) + .5 * n(2000, 9000) * env(t, .0004, .004)
    elif kind == "Soil":
        y = thump(t, 120 * s, .07, .3) * .9 + .8 * lp(n(None, None), 1100) * env(t, .003, .06) + .35 * n(1800, 5000) * env(t, .01, .035)
        for k in range(5):
            i = int((.03 + r.random() * .12) * SR); g = np.zeros(len(t)); g[i:i + 120] = r.standard_normal(120) * np.hanning(120); y += .25 * lp(g, 2200)
    elif kind == "Belt":
        y = thump(t, 100 * s, .05, .25) * .9 + .6 * bp(n(None, None), 350, 2200) * env(t, .002, .016) + .25 * modal(t, [(1400 * s, 1, .012), (2100 * s, .6, .01)])
        y += place(.5, (.06, (modal(t, [(900 * s, 1, .01)]) * .15)[:int(SR * .1)], 1), (.1, (noise(int(SR * .1), r, 1500, 6000) * env(T(.1), .0005, .006) * .2), 1))
    elif kind == "Glass":
        f = 1650 * s
        y = modal(t, [(f, 1, .32), (f * 2.32, .55, .2), (f * 4.0, .3, .1), (f * 6.1, .1, .05)]) * .5 + .4 * n(3000, 10000) * env(t, .0003, .004) + .35 * thump(t, 140 * s, .03)
    else:   # Machine: a heavy thud, a clank, a latch click
        y = thump(t, 55 * s, .16) * 1.1 + modal(t, [(230 * s, .6, .16), (350 * s, .35, .1), (610 * s, .2, .06)]) * .55 + .5 * n(1000, 6000) * env(t, .0005, .01)
        y += place(.5, (.1, (noise(int(SR * .1), r, 2500, 9000) * env(T(.1), .0003, .006) * .45), 1), (.1, (modal(T(.3), [(1100 * s, 1, .03)]) * .2), 1))
    if lift:
        sc = bp(n(None, None), 600, 3200) * np.sin(np.pi * np.clip(t / .09, 0, 1)) ** 2 * (t < .09)       # a little scrape on the way up
        y = place(.5, (0, sc * .45, 1), (.045, y[:int(SR * .4)] * .8, 1))
    return y


for kind in ("Wood", "Stone", "Metal", "Soil", "Belt", "Glass", "Machine"):
    for v in (1, 2, 3):
        out(f"S_Place_{kind}_{v}", hit(kind, v), .8, cave=.05)
    for v in (1, 2):
        out(f"S_Pick_{kind}_{v}", hit(kind, v, True), .7, cave=.04)

for v in (1, 2, 3):    # drag-build tick: a dry little wooden tock, three pitches stepping like a ratchet
    t = T(.08); r = rng(f"tick{v}")
    f = [880, 990, 1100][v - 1]
    out(f"S_Build_Tick_{v}", modal(t, [(f, 1, .012), (f * 2.4, .3, .006)]) + .4 * noise(len(t), r, 2500, 8000) * env(t, .0003, .003), .5)

t = T(.45); r = rng("undo")
out("S_Build_Undo", bp(noise(len(t), r), 500, 5000) * np.sin(np.pi * np.clip(t / .3, 0, 1)) ** 1.5 * .5 + sweep(t, 700, 260, 3) * env(t, .01, .12) * .5, .55)


# ---- belt, coins, orders, goals -----------------------------------------------------------------------------------------
def belt_hum():
    L = 4.0; n = int(SR * L); t = np.arange(n) / SR; r = rng("beltloop")
    y = .45 * np.sin(2 * np.pi * pf(54, L) * t) + .25 * np.sin(2 * np.pi * pf(108, L) * t + .7) + .08 * np.sin(2 * np.pi * pf(216, L) * t + 1.3)
    y *= 1 + .08 * np.sin(2 * np.pi * pf(1.5, L) * t)
    y += .22 * pnoise(n, r, 300, 1500) * (1 + .3 * np.sin(2 * np.pi * pf(3, L) * t))
    for k in range(16):    # roller joints
        i = int((k * L / 16) * SR); w = int(SR * .05)
        x = (modal(T(.05), [(160, 1, .01), (900, .3, .006)]) * .18)
        idx = (np.arange(w) + i) % n; y[idx] += x[:w]
    return y
out("S_Belt_Hum", belt_hum(), .45, loop=True)

for v in (1, 2, 3):
    t = T(.3); r = rng(f"drop{v}"); s = 1 + .1 * (v - 1)
    y = thump(t, 140 * s, .03, .3) + .4 * lp(noise(len(t), r), 1800) * env(t, .002, .02)
    y += place(.3, (.07, (thump(T(.1), 105 * s, .02) * .35), 1), (.12, (thump(T(.1), 90 * s, .015) * .15), 1))
    out(f"S_Belt_Drop_{v}", y, .5)


def coin(v):
    r = rng(f"coin{v}"); t = T(.9)
    f = [2350, 2640, 2960][v - 1]
    pop = sweep(T(.04), 420, 1500, 3) * env(T(.04), .001, .012) * .7                       # the pop
    ting = modal(t, [(f, 1, .22), (f * 1.505, .5, .14), (f * 2.76, .28, .08), (f * 4.1, .1, .04)]) * np.minimum(t / .001, 1)
    y = place(.9, (0, pop, 1), (.012, ting, .8))
    y += place(.9, (.14, (modal(T(.5), [(f * 1.26, 1, .12), (f * 1.9, .4, .07)]) * .22), 1))
    return y
for v in (1, 2, 3): out(f"S_Coin_{v}", coin(v), .6, cave=.05)

r = rng("register"); t = T(1.6)
drawer = bp(noise(len(t), r), 700, 3500) * np.sin(np.pi * np.clip(t / .12, 0, 1)) * (t < .12)
ka = thump(T(.15), 150, .02) * .8 + modal(T(.15), [(1300, 1, .012), (2300, .5, .01)]) * .7
out("S_Order_Register", place(1.6, (0, drawer * .35, 1), (0, ka, .9), (.12, bell(2093, 1.5) * .8, 1), (.2, bell(3136, 1.3) * .5, 1), (.2, drawer[:int(SR * .15)] * .1, 1), (.32, thump(T(.2), 70, .06) * .2, 1)), .75, cave=.06)

r = rng("done")
out("S_Order_Done", place(1.4, *[(k * .11, musicbox(mtof(m), 1.2, v, r), 1) for k, (m, v) in enumerate([(72, .8), (76, .85), (79, .9), (84, 1.0)])], (.33, bell(mtof(96), 1.0, .12), 1)), .7, cave=.15)
out("S_Goal_Step", place(.9, (0, musicbox(mtof(76), .8, .8, r), 1), (.12, musicbox(mtof(83), .8, 1, r), 1)), .55, cave=.12)
notes = [72, 76, 79, 84, 88, 91, 96]
y = place(3.2, *[(k * .085, musicbox(mtof(m), 2.2, .7 + .04 * k, r), 1) for k, m in enumerate(notes)],
          *[(.6 + k * .02, pad_note(mtof(m - 12), 1.2, .15, 1.3), .1) for k, m in enumerate([72, 76, 79])], (.62, bell(mtof(103), 2., .1), 1))
out("S_Goal_Complete", y, .8, cave=.25)


# ---- machines -----------------------------------------------------------------------------------------------------------
def harv_whirr():
    L = 2.0; n = int(SR * L); t = np.arange(n) / SR; r = rng("whirr")
    wob = np.sin(2 * np.pi * pf(2, L) * t) * .03
    ph = 2 * np.pi * np.cumsum(pf(240, L) * (1 + wob)) / SR
    y = (np.sin(ph) + .5 * np.sin(2 * ph) + .35 * np.sin(3 * ph) + .2 * np.sin(5 * ph)) * .35
    y = circ(bp, y, 150, 3000) + .15 * pnoise(n, r, 1500, 6000) * (1 + .5 * np.sin(2 * np.pi * pf(8, L) * t))
    return y
out("S_Harv_Whirr", harv_whirr(), .5, loop=True)
for v in (1, 2):
    t = T(.45); r = rng(f"servo{v}"); f = 1 + .12 * (v - 1)
    f0 = 220 * f * (1 + .6 * np.sin(np.pi * np.clip(t / .4, 0, 1)))
    ph = 2 * np.pi * np.cumsum(f0) / SR
    y = bp(np.sin(ph) + .5 * np.sin(2 * ph) + .3 * np.sin(3 * ph), 150, 3500) * np.sin(np.pi * np.clip(t / .42, 0, 1)) ** .6 + .12 * noise(len(t), r, 1500, 6000) * np.sin(np.pi * np.clip(t / .42, 0, 1))
    out(f"S_Harv_Servo_{v}", y, .5)
    t = T(.5); r = rng(f"grab{v}")
    snap = modal(t, [(1900 * f, 1, .012), (3100 * f, .5, .008)]) + .6 * noise(len(t), r, 2000, 9000) * env(t, .0003, .005)
    body = thump(t, 120 * f, .05) + modal(t, [(320 * f, .5, .08), (540 * f, .3, .05)])
    out(f"S_Harv_Grab_{v}", place(.5, (0, bp(noise(int(SR * .1), r), 800, 4000) * np.hanning(int(SR * .1)) * .3, 1), (.08, snap, .7), (.085, body, .8), (.15, modal(T(.3), [(2600 * f, 1, .02)]) * .12, 1)), .7, cave=.05)
    t = T(.35)
    out(f"S_Harv_Drop_{v}", thump(t, 95 * f, .04, .3) + .5 * lp(noise(len(t), r), 1200) * env(t, .002, .03) + place(.35, (.06, thump(T(.1), 80, .02) * .3, 1)), .5)


def gen_hum():
    L = 4.0; n = int(SR * L); t = np.arange(n) / SR; r = rng("gen")
    f = pf(60, L)
    y = .5 * np.sin(2 * np.pi * f * t) + .3 * np.sin(2 * np.pi * 2 * f * t + .4) + .18 * np.sin(2 * np.pi * 3 * f * t + 1.1) + .1 * np.sin(2 * np.pi * 5 * f * t)
    y += .1 * np.sin(2 * np.pi * pf(61.5, L) * t)                       # slow beating against the main hum
    y *= 1 + .06 * np.sin(2 * np.pi * pf(4, L) * t)
    y += .18 * pnoise(n, r, 200, 1200)
    return y
out("S_Gen_Hum", gen_hum(), .5, loop=True)
for v in (1, 2):
    r = rng(f"link{v}"); t = T(.4)
    zap = np.zeros(len(t))
    for k in range(9): i = int((r.random() * .06) * SR); zap[i:i + 60] += r.standard_normal(60) * np.hanning(60) * (.4 + r.random() * .5)
    out(f"S_Power_Link_{v}", hp(zap, 2000) * .6 + sweep(t, 700, 2200 + 300 * v, 2) * env(t, .003, .05) * .45 + modal(t, [(3500, 1, .015)]) * .2 + thump(t, 140, .02) * .3, .55, cave=.06)
t = T(1.2)
out("S_Battery_Full", place(1.2, (0, bell(mtof(91), 1.1) * .8, 1), (.13, bell(mtof(96), 1.0) * .9, 1)), .5, cave=.2)


def spray():
    L = 3.0; n = int(SR * L); t = np.arange(n) / SR; r = rng("spray")
    hiss = pnoise(n, r, 2500, 9500)
    pulse = .55 + .45 * np.sin(2 * np.pi * pf(11, L) * t) ** 2
    y = hiss * pulse * .6 + .3 * pnoise(n, r, 600, 2500)
    for k in range(60):    # drops hitting soil and leaves
        i = int(r.random() * n); x = sweep(T(.02), 1200 + 1500 * r.random(), 2500, 2) * np.hanning(int(SR * .02)) * (.15 + .25 * r.random())
        idx = (np.arange(len(x)) + i) % n; y[idx] += x
    return y
out("S_Sprinkler_Spray", spray(), .45, loop=True)


# ---- light, water -------------------------------------------------------------------------------------------------------
def creak():
    L = 2.5; n = int(SR * L); t = np.arange(n) / SR; r = rng("creak")
    f0 = 310 * (1 + .25 * np.sin(2 * np.pi * pf(.8, L) * t) + .1 * np.sin(2 * np.pi * pf(3.2, L) * t + 1))
    ph = np.cumsum(f0) / SR % 1
    saw = 2 * ph - 1
    y = bp(saw, 450, 1300) * (.6 + .4 * np.sin(2 * np.pi * pf(1.6, L) * t + .5) ** 2) * .5
    y += .3 * pnoise(n, r, 700, 2800) * (.5 + .5 * np.sin(2 * np.pi * pf(5, L) * t) ** 2)
    return y
out("S_Mirror_Creak", creak(), .35, loop=True)


def beam_hum():
    L = 6.0; n = int(SR * L); t = np.arange(n) / SR; r = rng("beam")
    y = np.zeros(n)
    for f, a, d in [(220, .5, .0), (329.6, .35, .7), (440, .3, 1.3), (554.4, .12, 2.1), (880, .06, .4)]:
        y += a * np.sin(2 * np.pi * pf(f, L) * t + d) * (.75 + .25 * np.sin(2 * np.pi * pf(.33 + .17 * d, L) * t + d))
        y += a * .7 * np.sin(2 * np.pi * pf(f + 1.7, L) * t) * .3        # slight detune: shimmer
    y += .05 * pnoise(n, r, 3000, 9000)
    return y
out("S_Beam_Hum", beam_hum(), .3, loop=True)


def pour():
    L = 3.0; n = int(SR * L); t = np.arange(n) / SR; r = rng("pour")
    y = .5 * pnoise(n, r, 800, 4500) + .3 * pnoise(n, r, 150, 700) * (.6 + .4 * np.sin(2 * np.pi * pf(5, L) * t + 1))
    for k in range(40):     # glugs
        i = int(r.random() * n); f = 280 + 300 * r.random(); x = sweep(T(.06), f, f * 1.7, 2) * env(T(.06), .004, .02) * (.2 + .3 * r.random())
        idx = (np.arange(len(x)) + i) % n; y[idx] += x
    return y
out("S_Water_Pour", pour(), .4, loop=True)


# ---- UI ------------------------------------------------------------------------------------------------------------------
for v in (1, 2):
    t = T(.12); r = rng(f"click{v}"); f = 700 * (1 + .18 * (v - 1))
    out(f"S_UI_Click_{v}", modal(t, [(f, 1, .018), (f * 2.3, .4, .01)]) + .3 * noise(len(t), r, 2000, 7000) * env(t, .0003, .004), .45)
t = T(.08); out("S_UI_Hover", modal(t, [(2200, 1, .008), (3300, .3, .005)]) * .5, .25)
r = rng("open"); out("S_UI_Open", place(.5, (0, bp(noise(int(SR * .25), r), 600, 4000) * np.sin(np.pi * np.linspace(0, 1, int(SR * .25))) * .25, 1), (.02, musicbox(mtof(79), .6, .6), 1), (.09, musicbox(mtof(84), .6, .7), 1)), .45, cave=.08)
out("S_UI_Close", place(.5, (0, bp(noise(int(SR * .2), r), 500, 3500) * np.sin(np.pi * np.linspace(0, 1, int(SR * .2))) * .2, 1), (.0, musicbox(mtof(84), .5, .6), 1), (.07, musicbox(mtof(76), .5, .6), 1)), .4, cave=.08)
out("S_UI_Buy", place(.9, (0, coin(2) * 1.0, 1), (.0, modal(T(.1), [(900, 1, .015)]) * .4, 1), (.11, musicbox(mtof(88), .7, .6), 1)), .65, cave=.06)
t = T(.4); out("S_UI_Error", place(.4, (0, thump(T(.2), 140, .05) * .7, 1), (.1, thump(T(.25), 105, .08) * .8, 1), (.0, lp(modal(t, [(180, 1, .06)]), 600) * .25, 1)), .45)
out("S_UI_Notify", place(1.1, (0, bell(mtof(79), 1.0) * .7, 1), (.12, bell(mtof(86), .9) * .6, 1)), .5, cave=.15)


# ---- the cat ------------------------------------------------------------------------------------------------------------
def purr():
    L = 3.0; n = int(SR * L); t = np.arange(n) / SR; r = rng("purr")
    rate = pf(24, L)
    puls = (np.sin(2 * np.pi * rate * t) * .5 + .5) ** 1.5
    y = pnoise(n, r, 60, 900) * puls
    y += .5 * (np.sin(2 * np.pi * rate * 4 * t) * .5 + .5) * pnoise(n, r, 90, 500)
    y *= .65 + .35 * np.sin(2 * np.pi * pf(.67, L) * t) ** 2            # breath in and out
    y = circ(lp, y, 1100) + .08 * circ(bp, pnoise(n, r), 600, 1200) * puls
    return y
out("S_Cat_Purr", purr(), .4, loop=True)


def meow(v):
    r = rng(f"meow{v}")
    dur = [.62, .5, .78][v - 1]; t = T(dur); x = t / dur
    f0 = [520, 600, 470][v - 1] * (1 + .35 * np.sin(np.pi * x) ** 1.3 - .1 * x + .02 * np.sin(2 * np.pi * 6 * t))
    ph = np.cumsum(f0) / SR % 1
    src = (2 * ph - 1) * .6 + (np.abs(2 * ph - 1) * 2 - 1) * .4
    f1 = 700 + 700 * np.sin(np.pi * x)          # the "mi-aow" vowel slide
    y = np.zeros(len(t)); blk = 256
    for i in range(0, len(t), blk):       # time-varying formant filter, block by block
        fc = float(f1[i]); seg = src[i:i + blk]
        for (c, bw, g) in ((fc, 140, 1.0), (fc * 2.7, 260, .5), (3200, 500, .15)):
            s = signal.butter(2, [max(80, c - bw), min(c + bw, 12000)], "band", fs=SR, output="sos")
            y[i:i + blk] += g * signal.sosfilt(s, np.pad(seg, (0, blk - len(seg))))[:len(seg)]
    a = np.minimum(t / .06, 1) * np.where(t > dur - .22, np.exp(-(t - (dur - .22)) / .08), 1) * (.6 + .4 * np.sin(np.pi * x))
    y = y * a + .03 * noise(len(t), r, 2000, 7000) * a
    return y
for v in (1, 2, 3): out(f"S_Cat_Meow_{v}", meow(v), .5, cave=.05)


# ---- footsteps ----------------------------------------------------------------------------------------------------------
def step(kind, v, heavy=1.0):
    r = rng(f"step{kind}{v}{heavy}"); t = T(.3); n = len(t); s = 1 + .07 * (v - 2)
    nz = lambda lo, hi: noise(n, r, lo, hi)
    if kind == "Stone":
        y = thump(t, 85 * s, .05) * .8 + .6 * nz(500, 3500) * env(t, .001, .02)
        for k in range(4): i = int((.01 + r.random() * .06) * SR); y[i:i + 60] += hp(r.standard_normal(60), 2000) * np.hanning(60) * .5
        y += .3 * modal(t, [(260 * s, 1, .03)])
    elif kind == "Wood":
        y = modal(t, [(150 * s, 1, .06), (280 * s, .6, .045), (460 * s, .3, .03)]) * .8 + .35 * nz(600, 3000) * env(t, .001, .012)
        if v == 2: y += .1 * bp(noise(n, r), 500, 1100) * env(t, .05, .08)    # a little board creak on one variant
    elif kind == "Grass":
        y = .5 * bp(noise(n, r), 2500, 8000) * env(t, .03, .06) + .6 * lp(noise(n, r), 600) * env(t, .005, .035) + thump(t, 75 * s, .04) * .35
    else:
        y = thump(t, 100 * s, .05) * .6 + .7 * lp(noise(n, r), 1500) * env(t, .004, .05) + .3 * hp(noise(n, r), 2500) * env(t, .01, .04)
    return y * heavy
for kind in ("Stone", "Wood", "Grass", "Soil"):
    for v in (1, 2, 3, 4): out(f"S_Step_{kind}_{v}", step(kind, v), .5)
for v in (1, 2): out(f"S_Land_{v}", step("Stone", v, 1.0) + step("Soil", v + 1) * .7 + thump(T(.3), 60, .1) * .5, .6)
t = T(.35); r = rng("jump"); out("S_Jump", bp(noise(len(t), r), 400, 3000) * np.sin(np.pi * np.clip(t / .3, 0, 1)) * .35 + thump(t, 90, .04) * .3, .35)


# ---- ambience -----------------------------------------------------------------------------------------------------------
def amb_bed():
    L = 24.0; n = int(SR * L); t = np.arange(n) / SR; r = rng("bed")
    y = 1.0 * pnoise(n, r, 30, 200) * (.7 + .3 * np.sin(2 * np.pi * pf(.083, L) * t))             # deep air
    y += .35 * pnoise(n, r, 200, 900) * (.5 + .5 * np.sin(2 * np.pi * pf(.125, L) * t + 1) ** 2)  # breath of the slope
    for f, a, ph in [(82.4, .06, 0), (123.5, .04, 1), (164.8, .035, 2), (247.0, .015, 3)]:         # soft resonance of the cave: a quiet open chord
        y += a * np.sin(2 * np.pi * pf(f, L) * t + ph) * (.6 + .4 * np.sin(2 * np.pi * pf(.05 + .02 * ph, L) * t + ph))
    y += .02 * pnoise(n, r, 3500, 9000)
    return y
out("S_Amb_Bed", amb_bed(), .35, loop=True)

for v in (1, 2, 3, 4):
    r = rng(f"drip{v}"); t = T(.25); f = [1100, 1350, 900, 1600][v - 1]
    d = sweep(t, f * .8, f * 1.5, 12) * env(t, .001, .035) * .8 + modal(t, [(f * 2.2, .3, .01)])
    y = place(2.5, (0, d, 1), (.17, d[:int(SR * .2)] * .22, 1), (.31, d[:int(SR * .2)] * .09, 1))
    out(f"S_Amb_Drip_{v}", reverb(np.pad(y, (0, int(SR * 1))), rt60=2.6, wet=.55, r=r, damp=2600), .45)


def wind(v):
    r = rng(f"wind{v}"); L = [8.0, 11.0][v - 1]; n = int(SR * L); t = np.arange(n) / SR
    sw = np.sin(np.pi * t / L) ** 2.2
    x = noise(n, r, None, None)
    y = np.zeros(n); blk = 2048
    for i in range(0, n, blk):
        fc = 260 + 340 * sw[min(i, n - 1)] + 60 * np.sin(i / SR * 1.3 + v)
        s = signal.butter(2, [fc * .6, fc * 1.5], "band", fs=SR, output="sos")
        seg = x[i:i + blk]; y[i:i + blk] = signal.sosfilt(s, seg) if i == 0 else signal.sosfilt(s, seg)   # block-wise retuned band (inaudible joins at this level, then cross-smoothed below)
    y = lp(y, 900) * sw * (1 + .2 * np.sin(2 * np.pi * .4 * t))
    hoot = np.sin(2 * np.pi * (180 + 12 * np.sin(t * .8)) * t) * sw ** 3 * .05                            # a faint hollow tone as it passes a crack
    return y + hoot
for v in (1, 2): out(f"S_Amb_Wind_{v}", edge(wind(v), 250), .3)


def reson(v):
    r = rng(f"reson{v}"); L = [7.0, 9.0][v - 1]; t = T(L)
    base = [110, 98][v - 1]
    y = np.zeros(len(t))
    for k, (m, a) in enumerate([(1, 1), (1.5, .6), (2, .5), (2.97, .15)]):
        y += a * np.sin(2 * np.pi * base * m * (1 + .0007 * k) * t + k) * np.sin(np.pi * t / L) ** 2.5
    return reverb(y, rt60=3.0, wet=.35, r=r, damp=1800)
for v in (1, 2): out(f"S_Amb_Reson_{v}", edge(reson(v), 250), .22)


# ---- the bed: a rustle of blankets, a soft sigh ------------------------------------------------------------------------
r = rng("bedrest"); t = T(2.2); n = len(t)
cloth = bp(noise(n, r), 400, 3500) * (np.sin(np.pi * np.clip(t / .5, 0, 1)) ** 2 * (t < .5) + .5 * np.sin(np.pi * np.clip((t - .6) / .4, 0, 1)) ** 2 * (t > .6)) * .5
sigh = np.zeros(n); x = (t - .7) / 1.2; sigh = lp(noise(n, r), 900) * np.where((x > 0) & (x < 1), np.sin(np.pi * np.clip(x, 0, 1)) ** 2, 0) * .5
sigh += .25 * np.sin(2 * np.pi * (170 - 40 * np.clip(x, 0, 1)) * t) * np.where((x > 0) & (x < 1), np.sin(np.pi * np.clip(x, 0, 1)) ** 2, 0)
out("S_Bed_Rest", cloth + sigh + thump(t, 70, .06) * .5 * (t < .3), .5, cave=.08)


# ---- first light reaches a crop: a rising music-box figure that blooms into a soft shimmer --------------------------------
r = rng("firstlight")
seq = [(0.00, 76, .7), (0.13, 79, .75), (0.26, 83, .8), (0.40, 88, .9), (0.58, 91, 1.0)]
y = place(3.2, *[(a, musicbox(mtof(m), 2.4, v, r), 1) for a, m, v in seq], (.58, bell(mtof(100), 2.4, .22), 1), (.1, pad_note(mtof(64), 1.2, .5, 1.4), .12), (.1, pad_note(mtof(71), 1.2, .5, 1.4), .09))
out("S_Plant_FirstLight", y, .7, cave=.28)


# ---- mirror motor: a slow worm-gear whirr with a soft tick for each tooth ------------------------------------------------
def motor_turn():
    L = 2.0; n = int(SR * L); t = np.arange(n) / SR; r = rng("mmotor")
    f = pf(95, L)
    y = .5 * np.sin(2 * np.pi * f * t) + .3 * np.sin(2 * np.pi * 2 * f * t + .5) + .18 * np.sin(2 * np.pi * 3 * f * t + 1) + .08 * np.sin(2 * np.pi * 7 * f * t)
    y *= 1 + .1 * np.sin(2 * np.pi * pf(3, L) * t)
    y = circ(bp, y, 70, 2500) + .1 * pnoise(n, r, 800, 3500)
    for k in range(12):      # the worm gear's teeth
        i = int(k * n / 12); w = int(SR * .02)
        x = modal(T(.02), [(1100, 1, .004), (2300, .4, .003)]) * .15
        y[(np.arange(w) + i) % n] += x[:w]
    return y
out("S_MirrorMotor_Turn", motor_turn(), .4, loop=True)
