"""Loudness and spectrum report for every generated wav: python Art/audio/loudness_report.py. Flags anything off target or harsh."""
import glob, os, wave
import numpy as np
from dsp import *
rows = []
for f in sorted(glob.glob(os.path.join(HERE, "sfx", "*.wav")) + glob.glob(os.path.join(HERE, "music", "*.wav"))):
    w = wave.open(f); ch = w.getnchannels(); x = np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, ch) / 32768
    mono = x.mean(axis=1); n = os.path.basename(f)[:-4]
    sp = np.abs(np.fft.rfft(mono * np.hanning(len(mono)))) ** 2; fr = np.fft.rfftfreq(len(mono), 1 / SR)
    cent = (sp * fr).sum() / sp.sum(); hi = sp[fr > 8000].sum() / sp.sum() * 100
    lu = loudness(x); pk = 20 * np.log10(np.abs(x).max() + 1e-9)
    flag = ("  LOUD" if lu > -17 else "") + ("  HARSH>8k" if n.startswith("S_UI_") and hi > 1 else "") + ("  CLIP" if pk > -0.3 else "")
    rows.append((n, len(x) / SR, lu, pk, cent, hi, flag))
    print(f"{n:24s} {len(x)/SR:5.1f}s  {lu:6.1f} LUFS  peak {pk:5.1f} dB  centroid {cent:6.0f} Hz  >8k {hi:5.2f}%{flag}")
