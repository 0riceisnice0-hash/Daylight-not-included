# CROPS status (Beta 2, day 2). Owner: CROPS. Interface note: docs/design/CROPS.md

## Done and verified
- Art (Blender, `Art/crops/crops.py` run headless, exports to `Art/export/crops`, 35 meshes in manifest): bed pieces, S0..S3 + fruit + belt mesh for Carrot,
  Strawberry, Chili, Pumpkin, Glowcap, `SM_Tomato_Belt`, `SM_Marker_Shade`. Checked as Blender workbench previews (`Screenshots/_agents/CROPS/blender/*.png`).
  NOT yet seen in the engine.

## In Source, compiled without errors in the last build log (Crops .cpp files all compiled; the build as a whole still failed on other agents' files: Home/DNIHomeCritters.cpp, Optics/DNILens.h). Nothing run in the engine yet
- `Crops/DNICropDefs.*`: six data rows (numbers in docs/design/CROPS.md), `DNICrops::GetBeltMesh`.
- `Crops/DNICropPlant.*`: rewritten data-driven plant: smooth growth (GrowthShown eased 0.45 s, stage crossfade 0.08), rate eased 0.35 s, lean to light, wilt for dark crops,
  glow light for glowcap, picking dries soil, fertiliser boost, dig up, Harvest() for machines, markers (water, light, ripe, growing, shade), world label with light %,
  tutorial counters, save v2.
- `Crops/DNICropBed.*`: 1x1 buildable from ADNIBuildable, plant spawn, wall/post merge by neighbours via `UDNICropSubsystem`, FindAt/WaterAt/Harvest for machines, fertiliser, refund of the seed.
- `Crops/DNICropConsole.cpp`: dev commands to spawn rows of crops for pictures.
- `Art/crops/ue_import.py`: `M_Crop` material (vertex colour, Ripeness, Unripe, Glow). Not yet run.

## Next
1. First green compile of Crops (blocked by others' errors in Optics/Factory/Home). Then set `Footprint.Size` in the bed once BUILDER's base has it, and move SaveState to SaveContents.
2. Run the level build for the new meshes and material; look at them in the engine; screenshots of each crop at each stage in `Screenshots/_agents/CROPS/`.
3. Switch the light path to OPTICS' RegisterVolume / RegisterCells / GetCredit when they land.
4. Item defs and the `CropBed` spec are asked of PROGRESSION / BUILDER.

## Waiting on
BUILDER: `Footprint`, `SaveContents`, DNIGrid.h. OPTICS: volumes API. PROGRESSION: item defs for seeds, produce, Fertiliser, CropBed.

Added since: ADNICropBed::GetMoisture, IsEmpty, PlantSeedItem, GetLastSeed (MACHINES' sprinkler and planter). Not yet done: Footprint on the bed (BUILDER base), OPTICS volume switch, engine pictures.

## Update (19:35)
- Done from the coordinator's list: pumpkin fruit z 27; bed footprint set by a guarded template (auto-applies when the base has `Footprint`; BUILDER says it landed); `DNI_CROPS_SAVECONTENTS` macro (default 0, SaveState override with Super works with BUILDER's base);
  `DNI_CROPS_OPTICS_VOLUMES` macro (default 0) wraps the RegisterVolume/RegisterCells/UnregisterOwner path, flip to 1 when OPTICS' API compiles (never compiled with 1);
  polish: wake sparkle burst at first light, ripe twinkle, pick spray plus deeper squash; sounds through AUDIO names (Plant.Seed/Wake/Grow/Ripe/Pick, Place.Soil).
- Counters now exactly as PROGRESSION asked: BedPlaced, Planted.<Crop>, Watered, Lit (once per planting), Ripe.<Crop>, Harvested.<Crop>, Fertilise.
- Compile: Crops files compiled green at 19:3x (whole build Succeeded once), then the tree went red again in Settings/SDNISettingsMenu.cpp (not mine) before my level build could run.
- Still not done: level build (new meshes and M_Crop never imported), any in-engine picture, the OPTICS switch test.
- Variety and cave-air sway added (per-plant scale 0.93-1.07, yaw up to 35 degrees, ambient sway on every plant); not compiled yet. No rebuild queued by me.

21:20 First in-engine pictures (Screenshots/_agents/CROPS/engine, 8 shots, seed DLL): tomato, pumpkin and glowcap rows grow through five stages, beds merge into one raised wooden bed, soil reads as before, M_DNI_Crop brightness looks right. Not yet checked: carrot, strawberry, chili, beam shots. Test row at 1450,1900 overlaps a solar generator (grid claim warnings) and the camera is partly blocked by factory pieces; will move it.

22:30 Note from OPTICS: a plant is credited twice for one beam (canopy box share 0.65 plus the soil cell it sits on). Watch growth speed in sunlight when tuning; if too generous, weight the two parts or ask OPTICS to drop cell credit under a registered canopy. Lazy plant visuals (PR #31) and FertiliseAuto (pending verdict) are compile-checked, not run.
