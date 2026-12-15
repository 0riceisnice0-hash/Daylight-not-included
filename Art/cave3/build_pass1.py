"""The Hollow, pass 1 (greybox): exact flat floor, 30 degree slope tunnel, ramp, walls, roof, lift shaft, plaza. Writes Art/export/cave3.
usage: blender -b -P build.py        Every polygon is built in Unreal cm and oriented so its normal points into the air (the room)."""
import os, sys; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(os.path.dirname(HERE), "scripts")]
import common
from common import *
from layout import *
common.EXPORT = os.path.join(ART, "export", "cave3"); os.makedirs(common.EXPORT, exist_ok=True)
for n, c in (("M_Hollow_Rock", (.2, .23, .31)), ("M_Hollow_Floor", (.25, .2, .15))):
    if n not in common.MATS: common.MATS.append(n); common.FALLBACK[n] = c


class Poly:
    def __init__(s): s.P = []; s.air = []; s.col = []
    def add(s, pts, air, col=(1, 0, 0, 0)):
        """pts: convex polygon (any winding); air: a vector from the surface into the room."""
        p = np.array(pts, float); n = np.cross(p[1] - p[0], p[2] - p[0])
        if n @ np.array(air, float) < 0: p = p[::-1]
        s.P.append(p); s.col.append(col)
    def build(s, name, material="M_Hollow_Rock"):
        V, T, C = [], [], []
        for p, c in zip(s.P, s.col):
            o = len(V); V += [tuple(q) for q in p]; C += [c] * len(p); T += [(o, o + k, o + k + 1) for k in range(1, len(p) - 1)]
        V = np.array(V); T = np.array(T); key = np.round(V * 4).astype(np.int64); _, idx, inv = np.unique(key, axis=0, return_index=True, return_inverse=True); inv = inv.ravel()
        col = np.array(C, np.float32)[idx]; V = V[idx]; T = inv[T]; T = T[(T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2])]
        me = bpy.data.meshes.new(name); me.vertices.add(len(V)); me.vertices.foreach_set("co", (V * [.01, -.01, .01]).ravel()); F = T[:, ::-1]
        me.loops.add(F.size); me.loops.foreach_set("vertex_index", F.ravel().astype(np.int32)); me.polygons.add(len(F)); me.polygons.foreach_set("loop_start", np.arange(len(F), dtype=np.int32) * 3); me.update()
        ca = me.color_attributes.new(name="Col", type="BYTE_COLOR", domain="POINT"); ca.data.foreach_set("color", col.ravel())
        FN = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); ax = np.abs(FN).argmax(1); P = V[T.ravel()] / 400; A = np.repeat(ax, 3); uv = me.uv_layers.new(name="UVMap")
        uv.data.foreach_set("uv", np.column_stack([np.where(A == 0, P[:, 1], P[:, 0]), np.where(A == 2, P[:, 1], P[:, 2])]).ravel())
        me.polygons.foreach_set("use_smooth", [False] * len(F)); ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); me.materials.append(mat(material)); return ob


def rect_xy(P, x0, x1, y0, y1, z, col=(1, 1, 0, 0), air=(0, 0, 1)): P.add([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], air, col)


X0, X1 = HALL["x"]; Y0, Y1 = HALL["y"]; ROOF = HALL["roof"]; YW = HALL["wall_y_west"]; WALL = (.8, 0, 0, 0)


def floor():
    P = Poly()
    for x0, x1, y0, y1 in ((X0, PORTALX, Y0, YW), (PORTALX, FOOTX, Y0, RAMPY[0]), (FOOTX, X1, Y0, Y1)):          # cut into long strips so no triangle is huge
        xs = np.unique(np.concatenate([np.linspace(x0, x1, max(2, int((x1 - x0) // 1100) + 1)), [x0, x1]])); ys = np.unique(np.concatenate([np.linspace(y0, y1, max(2, int((y1 - y0) // 1100) + 1)), [y0, y1]]))
        for a, b in zip(xs[:-1], xs[1:]):
            for c, d in zip(ys[:-1], ys[1:]): rect_xy(P, a, b, c, d, 0.)
    return P


def hall():
    P = Poly(); W = (0, 0, 0, 0)
    P.add([(X1, Y0, 0), (X1, Y1, 0), (X1, Y1, ROOF), (X1, Y0, ROOF)], (-1, 0, 0), WALL)                           # +X wall
    P.add([(X0, Y0, 0), (X0, YW, 0), (X0, YW, ROOF), (X0, Y0, ROOF)], (1, 0, 0), WALL)                             # -X wall
    P.add([(X0, Y0, 0), (X1, Y0, 0), (X1, Y0, ROOF), (X0, Y0, ROOF)], (0, 1, 0), WALL)                             # -Y wall
    P.add([(X0, YW, 0), (PORTALX, YW, 0), (PORTALX, YW, ROOF), (X0, YW, ROOF)], (0, -1, 0), WALL)                  # +Y wall, west part, set back
    P.add([(PORTALX, YW, 0), (PORTALX, RAMPY[0], 0), (PORTALX, RAMPY[0], ROOF), (PORTALX, YW, ROOF)], (1, 0, 0), WALL)   # step face beside the portal
    z0, z1 = zf(PORTALX), zf(PORTALX) + TUNV; P.add([(PORTALX, RAMPY[0], z1), (PORTALX, RAMPY[1], z1), (PORTALX, RAMPY[1], ROOF), (PORTALX, RAMPY[0], ROOF)], (1, 0, 0), WALL)   # lintel above the mouth
    P.add([(PORTALX, RAMPY[1], zf(PORTALX)), (FOOTX, RAMPY[1], 0), (FOOTX, RAMPY[1], ROOF), (PORTALX, RAMPY[1], ROOF)], (0, -1, 0), WALL)   # +Y wall over the ramp
    P.add([(FOOTX, RAMPY[1], 0), (X1, RAMPY[1], 0), (X1, RAMPY[1], ROOF), (FOOTX, RAMPY[1], ROOF)], (0, -1, 0), WALL)                         # +Y wall, east part
    P.add([(PORTALX, RAMPY[0], 0), (FOOTX, RAMPY[0], 0), (PORTALX, RAMPY[0], zf(PORTALX))], (0, -1, 0), (1, 0, .1, 0))   # the ramp's retaining face, seen from the hall
    # roof in strips (the lift shaft hole is cut out of it)
    def roof(x0, x1, y0, y1):
        if x1 - x0 < 1 or y1 - y0 < 1: return
        for a, b in zip(np.unique(np.r_[np.arange(x0, x1, 1500.), x1])[:-1], np.unique(np.r_[np.arange(x0, x1, 1500.), x1])[1:]): P.add([(a, y0, ROOF), (b, y0, ROOF), (b, y1, ROOF), (a, y1, ROOF)], (0, 0, -1), WALL)
    sx, sy = SHAFT["x"], SHAFT["y"]
    roof(X0, PORTALX, Y0, YW); roof(PORTALX, sx[0], Y0, RAMPY[1]); roof(sx[1], X1, Y0, RAMPY[1]); roof(sx[0], sx[1], Y0, sy[0]); roof(sx[0], sx[1], sy[1], RAMPY[1])
    P.add([(PORTALX, YW, ROOF), (PORTALX, RAMPY[0], ROOF), (PORTALX, RAMPY[0], ROOF)], (0, 0, -1)) if False else None
    # low parapet along the ramp's open edge
    h, t = 60., 40.; a, b = PORTALX, FOOTX; y0, y1 = RAMPY[0], RAMPY[0] + t
    P.add([(a, y0, zf(a) + h), (b, y0, zf(b) + h), (b, y1, zf(b) + h), (a, y1, zf(a) + h)], (0, 0, 1), (1, .6, 0, 0))
    P.add([(a, y0, zf(a)), (b, y0, zf(b)), (b, y0, zf(b) + h), (a, y0, zf(a) + h)], (0, -1, 0), (1, .6, 0, 0))
    P.add([(a, y1, zf(a)), (b, y1, zf(b)), (b, y1, zf(b) + h), (a, y1, zf(a) + h)], (0, 1, 0), (1, .6, 0, 0))
    P.add([(a, y0, zf(a)), (a, y1, zf(a)), (a, y1, zf(a) + h), (a, y0, zf(a) + h)], (-1, 0, 0), (1, .6, 0, 0))
    P.add([(b, y0, 0), (b, y1, 0), (b, y1, h), (b, y0, h)], (1, 0, 0), (1, .6, 0, 0))
    return P


def slope():
    """Ramp and tunnel: one floor plane from the plaza down to the ramp foot, side walls, ceiling. Strips of 600 cm along the slope."""
    P = Poly(); y0, y1 = RAMPY; xs = np.unique(np.r_[np.arange(MOUTHX, FOOTX, 600.), MOUTHX, FOOTX, PORTALX, CEILX]); xs = xs[xs >= MOUTHX]
    for a, b in zip(xs[:-1], xs[1:]):
        P.add([(a, y0, zf(a)), (b, y0, zf(b)), (b, y1, zf(b)), (a, y1, zf(a))], (0, 0, 1), (1, 1, 0, 0))
        if b <= PORTALX + .1:
            top = lambda x: min(zf(x) + TUNV, SURF) if x >= CEILX else SURF
            for y, d in ((y0, (0, 1, 0)), (y1, (0, -1, 0))):
                if a >= CEILX - .1: P.add([(a, y, zf(a)), (b, y, zf(b)), (b, y, zf(b) + TUNV), (a, y, zf(a) + TUNV)], d, WALL)
                else:
                    za, zb = min(zf(a), SURF), min(zf(b), SURF); pts = [(a, y, za), (b, y, zb), (b, y, SURF)] + ([] if abs(za - SURF) < 1e-6 and abs(zb - SURF) < 1e-6 else [(a, y, SURF)]); P.add(pts[:3] if abs(za - SURF) < 1e-6 else [(a, y, za), (b, y, zb), (b, y, SURF), (a, y, SURF)], d, WALL)
            if a >= CEILX - .1 and b <= PORTALX + .1: P.add([(a, y0, zf(a) + TUNV), (b, y0, zf(b) + TUNV), (b, y1, zf(b) + TUNV), (a, y1, zf(a) + TUNV)], (0, 0, -1), WALL)
    return P


def plaza():
    """Walled court at the top where the Perfect Mirror stands. HOME replaces the walls with the town's edge; the walls keep a player in the world."""
    P = Poly(); (x0, x1), (y0, y1), w = PLAZA["x"], PLAZA["y"], PLAZA["wall"]; a, b = RAMPY
    rect_xy(P, x0, MOUTHX, y0, y1, SURF); rect_xy(P, MOUTHX, x1, y0, a, SURF); rect_xy(P, MOUTHX, x1, b, y1, SURF)
    for P_, n in (([(x0, y0, SURF), (x1, y0, SURF), (x1, y0, SURF + w), (x0, y0, SURF + w)], (0, 1, 0)), ([(x0, y1, SURF), (x1, y1, SURF), (x1, y1, SURF + w), (x0, y1, SURF + w)], (0, -1, 0)),
                  ([(x0, y0, SURF), (x0, y1, SURF), (x0, y1, SURF + w), (x0, y0, SURF + w)], (1, 0, 0))): P.add(P_, n, WALL)
    P.add([(x1, y0, SURF), (x1, a, SURF), (x1, a, SURF + w), (x1, y0, SURF + w)], (-1, 0, 0), WALL); P.add([(x1, b, SURF), (x1, y1, SURF), (x1, y1, SURF + w), (x1, b, SURF + w)], (-1, 0, 0), WALL)
    # the ceiling's end face where the roof meets the plaza floor is a thin edge only: close it
    P.add([(CEILX, a, SURF), (CEILX, b, SURF), (CEILX, b, SURF + w), (CEILX, a, SURF + w)], (-1, 0, 0), WALL)
    return P


def shaft():
    P = Poly(); (x0, x1), (y0, y1), z0, z1 = SHAFT["x"], SHAFT["y"], ROOF, SHAFT["top"]
    P.add([(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)], (0, 1, 0), WALL); P.add([(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)], (0, -1, 0), WALL)
    P.add([(x0, y0, z0), (x0, y1, z0), (x0, y1, z1), (x0, y0, z1)], (1, 0, 0), WALL); P.add([(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)], (-1, 0, 0), WALL)
    rect_xy(P, x0, x1, y0, y1, z1, WALL, (0, 0, -1)); return P


def main():
    reset(); done = []
    for name, fn, note in (("SM_Hollow_Floor", floor, "Dead flat z=0. The buildable floor."), ("SM_Hollow_Hall", hall, "Hall walls, roof, portal face, ramp retaining face and parapet."),
                           ("SM_Hollow_Slope", slope, "Ramp and 30 degree tunnel, one floor plane up to the plaza."), ("SM_Hollow_Plaza", plaza, "Walled court outside the tunnel mouth, where the Perfect Mirror stands."),
                           ("SM_Hollow_Shaft", shaft, "Carved lift shaft from the roof above the lift up to the town level.")):
        ob = fn().build(name, "M_Hollow_Floor" if name.endswith("Floor") else "M_Hollow_Rock"); export(ob, "room", "world origin", "complex", note, nanite=False); done.append(name)
    write_json(dict(version=1, tunnel_mouth_x=MOUTHX, ceiling_end_x=CEILX, foot_x=FOOTX, mirror=MIRROR.round(1).tolist()), "layout_notes.json"); print("CHECK built", done)


if __name__ == "__main__": main()
