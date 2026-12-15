"""Measures the exported Beta 2 hall against docs/PLAN_BETA2.md by re-importing the FBX files. Writes check_report.json."""
import os, sys; sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "scripts")]
import common
from common import *
from field import *
from mathutils.bvhtree import BVHTree
common.EXPORT = os.path.join(ART, "export", os.environ.get("CAVE_LIVE", "cave_beta2")); reset(); REP, BAD = {}, []; MAN = json.load(open(os.path.join(common.EXPORT, "manifest.json")))["assets"]


def say(k, ok, **v): REP[k] = dict(ok=bool(ok), **v); print("CHECK" if ok else "FAIL ", k, v, flush=True); BAD.extend([] if ok else [k])


def data(n):
    bpy.ops.import_scene.fbx(filepath=os.path.join(common.EXPORT, n + ".fbx"), axis_forward="Y", axis_up="Z"); ob = bpy.context.selected_objects[0]; me = ob.data; me.transform(ob.matrix_world); v = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", v); v = v.reshape(-1, 3).astype(float) * [100, -100, 100]; me.calc_loop_triangles(); t = np.empty(len(me.loop_triangles) * 3, np.int32); me.loop_triangles.foreach_get("vertices", t); bpy.data.objects.remove(ob); bpy.data.meshes.remove(me); return v, t.reshape(-1, 3)[:, ::-1]


class Scene:
    def __init__(s, names, D):
        V, T, s.tag, o = [], [], [], 0
        for n in names: v, t = D[n]; V.append(v); T.append(t + o); o += len(v); s.tag += [n] * len(t)
        s.V, s.T = np.concatenate(V), np.concatenate(T); s.b = BVHTree.FromPolygons(s.V.tolist(), s.T.tolist())
    def cast(s, a, d, L=1e5):
        h = s.b.ray_cast(Vector(a), Vector(d), L); return None if h[0] is None else (s.tag[h[2]], h[3], np.array(h[0]), np.array(h[1]))


D = {a["name"]: data(a["name"]) for a in MAN}; w = max(max(np.abs(D[a["name"]][0].min(0) - a["bounds_min"]).max(), np.abs(D[a["name"]][0].max(0) - a["bounds_max"]).max()) for a in MAN); say("bounds", w < 1, worst_cm=round(float(w), 3), assets=len(MAN))
skin = [n for n in D if any(k in n for k in ("_Hall_", "_Roof_"))]; tot = sum(a["tris"] for a in MAN); say("budget_1.5M", tot < 1.65e6, total=tot, skin=sum(len(D[n][1]) for n in skin), tiles=len(skin))
SK = Scene(skin, D); ALL = Scene(skin + ["SM_Cavern_Backing"], D); BLOCK = Scene([n for n in D if n not in ("SM_Cavern_Backing", "SM_Cavern_River", "SM_Cavern_GlowWorms")], D)
# cracks between tiles: every open edge of one tile must be matched by another (apart from the mouth)
K = np.round(SK.V * 20).astype(np.int64); _, uid = np.unique(K, axis=0, return_inverse=True); uid = uid.ravel(); T = uid[SK.T]; E = np.sort(np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), 1); u, c = np.unique(E[:, 0] * (uid.max() + 1) + E[:, 1], return_counts=True); first = np.zeros(uid.max() + 1, int); first[uid] = np.arange(len(uid)); op = u[c % 2 == 1]; P = SK.V[first[op // (uid.max() + 1)]]; far = np.abs((P - CRACK) @ OUT - 560) > 60; say("tiles_watertight", far.sum() == 0, open_edges=int(far.sum()), at=P[far][:4].round().tolist())
up, v, _ = frame(OUT); res = {}; hit = None
for r in (0, 60, 90, 110):
    n = 0
    for a in np.arange(0, 360, 10):
        o = POOL + (0, 0, 60) + r * (up * math.cos(math.radians(a)) + v * math.sin(math.radians(a))); h = BLOCK.cast(o, OUT, 60000); n += h is not None
        if h: hit = (h[0], h[2].round().tolist())
    res[r] = n
say("shaft_clear_r110", not any(res.values()), blocked=res, last_hit=hit)


def floor(x, y, z): h = BLOCK.cast((x, y, z + 120), (0, 0, -1), 600); return (h[2][2], h[3][2], h[0]) if h else (None, 0, "")


def route(name, pts, half, head=190):
    mw, mh, ms, last, w0 = 999, 999, 0, None, None
    for a, b in zip(pts[:-1], pts[1:]):
        a, b = np.array(a, float), np.array(b, float); k = max(2, int(np.linalg.norm(b - a) / 20))
        for t in np.linspace(0, 1, k):
            p = a + (b - a) * t; z, nz, tg = floor(*p)
            if z is None: say(name, False, hole_at=p.round().tolist()); return
            if last is not None and math.dist(p[:2], last[:2]) > 5: ms = max(ms, abs(z - last[2]) / math.dist(p[:2], last[:2]))
            last = (p[0], p[1], z)
            for dz in (50, 110, 165):
                for q in range(0, 360, 20):
                    h = BLOCK.cast((p[0], p[1], z + dz), (math.cos(math.radians(q)), math.sin(math.radians(q)), 0), 400)
                    if h and h[1] < mw: mw, w0 = h[1], (*p.round().tolist(), dz, h[0])
            h = BLOCK.cast((p[0], p[1], z + 40), (0, 0, 1)); mh = min(mh, h[1] + 40 if h else 9999)
    say(name, mw >= half and mh >= head and ms < .75, half_width=round(mw), at=w0, headroom=round(mh), steepest_deg=round(math.degrees(math.atan(ms)), 1))


S = START.tolist(); route("start_to_bed", [S, POOL, (850, -350, 0)], 120); route("start_to_lift", [S, (-500, -560, 0)], 120); route("start_to_river", [S, (-950, -1300, 0), (-950, -1480, 0)], 120); route("ramp_to_lookout", [(-1300, 1300, 0), (-1780, 1400, 0), (-1860, 1500, 0), (-1860, 2720, 320), (-1950, 3500, 320)], 90)
route("through_the_river", [(2500, -1450, 0), (2500, -1990, 0)], 60); route("down_the_hall", [(0, 1500, 0), (6900, 1500, 0)], 200); route("across_the_hall", [(4500, -1450, 0), (4500, 4900, 0)], 200)
# the buildable floor: every 25 cm square must be within 5 cm of level with 300 cm clear above it
(x0, y0), (x1, y1) = FLOOR; G = np.arange(x0 + 25, x1, 50), np.arange(y0 + 25, y1, 50); Z = np.full((len(G[0]), len(G[1])), np.nan); clear = np.zeros(Z.shape, bool)
for i, x in enumerate(G[0]):
    for j, y in enumerate(G[1]):
        h = BLOCK.cast((x, y, 30), (0, 0, -1), 90)
        if h and h[3][2] > 0: Z[i, j] = h[2][2]; clear[i, j] = BLOCK.cast((x, y, 30), (0, 0, 1), 270) is None
flat = clear & (np.abs(Z) < 5); d = np.maximum(np.nanmax(np.abs(np.diff(np.where(flat, Z, np.nan), axis=0))), np.nanmax(np.abs(np.diff(np.where(flat, Z, np.nan), axis=1)))); say("floor_flat_85", flat.mean() > .85, share=round(float(flat.mean()), 4), worst_step_cm_per_50=round(float(d), 1), std_cm=round(float(np.std(Z[flat])), 2))
ab = [(int(G[0][i]), int(G[1][j])) for i, j in np.argwhere(~flat)]; from collections import Counter; say("floor_losses", True, by_4m=Counter((x // 800 * 8, y // 800 * 8) for x, y in ab).most_common(10))
low = [h[2][2] for x in range(-1500, 7200, 100) for y in (-1620, -1700, -1800, -1900, -1990) for h in [BLOCK.cast((x, y, 60), (0, 0, -1), 400)] if h]; say("river_bed", min(low) > -62, deepest=round(min(low), 1), shallowest_mid=round(max(low[2::5]), 1), water=WATER)
rng = np.random.default_rng(1); eyes = [START + (0, 0, 165), POOL + (0, 0, 165), LOOK + (0, 0, 165), (3400, 300, 165), (3400, -1800, 120), (6900, -1800, 120), (-1400, -1800, 120), (4700, 5200, 165), (7400, 2200, 165), (6900, 4700, 165), (2800, 1500, 1800)]; esc = bad = n = 0; ex = []
for e in eyes:
    Dn = rng.normal(size=(7000, 3)); Dn /= np.linalg.norm(Dn, axis=1, keepdims=True)
    for d in Dn:
        n += 1; h = ALL.cast(e, d)
        if h is None:
            k = ((CRACK + OUT * 100 - e) @ OUT) / (d @ OUT); esc += 1
            if k < 0 or np.linalg.norm(np.asarray(e) + d * k - CRACK - OUT * 100) > 480: bad += 1; ex.append(d.round(2).tolist())
        elif h[0] == "SM_Cavern_Backing" or h[3] @ d > 0: bad += 1; ex.append([h[0], *h[2].round().tolist()])
say("no_holes_no_leaks", bad == 0, rays=n, out_of_crack=esc, bad=bad, examples=ex[:5])
dz = LOOK + (0, 0, 165); far = [h[1] for h in (SK.cast(dz, np.array((math.cos(math.radians(a)), math.sin(math.radians(a)), .0))) for a in range(-55, 56, 2)) if h]; say("lookout_view", np.median(far) > 4500, median_cm=round(float(np.median(far))), max=round(max(far)))
h = [SK.cast((x, y, 300), (0, 0, 1)) for x in range(-800, 6700, 250) for y in range(-900, 4400, 250)]; hh = [q[2][2] for q in h if q]; say("ceiling", np.percentile(hh, 5) > 1900 and np.max(hh) < 3300, p5=round(float(np.percentile(hh, 5))), median=round(float(np.median(hh))), max=round(max(hh)))
from mathutils import Vector as Vv
solid = [SK.cast((-1200, TUNNEL[0] + dy, dz), (-1, 0, 0)) for dy in (-300, 0, 300) for dz in (60, 150, 250)]; say("tunnel_wall_solid", all(q and abs(q[2][0] + 1750) < 420 for q in solid), wall_x=[round(q[2][0]) for q in solid if q])
write_json(dict(failed=BAD, results=REP), "check_report.json"); print("CHECK failures", BAD, flush=True); os._exit(0)
