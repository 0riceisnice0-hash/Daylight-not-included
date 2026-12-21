# TERRAIN (+ART since the siblings brief) status (updated 00:08, 21 Dec: STOPPED for the night)

Owns: terrain data and build (tools/valley_*.py, valley_build.sh), Terrain/ C++ (DNITerrainTools, DNICableCar), and since the siblings
brief ENVART's files: Art/valley/env/*, Valley/DNIValleyLook/House/Forest, the M_V_* materials, tools/env_mats.sh.
Nothing here was checked by looking at the game: the user is the visual tester (no screenshots, no game runs by this agent).
Checks are numeric (layout line-of-sight, editor probe of ground heights, build report `Saved/valley_build.json`).

## Data (unchanged)
Kartverket NHM DTM 1 m, CC BY 4.0 (commercial OK, credit "© Kartverket"); OSM roads/river (ODbL). docs/valley/DATA_SOURCES.md.
1:1 terrain, 7.56 x 6.05 km at 1.5 m + a 20.8 x 17 km far ring at 30 m. One always-loaded level (no World Partition).

## Blocker (done, rebuilt 23:47)
- RidgeCollector_1 at the terrace's town-facing lip (6, -695.5) on a 10 m mast. Ray to the beds clears the real terrain by >= 4.9 m and
  every house box by 14.4 m (printed by tools/valley_layout.py, stored in valley_layout.json).
- Beds (100, 30) in the open yard; the yard house moved to the west side (78, 26). Sell point inside the yard plot: Market marker
  (124, 29), two market huts, a sell table. PlayerStart_Yard (104, 44), tag "Yard", facing the ridge (754 m away, 441 m up, 30 deg up).
- Tor's start: DNIValleyMarker Kind=RidgeOperator (-4, -703.6), behind the operator platform (a marker, not a second PlayerStart).

## Summer valley (in this round)
- No snow: valley_weights.py / valley_backdrop.py paint grass on everything not steep (rock > 34 deg, rocky patches above +600 m);
  the Snow layer is painted 0 everywhere and draws as grass if it ever shows. Grass = leafy_grass near, aerial_grass_rock far, green.
- Road = asphalt_02; yard = gravelly_sand; roof snow geometry removed from the houses (houses.py, DNI_VALLEY_WINTER=1 brings it back);
  M_V_Snow now draws as roof metal; no snow on the fir needles.
- Sky: ADNIValleyLook now FOLLOWS OPTICS' sun (UDNIOpticsSubsystem::GetSunDirection) instead of pushing its own; more sky light and
  summer haze so the shaded town reads as daylight. The cave's glare overlay is off in the valley (bGlare=false) and the billboard
  sun disc is hidden on outdoor maps (it drew through the mountains: CRITIC H03/H07). Landed f2d7fee.
- Forest: trees sunk by slope (no floating on 30-40 deg ground), both fir kinds (Fir01c + Fir01b), Nanite voxelize. Landed f43e8bf.
- River Måna: SM_V_River, a 22 m wide ribbon on the OSM line over the real DTM (never runs uphill), M_V_Water (dark, smooth, no glow).

## The two places
- Yard: post-and-rail fence round the plot with a gate to the street, trough by the water marker, bucket, rain barrel, spade, boots,
  bench, ladder, watering can, compost bags, sell table and crates at the market huts.
- Mirror station: the collector, the shed, an operator platform (4 x 3 m deck, railings, steps), a spotting scope on a tripod on its
  front rail aimed at the beds (built 30 deg down = the real sight line), crate, barrel, ladder.
- Props are Poly Haven CC0 (docs/valley/ENV_ASSETS.md) or made here (Art/valley/env/sites.py).

## Live editor state at the stop (21 Dec 00:08)
- Pushed live and SAVE FAILED (python tools/live.py save printed "SAVE FAILED"; not investigated): the dressing actors (72: fence,
  yard props, platform, scope, ridge props), River_Mana, Marker_RidgeOperator moved to (-4,-703.6), summer weightmaps repainted on
  both landscapes (tools/valley_live_dress.py actors|paint). The map on disk is still the 23:48 build (snowy layers, no dressing).
  Layer infos are /Game/Valley/Terrain/Layers/<Name>_LayerInfo (made live; valley_build.py now loads them by that name).
- Two live shots looked at (Saved/Live/shots/terrain_yard_to_ridge.png, terrain_ridge_to_yard.png): STILL WINTRY. Roofs still white,
  ground still pale grey/white, platform wood draws black. Cause found: the headless env_mats runs (23:4x-23:55) did not save
  M_V_* to disk (M_V_Snow.uasset 23:07, M_V_Landscape 23:29, SM_VH_HouseA_N 23:09: likely the user's running game held the files).
  The props (/Game/Valley/Env/Props, 23:58) did save. The in-editor `mats` rebuild at the stop FINISHED OK (Saved/env_mats.json 00:07,
  20 materials incl. M_V_Water) and these DID save to disk (M_V_Landscape 00:07, M_V_Snow/M_V_Wood 00:05): materials are summer now.
  Not looked at after that (no shot taken after the stop order). House meshes on disk still carry the snow geometry (SM_VH_* 23:09),
  but their M_V_Snow slot now draws as dark roof metal. The MAP save still failed: dressing/river/repaint exist only in the open editor.
- LEAD swapped M_V_Landscape's snow textures for leafy_grass/aerial_grass_rock live and saved it; env_mats.py's landscape() already
  uses leafy_grass near + aerial_grass_rock far with no snow (TERRAIN edit), so a rebuild keeps summer. Check they agree.

## Next (tomorrow, in order)
1. Find out why `python tools/live.py save` fails and save the map (or redo: valley_live_dress.py actors + paint, then save).
   Run `meshes` INSIDE the live editor (live.py exec with DNI_ENV_STEPS=meshes) so the houses lose the snow geometry.
2. Platform/fence/trough black: sites.py meshes have no vertex colour; M_V_Wood reads vertex colour (R grime, G wear). Write
   vertex colours (R 1, G 0, B random) in sites.py like houses.py does, re-export, reimport live.
3. Shots from the same two cameras to confirm summer; then CRITIC.
4. Not done: birch/broadleaf (tree_small_02 needs a foliage material), ground grass cards, ENV comparison naturalistic vs calm.

## Missing / not verified
- Nobody has looked at any of this in the game yet. Fence/prop heights are from the layout's ground function, not traced in-editor.
- No birch (no CC0 birch model found); no ground foliage (grass cards) yet; tree_small_02/shrub_01 fetched but unused.
- The rest of town is unchanged (19 houses on Sam Eydes gate). The cable car is kept.

## Layout (UE m, +X east, +Y south; Z rel. square = 296.6 m a.s.l.)
| What | Where | Z |
|---|---|---|
| Player start (Ingrid) | (104, 44) in the yard, facing the ridge | -4.0 |
| Beds | (100, 30) | -4.0 |
| Water / trough | (116, 42) / (119.5, 45.5) | -4.0 |
| Market (sell) | (124, 29) + huts (129, 20), (129, 38), table (125.6, 20) | -4.0 |
| Collector control | (86, 42) | -4.0 |
| Yard plot | centre (102, 28), 60 x 44 m, fenced at x 70/134, y 5/51 | -4.0 |
| Ridge terrace | (0, -703), 44 x 18 m | +437.0 |
| Collector | (6, -695.5), 10 m mast | +437.0 |
| Operator platform / scope | (-4, -700) / (-4, -698.7) | +437.0 / deck +0.6 |
| Tor's start marker | (-4, -703.6) | +437.0 |
| Mirror benches W/E | (-75, -712) / (80, -716) | +429.7 / +455.4 |
| Cable car | (-45, -140) -> (-16, -697), 40 s | |
| Greenhouse stretch / factory yard | (150, 222) / (620, 200) | -8.9 / -11.9 |
| River Måna | ~60 m south of the yard (y ~105 at x 100) | ~-14 |
