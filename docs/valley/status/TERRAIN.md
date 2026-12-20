# TERRAIN status (updated 23:40, 20 Dec)

## Done and seen
- Data: Kartverket NHM DTM 1 m (CC BY 4.0, commercial OK, "© Kartverket") + OSM roads/river (ODbL, "© OpenStreetMap contributors").
  Recorded in docs/valley/DATA_SOURCES.md with exact service, retrieval date, area, CRS, attribution text. Fetch: `python -I tools/valley_fetch.py dtm far osm`.
- Heightmap: `python -I tools/valley_heightmap.py` -> 5041 x 4033 vertices at 1.5 m (7.56 x 6.05 km), real DTM bilinear 1 m -> 1.5 m,
  1:1 horizontal and vertical. Square ground = 296.6 m a.s.l. = Z 0. Range -47 m .. +1585 m. Preview looked at (Art/valley/terrain/preview.png).
- Winter sun check on the real heightfield (10 m data, ray march, sun due south): on 20 Dec noon (6.7 deg) the real Solspeilet spot (734 m)
  IS lit and the lowest lit point in that column is 726 m: the real mirrors sit right on the winter shadow line. The square is shaded even
  at 20 deg sun (Feb/Oct). ENVART's DayOfYear 40 (~14 deg) gives margin.
- Layout: `python -I tools/valley_layout.py` -> earthworks (7 pads, 0.038 km2 changed, listed with max change in valley_layout.json "edits")
  and the actor list. Start in the square looking at the ridge terrace: 734 m away, 442 m up, 31 deg up, yaw -92.

## Not yet / in progress
- C++: Terrain/DNITerrainTools (flush landscape, ground Z) + Terrain/DNICableCar (two counter-running cabins, 40 s ride). Landing.
- Map build: tools/valley_build.sh -> /Game/Maps/Valley (non-World-Partition, all loaded). First build pending the land.
- Then: run_game.ps1 default -> Valley; pictures from street + ridge; far backdrop (10 m, ~22 x 18 km, Gaustatoppen); road/river surface
  (landscape layers or meshes, with ENVART); more streets as block-outs.

## Layout (UE m, +X east, +Y south; Z rel. square)
| What | Where | Z |
|---|---|---|
| Player start | (30, 30) in the square, yaw -92 (north), look pitch +31 | 0 |
| Market (sell) | (40, 22) on the square, two market huts | ~0 |
| Yard (starter) | (102, 28), 40 x 40 m levelled | -4.0 |
| Beds | (96, 22): just S of the yard house, hidden from the ridge, so the hand mirror carries the patch the last metres | -4.0 |
| Water | (116, 42) | -4.0 |
| Ridge terrace (first collector) | (0, -703), 44 x 18 m bench at the real Solspeilet spot | +441.5 |
| Mirror benches W/E | (-75, -712) / (80, -716), 60 x 12 m | +430 / +455 |
| Cable car | bottom (-45, -140) +11.5 -> top (-16, -697) on the ridge terrace, 40 s | |
| Greenhouse stretch | (150, 222), 220 x 44 m S of the river | -8.9 |
| Factory yard | (620, 200), 140 x 90 m east field | -11.9 |
| Upper plateau (natural, not levelled) | y -1300 .. -2900, +750..+850 m, lakes, hummocky: future mirror fields | |
| Finished street | Sam Eydes gate (real line) x -150..+180, 19 fictional houses both sides | ~0..+3 |
