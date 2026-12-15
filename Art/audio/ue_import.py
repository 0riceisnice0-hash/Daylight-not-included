"""Imports every wav in Art/audio/sfx and Art/audio/music into /Game/Sounds. Called by tools/build_level.py as ue_import.main(); needs the editor.
Safe to run again (assets are replaced in place). Loops and 2D sounds are flagged by name below; everything else gets the A_Fac_Near attenuation
(inner 250 cm, falls off by 2200 cm), which the factory import also uses."""
import os

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
FOLDER = "/Game/Sounds"
LOOP_WORDS = ("_MirrorMotor", "_Hum", "_Whirr", "_Spray", "_Creak", "_Pour", "_Purr", "_Bed")
FLAT = ("S_UI_", "S_Goal_", "S_Order_", "S_Coin_", "S_Amb_Bed", "S_Amb_Wind", "S_Amb_Reson", "S_Beam_", "S_Mirror_Creak", "S_Water_Pour", "S_Jump", "S_Land_", "M_")


def near():
    path = FOLDER + "/A_Fac_Near"
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    made = tools.create_asset("A_Fac_Near", FOLDER, unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
    settings = made.get_editor_property("attenuation")
    settings.set_editor_property("attenuation_shape_extents", unreal.Vector(250, 0, 0))
    settings.set_editor_property("falloff_distance", 2200.0)
    made.set_editor_property("attenuation", settings)
    assets.save_loaded_asset(made, False)
    return made


def bring_in(path, name):
    task = unreal.AssetImportTask()
    for key, value in (("filename", path), ("destination_path", FOLDER), ("destination_name", name),
                       ("automated", True), ("replace_existing", True), ("save", False)):
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    made = assets.load_asset(f"{FOLDER}/{name}")
    if made is None:
        raise RuntimeError(f"{name} did not import")
    return made


def main():
    if not assets.does_directory_exist(FOLDER):
        assets.make_directory(FOLDER)
    attenuation = near()
    count = 0
    for sub in ("sfx", "music"):
        folder = os.path.join(HERE, sub)
        if not os.path.isdir(folder):
            continue
        for file in sorted(os.listdir(folder)):
            if not file.endswith(".wav"):
                continue
            name = file[:-4]
            wave = bring_in(os.path.join(folder, file), name)
            looping = name.startswith("M_") or any(w in name for w in LOOP_WORDS)
            wave.set_editor_property("looping", looping)
            if name.startswith(FLAT):
                wave.set_editor_property("attenuation_settings", None)
            else:
                wave.set_editor_property("attenuation_settings", attenuation)
            if looping:
                try:
                    wave.set_editor_property("virtualize_when_silent", True)
                except Exception:
                    pass
            assets.save_loaded_asset(wave, False)
            count += 1
    unreal.log(f"ue_import (audio): {count} sounds imported")
