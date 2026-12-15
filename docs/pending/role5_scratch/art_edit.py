"""Ripe marker, see-through-everything marker materials, sound import. usage: python art_edit.py <Art folder>"""
import sys,os
A=sys.argv[1]
def ed(f,subs):
    p=os.path.join(A,"tools",f); raw=open(p,encoding="utf8",newline="").read(); nl="\r\n" if "\r\n" in raw else "\n"; s=raw.replace("\r\n","\n")
    for a,b in subs:
        assert s.count(a)==1,(f,s.count(a),a[:70]); s=s.replace(a,b)
    open(p,"w",encoding="utf8",newline=nl).write(s)
ed("tools.py",[
("M_Marker_Sun=(1, .6, .05), ","M_Marker_Sun=(1, .6, .05), M_Marker_Ripe=(.95, .05, .03), M_Marker_Leaf=(.1, .7, .12), "),
('''

_up = common.update_manifest''','''

@asset("SM_Marker_Ripe", "centre, faces both ways along X", "none", .35)
def f(m):
    # Fruit and leaves must not overlap: the marker materials ignore depth.
    def slab(o, material):
        n = len(o); V = [[x, *p] for x in (-.7, .7) for p in o]
        m.add(V, [list(range(n))[::-1], list(range(n, 2 * n))] + [[i, (i + 1) % n, (i + 1) % n + n, i + n] for i in range(n)], material)
    t = np.radians(np.linspace(0, -360, 28, endpoint=False)); slab([[4.3 * math.cos(a), 3.5 * math.sin(a) - 1.5] for a in t], "M_Marker_Ripe")
    for a in (-58, 0, 58):
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); slab([[c * y + s * z, 2.25 - s * y + c * z] for y, z in ((-.75, .3), (-.6, 1.5), (0, 2.9), (.6, 1.5), (.75, .3))], "M_Marker_Leaf")


_up = common.update_manifest''')])
ed("preview.py",[("M_Marker_Sun=(1, .6, .05), ","M_Marker_Sun=(1, .6, .05), M_Marker_Ripe=(.95, .05, .03), M_Marker_Leaf=(.1, .7, .12), "),
('("SM_Marker_Sun", 10, 0), ("SM_SeedHole", 0, 0)','("SM_Marker_Sun", 10, 0), ("SM_SeedHole", 0, 0), ("SM_Marker_Ripe", 25, 0)'),("220, 245][k]","220, 245, 212][k]")])
ed("materials_tools.py",[
('''    "M_Splitter_Glass"''','''    "M_Marker_Ripe": f"{FOLDER}/M_DNI_MarkerRipe",
    "M_Marker_Leaf": f"{FOLDER}/M_DNI_MarkerLeaf",
    "M_Splitter_Glass"'''),
('''                                   ("M_DNI_MarkerSun", (1.0, 0.52, 0.04), False)):''','''                                   ("M_DNI_MarkerSun", (1.0, 0.52, 0.04), False),
                                   ("M_DNI_MarkerRipe", (0.95, 0.04, 0.02), False),
                                   ("M_DNI_MarkerLeaf", (0.06, 0.55, 0.08), False)):'''),
('''        colour(plain, value, P.MP_EMISSIVE_COLOR)
''','''        else:
            # Markers are signs, not things: no leaf, tool or rock may hide them.
            plain.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
            plain.set_editor_property("disable_depth_test", True)
            number(plain, 1.0, P.MP_OPACITY, 100)
        colour(plain, value, P.MP_EMISSIVE_COLOR)
'''),
('''    finish(crystal)
''','''    finish(crystal)
    sounds(unreal, assets, tools)


def sounds(unreal, assets, tools):
    near_path = "/Game/Sounds/A_Tool_Near"
    if not assets.does_directory_exist("/Game/Sounds"):
        assets.make_directory("/Game/Sounds")
    near = assets.load_asset(near_path) if assets.does_asset_exist(near_path) else tools.create_asset(
        "A_Tool_Near", "/Game/Sounds", unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
    settings = near.get_editor_property("attenuation")
    settings.set_editor_property("attenuation_shape_extents", unreal.Vector(300, 0, 0))
    settings.set_editor_property("falloff_distance", 2600.0)
    near.set_editor_property("attenuation", settings)
    assets.save_loaded_asset(near, False)
    folder = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sounds")
    for file in sorted(os.listdir(folder)):
        if not file.endswith(".wav"):
            continue
        name = file[:-4]
        task = unreal.AssetImportTask()
        for key, value in (("filename", os.path.join(folder, file)), ("destination_path", "/Game/Sounds"),
                           ("destination_name", name), ("automated", True), ("replace_existing", True), ("save", False)):
            task.set_editor_property(key, value)
        tools.import_asset_tasks([task])
        wave = assets.load_asset(f"/Game/Sounds/{name}")
        if wave is None:
            raise RuntimeError(f"{name} did not import")
        wave.set_editor_property("attenuation_settings", near)
        assets.save_loaded_asset(wave, False)
'''),
('''FOLDER = "/Game''','''import os

FOLDER = "/Game''')])
