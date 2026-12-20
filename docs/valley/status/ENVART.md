# ENVART status (environment art + lighting, valley)

## Done and seen
- (nothing seen in a picture yet)

## Done, not yet seen
- ADNIValleyLook (Source/DNI/Valley/DNIValleyLook.*, landed): real solar sun for 59.88 N (DayOfYear 40, SolarHour 12.3), shadowed
  directional (VSM; far cascades to 8 km for Low), sky atmosphere from sea level (-290 m), real-time sky light with DFAO and a cold snow
  bounce, thin blue height fog (start 150 m, max opacity 0.55), histogram auto exposure EV 0.5..3 + local exposure, winter grade, glare.
  Authority for the sun: GetSunDirection(). CVars dni.Sun.Day, dni.Sun.Hour, dni.Look.Style (0 natural / 1 calm), dni.Look.ValleyEV.
- ADNIValleyHouse (landed): kit house actor, both looks loaded, swap by dni.Look.Style; paint palette in linear (FaluRed, Ochre, White,
  DarkStain, GreyGreen, PaleYellow) via custom primitive data.
- Art/valley/env/env_mats.py (+ env_run.py, tools/env_mats.sh): /Game/Valley/Env M_V_* from CC0 scans (Poly Haven), MPC_DNI_Valley.Calm.
- Art/valley/env/env_testmap.py: /Game/Maps/EnvTest look-dev stand-in (NOT real terrain, NOT the game map).
- House kit (Blender, Art/valley/env/houses.py) in progress (helper).

- Valley look drives the optics sun (UDNIOpticsSubsystem::SetSunDirection each tick); outdoor beam scales (patch / shaft 0.35).
- ADNIValleyForest (landed): procedural spruce on landscape (or DNIGround-tagged meshes), treeline, keep-clear boxes/tag; trees from
  Poly Haven fir_tree_01 split into SM_VT_Fir01b/c (Art/valley/env/trees.py), Nanite, masked two-sided foliage with snow on top.
- Collector art (Art/valley/env/collector.py): SM_VR_CollPost/Yoke/Frame/Glass, concrete footing + anchor bolts + rusty steel + 12 facets.
- House kit done by helper (Art/valley/env/houses.py): HouseA/HouseB/Terrace/Shed/MarketHut x N/S, previews Art/previews/valley_env.
- M_V_Landscape: weightmapped Snow/Rock/Grass/Road/Gravel with two-size anti-tiling, macro field, tri-planar rock (LEAD's request).
- Sources/licences: docs/valley/ENV_ASSETS.md (all CC0).

## Seen in pictures
- EnvTest 22:58 (Saved/Shots_runs/1220_225826_shots_envtest_3631): sky/shade read; rock streaked + gridded on steep slabs (fixed:
  tri-planar), far aerial snow too contrasty (fixed: contrast tamed), haze too strong toward the south wall (fixed: 0.006 -> 0.0018).

## Next
- Materials build green -> test map -> first pictures (street in shade, ridge in sun) -> tune exposure/fog.
- Beam patch brightness in valley units (with OPTICS), collector/belt/hut looks, forest scatter, two-look comparison on the real map.
