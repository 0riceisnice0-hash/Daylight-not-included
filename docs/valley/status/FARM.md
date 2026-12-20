# FARM status (valley)

## Done, and how I know
- **Separate valley saves**: `Saved/SaveGames/Valley` (tests in `Valley/Test`), unconditionally. Landed 85a438d. The cave save folder is
  never written. Known from the code only: no run has checked the folder on disk yet.
- **Build plots / terraces on real terrain** (`ADNIBuildPlot`, `DNIGrid` plots). Grid levels count from each plot's floor.
  `ADNIMarketDock` is a 1 m timber dock under the chute (stand-in cube). Landed 3662057.
- **Valley farm** (`UDNIValleyFarm`, `ADNIValleyMarker`): yard plot, 3 starter beds, trough, chute on the dock, from TERRAIN's markers.
  A Valley map with a missing marker logs an Error; only TEST maps fall back to guessed spots.
- **Cave pieces retired per map**: `valley_story.json` (v01..v08 cards, 4 goals; no notes, orders, lift or crack). 0 starting coins.
  The factory's own chute spawn is skipped in the valley.
- **Build menu allow-list**: HandMirror, WateringCan, TomatoSeed, CropBed, Mount, Splitter, SolarGenerator, Harvester, Pylon, Conveyor.
  Relay is priced (40) but not released until played. Prices: docs/valley/PROGRESSION.md.
- **dni.Valley.SelfTest** (headless, `sh tools/valley_selftest.sh`), run 3 on Template_Default: **ALL PASS**.
  - The harvester picks onto the belt: flat, flat, turn, RAMP, flat ×5 onto the dock and into the chute; paid 35 s after building.
  - Blocking the generator: 0 W, and harvesting stops (9 → 9).
  - The 8 tomatoes already on the unpowered belt all ride in and sell (1 → 9).
  - It uses +500 coins, unlocks and faked light: TEST SET-UP, not a proof.
- **Real bug found and fixed:** the belt drag (`PlanBelt`) put a ramp on a corner cell, and ramps only take fruit from straight
  behind, so every tomato jammed at its foot. A player would have hit this. Fixed in 3276383.

## In flight
- `DNIPlaytestValley.cpp`: the scripted playable-proof route (`DNI_PLAYTEST=valley sh tools/playtest.sh`, with DNI_MAP for a test map).
  Real key and mouse input, no debug money.
  - Run 1 (Template_Default + stand-in collector): steps 1–5 PASS. Those are: fresh save, the yard, planting, watering at the
    trough, and aiming the collector from the yard post (crosshair 5 cm off, patch 6 cm from the mark, 0.57 of a beam arriving).
  - Step 6 FAILED: the hand mirror caught 0.27 of the beam against the cave's 0.3 bar. The valley bar is now 0.15 (landed d7859b6).
  - Everything after step 6 cascaded from having no fruit.
  - Run 2 stopped itself because the user started playing. Run 3 is queued.
- Tomato tuned to OPTICS' valley numbers (linear 0.03 to 0.45). Not seen in game yet.

## Not done / honest gaps
- Nothing has been played by a person. No picture taken by me yet.
- Light routing for the generator: plan A is a splitter in the mount's beam. If it doesn't catch, the route re-aims the collector
  (TIME-SHARED light) and says so in the report.
- "Block the generator" is done by turning the collector away, not by a physical obstruction.
- Needs the real `/Game/Maps/Valley` with markers. TERRAIN was asked to move the Market marker into the yard (LOG).
