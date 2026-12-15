"""Two original cozy loops, composed and synthesised here (numpy + scipy). Each has a BASE stem and a LAYER stem of identical
length; the game keeps the base playing and fades the layer in as the factory gets busier. Both loop seamlessly (reverb tails wrap).
Writes Art/audio/music/M_<Track>_Base.wav and _Layer.wav, stereo 44.1 kHz 16 bit.
Run: python Art/audio/make_music.py [Hearth|Lantern]. Nothing recorded, nothing downloaded."""
import sys
import numpy as np
from dsp import *

ONLY = sys.argv[1] if len(sys.argv) > 1 else ""


class Stem:
    def __init__(self, seconds):
        self.n = int(SR * seconds); self.buf = np.zeros((self.n, 2))

    def put(self, at, x, gain=1.0, pan=0.0):
        """Add a mono sound at `at` seconds; whatever runs past the end wraps round to the start, so loops are seamless."""
        i = int(at * SR) % self.n
        l = np.cos((pan + 1) * np.pi / 4); r = np.sin((pan + 1) * np.pi / 4)
        idx = (np.arange(len(x)) + i) % self.n
        np.add.at(self.buf[:, 0], idx, x * gain * l * 1.414)
        np.add.at(self.buf[:, 1], idx, x * gain * r * 1.414)


def pan_of(m): return float(np.clip((m - 72) / 40, -.5, .5))


def render(track, bpm, beats_per_bar, chords, prog, melody, base_name, arp, pad_gain=1.0, voice="box"):
    spb = 60.0 / bpm; bar = spb * beats_per_bar; total = bar * len(prog)
    r = rng(track)
    base, layer = Stem(total), Stem(total)

    # --- pad and bass: the warm floor
    for b, ch in enumerate(prog):
        notes = [midi(x) for x in chords[ch]]
        t0 = b * bar
        for k, m in enumerate(notes):
            low = m < 50
            if low:   # bass: round and soft, on beat 1 and (for 4/4) beat 3 an octave up fifth
                t = T(bar * .9)
                x = (np.sin(2 * np.pi * mtof(m) * t) + .3 * np.sin(4 * np.pi * mtof(m) * t)) * env(t, .02, bar * .35)
                base.put(t0 + .01 * r.standard_normal(), x, .5 if k == 0 else .22, 0)
            else:
                x = pad_note(mtof(m), bar * 1.0, a=1.0, rel=1.6, bright=.45)
                base.put(t0 + (k * .035), lp(x, 2600), .16 * pad_gain, [-.4, .4, -.2, .25, 0][k % 5])
    # --- melody (music box, a little sparse and human)
    for b, line in enumerate(melody):
        for beat, name, dur in line:
            m = midi(name); at = b * bar + beat * spb + .012 * r.standard_normal()
            v = .75 + .2 * r.random()
            x = musicbox(mtof(m), 3.0, v, r) if voice == "box" else bell(mtof(m), 3.0, v) * .8 + musicbox(mtof(m), 3.0, .3, r)
            base.put(at, x, .55, pan_of(m) + .1)
    # --- layer: nylon arpeggios
    steps = arp["steps"]; pattern = arp["pattern"]
    for b, ch in enumerate(prog):
        tones = [midi(x) + 12 * arp.get("up", 0) for x in chords[ch] if midi(x) >= 52 or True]
        tones = sorted(tones)
        upper = [m for m in tones if m >= 55] or tones
        for s in range(steps):
            idx = pattern[s % len(pattern)] % len(upper)
            m = upper[idx] + (12 if (s % 4 == 3 and arp.get("sparkle")) else 0)
            at = b * bar + s * (bar / steps) + .008 * r.standard_normal()
            v = .55 + .3 * (s % 2 == 0) + .1 * r.random()
            layer.put(at, pluck(mtof(m), 2.2, v, .35, r) * (arp.get("gain", .7)), .5, pan_of(m) * 1.4)
        if b % 2 == 0 and arp.get("shimmer"):
            m = midi(chords[ch][-1]) + 12
            layer.put(b * bar + bar * .5, bell(mtof(m), 3.0, .5), .12, .35 if b % 4 else -.35)

    for stem, name, wet, rt in ((base, "Base", .30, 2.4), (layer, "Layer", .34, 2.0)):
        y = stem.buf
        y = reverb(y, rt60=rt, wet=wet, r=rng(track + name), damp=3200, wrap=True)
        y = np.stack([circ(lp, y[:, 0], 9000), circ(lp, y[:, 1], 9000)], axis=1)
        y = soft(y / np.abs(y).max(), 1.15)
        save("music", f"M_{track}_{name}", y, .62, loop=True, lufs=-23 if name == "Base" else -26)
    print(track, "length", round(total, 2), "s")


if not ONLY or ONLY == "Hearth":
    chords = {"Cmaj9": ["C2", "G2", "E3", "B3", "D4"], "Am9": ["A1", "E2", "C3", "G3", "B3"], "Fmaj7": ["F2", "C3", "A3", "E4", "G4"],
              "G69": ["G1", "D2", "B2", "E3", "A3"], "Em7": ["E2", "B2", "G3", "D4", "B4"], "Dm9": ["D2", "A2", "F3", "C4", "E4"]}
    # Am9/G69 bass voices are one octave lower so the bass note is clearly below the pad
    prog = ["Cmaj9", "Am9", "Fmaj7", "G69", "Cmaj9", "Em7", "Fmaj7", "G69", "Am9", "Fmaj7", "Cmaj9", "G69", "Fmaj7", "Em7", "Dm9", "G69"]
    N = lambda *a: [a[i:i + 3] for i in range(0, len(a), 3)]
    melody = [N(0, "E5", 1, 1.5, "G5", 1, 2.5, "A5", 1.5), N(0, "G5", 1.5, 1.5, "E5", 1, 2.5, "C5", 1.5), N(0, "C5", 1, 1, "E5", 1, 2, "A5", 1, 3, "G5", 1),
              N(0, "D5", 1.5, 1.5, "G5", 1, 2.5, "B5", 1.5), N(0, "E5", 1, 1, "D5", 1, 2, "C5", 2), N(0, "E5", 1.5, 1.5, "G5", 1, 2.5, "B5", 1.5),
              N(0, "A5", 1.5, 1.5, "G5", 1, 2.5, "E5", 1, 3.5, "C5", .5), N(0, "D5", 1, 1, "E5", 1, 2, "G5", 2),
              N(0, "C6", 1.5, 1.5, "B5", 1, 2.5, "A5", 1.5), N(0, "A5", 1, 1, "C6", 1, 2, "A5", 1, 3, "G5", 1), N(0, "E5", 1, 1, "G5", 1, 2, "C6", 2),
              N(0, "B5", 1.5, 1.5, "A5", 1, 2.5, "G5", 1.5), N(0, "A5", 1, 1, "G5", 1, 2, "E5", 1, 3, "F5", 1), N(0, "G5", 1.5, 1.5, "E5", 1, 2.5, "D5", 1.5),
              N(0, "F5", 1, 1, "A5", 1, 2, "C6", 1, 3, "E6", 1), N(0, "D6", 1.5, 1.5, "B5", 1, 2.5, "G5", 1.5)]
    render("Hearth", 76, 4, chords, prog, melody, "Hearth", dict(steps=8, pattern=[0, 2, 1, 3, 2, 1, 3, 2], gain=.7, shimmer=True), 1.0)

if not ONLY or ONLY == "Lantern":
    chords = {"F": ["F2", "C3", "A3", "E4", "G4"], "Dm": ["D2", "A2", "F3", "C4", "E4"], "Bb": ["Bb1", "F2", "D3", "A3", "C4"],
              "C": ["C2", "G2", "Bb3", "D4", "F4"], "Am": ["A1", "E2", "G3", "C4", "E4"], "Gm": ["G1", "D2", "Bb2", "F3", "A3"]}
    prog = ["F", "Dm", "Bb", "C", "F", "Am", "Bb", "C", "Dm", "Gm", "Bb", "F", "Gm", "C", "F", "F"]
    N = lambda *a: [a[i:i + 3] for i in range(0, len(a), 3)]
    melody = [N(0, "A4", 1, 1, "C5", 1, 2, "F5", 1), N(0, "D5", 2, 2, "F5", 1), N(0, "D5", 1, 1, "C5", 1, 2, "Bb4", 1), N(0, "C5", 3),
              N(0, "A4", 1, 1, "C5", 1, 2, "F5", 1), N(0, "E5", 1, 1, "C5", 1, 2, "A4", 1), N(0, "D5", 1, 1, "F5", 1, 2, "D5", 1), N(0, "G5", 1, 1, "F5", 1, 2, "D5", 1),
              N(0, "F5", 1, 1, "A5", 1, 2, "F5", 1), N(0, "G5", 1, 1, "F5", 1, 2, "D5", 1), N(0, "D5", 1, 1, "F5", 1, 2, "A5", 1), N(0, "C6", 2, 2, "A5", 1),
              N(0, "Bb5", 1, 1, "G5", 1, 2, "D5", 1), N(0, "D5", 1, 1, "F5", 1, 2, "G5", 1), N(0, "A5", 1, 1, "F5", 1, 2, "C5", 1), N(0, "A4", 1, 1, "C5", 1, 2, "F5", 1)]
    render("Lantern", 66, 3, chords, prog, melody, "Lantern", dict(steps=6, pattern=[0, 2, 3, 2, 4, 3], gain=.7, up=0, shimmer=True), .85, voice="bell")
