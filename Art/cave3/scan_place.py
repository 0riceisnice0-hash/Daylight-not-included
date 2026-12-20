"""CAVE v5: where the scanned rock models go. Blender, headless:  sh bl.sh scan_place.py
Loads the exported cave shell (Art/export/cave3/*.fbx), ray-casts the walls, and lays scanned cliffs / rock faces along them (sunk into
the wall and below the floor, so they read as the cave's own rock, never as islands), with boulders half-buried at the wall foot.
Writes Art/cave3/scan_placements.json in Unreal cm (x fwd, y right, z up). Unreal places them (Art/cave3/scan_assets.py place()).

Model facts (Blender, metres): cliffs and rock faces have their open/scanned FRONT facing Blender -Y, origin at the foot of the front.
In Unreal (FBX import flips Y) the front faces +Y. So yaw = atan2(-n.x, n.y) points the front along the inward wall normal n.
"""
import bpy, bmesh, json, math, os, random, sys
from mathutils import Vector
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
EXPORT = os.path.join(ROOT, "Art", "export", "cave3")
OUT = os.path.join(HERE, "scan_placements.json")
FLIP = float(os.environ.get("SCAN_FLIP_YAW", "0"))     # 180 if the fronts turn out to face the wall

# metres in Blender; front proud depth (m) and width/height of each model at scale 1 (from SOURCE dims / bounds)
MODELS = {
    "namaqualand_cliff_02": dict(w=20.2, h=7.0, front=2.19, back=4.4),
    "namaqualand_cliff_01": dict(w=8.3, h=5.0, front=0.78, back=3.6),
    "rock_face_02": dict(w=4.9, h=4.6, front=0.23, back=3.2),
    "rock_face_01": dict(w=7.1, h=4.9, front=0.9, back=4.7),
}
BOULDERS = ["namaqualand_boulder_02", "namaqualand_boulder_04", "namaqualand_boulder_05"]

# Unreal cm boxes nothing may intrude on (x0, y0, x1, y1)
BUILD = [(-6000, -3100, 1200, 1500), (1200, -3100, 2300, 2400), (2300, -3100, 3200, 900)]
KEEP = [(2550, 1450, 3330, 2470, "hut"), (2700, 900, 3330, 1500, "lift"), (2250, 2150, 2700, 2470, "spring"),
        (2050, 1050, 2450, 1450, "chute"), (-200, 1560, 830, 2000, "slice"), (1250, 1850, 2350, 2470, "sunspot+ramp foot"),
        (-2650, 2250, -1900, 2470, "spawn"), (-3300, 1500, -2550, 2800, "mirror+mouth")]


def load():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    objs = []
    for n in ("SM_Hollow_Hall", "SM_Hollow_Ramp", "SM_Hollow_Slope", "SM_Hollow_Floor", "SM_Hollow_SliceRocks"):
        p = os.path.join(EXPORT, n + ".fbx")
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=p)
        objs += [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
    bm = bmesh.new()
    for o in objs:
        m = o.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
        m.transform(o.matrix_world)
        bm.from_mesh(m)
    bm.verts.ensure_lookup_table()
    xs = [v.co.x for v in bm.verts]
    unit = 100.0 if max(xs) < 200 else 1.0      # blender metres -> unreal cm
    print(f"[place] {len(objs)} objects, {len(bm.verts)} verts, x {min(xs):.1f}..{max(xs):.1f}, unit {unit}")
    return BVHTree.FromBMesh(bm), unit


def to_bl(p, unit):          # unreal cm -> blender (FBX import flips Y)
    return Vector((p[0] / unit, -p[1] / unit, p[2] / unit))


def to_ue(v, unit):
    return (v.x * unit, -v.y * unit, v.z * unit)


def inside(x, y, boxes, pad=0.0):
    return any(b[0] - pad <= x <= b[2] + pad and b[1] - pad <= y <= b[3] + pad for b in boxes)


def main():
    random.seed(20)
    tree, unit = load()

    def ray(o_ue, d_ue, dist=6000.0):
        o = to_bl(o_ue, unit); d = Vector((d_ue[0], -d_ue[1], d_ue[2])).normalized()
        hit = tree.ray_cast(o, d, dist / unit)
        if hit[0] is None:
            return None, None
        n = hit[1]
        return to_ue(hit[0], unit), (n.x, -n.y, n.z)

    def ground(x, y, top=3000.0):
        p, n = ray((x, y, top), (0, 0, -1), 6000)
        return p[2] if p else None

    rocks = []
    walls = []   # (point, inward normal xy)
    # -------- hall walls: walk a ring inside the hall, cast outwards at 1.5 m and 4 m
    ring = []
    for x in range(-6300, 3200, 250):
        ring.append(((x, -3000), (0, -1))); ring.append(((x, 2000), (0, 1)))
    for y in range(-3000, 2300, 250):
        ring.append(((-6200, y), (-1, 0))); ring.append(((3000, y), (1, 0)))
    for (x, y), d in ring:
        z0 = ground(x, y, 400) or 0.0
        p, n = ray((x, y, z0 + 150), (d[0], d[1], 0), 2500)
        if p is None or abs(n[2]) > 0.6:
            continue
        nh = Vector((n[0], n[1])).normalized()
        walls.append((p, nh, "hall"))
    # -------- the tunnel and ramp: cast sideways from the beam axis
    for x in range(-2500, 1200, 220):
        zr = (1203.6 - x) * 0.57735
        for side in (-1, 1):
            if side < 0 and x > -1250:
                continue       # in the hall the ramp's -Y side is the open lip, not a wall
            p, n = ray((x, 2150, zr + 160), (0, side, 0), 900)
            if p is None or abs(n[2]) > 0.6:
                continue
            walls.append((p, Vector((n[0], n[1])).normalized(), "tunnel"))
    # -------- the ramp's retaining lip, hall side (x -1150..-250; the style-gate slice owns -200..830): cast +Y from the hall floor
    lips = []
    for x in range(-1150, -250, 300):
        zr = (1203.6 - x) * 0.57735
        p, n = ray((x, 1300, min(zr * 0.45, 300)), (0, 1, 0), 900)
        if p is not None and abs(n[2]) < 0.7:
            lips.append((p, x, zr))
    print(f"[place] {len(walls)} wall hits, {len(lips)} lip hits")

    # -------- lay rock faces along the walls, spacing by model width
    taken = []   # (x, y, radius)

    def free(x, y, r):
        return all((x - a) ** 2 + (y - b) ** 2 > (r + c) ** 2 for a, b, c in taken)

    random.shuffle(walls)
    walls.sort(key=lambda w: 0 if w[2] == "tunnel" else 1)
    for p, n, kind in walls:
        if inside(p[0], p[1], [k[:4] for k in KEEP], 150):
            continue
        if kind == "tunnel":
            aid = random.choice(["rock_face_02", "rock_face_02", "namaqualand_cliff_01"])
            s = random.uniform(0.55, 0.75)
        else:
            far = p[0] < 0 or p[1] < 0
            aid = random.choices(["namaqualand_cliff_02", "namaqualand_cliff_01", "rock_face_01", "rock_face_02"],
                                 [3 if far else 0.5, 2, 2, 1.5])[0]
            s = random.uniform(0.8, 1.25) if aid != "namaqualand_cliff_02" else random.uniform(0.7, 1.0)
        M = MODELS[aid]
        half = M["w"] * 100 * s * 0.5
        if not free(p[0], p[1], half * 0.75):
            continue
        proud = M["front"] * 100 * s
        sink_out = random.uniform(-0.15, 0.35) * 100          # how far the face stands out from the shell (m -> cm)
        back = M["back"] * 100 * s
        push = back * random.uniform(0.35, 0.55) + sink_out
        ok = False
        while push > -back * 0.2:       # pull back into the wall until the front stays off the buildable floor
            org = (p[0] + n.x * push, p[1] + n.y * push)
            tip = (org[0] + n.x * proud * 1.1, org[1] + n.y * proud * 1.1)
            if not (inside(tip[0], tip[1], BUILD, 30) or inside(tip[0], tip[1], [k[:4] for k in KEEP], 60)):
                ok = True; break
            push -= 40
        if not ok:
            continue
        if kind == "tunnel":
            # beam clearance: stay > 175 cm from the axis (y 2150)
            if abs(tip[1] - 2150) < 175:
                continue
        zf = ground(org[0] + n.x * 120, org[1] + n.y * 120, p[2] + 250) or p[2] - 150
        z = zf - random.uniform(40, 110)
        yaw = math.degrees(math.atan2(-n.x, n.y)) + random.uniform(-14, 14) + FLIP
        rocks.append(dict(id=aid, at=[round(org[0]), round(org[1]), round(z)], yaw=round(yaw, 1),
                          pitch=round(random.uniform(-4, 4), 1), roll=round(random.uniform(-3, 3), 1), scale=round(s, 2), why=kind))
        taken.append((p[0], p[1], half * 0.75))
        # a second, higher layer (ledge / overhang) on tall hall walls now and then
        if kind == "hall" and random.random() < 0.75:
            up = zf + random.uniform(380, 900)
            q, qn = ray((p[0] + n.x * 400, p[1] + n.y * 400, up), (-n.x, -n.y, 0), 1500)
            if q is not None and abs(qn[2]) < 0.7:
                a2 = random.choice(["rock_face_01", "namaqualand_cliff_01"])
                s2 = random.uniform(0.7, 1.1)
                pr2 = MODELS[a2]["front"] * 100 * s2
                pb2 = MODELS[a2]["back"] * 100 * s2 * 0.45
                o2 = (q[0] + n.x * pb2, q[1] + n.y * pb2)
                rocks.append(dict(id=a2, at=[round(o2[0]), round(o2[1]), round(q[2] - 120)], yaw=round(yaw + random.uniform(-20, 20), 1),
                                  pitch=round(random.uniform(-10, 6), 1), roll=round(random.uniform(-8, 8), 1), scale=round(s2, 2), why="ledge"))
        # boulders half-buried at the wall foot
        if kind == "hall" and random.random() < 0.55:
            for _ in range(random.randint(1, 3)):
                d = proud + random.uniform(40, 220)
                side = random.uniform(-half * 0.8, half * 0.8)
                bx = p[0] + n.x * d - n.y * side
                by = p[1] + n.y * d + n.x * side
                if inside(bx, by, BUILD, 120) or inside(bx, by, [k[:4] for k in KEEP], 120):
                    continue
                bz = ground(bx, by, p[2] + 250)
                if bz is None:
                    continue
                b = random.choice(BOULDERS)
                bs = random.uniform(0.6, 1.4)
                rocks.append(dict(id=b, at=[round(bx), round(by), round(bz - random.uniform(0.25, 0.45) * 100 * bs)], yaw=round(random.uniform(0, 360), 1),
                                  pitch=round(random.uniform(-12, 12), 1), roll=round(random.uniform(-12, 12), 1), scale=round(bs, 2), why="boulder"))
    for p, x, zr in lips:
        aid = random.choice(["rock_face_02", "namaqualand_cliff_01"])
        M = MODELS[aid]
        s = min(random.uniform(0.75, 1.05), (zr * 0.8) / (M["h"] * 100))   # stays below the lip top (lanterns)
        proud = M["front"] * 100 * s
        org = (p[0], p[1] - M["back"] * 100 * s * random.uniform(0.3, 0.45))
        yaw = math.degrees(math.atan2(0.0, -1.0)) + random.uniform(-10, 10) + FLIP
        rocks.append(dict(id=aid, at=[round(org[0]), round(org[1]), round(-random.uniform(40, 90))], yaw=round(yaw, 1),
                          pitch=round(random.uniform(-4, 4), 1), roll=round(random.uniform(-3, 3), 1), scale=round(s, 2), why="lip"))
        for _ in range(random.randint(1, 2)):
            b = random.choice(BOULDERS); bs = random.uniform(0.5, 1.0)
            bx = x + random.uniform(-150, 150); by = p[1] - random.uniform(90, 200)
            if inside(bx, by, BUILD, 0):
                continue
            rocks.append(dict(id=b, at=[round(bx), round(by), round(-0.35 * 100 * bs)], yaw=round(random.uniform(0, 360), 1),
                              pitch=round(random.uniform(-12, 12), 1), roll=round(random.uniform(-12, 12), 1), scale=round(bs, 2), why="boulder"))
    # the spring: a scanned rock face the water seeps from, and a few half-buried stones around the low pool (2450, 2300)
    rocks.append(dict(id="rock_face_02", at=[2470, 2440, -50], yaw=180.0 + FLIP, pitch=-3, roll=2, scale=0.6, why="spring"))
    rocks.append(dict(id="namaqualand_cliff_01", at=[2200, 2470, -80], yaw=172.0 + FLIP, pitch=0, roll=-3, scale=0.45, why="spring"))
    for k, (bx, by, bs, yw) in enumerate([(2330, 2390, 0.45, 40), (2590, 2380, 0.55, 200), (2620, 2250, 0.35, 120), (2290, 2230, 0.3, 300)]):
        rocks.append(dict(id="namaqualand_boulder_05", at=[bx, by, round(-0.25 * 53 * bs)], yaw=yw, pitch=6, roll=-5, scale=bs, why="spring"))
    rocks.append(dict(id="namaqualand_cliff_01", at=[-1500, 1700, -60], yaw=180.0 + FLIP, pitch=0, roll=2, scale=0.9, why="seam"))
    json.dump({"note": "written by Art/cave3/scan_place.py (Blender); Unreal cm; ids = Poly Haven models in Art/sourced/polyhaven", "rocks": rocks},
              open(OUT, "w"), indent=0)
    from collections import Counter
    print("[place] EXPORT", len(rocks), dict(Counter(r["why"] for r in rocks)), dict(Counter(r["id"] for r in rocks)))


main()
