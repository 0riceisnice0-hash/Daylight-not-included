"""Small DSP kit shared by make_sfx.py and make_music.py. numpy + scipy only. Nothing recorded, nothing downloaded."""
import os, wave
import numpy as np
from scipy import signal

SR = 44100
HERE = os.path.dirname(os.path.abspath(__file__))


def rng(name):
    return np.random.default_rng(abs(hash_str(name)) % (2 ** 32))


def hash_str(s):
    h = 2166136261
    for c in s:
        h = ((h ^ ord(c)) * 16777619) & 0xFFFFFFFF
    return h


def T(s):
    return np.arange(int(SR * s)) / SR


def env(t, a, d):
    """Quick attack, exponential decay."""
    return np.minimum(t / max(a, 1e-4), 1) * np.exp(-t / d)


def sos(kind, fc, order=2):
    fc = np.clip(fc, 5, SR * 0.45)
    return signal.butter(order, fc, btype=kind, fs=SR, output="sos")


def lp(x, fc, order=2): return signal.sosfilt(sos("low", fc, order), x, axis=0)
def hp(x, fc, order=2): return signal.sosfilt(sos("high", fc, order), x, axis=0)
def bp(x, lo, hi, order=2): return signal.sosfilt(sos("band", [lo, hi], order), x, axis=0)


def noise(n, r, lo=None, hi=None):
    x = r.standard_normal(n)
    if lo: x = hp(x, lo)
    if hi: x = lp(x, hi)
    return x / (np.abs(x).max() + 1e-9)


def pnoise(n, r, lo=20, hi=None):
    """Periodic band-limited noise: exactly loops. Built in the frequency domain."""
    X = (r.standard_normal(n // 2 + 1) + 1j * r.standard_normal(n // 2 + 1))
    f = np.fft.rfftfreq(n, 1 / SR)
    g = (1 / (1 + (lo / np.maximum(f, 1)) ** 4))
    if hi: g = g / (1 + (f / hi) ** 4)
    y = np.fft.irfft(X * g, n)
    return y / (np.abs(y).max() + 1e-9)


def pf(f, L):
    """Frequency rounded to a whole number of cycles in L seconds, so a tone loops without a click."""
    return max(1, round(f * L)) / L


def modal(t, modes):
    """modes: (freq, amp, decay_seconds). Struck-object sound."""
    y = np.zeros_like(t)
    for f, a, d in modes:
        y += a * np.sin(2 * np.pi * f * t) * np.exp(-t / d)
    return y


def sweep(t, f0, f1, curve=4.0):
    """Sine with exponential glide from f0 to f1 over the length of t."""
    k = np.exp(-curve * t / max(t[-1], 1e-3))
    f = f1 + (f0 - f1) * k
    return np.sin(2 * np.pi * np.cumsum(f) / SR)


def place(total, *bits):
    y = np.zeros(int(SR * total))
    for at, x, g in bits:
        i = int(at * SR); x = x[:max(0, len(y) - i)]; y[i:i + len(x)] += x * g
    return y


def ir(rt60, r, length=None, damp=3500, pre=0.0, stereo=False):
    n = int(SR * (length or rt60 * 1.1))
    def one():
        t = np.arange(n) / SR
        x = r.standard_normal(n) * np.exp(-6.9 * t / rt60)
        # darker as it decays: blend a bright and a dark copy
        d = lp(x, damp * 0.35)
        k = np.exp(-t / (rt60 * 0.5))
        x = lp(x, damp) * k + d * (1 - k)
        x[:int(SR * 0.004)] *= np.linspace(0, 1, int(SR * 0.004))
        return np.concatenate([np.zeros(int(SR * pre)), x])
    if stereo: return np.stack([one(), one()], axis=1)
    return one()


def reverb(x, rt60=1.2, wet=0.2, r=None, damp=3500, pre=0.012, wrap=False, tail=None):
    """Convolution reverb. Mono in -> mono out, stereo in -> stereo out. wrap=True folds the tail back onto the start so loops stay seamless."""
    r = r or np.random.default_rng(1)
    stereo = x.ndim == 2
    n = len(x)
    h = ir(rt60, r, damp=damp, pre=pre, stereo=True)
    h /= np.sqrt((h ** 2).sum(axis=0, keepdims=True)) / 1.0 + 1e-9
    chans = [x[:, 0], x[:, 1]] if stereo else [x, x]
    outs = []
    for c, xc in enumerate(chans):
        full = signal.fftconvolve(xc, h[:, c])
        if wrap:
            wrapped = full[:n].copy()
            rest = full[n:]
            while len(rest):
                seg = rest[:n]; wrapped[:len(seg)] += seg; rest = rest[n:]
            full = wrapped
        else:
            full = full[:n + int(SR * (tail or 0))]
        outs.append(full)
    L = min(len(o) for o in outs)
    outs = [o[:L] for o in outs]
    dry = [(xc[:L] if len(xc) >= L else np.pad(xc, (0, L - len(xc)))) for xc in chans]
    scale = np.abs(dry[0]).max() / (np.abs(outs[0]).max() + 1e-9)
    res = [d * (1 - wet * 0.5) + o * scale * wet * 1.6 for d, o in zip(dry, outs)]
    return np.stack(res, axis=1) if stereo else (res[0] + res[1]) * 0.5


def edge(y, ms=8):
    k = int(SR * ms / 1000)
    if k and len(y) > 2 * k:
        y = y.copy(); y[:k] *= np.linspace(0, 1, k) ** 1.5; y[-k:] *= np.linspace(1, 0, k) ** 1.5
    return y


def soft(y, drive=1.0):
    return np.tanh(y * drive) / np.tanh(drive)


_METER = None


def _kw(x):
    for f in _METER._filters.values(): x = f.apply_filter(x)
    return x


def loudness(y):
    """Momentary loudness (LUFS, K-weighted) of the loudest 400 ms; shorter sounds are padded with silence to 400 ms. Stereo or mono."""
    global _METER
    import pyloudnorm as pyln
    if _METER is None: _METER = pyln.Meter(SR)
    k = np.asarray(y, dtype=np.float64)
    if len(k) > SR * 5: return float(_METER.integrated_loudness(k))
    k = k[:, None] if k.ndim == 1 else k
    if len(k) < int(SR * .4): k = np.pad(k, ((0, int(SR * .4) - len(k)), (0, 0)))
    k = np.stack([_kw(k[:, c]) for c in range(k.shape[1])], axis=1)
    w = int(SR * .4); h = w // 4
    ms = np.cumsum(np.concatenate([np.zeros((1, k.shape[1])), k ** 2]), axis=0)
    best = max(((ms[i + w] - ms[i]) / w).sum() for i in range(0, len(k) - w + 1, h))
    return -0.691 + 10 * np.log10(best + 1e-12)


def save(folder, name, y, peak=0.8, loop=False, quiet=False, lufs=None, highcut=None):
    y = np.asarray(y, dtype=np.float64)
    if highcut:
        y = np.stack([circ(lp, y[:, c], highcut, 4) for c in range(y.shape[1])], axis=1) if y.ndim == 2 else (circ(lp, y, highcut, 4) if loop else lp(y, highcut, 4))
    if not loop: y = edge(y, 12)
    m = np.abs(y).max()
    if lufs is not None and m > 0:
        y = y / m * 0.5
        y = y * 10 ** ((lufs - loudness(y)) / 20)
        y = 0.95 * np.tanh(y / 0.95)             # soft limiter: a short loud transient never goes past -0.4 dBFS
        if np.abs(y).max() > 0.97: y = y / np.abs(y).max() * 0.97
    elif m > 0: y = y / m * peak
    d = os.path.join(HERE, folder); os.makedirs(d, exist_ok=True)
    ch = 1 if y.ndim == 1 else 2
    with wave.open(os.path.join(d, name + ".wav"), "wb") as w:
        w.setnchannels(ch); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((np.clip(y, -1, 1) * 32767).astype("<i2").tobytes())
    if not quiet: print("WAV", folder, name, round(len(y) / SR, 2), "s", "stereo" if ch == 2 else "mono", "peak", round(float(np.abs(y).max()), 2))


# ---- music-box and friends -----------------------------------------------------------------------------------------
def mtof(m): return 440.0 * 2 ** ((m - 69) / 12)

NOTE = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def midi(s):
    """'C#4' -> 61, 'Bb3' -> 58"""
    n = NOTE[s[0]]; i = 1
    while i < len(s) and s[i] in "#b":
        n += 1 if s[i] == "#" else -1; i += 1
    return n + 12 * (int(s[i:]) + 1)


def musicbox(f, dur=2.0, vel=1.0, r=None):
    """Tuned-tine tone: near-harmonic partials that die at different speeds, and a tiny comb click."""
    t = T(dur)
    y = (np.sin(2 * np.pi * f * t) * np.exp(-t / 1.1)
         + 0.28 * np.sin(2 * np.pi * f * 2.99 * t + 0.6) * np.exp(-t / 0.28)
         + 0.10 * np.sin(2 * np.pi * f * 5.97 * t + 1.1) * np.exp(-t / 0.10)
         + 0.04 * np.sin(2 * np.pi * f * 9.1 * t) * np.exp(-t / 0.04))
    y *= np.minimum(t / 0.002, 1)
    if r is not None:
        y += 0.05 * noise(len(t), r, 2500, 9000) * np.exp(-t / 0.004)
    return y * vel


def bell(f, dur=2.5, vel=1.0):
    t = T(dur)
    return vel * (np.sin(2 * np.pi * f * t) * np.exp(-t / 0.9) + 0.4 * np.sin(2 * np.pi * f * 2.76 * t) * np.exp(-t / 0.45)
                  + 0.2 * np.sin(2 * np.pi * f * 5.4 * t) * np.exp(-t / 0.2)) * np.minimum(t / 0.001, 1)


def pluck(f, dur=2.0, vel=1.0, bright=0.5, r=None):
    """Karplus-Strong string, soft nylon: noise burst through a damped delay-line comb."""
    r = r or np.random.default_rng(int(f))
    n = int(SR * dur)
    N = int(round(SR / f))
    x = np.zeros(n)
    burst = r.standard_normal(N)
    burst = lp(burst, 600 + 4000 * bright)
    x[:N] = burst
    a = np.zeros(N + 2); a[0] = 1; a[N] = -0.5 * 0.9985; a[N + 1] = -0.5 * 0.9985
    y = signal.lfilter([1.0], a, x)
    y *= np.minimum(np.arange(n) / (SR * 0.002), 1)
    return y / (np.abs(y).max() + 1e-9) * vel


def pad_note(f, dur, a=1.2, rel=1.5, r=None, bright=0.5):
    """Warm pad: three slightly detuned saw-ish waves, low-passed, with a slow attack."""
    n = int(SR * (dur + rel)); t = np.arange(n) / SR
    y = np.zeros(n)
    for dt in (-0.0035, 0.0, 0.0035):
        ph = 2 * np.pi * f * (1 + dt) * t
        y += np.sin(ph) + 0.5 * np.sin(2 * ph) * bright + 0.25 * np.sin(3 * ph) * bright ** 2 + 0.12 * np.sin(4 * ph) * bright ** 3
    e = np.minimum(t / a, 1) ** 1.5
    e *= np.where(t > dur, np.exp(-(t - dur) / (rel * 0.35)), 1)
    return y * e / 3


def circ(f, x, *a):
    """Apply a filter to a periodic signal without a start-up click at the loop seam."""
    n = len(x)
    return f(np.tile(x, 3), *a)[n:2 * n]
