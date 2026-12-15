"""Builds the listening pack for a human: Screenshots/_agents/AUDIO/listen/*.mp3 + highlights.txt. Needs ffmpeg on PATH."""
import os, subprocess, wave
import numpy as np
from dsp import *

OUT = os.path.join(HERE, "..", "..", "Screenshots", "_agents", "AUDIO", "listen"); os.makedirs(OUT, exist_ok=True)
TOOLS = os.path.join(HERE, "..", "tools", "sounds"); FAC = os.path.join(HERE, "..", "factory", "sounds")


def load(path):
    w = wave.open(path); ch = w.getnchannels(); x = np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, ch) / 32768
    return x


def find(name):
    for d in (os.path.join(HERE, "sfx"), os.path.join(HERE, "music"), TOOLS, FAC):
        p = os.path.join(d, name + ".wav")
        if os.path.exists(p): return load(p)
    raise FileNotFoundError(name)


def mp3(name, x, kbps):
    x = np.clip(x, -1, 1); raw = os.path.join(OUT, name + ".wav")
    with wave.open(raw, "wb") as w:
        w.setnchannels(x.shape[1]); w.setsampwidth(2); w.setframerate(SR); w.writeframes((x * 32767).astype("<i2").tobytes())
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", raw, "-b:a", f"{kbps}k", os.path.join(OUT, name + ".mp3")], check=True)
    os.remove(raw)


for track in ("Hearth", "Lantern"):
    b = find(f"M_{track}_Base"); l = find(f"M_{track}_Layer")
    mp3(f"music_{track}_x2", np.concatenate([b, b + l * 1.0]), 112)

sfx = [("S_Place_Wood_1", "place wood"), ("S_Place_Stone_2", "place stone"), ("S_Place_Metal_1", "place metal"), ("S_Place_Soil_1", "place soil (bed)"), ("S_Place_Belt_1", "place belt"),
       ("S_Pick_Wood_1", "pick up wood"), ("S_Build_Tick_1", "drag-build tick"), ("S_Belt_Drop_1", "item lands on belt"), ("S_Coin_1", "sell coin"), ("S_Order_Register", "cash register (new order)"),
       ("S_Order_Done", "order done"), ("S_Goal_Complete", "goal complete"), ("S_Harv_Grab_1", "harvester grab"), ("S_Plant_Pick", "picking pop (from Beta 1)"), ("S_Water_Fill", "refill at spring (Beta 1)"),
       ("S_UI_Click_1", "UI click"), ("S_UI_Buy", "UI buy"), ("S_UI_Notify", "UI notify"), ("S_Cat_Meow_1", "cat meow"), ("S_Cat_Purr", "cat purr loop (first 3 s)"),
       ("S_Step_Stone_1", "step stone"), ("S_Step_Wood_2", "step wood"), ("S_Step_Grass_1", "step grass"), ("S_Amb_Drip_1", "cave drip"), ("S_Amb_Wind_1", "wind down the slope"),
       ("S_Gen_Hum", "generator hum loop (first 3 s)"), ("S_Belt_Hum", "belt hum loop (first 3 s)"), ("S_Beam_Hum", "beam hum loop (first 3 s)"), ("S_Bed_Rest", "resting in bed")]
gap = np.zeros((int(SR * .7), 1)); parts = []; lines = []; at = 0.0
for n, label in sfx:
    x = find(n).mean(axis=1, keepdims=True)
    if "loop" in label: x = x[:int(SR * 3)]
    x = x * 0.9; lines.append(f"{at:6.1f} s  {label}  [{n}]"); parts += [x, gap]; at += (len(x) + len(gap)) / SR
y = np.concatenate(parts); mp3("highlights", np.repeat(y, 2, axis=1), 96)
open(os.path.join(OUT, "highlights.txt"), "w").write("Highlights, in order (time from start):\n" + "\n".join(lines) + "\n\nMusic: music_Hearth_x2.mp3 and music_Lantern_x2.mp3 play the loop twice: first pass base stem only (calm), second pass with the layer (busy).\nEvery sound is synthesised; none recorded. Levels here are the raw files; in game PlaySfx volumes and distance change them.\n")
print("listening pack ->", os.path.abspath(OUT)); [print(f, os.path.getsize(os.path.join(OUT, f)) // 1024, "KB") for f in sorted(os.listdir(OUT))]
