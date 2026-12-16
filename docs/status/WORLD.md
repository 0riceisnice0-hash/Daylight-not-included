# WORLD status (stopped at midnight, 15-16 Dec)

## State
The Hollow is built and exported to Art/export/cave3 (SM_Hollow_Floor, _Hall, _Ramp, _Slope, _Plaza, _Shaft, margin_props.json). `sh bl.sh build.py` then `sh bl.sh check.py` (run from Art/cave3, Blender 4.1) pass: failures []. LIVE exists (the lead created it). Header Source/DNI/Core/DNILayout3.h is shipped through PRs (last: #30, lift yard). Nothing is pending in my worktree D:/DNI_wt/world.

## What it is now
- Short natural downhill entrance, no stairs: lumpy 30 degree slope from the hall floor (foot x 1203.6) to the daylight mouth (x -2607, ground z 2200), about 38 m. Mirror (-3080, 2150, 2673.2); beam 30 degrees, lands on the Sunspot (1550, 2150, 0).
- A rock bank (2.5-4.5 m, tapering to a low lip near the foot) along the ramp's open edge (y 1850-1935).
- Plaza outside the mouth (x -5200..-1507, y 950..3350, z 2200) with a village placed by tools/level_world.py; lift yard (x 2450-3650, y 550-1850, z 2200) at the top of the shaft; ShaftTopZ 2200.
- Hall: vault roof 11-17 m, curved corners, overhangs, alcoves, wall-foot boulders. Buildable rects 72 x 46 m (FarmFloorA -6000,-3100,1200,1500 etc.), dead flat; margin outside them is rubble up to 1.6 m with stalagmites and rocks; margin props (53) in margin_props.json placed by level_world.py.
- Player start yaw 177.6, pitch 27.
- level_world.py reads PerfectMirror, SunspotCentre, PlayerStart, HutPos from DNILayout3.h; it also places DNIDripPool beside the spring basin, the village and margin props.

## check.py proves
Floor flat and area, farm size 72x46, beam clear (142 cm radius), beam lands on buildable Sunspot, mirror visible from start, walkable everywhere with 190 cm headroom, no ledges, key places reachable, nobody leaves the world, no holes or leaks (30k rays), shaft open, slope 30, slope short, Sunspot cell and neighbours open, Sunspot visible from the farm side.

## Not seen yet in Unreal
The newest pictures I read were hollow_rubble (dark, exposure). Not yet reviewed: Screenshots/_agents/WORLD/hollow_bank and hollow_sunspot (requests are in Saved/shot_requests/WORLD.txt), the tapered bank, the stalagmite margin, the props, the village, the lift yard.

## Next steps for a fresh agent
1. Read the new WORLD pictures once INTEGRATOR builds; fix what looks wrong (walls still smooth, strata, bank look).
2. Terraces were proposed by the lead but deferred: they would touch every z = 0 assumption; ask BUILDER about per-cell levels first.
3. Not done: backing slab (light blocker) behind the shell; real water puddles (needs LOOK's material); more puddle spots; WallSpots refresh for HOME after the sculpt.
4. Rollback copies in Art/cave3: build_pre_*.py, layout_pre_*.py.
5. Rules: edit Source/ only in the worktree and ship with tools/pr.sh; use `.f` or `%.1ff` for float literals and grep for digits followed by `.f`; never create LIVE yourself.
