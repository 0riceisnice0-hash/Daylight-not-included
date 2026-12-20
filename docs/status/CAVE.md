# CAVE status (Beta 3, 20 Dec 2026)

## V5 (20 Dec evening): real scanned material (Poly Haven CC0, sources in Art/sourced/polyhaven/<id>/SOURCE.json)
- SPAWN: new games start at the TOP of the entrance slope (-2350, 2330, 2052) facing +X down into the cave, pitch -10 (DNILayout3.h
  PlayerStart; respawn without a bed goes there too). Landed green. FLOW's route checks for the old foot-of-slope start must change.
- FAST PATCH (no full level build): `sh tools/cave_patch.sh` (~2-3 min) runs Art/cave3/scan_patch.py in UnrealEditor-Cmd:
  scan_assets.import_all() (textures + models into /Game/Sourced/<id>, materials M_ScanRock / M_ScanRockProp / M_ScanFloor in
  /Game/Materials/HollowScan), re-points SM_Hollow_* slots, re-places scanned rocks (labels Scan_*) in Hollow_Try, saves the map.
- Materials: Art/cave3/scan_hlsl.py (fxc test: python Art/cave3/scan_hlsl.py). Rock = rock_face_03 tri-planar at 4.2 m + same at 14.5 m
  (macro light/dark) + cliff_side strata drifting in over 24 m, desaturated to cool blue-grey, ochre only in bands; seeps/damp floor foot =
  wet (dark, glossy); ramp/tunnel floor = rocky_trail. Floor = rock_ground at two scales/angles blended by noise, rocky_trail on the
  walked paths with boot prints, wet margins; grid/home-zone/Sunspot overlays kept. Crazy-paving cracks and Voronoi clods removed.
  Scanned models use M_ScanRockProp: same world-space stone + their own normal map and cavities, so they match the shell.
- Placement: Art/cave3/scan_placements.json written by Blender `cd Art/cave3; sh bl.sh scan_place.py` (ray-casts the exported shell:
  cliffs/rock faces sunk into hall + tunnel walls and below the floor, higher ledges, boulders half-buried at the wall foot, rock faces
  on the ramp lip's hall side; keeps out of buildable floor, hut, lift, spring, chute, slice, beam axis, spawn).
- TODO for the full level build: Art/cave3/ue_import.py (SLOTS -> scanned materials) + level_world.py placing Scan_* (else a level build
  undoes the patch). See LOG.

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

## Night stop, 20 Dec 01:35 (update)
- IN THE LEVEL, UNSEEN: CRAFT's level build at 01:03 (Saved/build_level.json) imported all my meshes: SM_Hollow_Floor/Hall/Ramp/Slope/
  Shaft, SM_Hollow_Plaza (new: town ground, no walls), SM_Hollow_Yard (new: lift-yard ground), SM_Hollow_SliceRocks + SliceWater
  (style-gate slice), and the cave_surfaces materials. Its only problem was CRAFT's Art/home/ue_import.py (M_HutWood Noise pin).
  NOBODY HAS TAKEN A PICTURE OF IT IN UNREAL YET: my shot run sat in the lock queue and was stopped at the night stop.
- Town ground (Blender only, seen: Screenshots/_agents/CAVE/blender/town_sheet3.png): walls gone; flat court, steep unclimbable bank
  4-6 m, hills to the skyline; the tunnel mouth sits in a cutting into the hill's foot. Looks: bank faces drape like cloth (vertical
  streaks), the cutting's walls are straight vertical planes, the face over the mouth is a flat slab. A dark patch on the far skyline in
  t01 (east) not explained. check.py passes it (walkers held, roof clearance >= 4 m).
- Slice (Blender only, seen: blender/s01_slice_fp.png, s02_slice_close.png): bedded rock layers with flat broken faces stepping out of the
  ramp's retaining face, fallen blocks half sunk, soil banked against them, puddle in a dip. Not yet seen under in-game light.
- check.py (Art/cave3, `sh bl.sh check.py`): all pass except walk_headroom_190 at (607,1806): one nook under a rock layer.
- C++: PR #91 (wall moss/glowcaps parked, pool on level ground) and PR #94 (Perfect Mirror 0.45 scale, cloud-blob sky dome hidden) are
  merged and green. Worktree D:/DNI_wt/CAVE is clean. Nothing uncommitted in C++.
- tools/level_world.py: margin prefab rocks parked (`_margin_props` call commented), cat/fences/picket fence parked. In effect at the
  NEXT level build (the 01:03 one may already include it: it ran after my 00:30 edit).
- Art/cave3/check.py, render_cave.py, build.py honour DNI_CAVE_EXPORT (scratch export dir, e.g. Art/cave3/wip_export) so WIP builds
  don't touch what the level imports. Art/cave3/wip_export is scratch: delete freely.

## Exact next steps for a fresh CAVE agent
1. Take the pictures (lock queue; waits for the user): `cat Art/cave3/shots_cave_slice.txt <(grep -v "^#" Art/cave3/shots_cave_b3.txt)
   > Saved/cave_shotlist.txt; DNI_MAP=/Game/Maps/Hollow_Try SHOTS_MINUTES=14 sh tools/shots.sh Saved/cave_shotlist.txt`, then copy
   Saved/Shots/*.png to Screenshots/_agents/CAVE/after1/. Compare with Screenshots/_agents/CAVE/before/ (same views c01..c11, w00..w16).
2. Look at g01..g06 (slice) honestly. If it reads as stone and not kit, copy the High+Medium g01, g02, g05 into
   `Screenshots/07 - Beta 3/style_gate/` and LOG to CRITIC (022) with the coordinates: slice x -100..900, y 1500..1850; CRAFT's bed+belt
   at x 1200..2000, y 1500..2000; camera g01 eye (1500,950,165) at (650,1800,80). Nothing rolls out before CRITIC says PASS.
3. Town banks: break the draped faces (flat-shaded bedded blocks like the slice along the bank foot, or a finer grid + strata), give the
   cutting irregular walls and an arch/overhang over the mouth. Iterate in a scratch export (DNI_CAVE_EXPORT) then build for real.
4. Still open: CRITIC 005 spawn at the top (LEAD), 011 floating red squares (source not found: not in level_world or Source/DNI by
   z 2200 search), 013 fences (parked) / shaft box (gone), 016 (moss/cat parked; sideways mushrooms: verify in pictures).

## Not done / next
- Level build + AFTER pictures (queued), slice pictures into `Screenshots/07 - Beta 3/style_gate/` for CRITIC.
- Town: still a walled pen. Plan: replace the plaza/yard walls with terrain (rock banks with broken faces, then grass rising away).
- Margin prefab rocks (FACTORYART SM_Rock_*): to be parked from the level (style gate).
- Spawn at the top (CRITIC 005): LEAD's call.
