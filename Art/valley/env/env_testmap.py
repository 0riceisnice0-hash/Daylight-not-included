"""ENVART look-dev map /Game/Maps/EnvTest: NOT the game map and NOT real terrain. A crude stand-in so materials, houses and the valley
light can be judged before TERRAIN's real Rjukan map exists: a snowy floor, a steep slab ~1.5 km to the south (casts the winter shade
over the 'square'), a slope to the north rising ~450 m (catches the sun), one street of kit houses, a road strip. Run via env_run.py with
DNI_ENV_TESTMAP=1."""
import unreal

MAP = "/Game/Maps/EnvTest"
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assets = unreal.EditorAssetLibrary


def spawn(cls, loc, rot=(0, 0, 0)):
    return actors.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(roll=rot[0], pitch=rot[1], yaw=rot[2]))


def slab(loc, scale, rot, mat, ground=False):
    a = spawn(unreal.StaticMeshActor, loc, rot)
    if ground:
        a.tags = [unreal.Name("DNIGround")]
    c = a.static_mesh_component
    c.set_static_mesh(assets.load_asset("/Engine/BasicShapes/Cube"))
    a.set_actor_scale3d(unreal.Vector(*scale))
    c.set_material(0, assets.load_asset(mat))
    return a


def build():
    notes = []
    levels.new_level(MAP) if not assets.does_asset_exist(MAP) else levels.load_level(MAP)
    for a in actors.get_all_level_actors():
        actors.destroy_actor(a)
    ground = "/Game/Valley/Env/M_V_Ground"
    # floor 6 x 6 km (cube 100 cm: scale in metres)
    slab((0, 0, -500), (6000, 6000, 10), (0, 0, 0), ground)
    # south wall: a 40-degree slope whose top is ~900 m up, 1.0-2.2 km south (+Y)
    slab((0, 160000, 0), (6000, 1500, 400), (40, 0, 0), ground, True)
    # north slope: 32 degrees, rising from ~250 m north to ~450 m up at ~700 m north (-Y)
    slab((0, -60000, 0), (6000, 900, 500), (-32, 0, 0), ground, True)
    # a flat terrace on the north slope for the ridge site
    slab((0, -69300, 44000), (60, 30, 2), (0, 0, 0), "/Game/Valley/Env/M_V_Yard")
    # street running E-W through the square, and the yard
    slab((0, 0, -10), (400, 8, 2), (0, 0, 0), "/Game/Valley/Env/M_V_Road")
    slab((0, 1800, -12), (30, 20, 2), (0, 0, 0), "/Game/Valley/Env/M_V_Yard")
    look = spawn(unreal.load_class(None, "/Script/DNI.DNIValleyLook"), (0, 0, 0))
    house = unreal.load_class(None, "/Script/DNI.DNIValleyHouse")
    if house:
        kinds = ["HOUSE_A", "HOUSE_B", "TERRACE", "HOUSE_A", "HOUSE_B", "HOUSE_A"]
        paints = ["FALU_RED", "OCHRE", "WHITE", "DARK_STAIN", "FALU_RED", "PALE_YELLOW"]
        for i, (k, p) in enumerate(zip(kinds, paints)):
            x = -4500 + i * 1700 + (500 if k == "TERRACE" else 0)
            for side, y, yaw in ((0, -1400, -90), (1, 1400, 90)):
                h = spawn(house, (x + side * 300, y, 0), (0, 0, yaw))
                h.set_editor_property("type", getattr(unreal.DNIHouseType, k))
                h.set_editor_property("paint", getattr(unreal.DNIHousePaint, paints[(i + side * 3) % 6]))
                h.set_editor_property("seed", i * 7 + side)
                h.refresh()
        notes.append("houses placed")
    forest = unreal.load_class(None, "/Script/DNI.DNIValleyForest")
    if forest:
        f = spawn(forest, (0, 0, 0))
        f.set_editor_property("extent", unreal.Vector2D(200000, 200000))
        f.set_editor_property("floor_z", 1500.0)
        f.set_editor_property("keep_clear", [unreal.Box(unreal.Vector(-60000, -8000, -1e5), unreal.Vector(60000, 8000, 1e5)),
                                             unreal.Box(unreal.Vector(-4000, -73000, -1e5), unreal.Vector(4000, -66000, 1e5))])
        notes.append("forest placed")
    spawn(unreal.PlayerStart, (0, 300, 100), (0, 10, -90))
    levels.save_current_level()
    notes.append(f"{MAP} saved")
    return notes
