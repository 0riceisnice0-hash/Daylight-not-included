# CAVE status (Beta 3, 20 Dec 2026)

Owner of: cave shape, entrance slope and reveal, town, sky, clipping, water placement, rock and ground surfaces. Files: `Art/cave3/*`
(build.py, check.py, render_cave.py, shots_cave_*.txt), `tools/cave_surfaces.py` (rock + ground HLSL, imported by CRAFT's
materials_light.py), `tools/level_world.py`, `Home/DNIWallDresser`, `Home/DNIMineCorner`, `Home/DNIPerfectMirror` (size/placement).

## Done (in files; "seen" says where)
- BEFORE pictures, High + Medium, editor -game run: `Screenshots/_agents/CAVE/before/` (contact sheet `sheet_before_high.png`). Seen.
- Cave build (`Art/cave3/build.py`, backup `build_pre_beta3.py`, old exports in `Art/cave3/export_pre_beta3/`):
  - hall roof lifts into a dome over the farm (to ~29 m), walls stand 6.5-12 m before the vault turns over, strata shelves and
    overhang lips on the walls, hanging rock masses in the high roof. Under the town and lift yard the roof is capped at 19 m.
  - ramp lip is now a peaked rock lip ~1.1 m (was a 2.5-4.5 m parapet that hid the hall), tapering near the foot; rock ribs and a
    talus at the wall foot on the ramp surface.
  - lift shaft walls start exactly at the roof's hole: the grey collar box hanging from the ceiling is gone.
  - water sites: rubble levelled where water lies (pool + 2 puddles, all in the west margin); no random puddles on slopes.
  - STYLE GATE slice (x -100..900, y 1500..1850, foot of the ramp's retaining face, beside the first beds): bedded rock layers with
    broken faces stepping out of the wall, bottom ledge going under the soil, fallen blocks half buried, soil banks up to the rock,
    a puddle in a real dip (`SM_Hollow_SliceRocks`, `SM_Hollow_SliceWater`, floor sculpt). Blender previews seen
    (`Screenshots/_agents/CAVE/blender/s01*, s02*`). Not yet seen in Unreal.
  - Held back (style gate): cone stalactites, lathe columns, lumpy lip boulders (`DNI_CAVE_OLD_STYLE=1` builds them; don't).
  - `check.py`: all pass except one head-room cell at (607,1806) under the slice's rock layers (accepted: it is rock, not floor).
- `tools/cave_surfaces.py`: new rock (blue-grey stone, ochre bands, seeps, wet vs dry, calcite crust, chip bump) and ground (broad
  moisture/stone drift, clods, cracks, boot prints on the paths, damp margin). fxc test-compiles. Not yet seen in Unreal.
- C++ (PRs): wall moss/sideways glowcaps parked, pool moved to level ground (#91 merged); Perfect Mirror glass 0.45 scale (~4 m),
  cloud-blob sky dome hidden (PR open).
- `tools/level_world.py`: cat and home fence parked (Home actor props), village picket fence parked.

## Not done / next
- Level build + AFTER pictures (queued), slice pictures into `Screenshots/07 - Beta 3/style_gate/` for CRITIC.
- Town: still a walled pen. Plan: replace the plaza/yard walls with terrain (rock banks with broken faces, then grass rising away).
- Margin prefab rocks (FACTORYART SM_Rock_*): to be parked from the level (style gate).
- Spawn at the top (CRITIC 005): LEAD's call.
