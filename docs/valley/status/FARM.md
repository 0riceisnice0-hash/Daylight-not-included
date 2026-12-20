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
- **dni.Valley.SelfTest** (headless, `sh tools/valley_selftest.sh`), run 1 on Template_Default: beds, yard floor and chute-on-dock PASS.
  Every build FAILed with "Not unlocked yet" because my test set-up did not grant MountPlaced. That is fixed in the set-up (labelled);
  re-run pending. The belt plan it printed was flat, flat, RAMP, then flat ×6 at level 1 into the chute: the shape is right.
  The self-test uses +500 coins and faked light: TEST SET-UP, not a proof.

## In flight
- `DNIPlaytestValley.cpp`: the scripted playable-proof route (`-DNIPlaytest -DNIValleyRun`). It plays through real key and mouse
  input, with no debug money. It covers the steps listed in PROGRESSION.md, and runs the generator block as the collector aimed
  away. Landing now; NOT RUN YET.
- Tomato tuned to OPTICS' valley numbers (linear 0.03 to 0.45). Not seen in game yet.

## Not done / honest gaps
- Nothing has been played by a person. No picture taken by me yet.
- Light routing for the generator: plan A is a splitter in the mount's beam. If it doesn't catch, the route re-aims the collector
  (TIME-SHARED light) and says so in the report.
- "Block the generator" is done by turning the collector away, not by a physical obstruction.
- Needs the real `/Game/Maps/Valley` with markers. TERRAIN was asked to move the Market marker into the yard (LOG).
