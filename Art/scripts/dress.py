"""Set dressing that depends on the finished rock: placements, cables along the ceiling, grass and ivy round the opening."""
import os, sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
from mathutils.bvhtree import BVHTree


def load(*names):
    V, T, o = [], [], 0
    for n in names:
        bpy.ops.import_scene.fbx(filepath=os.path.join(EXPORT, n + ".fbx"), axis_forward="Y", axis_up="Z"); ob = bpy.context.selected_objects[0]; me = ob.data; me.transform(ob.matrix_world)
        a = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", a); a = a.reshape(-1, 3) * [100, -100, 100]; V += a.tolist(); T += [[i + o for i in p.vertices] for p in me.polygons]; o += len(a); bpy.data.objects.remove(ob)
    return BVHTree.FromPolygons(V, T)


def up(b, x, y, z=100): h = b.ray_cast(Vector((x, y, z)), Vector((0, 0, 1)), 900); return h[0].z if h[0] else None
def down(b, x, y, z=90): h = b.ray_cast(Vector((x, y, z)), Vector((0, 0, -1)), 200); return h[0].z if h[0] else 0



P = []


def put(asset, x, y, z=None, yaw=0, pitch=0, roll=0, scale=(1, 1, 1), light=None):
    e = dict(asset=asset, location=[round(x, 1), round(y, 1), round(down(B, x, y) if z is None else z, 1)], rotation=dict(yaw=yaw, pitch=pitch, roll=roll), scale=[round(s, 3) for s in scale])
    if light: e["light"] = light
    P.append(e); return e


MESH, TAKEN = {}, []


def verts(asset):
    if asset not in MESH:
        bpy.ops.import_scene.fbx(filepath=os.path.join(EXPORT, asset + ".fbx"), axis_forward="Y", axis_up="Z"); ob = bpy.context.selected_objects[0]; me = ob.data; me.transform(ob.matrix_world)
        MESH[asset] = (np.array([v.co for v in me.vertices]) * [100, -100, 100], [tuple(p.vertices) for p in me.polygons]); bpy.data.objects.remove(ob)
    return MESH[asset]


def spot(asset, x, y, yaw=0, r=None, lift=1.5, k_=1.):
    """Nearest place to (x, y) where the prop touches no rock, stays off the walking route and off its neighbours."""
    from cave import ROUTE
    V, F = verts(asset); V = V * k_; a = math.radians(yaw); V = V @ np.array([[math.cos(a), math.sin(a), 0], [-math.sin(a), math.cos(a), 0], [0, 0, 1]]); r = r or np.hypot(*V[:, :2].T).max() * .86
    for k in range(0, 170, 5):
        for q in range(max(1, k // 3)):
            t = 2 * math.pi * q / max(1, k // 3); X, Y = x + k * math.cos(t), y + k * math.sin(t); W = V + [X, Y, down(B, X, Y) + lift]
            if any(math.hypot(X - a_, Y - b_) < (r + c_) for a_, b_, c_ in TAKEN): continue
            d = min(float(np.hypot(*(np.subtract((X, Y), p) - np.clip(np.dot(np.subtract((X, Y), p), np.subtract(s, p)) / np.dot(np.subtract(s, p), np.subtract(s, p)), 0, 1) * np.subtract(s, p)))) for p, s in zip(ROUTE[:-1], ROUTE[1:]))
            if d < 62 + r * .9 or not up(S, X, Y, 60): continue
            if R.overlap(BVHTree.FromPolygons(W.tolist(), F)): continue
            TAKEN.append((X, Y, r)); print(f"acro-free {asset} moved {k}"); return X, Y
    raise RuntimeError("no room for " + asset)


def acro(x, y):
    h = up(S, x, y); z = down(B, x, y); put("SM_Prop_AcroProp", x, y, z, yaw=int(x) % 90, scale=(1, 1, (h - z + 3) / 270)); print("acro", x, y, h)


def lamp(x, y, w):
    h = up(S, x, y); put("SM_Prop_HangingLamp", x, y, h + 1, light=dict(type="point", location=[x, y, round(h - 45, 1)], color=[1, .72, .40], watts=w, note="optional practical, keep dim")); return (x, y, h - 3)


def on(base, yaw, dx, dy):
    a = math.radians(yaw); return base[0] + dx * math.cos(a) - dy * math.sin(a), base[1] + dx * math.sin(a) + dy * math.cos(a)


POST = None


def layout():
    global POST
    put("SM_Prop_Frame", -642, 100, scale=(1, 1, min(1, (min(up(S, -642, y) for y in (40, 100, 150)) + 8) / 248))); acro(30, 300); acro(-470, 178); acro(452, 232); TAKEN.extend([(30, 300, 10), (-470, 178, 10), (452, 232, 10), (-150, -180, 66), (462, -32, 1)])
    put("SM_Prop_SoldSign", *spot("SM_Prop_SoldSign", -318, 182, 27, 14, k_=.74), yaw=27, scale=(.74, .74, .74)); POST = spot("SM_Prop_PowerPost", -240, -300, 62); put("SM_Prop_PowerPost", *POST, yaw=62); put("SM_Prop_ElecBox", *on(POST, 62, 6, 0), 125, yaw=62)
    c = spot("SM_Prop_Crate", -95, -325, 14, 44); z = down(B, *c) + 62.3; put("SM_Prop_Crate", *c, yaw=14); put("SM_Prop_Toolbox", *on(c, 14, 4, 6), z, yaw=-2); put("SM_Prop_Mug", *on(c, 14, -24, 20), z, yaw=120); put("SM_Prop_Trowel", *on(c, 14, -8, -20), z, yaw=20)
    put("SM_Prop_Stool", *spot("SM_Prop_Stool", -165, -325), yaw=10)
    w = spot("SM_Prop_WorkLamp", 10, -285, -50, 36); a = math.radians(-50); put("SM_Prop_WorkLamp", *w, yaw=-50, light=dict(type="spot", location=[round(w[0] + 12 * math.cos(a), 1), round(w[1] + 12 * math.sin(a), 1), 141], rotation=dict(yaw=-50, pitch=6, roll=0), color=[1, .78, .5], watts=14, note="optional practical, grazes the left wall"))
    put("SM_Prop_PipeRun", 450, -32); put("SM_Prop_Barrel", *spot("SM_Prop_Barrel", 475, -240, -25), yaw=-25)
    q = spot("SM_Prop_Pallet", 385, -320, 8, 58); z = down(B, *q) + 12.4; put("SM_Prop_Pallet", *q, yaw=8)
    for dx, dy, dz, y in ((-25, 2, 0, 96), (24, -2, 0, 84), (-1, 0, 15, 100)): put("SM_Prop_SoilBag", *on(q, 8, dx, dy), z + dz, yaw=y)
    put("SM_Prop_WateringCan", *spot("SM_Prop_WateringCan", 235, -262, 160, 24), yaw=160); h = spot("SM_Prop_HarvestCrate", 300, -270, -12, 30); put("SM_Prop_HarvestCrate", *h, yaw=-12); put("SM_Prop_Bucket", *spot("SM_Prop_Bucket", 100, -255), yaw=30)
    s = spot("SM_Prop_Rake", -42, -340, 0, 16); put("SM_Prop_Rake", *s, 0 - 5); g = spot("SM_Prop_Shovel", 330, -310, 30, 10); put("SM_Prop_Shovel", *g, -9, yaw=30)
    k = spot("SM_Prop_Crate", -478, -132, -12, 44); put("SM_Prop_Crate", *k, yaw=-12); put("SM_Prop_HarvestCrate", *k, down(B, *k) + 62.3, yaw=70)
    return [lamp(-120, 115, 5), lamp(330, 215, 5)]


def cable(m, a, b, n, sag, col=11, r=1.2):
    """Cable clipped to the ceiling between a and b: n hooks with a slack loop between each pair."""
    H = []
    for t in np.linspace(0, 1, n + 1):
        x, y = a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t; H.append((x, y, (up(S, x, y) or a[2]) - 3))
    H[0], H[-1] = a, b; pts = []
    for p, q in zip(H[:-1], H[1:]):
        p, q = np.array(p), np.array(q)
        for t in np.linspace(0, 1, 7)[:-1]:
            c = p + (q - p) * t - [0, 0, sag * 4 * t * (1 - t)]; h = up(S, c[0], c[1]); c[2] = min(c[2], (h or 999) - 2.2); pts.append(c)
    pts.append(np.array(H[-1])); tube(m, pts, r, "M_MetalPainted", 6, ("cell", col))
    for h in H[1:-1]: box(m, np.array(h) + [0, 0, 2], (3, 3, 5), "M_MetalPainted", None, ("cell", 7))


def cables(L):
    m = MB(); c, s = math.cos(math.radians(62)), math.sin(math.radians(62)); e = np.array([POST[0] + 14 * c, POST[1] + 14 * s, 160.]); t = (e[0] + 4, e[1] + 4, up(S, e[0] + 4, e[1] + 4) - 3)
    tube(m, [e, e + [0, 0, 14], e + [2, 2, 30], np.array(t) - [0, 0, 14], t], 1.2, "M_MetalPainted", 6, ("cell", 11)); cable(m, t, L[0], 7, 13); cable(m, L[0], L[1], 8, 14)
    e2 = e + [10, -8, 0]; gy = lambda x, y: down(B, x, y) + 1.2                                    # floor lead to the work lamp
    tube(m, [(e[0] + 2, e[1], 90), (e[0] + 8, e[1] + 4, 60), (e[0] + 14, e[1] + 8, 14)] + [(x, y, gy(x, y)) for x, y in ((-200, -284), (-165, -292), (-130, -284), (-90, -276), (-50, -283), (-15, -296), (8, -285))], 1.2, "M_MetalPainted", 6, ("cell", 0))
    ob = m.build("SM_Prop_CableRun", weighted=False); outward(ob); finish(ob); export(ob, "prop", "world origin: place at 0,0,0", "none", "Follows the cave ceiling")
    P.append(dict(asset="SM_Prop_CableRun", location=[0, 0, 0], rotation=dict(yaw=0, pitch=0, roll=0), scale=[1, 1, 1]))


def greenery():
    """Grass on the lit sill, ivy from the upper rim. Nothing enters the sun cylinder."""
    m = MB(); rng = np.random.default_rng(6); O = (OPENING - MIRROR) / np.linalg.norm(OPENING - MIRROR); ax = np.array([.88, -.28, .39]); ax /= np.linalg.norm(ax); u, w, _ = frame(ax); Z = np.array([0, 0, 1.]); seeds = []
    far = lambda p: np.linalg.norm((p - MIRROR) - O * ((p - MIRROR) @ O))
    for t in range(-25, 125, 9):
        for a in range(0, 360, 7):
            q = math.radians(a + rng.uniform(-3, 3)); d = u * math.cos(q) + w * math.sin(q); o = OPENING + ax * (t + rng.uniform(-4, 4)); h = S.ray_cast(Vector(o), Vector(d), 260)
            if h[0]: seeds.append((np.array(h[0]), np.array(h[1]) if np.dot(h[1], d) < 0 else -np.array(h[1]), t))
    ng = ni = 0
    def blade(p, d, L, wd):
        s = np.cross(d, Z); s /= np.linalg.norm(s) + 1e-6; V = []; hh = np.array([d[0], d[1], 0])
        for t, k in ((-.1, 1), (.4, .85), (.75, .5), (1, .04)): c = p + L * (Z * (t - .28 * t * t) + hh * (.25 * t + .5 * t * t)); V += [c - s * wd * k, c + s * wd * k]
        F = [[2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2] for i in range(3)]; U = [[(.05 * (q % 2) + p[0] / 90 % 1, q / 8) for q in f] for f in F]; m.add(V, F + [f[::-1] for f in F], "M_Grass", U + [x[::-1] for x in U], True)
    for p, n, t in seeds:
        if n[2] > .45 and t > 10 and far(p) > 58 and rng.random() < .62:
            room = far(p) - 50; ng += 1
            for _ in range(8): a = rng.uniform(0, 6.28); blade(p + [rng.uniform(-6, 6), rng.uniform(-6, 6), -1], np.array([math.cos(a), math.sin(a), 0]) * rng.uniform(.3, 1), min(rng.uniform(9, 21), max(6, room)), rng.uniform(.9, 1.5))
        elif n[2] < -.1 and -20 < t < 80 and far(p) > 66 and rng.random() < .20:
            L = rng.uniform(22, 60); q = [p + n * 2]
            for k in range(int(L / 7)): q.append(q[-1] + [rng.uniform(-1.5, 1.5), rng.uniform(-1.5, 1.5), -7])
            q = [c for c in q if far(c) > 53]
            if len(q) < 3: continue
            ni += 1; tube(m, q, .5, "M_Stem", 4, vscale=12)
            for i, c in enumerate(q[:-1]):
                a = rng.uniform(0, 6.28); d = np.array([math.cos(a), math.sin(a), -.7]); d /= np.linalg.norm(d); s = np.cross(d, Z); s /= np.linalg.norm(s); L2 = rng.uniform(6, 9); nn = np.cross(s, d)
                V = [c, c + L2 * (d * .35 - s * .45), c + L2 * (d * .5 + nn * .12), c + L2 * (d * .35 + s * .45), c + L2 * d]; F = [[0, 1, 2], [0, 2, 3], [1, 4, 2], [2, 4, 3]]; uu = [(.5, .05), (.1, .4), (.5, .5), (.9, .4), (.5, .97)]; U = [[uu[i] for i in f] for f in F]
                m.add(V, F + [f[::-1] for f in F], "M_Leaf", U + [x[::-1] for x in U], True)
    print("tufts", ng, "ivy", ni); ob = m.build("SM_Cave_Greenery", weighted=False); export(ob, "room", "world origin", "none", "Grass sill and ivy round the opening; real back faces")


if __name__ == "__main__":
    reset(); S = load(*SHELL); B = load("SM_Cave_Floor"); R = load(*SHELL, "SM_Cave_Rubble")
    if "--map" in sys.argv:
        print("MAP      " + " ".join(f"{y:5d}" for y in range(-520, 480, 60)))
        for x in range(660, -780, -60): print(f"MAP {x:5d}" + " ".join(f"{(up(S, x, y, 60) or 0):5.0f}" for y in range(-520, 480, 60)))
    else:
        L = layout(); cables(L); greenery()
        anchors = [dict(asset="SM_Mirror_Base", location=[-150, -180, 0]), dict(asset="SM_Mirror_Yoke", location=[-150, -180, 150]), dict(asset="SM_Mirror_Panel", location=[-150, -180, 150]), dict(asset="SM_CropBed", location=[250, 80, 0])]
        anchors += [dict(asset="SM_Tomato_S3", location=[250, 80 + (i - 2.5) * 55, 45], plant=i) for i in range(6)]
        write_json({"convention": "Unreal cm. rotation = FRotator degrees. scale = per axis. 'light' is a suggested practical, not required. 'anchors' are spawned by gameplay code and listed for reference.", "props": P, "anchors": anchors}, "placements.json")
