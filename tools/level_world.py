"""WORLD's part of the level build: the Hollow's actors. build_level.py calls place(ctx) once cave3 is live (see docs/design/INTEGRATOR.md).
Numbers come from Art/cave3/layout.py, which mirrors Source/DNI/Core/DNILayout3.h. Cave meshes are placed by build_level (kind 'room')."""
import os, sys

class _L:
    """Plain copy of Source/DNI/Core/DNILayout3.h (UE's python has no numpy, so Art/cave3/layout.py cannot be imported here). Art/cave3/check.py compares the header with layout.py."""
    MIRROR = (-3080.0, 2150.0, 2673.2)
    SUNSPOT = (1550.0, 2150.0, 0.0)
    START = (1700.0, 1950.0, 0.0)
    START_YAW, START_PITCH = 180.0, 22.0
    HUT = (2950.0, 1950.0, 0.0)


def _vec(text, name):
    import re
    m = re.search(name + r"\(\s*(-?[\d.]+)f?\s*,\s*(-?[\d.]+)f?\s*,\s*(-?[\d.]+)f?\s*\)", text)
    return tuple(float(g) for g in m.groups()) if m else None


def _layout(ctx):
    """The header is the one source: read the anchors from it, keep the plain copy as a fallback."""
    try:
        here = os.path.dirname(os.path.abspath(__file__)); text = open(os.path.join(os.path.dirname(here), "Source", "DNI", "Core", "DNILayout3.h"), encoding="utf-8").read()
        for attr, name in (("MIRROR", "PerfectMirror"), ("SUNSPOT", "SunspotCentre"), ("START", "PlayerStart"), ("HUT", "HutPos")):
            v = _vec(text, name)
            if v: setattr(_L, attr, v)
    except Exception as exc:
        ctx.note(f"level_world: could not read DNILayout3.h, using the built-in copy: {exc}")
    return _L


def _try_set(actor, name, value, ctx):
    try:
        actor.set_editor_property(name, value)
    except Exception as exc:  # property names belong to OPTICS: do not fail the whole level over one
        ctx.note(f"level_world: could not set {name} on {actor.get_name()}: {exc}")


def place(ctx):
    L = _layout(ctx)
    u = ctx.unreal
    have = lambda prefix: any(n.startswith(prefix) for n in ctx.entries)

    # the one steady beam: the Perfect Mirror (HOME models it) sends it down the tunnel axis to the Sunspot
    sun = ctx.place_class("DNISunSource", tuple(L.MIRROR), stand_in=(40, 40, 40))
    if sun is not None:
        _try_set(sun, "use_aim_point", True, ctx)
        _try_set(sun, "aim_point", ctx.vec(L.SUNSPOT), ctx)
        _try_set(sun, "beam_radius", 45.0, ctx)
        sun.set_actor_label("SunSource_PerfectMirror")

    # the player: by the Sunspot at the ramp foot, looking up the slope at the mirror
    ctx.spawn(u.PlayerStart, (L.START[0], L.START[1], L.START[2] + 100), ctx.turn(L.START_YAW, L.START_PITCH, 0), "PlayerStart")

    # home zone: real classes where they exist, grey stand-ins until they do (HOME's actors: docs/design/HOME.md)
    ctx.place_class("DNIProduceLift", (3000, 1200, 0), ctx.turn(180), stand_in=(300, 300, 260))
    ctx.place_class("DNINoticeBoard", (2400, 1700, 0), ctx.turn(0), stand_in=(20, 120, 160))
    home = getattr(u, "DNIHome", None)
    if home is not None:
        ctx.spawn(home, (L.HUT[0] + 40, L.HUT[1], 0), ctx.turn(0), "Home")
    else:
        ctx.problem("level_world: DNIHome class missing (editor needs a compile): the Hollow has no hut")
    for cls, pos in (("DNIPerfectMirror", tuple(L.MIRROR)), ("DNILiftHeadframe", (3000, 1200, 0))):
        if getattr(u, cls, None) is not None:
            ctx.spawn(getattr(u, cls), pos, ctx.turn(0), cls[3:])
    if ctx.meshes.get("SM_Home_SpringBasin"):
        ctx.place_mesh("SM_Home_SpringBasin", (2450, 2380 - 25, 0), ctx.turn(90), 1.0, "SpringBasin")
    else:
        ctx.place_class("DNIDripPool", (2450, 2380, 0), ctx.turn(-90), stand_in=(120, 120, 40))
    if ctx.meshes.get("SM_Home_ChuteBin"):
        ctx.place_mesh("SM_Home_ChuteBin", (2250, 1250, 0), ctx.turn(0), 1.0, "ChuteBin")  # centre of the last belt cell before the mouth
    ctx.note("level_world: Hollow actors placed (sun, PlayerStart, lift, board, home, spring, chute)")
