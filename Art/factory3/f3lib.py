"""Factory3 shared kit: registry, merge/mirror helpers, build + export. Authored in Unreal cm (X fwd, Y right, Z up).
Every part's origin is stated in its registry note. Level floor z=0, belt surface z=30, level height 100."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ART = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ART, "scripts")); sys.path.insert(0, os.path.join(ART, "factory"))
_argv = sys.argv; sys.argv = [sys.argv[0]]          # props.py reads argv for filters
import common
from common import *
import factory as F0                                # yesterday's helpers: ring, beltloop, hexa (also sets EXPORT)
from props import *
sys.argv = _argv
common.EXPORT = os.path.join(ART, "export", "factory3")
common.FALLBACK.update({"M_Fac_Rubber": (.035, .035, .04), "M_Fac_Lamp": (.1, .9, .3), "M_Fac_Strip": (1., .55, .12), "M_Fac_Solar": (.03, .07, .22),
                        "M_Fac_Glass": (.75, .92, 1), "M_Fac_GlassHalf": (.8, .88, .95), "M_Fac_GlassFrost": (.95, .93, .85), "M_Fac_Soil": (.1, .055, .035), "M_Fac_Paint": (.9, .4, .08), "M_Fac_Steel": (.5, .52, .55)})
common.FALLBACK.setdefault("M_Hollow_Puddle", (.02, .03, .04))
RUB, LAMP, STRIP, SOLAR = "M_Fac_Rubber", "M_Fac_Lamp", "M_Fac_Strip", "M_Fac_Solar"
GLASS, HALF, FROST = "M_Fac_Glass", "M_Fac_GlassHalf", "M_Fac_GlassFrost"
ring, hexa, beltloop = F0.ring, F0.hexa, F0.beltloop
PARTS = {}
LEVEL, BELT_Z = 100., 30.


def part(name, kind, bevel=.6, seg=1, coll="simple", note="", sockets=None, pivots=None, footprint=None):
    def deco(fn):
        PARTS[name] = dict(fn=fn, kind=kind, bevel=bevel, seg=seg, coll=coll, note=note, sockets=sockets or {}, pivots=pivots or {}, footprint=footprint); return fn
    return deco


def merge(m, t, R=None, T=(0, 0, 0), mirror=False):
    """Copy the solid parts of MB t into MB m, rotated by R, moved by T, optionally mirrored across Y (faces re-wound)."""
    V = np.array(t.v, float)
    if R is not None: V = V @ np.array(R).T
    V = V + np.array(T, float)
    if mirror: V[:, 1] *= -1
    groups = {}
    for i in range(len(t.f)): groups.setdefault((t.m[i], t.sm[i]), []).append(i)
    for (s, sm), ids in groups.items():
        used = sorted({v for i in ids for v in t.f[i]}); idx = {v: k for k, v in enumerate(used)}
        Fc = [[idx[v] for v in t.f[i]] for i in ids]; U = [t.uv[i] for i in ids]
        if mirror: Fc = [f[::-1] for f in Fc]; U = [u[::-1] if u else u for u in U]
        m.add(V[used], Fc, t.slots[s], U, sm)


def strip_quad(m, x0, x1, y0, y1, z, d, mat_=RUB):
    """Flat quad (the top of a rubber arm). d = unit flow direction (x, y); v runs along it in metres, u across, rising to the right of the flow."""
    d = np.array(d, float); r = np.array([-d[1], d[0]])
    corners = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    ctr = np.array([(x0 + x1) / 2, (y0 + y1) / 2]); half = np.array([(x1 - x0) / 2, (y1 - y0) / 2])
    wide = abs(r[0]) * (x1 - x0) + abs(r[1]) * (y1 - y0)
    uv = [(((np.array(c) - ctr) @ r + wide / 2) / wide, ((np.array(c) - ctr) @ d) / 100.) for c in corners]
    m.add([[x, y, z] for x, y in corners], [[0, 1, 2, 3]], mat_, [uv])


def build3(name):
    import bmesh
    p = PARTS[name]; m = MB(); p["fn"](m); ob = m.build(name, weighted=False)
    bm = bmesh.new(); bm.from_mesh(ob.data); bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=.00005)
    solar = [k for k, s in enumerate(m.slots) if s in (SOLAR, "M_Glass_Mirror")]          # open quads already face the right way
    bmesh.ops.recalc_face_normals(bm, faces=[f for f in bm.faces if f.material_index not in solar]); bm.to_mesh(ob.data); bm.free()
    finish(ob, p["bevel"], p["seg"])
    if m.late: lt = m.late.build(name + "_text", weighted=False); outward(lt); join(ob, lt)
    for i, s in enumerate(ob.material_slots):                                       # own tamer paint and steel (see ue_import.py): no hot edge highlights under the Hollow's light
        alias = {"M_MetalPainted": "M_Fac_Paint", "M_Metal": "M_Fac_Steel"}.get(s.material.name if s.material else "")
        if alias:
            if alias not in bpy.data.materials: c = s.material.copy(); c.name = alias; wear_preview(c)
            s.material = bpy.data.materials[alias]
    bake_wear(ob, p["bevel"])
    return ob


def wear_preview(mt):
    """Preview only (UE reads the same colours in ue_import.calm): grime darkens, edge wear shows chipped grey."""
    nt = mt.node_tree; b = nt.nodes["Principled BSDF"]; link = next((k for k in nt.links if k.to_socket == b.inputs["Base Color"]), None)
    src = link.from_socket if link else None
    vc = nt.nodes.new("ShaderNodeVertexColor"); vc.layer_name = "Col"; sp = nt.nodes.new("ShaderNodeSeparateColor"); nt.links.new(vc.outputs[0], sp.inputs[0])
    mul = nt.nodes.new("ShaderNodeMix"); mul.data_type = "RGBA"; mul.blend_type = "MULTIPLY"; mul.inputs[0].default_value = 1
    if src: nt.links.new(src, mul.inputs[6])
    else: mul.inputs[6].default_value = b.inputs["Base Color"].default_value
    g = nt.nodes.new("ShaderNodeMath"); g.operation = "MULTIPLY_ADD"; nt.links.new(sp.outputs[0], g.inputs[0]); g.inputs[1].default_value = .45; g.inputs[2].default_value = .55
    gv = nt.nodes.new("ShaderNodeCombineColor"); [nt.links.new(g.outputs[0], gv.inputs[i]) for i in range(3)]
    nt.links.new(gv.outputs[0], mul.inputs[7])
    wr = nt.nodes.new("ShaderNodeMix"); wr.data_type = "RGBA"; wr.inputs[7].default_value = (.12, .11, .1, 1)
    nt.links.new(mul.outputs[2], wr.inputs[6]); w2 = nt.nodes.new("ShaderNodeMath"); w2.operation = "MULTIPLY"; w2.inputs[1].default_value = .75
    nt.links.new(sp.outputs[1], w2.inputs[0]); nt.links.new(w2.outputs[0], wr.inputs[0]); nt.links.new(wr.outputs[2], b.inputs["Base Color"])


def bake_wear(ob, bevel_cm):
    """Vertex colour per face corner (linear): R = grime multiplier (darker towards the floor, mottled), G = edge wear (only on the narrow bevel faces, ragged).
    Read by M_Fac_Paint / M_Fac_Steel in ue_import.py. Other materials ignore it."""
    import bmesh
    me = ob.data; bm = bmesh.new(); bm.from_mesh(me); bm.faces.ensure_lookup_table()
    limit = max(1.5, bevel_cm * 2.4); narrow = []
    for f in bm.faces:
        per = sum(e.calc_length() for e in f.edges)
        narrow.append(f.calc_area() / (per / 2 + 1e-9) * 100 < limit)
    bm.free()
    worn = {k for k, s in enumerate(me.materials) if s and s.name in ("M_Fac_Paint", "M_Fac_Steel")}
    V = np.array([v.co for v in me.vertices]) * 100                       # cm, Blender axes
    hsh = lambda p: (np.sin(p @ np.array([12.9898, 78.233, 37.719])) * 43758.5453) % 1.0
    noise = hsh(np.round(V, 1)); z = V[:, 2]
    n = len(me.loops); col = np.ones((n, 4), np.float32)
    for poly in me.polygons:
        if poly.material_index not in worn: continue
        for li in poly.loop_indices:
            vi = me.loops[li].vertex_index
            col[li, 0] = 1.0 - .45 * math.exp(-max(z[vi], 0) / 24.) * (.6 + .4 * noise[vi]) - .08 * noise[vi]
            col[li, 1] = (.3 + .7 * noise[vi]) if narrow[poly.index] else 0.0
            col[li, 2] = 1.0
    attr = me.color_attributes.new("Col", "FLOAT_COLOR", "CORNER"); attr.data.foreach_set("color", col.ravel())
    me.color_attributes.active_color = attr


def export_all(filters=()):
    reset(); n = 0
    if not filters:
        stale = [a["name"] for a in json.load(open(os.path.join(common.EXPORT, "manifest.json")))["assets"] if a["name"] not in PARTS] if os.path.exists(os.path.join(common.EXPORT, "manifest.json")) else []
        if stale: update_manifest([], remove=stale); print("REMOVED", stale)
    for name, p in PARTS.items():
        if filters and not any(f.lower() in name.lower() for f in filters): continue
        ob = build3(name)
        extra = {"nanite": False}
        if p["sockets"]: extra["sockets"] = p["sockets"]
        if p["pivots"]: extra["pivots"] = p["pivots"]
        if p["footprint"]: extra["footprint"] = p["footprint"]
        export(ob, p["kind"], "see note", p["coll"], p["note"], **extra); n += 1
        for o in list(bpy.context.scene.objects): bpy.data.objects.remove(o)
    print("EXPORTED", n)


def facequad(m, pts, normal, material, uvs=None):
    """One open quad whose front faces `normal` (authored coords). Order is fixed for you."""
    P_ = [np.array(q, float) for q in pts]; n = np.cross(P_[1] - P_[0], P_[2] - P_[0])
    idx = [0, 1, 2, 3] if n @ np.array(normal, float) < 0 else [3, 2, 1, 0]
    uvs = uvs or [(0, 0), (1, 0), (1, 1), (0, 1)]
    m.add([P_[i] for i in idx], [[0, 1, 2, 3]], material, [[uvs[i] for i in idx]])


def hw(m):
    """Unbevelled detail accumulator (bolts, caps, gears): cheap in triangles, joined after the bevel (same slot as the lettering)."""
    if m.late is None: m.late = MB()
    return m.late


def gear(m, c, R, r_in, r_root, r_tip, n, thick, mat=None, col=None, a0=0., a1=360., phase=0.):
    """Spur gear (or a sector of one, angles a0..a1 degrees) as one extruded toothed plate. Local plane = xy, axis = local z, centred on c, turned by R.
    Chunky trapezoid teeth. Use R = rot(0, 0, 90) for an axis along Y with the angle measured in the x-z plane (from +x towards +z)."""
    mat = mat or M; full = (a1 - a0) >= 359.9; p = 360. / n; prof = []
    ph = phase if full else a0
    for k in range(n + 1):
        for fr, r in ((0, r_root), (.08, r_root), (.26, r_tip), (.60, r_tip), (.78, r_root)):
            a = ph + (k + fr) * p
            if full and a >= ph + 360 - 1e-6: continue
            if not full and not (a0 - 1e-6 <= a <= a1 + 1e-6): continue
            prof.append((a, r))
    if not full: prof = [(a0, r_root)] + [q for q in prof if q[0] > a0 + 1e-6 and q[0] < a1 - 1e-6] + [(a1, r_root)]
    N = len(prof); V = []
    for z in (-thick / 2, thick / 2):
        V += [[r * math.cos(math.radians(a)), r * math.sin(math.radians(a)), z] for a, r in prof]
        V += [[r_in * math.cos(math.radians(a)), r_in * math.sin(math.radians(a)), z] for a, r in prof]
    o = lambda zi, i: zi * 2 * N + i; ii = lambda zi, i: zi * 2 * N + N + i; F = []
    for i in range(N if full else N - 1):
        j = (i + 1) % N
        for zi in (0, 1): F.append([ii(zi, i), o(zi, i), o(zi, j), ii(zi, j)])
        F.append([o(0, i), o(0, j), o(1, j), o(1, i)]); F.append([ii(0, i), ii(0, j), ii(1, j), ii(1, i)])
    if not full:
        for i in (0, N - 1): F.append([o(0, i), ii(0, i), ii(1, i), o(1, i)])
    V = np.array(V) @ np.array(R).T + np.array(c, float)
    m.add(V, F, mat, [cell(col, 4)] * len(F) if mat == P else None)
