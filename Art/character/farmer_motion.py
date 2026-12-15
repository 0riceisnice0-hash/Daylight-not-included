"""Astra's farmer clips, Rig/Motion/*.json, to one small file the game reads: Content/Story/FarmerMotion.bin.

python farmer_motion.py   (from anywhere; reads Art/character_astra, which stays untouched)
Only the clips in CLIPS go in. Each bone is stored relative to its parent, so clips can be blended and the head turned.
Layout, little-endian: "DNFM", u32 version, u16 fps, u16 bones, u16 clips;
bones: u8 length, name, i16 parent (-1 for Root), in an order where parents come first;
clips: u8 length, name, u8 loop, u16 frames, u8 events {u8 length, name, u16 frame}, frames x 4 u8 controls
(right hand, left hand, prop, set), then frames x bones x 10 i16: position cm x 100, rotation quaternion x y z w x 32767, scale x 4096.
Every clip keeps Astra's closing frame (a loop's repeats its first), so a clip lasts (frames - 1) / fps.
"""
import json
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.environ.get("DNI_ROOT") or os.path.dirname(os.path.dirname(HERE))
MOTION = os.path.join(ROOT, "Art", "character_astra", "Rig", "Motion")
OUT = os.path.join(ROOT, "Content", "Story", "FarmerMotion.bin")
# What the game plays. Menu and dressing room for now; the body in mirrors adds its own later.
CLIPS = ["Idle", "Wave", "LookAround", "Stretch", "WipeBrow", "Point", "Jog", "Crouch_Idle", "Crouch_Jog", "Crouch_Down", "Crouch_Up"]
VERSION = 1


def matrix(row):
    return [[row[0], row[1], row[2], row[3]], [row[4], row[5], row[6], row[7]], [row[8], row[9], row[10], row[11]]]


def inverse_rigid(m):
    r = [[m[j][i] for j in range(3)] for i in range(3)]
    t = [-sum(r[i][k] * m[k][3] for k in range(3)) for i in range(3)]
    return [r[i] + [t[i]] for i in range(3)]


def times(a, b):
    out = [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(4)] for i in range(3)]
    for i in range(3):
        out[i][3] += a[i][3]
    return out


def column(m, j):
    return [m[0][j], m[1][j], m[2][j]]


def quaternion(r):
    """x, y, z, w of a rotation given as columns-are-axes."""
    trace = r[0][0] + r[1][1] + r[2][2]
    if trace > 0:
        s = math.sqrt(trace + 1) * 2
        q = ((r[2][1] - r[1][2]) / s, (r[0][2] - r[2][0]) / s, (r[1][0] - r[0][1]) / s, s / 4)
    elif r[0][0] > r[1][1] and r[0][0] > r[2][2]:
        s = math.sqrt(1 + r[0][0] - r[1][1] - r[2][2]) * 2
        q = (s / 4, (r[0][1] + r[1][0]) / s, (r[0][2] + r[2][0]) / s, (r[2][1] - r[1][2]) / s)
    elif r[1][1] > r[2][2]:
        s = math.sqrt(1 + r[1][1] - r[0][0] - r[2][2]) * 2
        q = ((r[0][1] + r[1][0]) / s, s / 4, (r[1][2] + r[2][1]) / s, (r[0][2] - r[2][0]) / s)
    else:
        s = math.sqrt(1 + r[2][2] - r[0][0] - r[1][1]) * 2
        q = ((r[0][2] + r[2][0]) / s, (r[1][2] + r[2][1]) / s, s / 4, (r[1][0] - r[0][1]) / s)
    n = math.sqrt(sum(v * v for v in q))
    return [v / n for v in q]


def rotate(q, v):
    x, y, z, w = q
    u = (x, y, z)
    t = [2 * (u[1] * v[2] - u[2] * v[1]), 2 * (u[2] * v[0] - u[0] * v[2]), 2 * (u[0] * v[1] - u[1] * v[0])]
    return [v[i] + w * t[i] + (u[(i + 1) % 3] * t[(i + 2) % 3] - u[(i + 2) % 3] * t[(i + 1) % 3]) for i in range(3)]


def main():
    with open(os.path.join(MOTION, "index.json"), encoding="utf-8") as handle:
        index = json.load(handle)
    parents = index["parents"]
    order = []
    while len(order) < len(parents):
        for bone, parent in parents.items():
            if bone not in order and (parent is None or parent in order):
                order.append(bone)
    slot = {bone: i for i, bone in enumerate(order)}
    clips = {c["name"]: c for c in index["clips"]}
    out = bytearray(b"DNFM" + struct.pack("<IHHH", VERSION, index["fps"], len(order), len(CLIPS)))
    for bone in order:
        out += struct.pack("<B", len(bone)) + bone.encode() + struct.pack("<h", slot[parents[bone]] if parents[bone] else -1)
    worst = {"shear": 0., "rigid": 0., "rebuilt": 0.}
    for name in CLIPS:
        info = clips[name]
        with open(os.path.join(MOTION, name + ".json"), encoding="utf-8") as handle:
            data = json.load(handle)
        assert data["fps"] == index["fps"] and len(data["component3x4"]) == info["frames"] + 1 == len(data["controls"]), name
        frames = data["component3x4"]
        events = sorted(info.get("events", {}).items(), key=lambda e: e[1])
        events = [(k, v) for k, v in events if isinstance(v, int) and k != "SpeedCmSec"]
        out += struct.pack("<B", len(name)) + name.encode() + struct.pack("<BHB", 1 if info["loop"] else 0, len(frames), len(events))
        for key, frame in events:
            out += struct.pack("<B", len(key)) + key.encode() + struct.pack("<H", frame)
        for row in data["controls"]:
            out += struct.pack("<4B", *[int(v) for v in row])
        where = {bone: i for i, bone in enumerate(data["order"])}
        for rows in frames:
            component = {bone: matrix(rows[where[bone]]) for bone in order}
            for bone in order:
                m = component[bone]
                parent = parents[bone]
                if parent:
                    p = component[parent]
                    # Only the *Shape leaves stretch; everything with children has to be a plain turn and move.
                    for j in range(3):
                        worst["rigid"] = max(worst["rigid"], abs(math.sqrt(sum(c * c for c in column(p, j))) - 1))
                    m = times(inverse_rigid(p), m)
                scale = [math.sqrt(sum(c * c for c in column(m, j))) for j in range(3)]
                axes = [[c / scale[j] for c in column(m, j)] for j in range(3)]
                for a, b in ((0, 1), (0, 2), (1, 2)):
                    worst["shear"] = max(worst["shear"], abs(sum(axes[a][k] * axes[b][k] for k in range(3))))
                rot = [[axes[j][i] for j in range(3)] for i in range(3)]
                q = quaternion(rot)
                # Rebuild the stretched axes from what is stored, as the game will.
                for j in range(3):
                    unit = [1. if k == j else 0. for k in range(3)]
                    got = [v * scale[j] for v in rotate(q, unit)]
                    worst["rebuilt"] = max(worst["rebuilt"], max(abs(g - c) for g, c in zip(got, column(m, j))))
                t = [m[0][3], m[1][3], m[2][3]]
                assert all(abs(v) < 327 for v in t) and all(s < 7.9 for s in scale), (name, bone, t, scale)
                out += struct.pack("<10h", *[round(v * 100) for v in t], *[round(v * 32767) for v in q], *[round(s * 4096) for s in scale])
    for key, limit in (("rigid", .002), ("shear", .01), ("rebuilt", .01)):
        assert worst[key] < limit, f"{key} {worst[key]}"
    target = sys.argv[1] if len(sys.argv) > 1 else OUT
    os.makedirs(os.path.dirname(target), exist_ok=True)
    with open(target, "wb") as handle:
        handle.write(out)
    print(f"wrote {target}: {len(CLIPS)} clips, {len(order)} bones, {len(out) // 1024} KB; worst {worst}")


if __name__ == "__main__":
    main()
