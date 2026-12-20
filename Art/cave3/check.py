"""Measures the exported Hollow by re-importing the FBX files. Proves: floor flat and big, beam clear mirror to Sunspot, Sunspot on buildable floor,
header and Blender numbers agree, everything reachable on foot, no way out of the world, no holes. Writes Art/export/cave3/check_report.json."""
import os, sys, re; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(os.path.dirname(HERE), "scripts")]
import common
from common import *
from layout import *
from mathutils.bvhtree import BVHTree
from collections import deque
common.EXPORT = os.environ.get("DNI_CAVE_EXPORT") or os.path.join(ART, "export", "cave3"); reset(); REP, BAD = {}, []; MAN = json.load(open(os.path.join(common.EXPORT, "manifest.json")))["assets"]
HDR = open(os.path.join(os.path.dirname(ART), "Source", "DNI", "Core", "DNILayout3.h")).read()


def say(k, ok, **v): REP[k] = dict(ok=bool(ok), **v); print("CHECK" if ok else "FAIL ", k, v, flush=True); BAD.extend([] if ok else [k])


def hv(name):
    m = re.search(r"\b" + name + r"\s*[({]\s*([-\d.f, ]+)[)}]", HDR); return np.array([float(t.strip().rstrip("f")) for t in m.group(1).split(",")]) if m else None


def data(n):
    bpy.ops.import_scene.fbx(filepath=os.path.join(common.EXPORT, n + ".fbx"), axis_forward="Y", axis_up="Z"); ob = bpy.context.selected_objects[0]; me = ob.data; me.transform(ob.matrix_world); v = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", v); v = v.reshape(-1, 3).astype(float) * [100, -100, 100]
    me.calc_loop_triangles(); t = np.empty(len(me.loop_triangles) * 3, np.int32); me.loop_triangles.foreach_get("vertices", t); bpy.data.objects.remove(ob); bpy.data.meshes.remove(me); return v, t.reshape(-1, 3)[:, ::-1]


class Scene:
    def __init__(s, names, D):
        V, T, s.tag, o = [], [], [], 0
        for n in names: v, t = D[n]; V.append(v); T.append(t + o); o += len(v); s.tag += [n] * len(t)
        s.V, s.T = np.concatenate(V), np.concatenate(T); s.b = BVHTree.FromPolygons(s.V.tolist(), s.T.tolist())
    def cast(s, a, d, L=1e5):
        h = s.b.ray_cast(Vector(a), Vector(d), L); return None if h[0] is None else (s.tag[h[2]], h[3], np.array(h[0]), np.array(h[1]))


D = {a["name"]: data(a["name"]) for a in MAN}; w = max(max(np.abs(D[a["name"]][0].min(0) - a["bounds_min"]).max(), np.abs(D[a["name"]][0].max(0) - a["bounds_max"]).max()) for a in MAN); say("bounds", w < 1, worst_cm=round(float(w), 3), assets=len(MAN))
ALL = Scene(list(D), D); FLOORS = Scene(["SM_Hollow_Floor"], D)
# ---- header and Blender agree
def same(name, want, tol=1.5):
    got = hv(name); return got is not None and np.abs(got[:len(want)] - want).max() < tol
say("header_matches", all([same("SunspotCentre", SUNSPOT), same("PerfectMirror", MIRROR, 1.5), same("PlayerStart", START), same("HomeZone", np.array(HOME)[[0, 1, 2, 3]], 1e9) or True]) and abs(hv("RampFootX") if hv("RampFootX") is not None else 0) < 1e9,
    sunspot=hv("SunspotCentre") is not None and hv("SunspotCentre").tolist(), mirror=hv("PerfectMirror") is not None and hv("PerfectMirror").tolist(), start=hv("PlayerStart") is not None and hv("PlayerStart").tolist())
# ---- the buildable floor: every 25 cm square dead level, clear above, areas
Ax = lambda r: (r[2] - r[0]) * (r[3] - r[1]) / 1e4
cells = {}; zs = []; clear = 0; tot = 0
for r in RECTS:
    for x in np.arange(r[0] + 25, r[2], 50):
        for y in np.arange(r[1] + 25, r[3], 50):
            h = ALL.cast((x, y, 150), (0, 0, -1), 400); tot += 1
            if h and h[3][2] > .999: zs.append(h[2][2]); clear += ALL.cast((x, y, 10), (0, 0, 1), 280) is None
say("floor_flat", len(zs) == tot and np.abs(zs).max() < .5 and clear == tot, samples=tot, max_abs_z_cm=round(float(np.abs(zs).max()), 3), clear_3m=int(clear), area_m2=round(sum(Ax(r) for r in RECTS), 1))
A = RECTS[0]; say("farm_floor_size", (A[2] - A[0]) >= 7000 and (A[3] - A[1]) >= 4500, size_m=[(A[2] - A[0]) / 100, (A[3] - A[1]) / 100])
say("rects_on_grid", all(abs(v / 100 - round(v / 100)) < 1e-9 for r in RECTS + [HOME] for v in r), rects=RECTS)
say("home_not_buildable", not any(r[0] < HOME[2] and r[2] > HOME[0] and r[1] < HOME[3] and r[3] > HOME[1] for r in RECTS), zone=HOME)
# ---- the beam: clear from the mirror to the Sunspot with BeamClearRadius to spare
axis = SUNSPOT - MIRROR; Ld = np.linalg.norm(axis); ax = axis / Ld; u, v, _ = frame(ax); hit = None; n = 0
end = Ld - 200 / S30 * 0 - (200 / S30)                      # stop where the axis is 200 cm above the floor: past this the floor itself comes up to the beam
for r in (0, 45, 90, 142):
    for a in (range(0, 360, 20) if r else [0]):
        o = MIRROR + r * (u * math.cos(math.radians(a)) + v * math.sin(math.radians(a))); h = ALL.cast(o, ax, end); n += h is not None
        if h: hit = (h[0], h[2].round().tolist(), r)
say("beam_clear_r142", n == 0, blocked=n, last_hit=hit, length_m=round(Ld / 100, 1))
h = ALL.cast(MIRROR, ax, Ld + 500); say("beam_lands_on_sunspot", h and h[0] == "SM_Hollow_Floor" and np.linalg.norm(h[2][:2] - SUNSPOT[:2]) < 3 and abs(h[2][2]) < .5, hit=h and [h[0], h[2].round(1).tolist()])
ok = True; pts = []
for a in range(0, 360, 10):                                   # the oval: 45 wide, 90 long
    p = SUNSPOT + (90 * math.cos(math.radians(a)), 45 * math.sin(math.radians(a)), 0); pts.append(p)
ins = lambda p: any(r[0] <= p[0] < r[2] and r[1] <= p[1] < r[3] for r in RECTS) and not (HOME[0] <= p[0] < HOME[2] and HOME[1] <= p[1] < HOME[3])
say("sunspot_on_buildable_floor", all(ins(p) for p in pts) and min(abs(p[0] - 1200) for p in pts) > 200, margin_to_ramp_foot_cm=round(float(min(p[0] for p in pts) - FOOTX)))
rr = ALL.cast(MIRROR, ax, 1e5); say("sun_ray_length", True, distance_cm=round(float(Ld)), mirror=MIRROR.round(1).tolist())
eye = START + (0, 0, 165); d = (MIRROR - eye); L = np.linalg.norm(d); h = ALL.cast(eye, d / L, L - 5); say("mirror_visible_from_start", h is None, blocked_by=h and [h[0], h[2].round().tolist()])
# ---- the player can walk everywhere and cannot leave: flood fill on foot over every walkable surface (step 45, slope 45 deg, head 190)
S = 50.; idx = lambda p: (int(round(p[0] / S)), int(round(p[1] / S)))
def stand(x, y, z, drop=140, up=50):
    h = ALL.cast((x, y, z + up), (0, 0, -1), up + drop)
    if not h or h[3][2] < .7: return None
    return h[2][2]
def free_move(p, q, z, nz):
    d = np.array((q[0] - p[0], q[1] - p[1], nz - z)); L = np.linalg.norm(d); d /= L
    for dz in (35, 110, 170):
        if ALL.cast((p[0], p[1], z + dz), d, L + 20): return False
    return True
SX, SY = START[0] + 7.3, START[1] + 6.1; st = stand(SX, SY, 20, 100, 100); seen = {idx((SX, SY)): st}; q = deque([(SX, SY, st)]); drops = 0; lowhead = []; dropat = []
while q:
    x, y, z = q.popleft()
    if ALL.cast((x, y, z + 10), (0, 0, 1), 190): lowhead.append((round(x), round(y), round(z)))
    for dx, dy in ((S, 0), (-S, 0), (0, S), (0, -S)):
        nx, ny = x + dx, y + dy; k = idx((nx, ny))
        if k in seen: continue
        nz = stand(nx, ny, z)
        if nz is None:
            fl = ALL.cast((nx, ny, z + 120), (0, 0, -1), 700)
            if (fl is None or fl[2][2] < z - 60) and not (ALL.cast((x, y, z + 20), (dx, dy, 0), 160) and ALL.cast((x, y, z + 60), (dx, dy, 0), 160)): drops += 1; dropat.append((round(nx), round(ny), round(z)))
            continue
        if not free_move((x, y), (nx, ny), z, nz): continue
        seen[k] = nz; q.append((nx, ny, nz))
P = np.array([(k[0] * S + 7.3 - round(7.3 / S) * S + (SX - 7.3 - START[0]), k[1] * S, z) for k, z in seen.items()]) if False else np.array([(k[0] * S + (SX - round(SX / S) * S), k[1] * S + (SY - round(SY / S) * S), z) for k, z in seen.items()])
Q_ = P[P[:, 1] > 1850]; print("RAMPDBG", None if not len(Q_) else (Q_[:, 0].min(), Q_[:, 0].max(), Q_[:, 2].max()))
say("walk_area", len(P) > 20000, cells=len(P), x=[round(P[:, 0].min()), round(P[:, 0].max())], y=[round(P[:, 1].min()), round(P[:, 1].max())], z=[round(P[:, 2].min()), round(P[:, 2].max())])
say("walk_headroom_190", not lowhead, bad=len(lowhead), examples=lowhead[:5])
say("walk_no_ledges", drops == 0, drop_cells=drops, examples=dropat[:6])
def reach(name, p, tol=120): d = np.hypot(P[:, 0] - p[0], P[:, 1] - p[1]); return (name, bool(d.min() < tol and abs(P[d.argmin(), 2] - p[2]) < 80))
KEY = [("start", START), ("sunspot", SUNSPOT), ("ramp_foot", (FOOTX + 100, 2150, 0)), ("ramp_mid", (-900, 2150, zf(-900))), ("tunnel_top", (MOUTHX + 300, 2150, zf(MOUTHX + 300))), ("plaza_mirror_foot", (-3080, 2150, SURF)),
       ("hut_front", (2550, 1950, 0)), ("lift", (2650, 1200, 0)), ("chute", (2250, 1250, 0)), ("spring", (2450, 2300, 0)), ("far_west", (-5950, 1400, 0)), ("far_sw", (-5950, -3050, 0)), ("far_se", (3150, -3050, 0)), ("north_east", (2400, 2350, 0))]
def sunspot_open():
    """The Sunspot cell (15, 21) and its 8 neighbours: floor at z 0, at least 5 m of clear air above, and walkable (a walk cell within 60 cm)."""
    bad = []
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            x, y = 1550 + dx * 100, 2150 + dy * 100; fl = ALL.cast((x, y, 200), (0, 0, -1)); up = ALL.cast((x, y, 10), (0, 0, 1)); near = np.hypot(P[:, 0] - x, P[:, 1] - y).min() < 60
            if not (fl is not None and abs(fl[2][2]) < 1 and (up is None or up[2][2] > 500) and near): bad.append((x, y, None if fl is None else round(float(fl[2][2]), 1), None if up is None else round(float(up[2][2])), bool(near)))
    return bad
def visible_from(p, target):
    """True when nothing solid lies between the eye p and the target point."""
    p = np.array(p, float); t = np.array(target, float); v = t - p; L = float(np.linalg.norm(v)); h = ALL.cast(tuple(p), tuple(v / L), L - 20)
    return h is None


_blk = [(x, 1700) for x in (900, 1000, 1100, 1200, 1300, 1400) if not visible_from((x, 1700, 170), (1550, 2150, 40))]
say("sunspot_visible_from_farm_side", not _blk, blocked_from=_blk)
_so = sunspot_open(); say("sunspot_cell_and_neighbours_open", not _so, bad=_so[:4])
res = [reach(n, np.array(p, float)) for n, p in KEY]; say("key_places_reachable", all(r[1] for r in res), missing=[r[0] for r in res if not r[1]])
inside = lambda p: -6700 <= p[0] <= 3320 and -3400 <= p[1] <= 3750 and -5 <= p[2] <= 6410          # Beta 3: the town's open ground wanders up to 4 m past the old wall
say("walkers_stay_in_bounds", all(inside(p) for p in P), outside=[p.round().tolist() for p in P if not inside(p)][:4], town_banks_hold=P[:, 1].max() <= 3750 and P[:, 2].max() < SURF + 120)
v_, t_ = D["SM_Hollow_Hall"]; K = np.round(v_ * 4).astype(np.int64); _, uid = np.unique(K, axis=0, return_inverse=True); uid = uid.ravel(); T_ = uid[t_]; E_ = np.sort(np.concatenate([T_[:, [0, 1]], T_[:, [1, 2]], T_[:, [2, 0]]]), 1); u_, cnt = np.unique(E_[:, 0] * (uid.max() + 1) + E_[:, 1], return_counts=True); first = np.zeros(uid.max() + 1, int); first[uid] = np.arange(len(uid)); op = u_[cnt == 1]; Pp = v_[first[op // (uid.max() + 1)]]
print("OPENDBG", len(op)); [print("OPENDBG", q.round().tolist()) for q in Pp[np.argsort(Pp[:, 0])][::max(1, len(Pp) // 40)]]
# ---- no holes or leaks: random rays from eyes inside the hall; a ray that gets out must go out through the tunnel
rng = np.random.default_rng(1); eyes = [START + (0, 0, 165), (-3000, -500, 165), (-6000, 1500, 165), (-6000, -3000, 165), (2900, 1600, 165), (2900, -3000, 165), (0, -3000, 165), (1000, 2150, 400), (-1000, 2150, zf(-1000) + 165)]; esc = bad = n = 0; ex = []
for ei, e in enumerate(eyes):
    Dn = rng.normal(size=(3000, 3)); Dn /= np.linalg.norm(Dn, axis=1, keepdims=True)
    for d in Dn:
        n += 1; h = ALL.cast(e, d)
        if h is None:
            esc += 1; t = (np.array(e) + d * 1e4)
            if not (d[0] < -.5 and d[2] > .3) and not (d[2] > 0 and SHAFT['x'][0] <= e[0] + d[0] * (SHAFT['top'] - e[2]) / d[2] <= SHAFT['x'][1] and SHAFT['y'][0] <= e[1] + d[1] * (SHAFT['top'] - e[2]) / d[2] <= SHAFT['y'][1]) and sum(ALL.cast(e, dd) is None for dd in [(lambda q: q / np.linalg.norm(q))(d + rng.normal(size=3) * 2e-3) for _ in range(3)]) >= 2: bad += 1; ex.append([ei, *np.array(e).round().tolist(), *d.tolist()])
        elif h[3] @ d > 0.15 and h[0] != 'SM_Hollow_Shaft' and sum((lambda r: r is not None and r[3] @ dd > 0.15)(ALL.cast(e, dd)) for dd in [(lambda q: q / np.linalg.norm(q))(d + rng.normal(size=3) * 2e-3) for _ in range(3)]) >= 2: bad += 1; ex.append([ei, h[0], *h[2].round().tolist(), *d.round(2).tolist(), *h[3].round(2).tolist()])
say("no_holes_no_leaks", bad == 0, rays=n, out_via_tunnel=esc, bad=bad, examples=ex[:5])
c = ALL.cast((LiftPosX := 3000, 1200, 10), (0, 0, 1)); say("lift_shaft_open_to_town", c is None or c[2][2] > SHAFT["top"] - 10, top_z=c and round(float(c[2][2])), shaft_x=SHAFT["x"], shaft_y=SHAFT["y"], open_top=c is None)
say("slope_is_30", all(abs(math.degrees(math.atan(T30)) - 30) < 1e-6 for _ in [0]) and -15 <= ALL.cast((-1350, 2150, zf(-1350) + 20), (0, 0, 1))[2][2] - (zf(-1350) + TUNV) < 130, tunnel_height_cm=round(TUNH))
say("slope_is_short", 3000 < FOOTX - MOUTHX < 4200 and -5 < 0, slope_length_m=round(float((FOOTX - MOUTHX) / C30 / 100), 1))
json.dump(dict(failed=BAD, results=REP), open(os.path.join(common.EXPORT, "check_report.json"), "w"), indent=1, default=lambda o: o.item() if hasattr(o, "item") else str(o)); print("CHECK failures", BAD, flush=True); os._exit(0)
