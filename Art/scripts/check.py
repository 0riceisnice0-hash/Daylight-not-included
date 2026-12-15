"""Re-imports every exported FBX and measures it against the contract. Writes Art/export/check_report.json. Exit code 1 on failure."""
import os, sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from render import *
from mathutils.bvhtree import BVHTree
from cave import ROUTE, OUT

reset(); REP, BAD = {}, []
MAN = {a["name"]: a for a in json.load(open(os.path.join(EXPORT, "manifest.json")))["assets"]}


def say(k, ok, **v):
    REP[k] = dict(ok=bool(ok), **v); print("CHECK" if ok else "FAIL ", k, v)
    if not ok: BAD.append(k)


def tri_data(name, M=None):
    me = imp_mesh(name); v = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", v); v = v.reshape(-1, 3).astype(float)
    if M is not None: v = v @ np.array(M)[:3, :3].T + np.array(M)[:3, 3]
    me.calc_loop_triangles(); t = np.empty(len(me.loop_triangles) * 3, np.int32); me.loop_triangles.foreach_get("vertices", t); m = np.empty(len(me.loop_triangles), np.int32); me.loop_triangles.foreach_get("material_index", m)
    return v * [100, -100, 100], t.reshape(-1, 3), [me.materials[i].name for i in m]


def imp_mesh(name):
    ob = imp(name); me = ob.data; bpy.data.objects.remove(ob); return me


class Scene:
    def __init__(s, items):
        V, T, s.tag = [], [], []; o = 0
        for name, M in items:
            v, t, m = tri_data(name, M); V.append(v); T.append(t + o); o += len(v); s.tag += [(name, k) for k in m]
        s.b = BVHTree.FromPolygons(np.concatenate(V).tolist(), np.concatenate(T).tolist())

    def hit(s, a, b):
        d = np.array(b, float) - a; L = np.linalg.norm(d); h = s.b.ray_cast(Vector(a), Vector(d / L), L); return None if h[0] is None else (s.tag[h[2]], h[3], np.array(h[0]))


# 1 bounds, UVs, normals, budgets
worst = 0; nouv = []; wrong = []
for n, a in MAN.items():
    v, t, _ = tri_data(n); lo, hi = v.min(0), v.max(0); worst = max(worst, np.abs(lo - a["bounds_min"]).max(), np.abs(hi - a["bounds_max"]).max()); me = bpy.data.meshes[n]
    if not me.uv_layers or len(t) != a["tris"]: nouv.append(n)
    if a["kind"] == "prop" or n in ("SM_Tomato_Fruit",):                           # signed volume: closed props must be positive
        p = v * [1, -1, 1]; vol = np.einsum("ij,ij->i", p[t[:, 0]], np.cross(p[t[:, 1]], p[t[:, 2]])).sum() / 6
        if vol <= 0: wrong.append(n)
say("fbx_bounds_match_manifest", worst < 1, worst_cm=round(float(worst), 3), assets=len(MAN)); say("uv_and_tri_counts", not nouv, bad=nouv); say("prop_normals_outward", not wrong, bad=wrong)
cave_t = sum(a["tris"] for n, a in MAN.items() if n.startswith("SM_Cave")); say("cave_budget", cave_t < 250000, tris=cave_t)
say("plant_budget", all(a["tris"] < 8600 for a in MAN.values() if a["kind"] == "plant"), tris={n: a["tris"] for n, a in MAN.items() if a["kind"] == "plant"})
miss = [f"T_{m[2:]}_{k}" for m in MATS for k in ("BC", "N", "ORM") if not os.path.exists(os.path.join(TEX, f"T_{m[2:]}_{k}.png"))]; say("textures_present", not miss, missing=miss)

# scene
def M4(loc, r=None, s=(1, 1, 1)):
    r = r or dict(yaw=0, pitch=0, roll=0); return Matrix.Translation(ue(loc)) @ Matrix.Rotation(-math.radians(r["yaw"]), 4, "Z") @ Matrix.Rotation(-math.radians(r["pitch"]), 4, "Y") @ Matrix.Rotation(math.radians(r["roll"]), 4, "X") @ Matrix.Diagonal((*s, 1))
rock = [(n, None) for n in (*SHELL, "SM_Cave_Rubble")]; props = [(p["asset"], M4(p["location"], p["rotation"], p["scale"])) for p in json.load(open(os.path.join(EXPORT, "placements.json")))["props"]]
extra = [("SM_Cave_Greenery", None), ("SM_Outside", None)]; FULL = Scene(rock + [("SM_Cave_Backing", None)] + extra + props); SOLID = Scene(rock + props); SHELLB = Scene([(n, None) for n in SHELL] + [("SM_Cave_Floor", None), ("SM_Cave_Backing", None)]); BACK = Scene([("SM_Cave_Backing", None)])
SUN = OPENING - MIRROR; SUN /= np.linalg.norm(SUN); u, w, _ = frame(SUN)

# 2 sun cylinder: parallel rays from 300 m out down to the mirror plane
res = {}
for r in (0, 15, 34, 45, 55, 65):
    c = []
    for a in np.arange(0, 360, 7.5):
        o = MIRROR + r * (u * math.cos(math.radians(a)) + w * math.sin(math.radians(a))); h = FULL.hit(o + SUN * 30000, o)
        if h: c.append(h[0][0])
        if r == 0: break
    res[r] = len(c); last = c
    if r <= 45 and c: print("  sun blockers", r, set(c))
say("sun_cylinder_clear_r45", not any(res[r] for r in (0, 15, 34, 45)), blocked_rays_by_radius=res)

# 3 fan mirror -> bed
blk = {}; cnt = 0
for ty in np.linspace(-100, 260, 13):
    for tx in (195, 250, 305):
        for tz in (50, 90, 140):
            T = np.array([tx, ty, tz]); d = T - MIRROR; d /= np.linalg.norm(d); p, q, _ = frame(d)
            for r in (0, 30, 60):
                for a in np.arange(0, 360, 30):
                    k = r * (p * math.cos(math.radians(a)) + q * math.sin(math.radians(a))); e = T + k
                    if e[2] < 48: continue
                    cnt += 1; h = SOLID.hit(MIRROR + k, e)
                    if h: blk[h[0][0]] = blk.get(h[0][0], 0) + 1
                    if r == 0: break
say("mirror_to_bed_fan_clear_r60", not blk, rays=cnt, blockers=blk)

# 4 route: 60 cm of free space each side, head room
FLOOR = Scene([("SM_Cave_Floor", None)]); mn, mh, where, zs = 999, 999, None, []
for a, b in zip(ROUTE[:-1], ROUTE[1:]):
    a, b = np.array(a, float), np.array(b, float); k = max(2, int(np.linalg.norm(b - a) / 12))
    for t in np.linspace(0, 1, k):
        x, y = a + (b - a) * t; f = FLOOR.hit((x, y, 80), (x, y, -80)); zs.append(f[2][2] if f else -999)
        for z in (25, 60, 100, 150, 180):
            for q in range(0, 360, 15):
                h = SOLID.hit((x, y, z), (x + 140 * math.cos(math.radians(q)), y + 140 * math.sin(math.radians(q)), z))
                if h and h[1] < mn: mn, where = h[1], (round(x), round(y), z, h[0][0])
        h = SOLID.hit((x, y, 60), (x, y, 900)); mh = min(mh, h[1] + 60 if h else 0)
say("route_width_120", mn >= 60, min_half_width_cm=round(mn, 1), at=where); say("route_headroom", mh >= 195, min_cm=round(mh, 1)); say("route_floor", min(zs) > -5 and max(zs) < 8, z_range=[round(min(zs), 1), round(max(zs), 1)])
bw = 999
for y in range(-120, 290, 10):
    for x, dx in ((195, -1), (305, 1)):
        for z in (40, 100, 150): h = SOLID.hit((x, y, z), (x + dx * 300, y, z)); bw = min(bw, h[1] if h else 999)
for x in range(195, 306, 10):
    for y, dy in ((-100, -1), (260, 1)):
        for z in (40, 100, 150): h = SOLID.hit((x, y, z), (x, y + dy * 300, z)); bw = min(bw, h[1] if h else 999)
say("bed_surround_120", bw >= 120, min_gap_cm=round(bw, 1))

# props against rock: triangles that cross the rock skin
RK = Scene(rock); emb = {}
for i, (n, M) in enumerate(props):
    v, t, _ = tri_data(n, M); q = len(RK.b.overlap(BVHTree.FromPolygons(v.tolist(), t.tolist()))); c = v.mean(0); near = RK.hit(c, c + [0, 0, 900])
    if q or not near: emb[f"{i}:{n}"] = q if near else "INSIDE ROCK"
say("prop_rock_contact", not any(v == "INSIDE ROCK" or (v > 40 and not any(s in k for s in ("Frame", "Acro", "Cable", "HangingLamp"))) for k, v in emb.items()), crossings=emb)

# 5 lightproof: from points all over the cave, any ray that gets out must leave through the mouth
rng = np.random.default_rng(1); pts = []
while len(pts) < 500:
    p = np.array([rng.uniform(-680, 600), rng.uniform(-480, 430), rng.uniform(15, 520)])
    dn, up_ = SHELLB.hit(p, p - [0, 0, 700]), SHELLB.hit(p, p + [0, 0, 1500])
    if dn and up_ and dn[0][0] in ("SM_Cave_Floor",) or (dn and up_ and dn[0][0] in SHELL and up_[0][0] in SHELL and p[2] < 200): pts.append(p)
def through(p, d, R=190):
    k = ((OPENING + OUT * 20 - p) @ OUT) / (d @ OUT) if abs(d @ OUT) > 1e-6 else -1; return k > 0 and np.linalg.norm(p + d * k - OPENING - OUT * 20) < R
def leaks(sc, dirs, per=None):
    out = leak = 0; ex = []
    for p in pts:
        D = dirs if per is None else (lambda q: q / np.linalg.norm(q, axis=1, keepdims=True))(rng.normal(size=(per, 3)))
        for d in D:
            if sc.hit(p, p + d * 5000) is None:
                out += 1
                if not through(p, d): leak += 1; ex.append((np.round(p).tolist(), np.round(d, 2).tolist()))
    return out, leak, ex[:4]
sky = [np.array([math.cos(math.radians(e)) * math.cos(math.radians(a)), math.cos(math.radians(e)) * math.sin(math.radians(a)), math.sin(math.radians(e))]) for e in (5, 20, 28, 45, 70, 88) for a in range(0, 360, 30)]
o, l, ex = leaks(SHELLB, None, 240); say("no_leak_random_120k_rays", l == 0, escaped_through_mouth=o - l, leaked=l, examples=ex)
bad = {}; n_ = 0; eyes = [np.array([x, y, 165.]) for x, y in ROUTE] + [np.array([470, -60, 165.]), np.array([-200, 60, 165.])]
for p in eyes:                                                                     # nobody should ever see the backing slab or the inside of the skin
    D = rng.normal(size=(6000, 3)); D /= np.linalg.norm(D, axis=1, keepdims=True)
    for d in D:
        h = SHELLB.b.ray_cast(Vector(p), Vector(d), 3000); n_ += 1
        if h[0] is None: continue
        nm = SHELLB.tag[h[2]][0]; back = (np.array(h[1]) @ d) < 0                   # authored frame is mirrored, so a front face reads as facing away
        if nm == "SM_Cave_Backing" or back: kk = nm + (" backface" if back else ""); bad.setdefault(kk, []).append(np.round(np.array(h[0])).tolist())
say("skin_has_no_visible_holes", sum(map(len, bad.values())) < n_ * .0005, rays=n_, bad={k: [len(v), v[:6]] for k, v in bad.items()})
o, l, ex = leaks(BACK, [d for d in sky if d[2] > 0]); say("backing_alone_blocks_sky", l == 0, through_mouth=o - l, leaked=l, examples=ex)
o = sum(SHELLB.hit(p, p + SUN * 5000) is None for p in pts); say("sun_direction_interior", True, points_in_direct_sun=o, of=len(pts))

# 6 what the opening shows
VIEW = Scene(rock + extra + [("SM_Cave_Backing", None)]); seen = {}
for nm, e, need in (("start", (-560, 40, 165), .25), ("mirror_right", (-170, -75, 165), .04), ("mirror_behind", (-250, -195, 165), .04), ("mirror_left", (-170, -275, 165), .04)):
    c = dict(village=0, land=0, sky=0); e = np.array(e, float); d = OPENING - e; L = np.linalg.norm(d); p, q, n = frame(d)
    for i in np.linspace(-150, 150, 61):
        for j in np.linspace(-150, 150, 61):
            t = e + (d + p * i + q * j) * 40; h = VIEW.hit(e, t)
            if h is None: c["sky"] += 1
            elif h[0][0] == "SM_Outside": c["village" if h[0][1] == "M_Village" else "land"] += 1
    s = sum(c.values()); seen[nm] = dict(open_deg2=round(s * (math.degrees(5 / L)) ** 2, 1), **{k: round(v / max(s, 1), 2) for k, v in c.items()}); seen[nm]["ok"] = seen[nm]["village"] >= need and seen[nm]["sky"] > .1
say("village_and_sky_visible", all(v["ok"] for v in seen.values()), views=seen)
write_json(dict(failed=BAD, results=REP), "check_report.json"); print("CHECK total failures", len(BAD), BAD); sys.stdout.flush(); os._exit(1 if BAD else 0)
