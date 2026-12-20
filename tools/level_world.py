"""WORLD's part of the level build: the Hollow's actors. build_level.py calls place(ctx) once cave3 is live (see docs/design/INTEGRATOR.md).
Numbers come from Art/cave3/layout.py, which mirrors Source/DNI/Core/DNILayout3.h. Cave meshes are placed by build_level (kind 'room')."""
import os, sys

class _L:
    """Plain copy of Source/DNI/Core/DNILayout3.h (UE's python has no numpy, so Art/cave3/layout.py cannot be imported here). Art/cave3/check.py compares the header with layout.py."""
    MIRROR = (-3080.0, 2150.0, 2673.2)
    SUNSPOT = (1550.0, 2150.0, 0.0)
    START = (-2350.0, 2330.0, 2052.0)   # Beta 3 LEAD decision: top of the entrance slope, looking down into the cave
    START_YAW, START_PITCH = 0.0, -10.0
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

    # the player: at the top of the entrance slope, looking down into the cave (the reveal)
    ctx.spawn(u.PlayerStart, (L.START[0], L.START[1], L.START[2] + 100), ctx.turn(L.START_YAW, L.START_PITCH, 0), "PlayerStart")

    # home zone: real classes where they exist, grey stand-ins until they do (HOME's actors: docs/design/HOME.md)
    ctx.place_class("DNIProduceLift", (3000, 1200, 0), ctx.turn(180), stand_in=(300, 300, 260))
    ctx.place_class("DNINoticeBoard", (2400, 1700, 0), ctx.turn(0), stand_in=(20, 120, 160))
    home = getattr(u, "DNIHome", None)
    if home is not None:
        actor = ctx.spawn(home, (L.HUT[0] + 40, L.HUT[1], 0), ctx.turn(0), "Home")
        # Beta 3 (CAVE): parked for now (user: "the sleepy cat looks horrible", "random fences you can walk through that do nothing").
        for prop in ("b_spawn_cat", "b_build_fence"):
            if actor is not None:
                _try_set(actor, prop, False, ctx)
    else:
        ctx.problem("level_world: DNIHome class missing (editor needs a compile): the Hollow has no hut")
    for cls, pos in (("DNIPerfectMirror", tuple(L.MIRROR)), ("DNILiftHeadframe", (3000, 1200, 0))):
        if getattr(u, cls, None) is not None:
            ctx.spawn(getattr(u, cls), pos, ctx.turn(0), cls[3:])
    # The spring (CAVE v5, CRITIC 035 "pancake stack"): no basin mesh any more. Water seeps from a scanned rock face (Scan_* rocks,
    # Art/cave3/scan_place.py 'spring') into a low natural pool drawn by the floor material (M_ScanFloor, SpringPool at 2450, 2300).
    # The DripPool actor is only the interaction volume, so the can can still be refilled.
    ctx.place_class("DNIDripPool", (2450, 2330, 0), ctx.turn(-90))
    if ctx.meshes.get("SM_Home_ChuteBin"):
        ctx.place_mesh("SM_Home_ChuteBin", (2250, 1250, 0), ctx.turn(0), 1.0, "ChuteBin")  # centre of the last belt cell before the mouth
    _village(ctx)
    # STYLE GATE (user, 20 Dec): the prefab margin rocks, stalagmites and puddles are 'little prefab islands'. Parked until the slice passes.
    # _margin_props(ctx)
    # CAVE v5: scanned rock models (Poly Haven CC0) sunk into the walls and floor: Art/cave3/scan_placements.json
    try:
        here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(os.path.dirname(here), "Art", "cave3"))
        import scan_assets
        ctx.note(f"level_world: {scan_assets.place()} scanned rocks placed")
    except Exception as exc:
        ctx.problem(f"level_world: scanned rocks failed: {exc}")
    ctx.note("level_world: Hollow actors placed (sun, PlayerStart, lift, board, home, spring, chute, village)")


def _village(ctx):
    """A small cosy village on the plaza outside the daylight mouth (x -5200..-1507, y 950..3350, ground z 2200), WEST of the mirror so the beam path stays clear.
    FACTORYART's town meshes face +X with the origin at bottom centre; the mirror is at x -3080, so the fronts look east."""
    Z = 2200.0
    spots = [
        ("SM_Town_CottageA", (-4650, 1350), 0), ("SM_Town_CottageB", (-4650, 2900), 0), ("SM_Town_CottageC", (-5000, 2150), 0),
        ("SM_Town_Well", (-3700, 2650), 0), ("SM_Town_MarketStall", (-3900, 1500), 0), ("SM_Town_Bench", (-3600, 1700), 90),
        ("SM_Town_Planter", (-3500, 2950), 0), ("SM_Town_Planter", (-3500, 1350), 0), ("SM_Town_Cart", (-4200, 3050), 20),
        ("SM_Town_LampPost_Glow", (-3550, 2450), 0), ("SM_Town_LampPost_Glow", (-4100, 1800), 0), ("SM_Town_LampPost_Glow", (-4100, 2500), 0), ("SM_Town_NoticeBoard", (-4100, 2150), 0),
    ]
    placed = 0
    for name, (x, y), yaw in spots:
        if ctx.meshes.get(name):
            ctx.place_mesh(name, (x, y, Z), ctx.turn(yaw), 1.0, name[3:] + f"_{placed}"); placed += 1
    # Beta 3 (CAVE): the picket fence that fenced nothing is parked.
    ctx.note(f"level_world: village placed ({placed} pieces)" if placed else "level_world: no town meshes in the build, village skipped")


def _margin_props(ctx):
    """FACTORYART's rocks, puddles and glowing clusters, placed where build.py computed them (Art/export/cave3/margin_props.json): only in the rubble margin."""
    import json
    here = os.path.dirname(os.path.abspath(__file__)); path = os.path.join(os.path.dirname(here), "Art", "export", "cave3", "margin_props.json")
    try:
        props = json.load(open(path))["props"]
    except Exception as exc:
        ctx.note(f"level_world: no margin props ({exc})"); return
    n = 0
    for k, p in enumerate(props):
        for suffix in ("", "_Glow"):
            name = p["mesh"] + suffix
            if suffix and "Cluster" not in p["mesh"]: continue
            if ctx.meshes.get(name):
                ctx.place_mesh(name, (p["x"], p["y"], p["z"]), ctx.turn(p["yaw"]), p.get("scale", 1.0), f"Rock_{k}{suffix}"); n += not suffix
    ctx.note(f"level_world: {n} margin props placed of {len(props)}")
