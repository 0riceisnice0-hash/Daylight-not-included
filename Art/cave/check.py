"""Measures the exported cavern against docs/CONTRACT_V2.md by re-importing the FBX files. Writes check_report.json."""
import os, sys; sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "scripts")]
import common
from common import *
from field import *
from mathutils.bvhtree import BVHTree
common.EXPORT = os.path.join(ART, "export", "cave"); reset(); REP, BAD = {}, []; MAN = json.load(open(os.path.join(common.EXPORT, "manifest.json")))["assets"]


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
skin = [n for n in D if any(k in n for k in ("_Near_", "_Hall_", "_Roof_"))]; tot = sum(a["tris"] for a in MAN); say("budget_1.5M", tot < 1.65e6, total=tot, skin=sum(len(D[n][1]) for n in skin), tiles=len(skin))
SK = Scene(skin, D); ALL = Scene(skin + ["SM_Cavern_Backing"], D); BLOCK = Scene([n for n in D if n not in ("SM_Cavern_Backing", "SM_Cavern_DripPool", "SM_Cavern_Lake", "SM_Cavern_GlowWorms")], D)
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


S = START.tolist(); route("start_to_bed", [S, POOL, (850, -350, 0)], 90); route("start_to_lift", [S, (-500, -560, 0)], 90); route("start_to_pool", [S, (-330, 840, 0)], 90); route("ramp_to_lookout", [(0, 900, 0), (230, 1160, 0), (800, 1150, 160), (1300, 1130, 320), (1500, 1120, 320)], 90); route("to_bridge", [S, (1000, 350, 0), (1900, 300, 0)], 90); route("first_ledge", [(2720, 300, 60), (3300, 300, 60), (3800, 300, 60)], 120)
for nm, (cx, cy, z), hx, hy in (("terrace", (250, 0, 0), 1250, 1200), ("first", (3450, 200, 60), 600, 600)):
    Z = []; bad = 0; n = 0
    for x in np.arange(cx - hx, cx + hx + 1, 50):
        for y in np.arange(cy - hy, cy + hy + 1, 50):
            f, nz, tg = floor(x, y, z); n += 1
            if f is None or abs(f - z) > 25 or nz < .9: bad += 1
            else: Z.append(f - z)
    say("buildable_" + nm, bad < n * .12, unusable_fraction=round(bad / n, 3), area_m=[hx / 50, hy / 50], height_std_cm=round(float(np.std(Z)), 1), range_cm=[round(min(Z), 1), round(max(Z), 1)])
rng = np.random.default_rng(1); eyes = [START + (0, 0, 165), POOL + (0, 0, 165), LOOK + (0, 0, 165), (3400, 300, 225), (-250, 900, 165), (1800, 300, 165), (5000, 0, 400), (8000, 300, 300), (4000, -2500, 0), (4000, 3000, 900), (-500, -600, 165)]; esc = bad = n = 0; ex = []
for e in eyes:
    Dn = rng.normal(size=(7000, 3)); Dn /= np.linalg.norm(Dn, axis=1, keepdims=True)
    for d in Dn:
        n += 1; h = ALL.cast(e, d)
        if h is None:
            k = ((CRACK + OUT * 100 - e) @ OUT) / (d @ OUT); esc += 1
            if k < 0 or np.linalg.norm(np.asarray(e) + d * k - CRACK - OUT * 100) > 480: bad += 1; ex.append(d.round(2).tolist())
        elif h[0] == "SM_Cavern_Backing" or h[3] @ d > 0: bad += 1; ex.append([h[0], *h[2].round().tolist()])
say("no_holes_no_leaks", bad == 0, rays=n, out_of_crack=esc, bad=bad, examples=ex[:5])
dz = LOOK + (0, 0, 165); far = [h[1] for h in (SK.cast(dz, np.array((math.cos(math.radians(a)), math.sin(math.radians(a)), .02))) for a in range(-70, 60, 2)) if h]; say("lookout_view", np.percentile(far, 80) > 3500, median_cm=round(float(np.median(far))), p80=round(float(np.percentile(far, 80))), max=round(max(far)))
h = [SK.cast((x, y, 300), (0, 0, 1)) for x in range(-1200, 8300, 400) for y in range(-2400, 2500, 400)]; hh = [q[2][2] for q in h if q]; say("ceiling", np.max(hh) > 2200, median=round(float(np.median(hh))), p90=round(float(np.percentile(hh, 90))), max=round(max(hh)))
write_json(dict(failed=BAD, results=REP), "check_report.json"); print("CHECK failures", BAD, flush=True); os._exit(0)
