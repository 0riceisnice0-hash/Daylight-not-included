# FACTORYART status (15 Dec, after first full pass)

## Done and verified (Blender, by script; nothing seen in engine yet)
- ~65 meshes in `Art/export/factory3` with a v1 manifest (bounds, sockets, pivots, footprint): belts (straight, turn, ramp, support top/leg/foot, merger, splitter, crate + fill, chute mouth), machines (generator set, pylon + glow, battery + gauge, unplugged card, harvester in 9 jointed parts, sprinkler, planter), optics (shared base, 4 yokes, mirror/splitter/lens/prism parts, glass separate, diffuser), structures (scaffold + ladder, platform + deck, stairs), decor (lantern + glow, sign, flower pot, bench, fences, path tile).
- Rebuild: `D:\blender\blender.exe -b -P Art/factory3/build.py`. Pictures: `f3_preview.py -- sheet <group> | icons | view <Item>`.
- 29 icons `Art/export/factory3/icons/T_Icon_<Item>.png` (256 px, transparent). Pictures in `Screenshots/_agents/FACTORYART/`: contact sheets (belts, optics, machines, structures, decor), `icon sheet.png`, `view_Harvester.png`.
- Agreed in writing: BUILDER (names, z 30; I changed the turn arc centre to (50,-50) and split the support), MACHINES (their updated sizes, SM_Mac_* names), CROPS (they own beds/plants/belt items). HOME told about the chute mouth, UI about icons, INTEGRATOR that the batch is ready.

## Not verified
- Import into UE (ue_import.py materials are unrun), in-engine pictures, scale next to the player, collision, UVs of the rubber scrolling in game.
- The Blender previews use stand-in materials (glass transparency, lamp colour differ from UE).

## Next
1. In-engine pictures once INTEGRATOR runs the level build (a showcase row via placements.json if wanted).
2. Fix what the engine shows (rubber scroll direction, socket offsets, glass look).
3. Polish: scuffs/decals, belt arrow paint, more decor (rug, lamp post), a cable material for MACHINES.

## Waiting on
INTEGRATOR (level build), BUILDER/MACHINES (feedback on sockets), HOME (chute face).

## Update (wave 2)
Added wear/grime vertex colours, M_Fac_Paint/M_Fac_Steel (anti-bloom), Rug, and 10 wave-2 meshes (see docs/design/FACTORYART.md). 79 FBX exported, contact sheet and icons rendered and viewed in Blender. NOT yet seen in engine; request pictures via Saved/shot_requests/FACTORYART.txt after the next combined build.

## Update (wave 3)
Tier meshes and far-end biome set added (see design doc); 97 FBX total, contact sheets viewed in Blender, not yet in engine.

## Update (waves 4-5)
110 FBX. Wave 4 interior props and wave 5 celebration decor added, icons viewed (clock, kettle, radio, seed rack, tool board, armchair, window box, bunting, table, scarecrow, chimes, mailbox). Still not seen in engine; waiting for dni.Factory.Kit from BUILDER to rewrite the shot request.

## Update (wave 6)
Town set (14 meshes) added, 124 FBX total, contact sheet viewed; placement to be agreed with WORLD.

## Update (wave 7)
Gables closed, arched bridge, six crop sell crates. Four extra crops exported but on hold (CROPS wants the lead's decision).

## Update (wave 7b)
Extra crops now 4 stages + Fruit; 159 FBX; icons for crops and crates rendered (viewed a sample).

## Update (waves 8-9)
Wave 8 (MACHINES brief, f3_wave8.py): SM_Mac_GrowLamp (+_GrowLampGlow, M_Fac_Strip custom data 0 Power; sockets cable, lamp_face), SM_Mac_Composter (+_CompostFill, sockets in/out), SM_Item_Fertiliser (icon T_Icon_FertiliserSack; no other fertiliser mesh existed, CROPS to confirm).
Wave 9 (BUILDER brief, f3_wave9.py): SM_Belt_Counter, SM_Belt_TunnelIn, SM_Belt_TunnelOut (belt included, mouth at x 0, 64 high hood).
Blender-checked and icons viewed; not seen in engine. Kit shot request (Saved/shot_requests/FACTORYART.txt) uses dni.Factory.Kit per group; first engine pictures were black (hall dark) so no engine verdict on any of my meshes yet.

## Midnight stop handover (read this first tomorrow)
State: everything is exported (Art/export/factory3, about 170 FBX plus icons, manifest.json) and scripts are saved in Art/factory3. Build all: `blender -b -P Art/factory3/build.py` (filters after `--`). Pictures/icons: `f3_preview.py -- sheet <group>` / `-- icons <Item...>` (groups in f3_items.py). Blender 4.1 at D:\blender\blender.exe; long runs must be backgrounded.
Waves done (all Blender-checked only, NONE seen in the engine): kit 1; wear/anti-bloom paint; wave2 decor+sorter+motor; wave3 tiers (mirror tin/silvered/polished/sunglass, belt/harvester/generator T2) + biome set; wave4 hut interior; wave5 celebration decor; wave6 town (gables closed, arched bridge); wave7 extra crops (Mushroom, Glowberry, Potato, Sunflower: S0..S3, Fruit, Belt) + SM_CrateFull_<crop> for ten crops; wave8 GrowLamp(+Glow), Composter(+CompostFill), SM_Item_Fertiliser; wave9 BeltCounter, BeltTunnelIn/Out; rock set (SM_Rock_Boulder_A-E, Stalagmites_A-C, Puddle_A/B with M_Hollow_Puddle, MushroomCluster, CrystalCluster, each with _Glow where lit). Files: f3_wave2..9, f3_rocks.
Next steps: (1) get engine verdicts: Saved/shot_requests/FACTORYART.txt uses dni.Factory.Kit per group; the first kit pictures were black (hall dark), rerun after LOOK's fix with BUILDER's work lights and re-aim views from the logged `row <kind> x0 x1 y z` lines. (2) Check in engine: belt rubber scroll direction, anti-bloom paint, wear colours, glass/emissive parts, tunnel/counter fit, sockets. (3) Fix weak art: herb bundle, sunflower head icon, tin vs silvered subtlety. (4) Icons for rock props not rendered. (5) Wire/ids with PROGRESSION for extras; pending decisions are the lead's. (6) Docs: docs/design/FACTORYART.md lists meshes per wave (rock set not yet listed).
