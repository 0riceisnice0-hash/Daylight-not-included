# FARM status (valley, siblings brief). Stopped for the night 21 Dec ~00:15. Worktree clean; everything is landed (head e213d82).

Only results on **/Game/Maps/Valley** count. Anything else is labelled TEST MAP.

## Done, and how I know
- **Growth rules on /Game/Maps/Valley with the REAL ridge collector's light** (`sh tools/valley_growthtest.sh`, run 2, 21 Dec 00:1x).
  - Scripted console test, not a person.
  - Test set-up: the test planted the beds by code and set the soil wet or dry by code. No light was faked.
  - Collector: sunlit 1.00, 859 m from the beds, clear line of sight to all 3 beds.
  - **PASS:** lit + wet grows (+0.32 in 8 s at light 0.74). Wet + unlit does not grow. Lit + dry does not grow.
  - **PASS:** moving the patch 5 m off stops credit. Moving it to another bed makes that bed grow while the first one stops. Moving it
    back makes the first grow again.
  - **PASS:** in all 5 phases, the plant inside the drawn patch is the only one credited (neighbours 1 m away get 0).
  - **PASS:** first ripe tomato after 19 s of lit + wet time.
  - Full output: `Saved/valley_growthtest.txt`.
- **"Needs water" after a passed watering step: fixed.** The route tapped the can once and stopped at moisture 0.08. A tap gives ~0.1 and
  dries in ~30 s. The route now holds the pour until moisture ≥ 0.9.
- **CRITIC 003 holes fixed in the automation route** (4787c84). These changes are code only and have not run on Valley:
  - "Newly grown" is a check: 0 ripe when the harvester goes down.
  - "Harvesting stops" needs ripe fruit within reach.
  - TIME-SHARED light is red.
  - The generator is cut by a real board.
  - The map is a check.
- Earlier, TEST MAP only: the headless self-test passed harvester → belt flat/ramp/flat → chute → wallet, and the generator block.
  The PlanBelt ramp-on-corner bug is fixed.

## Not done / why
- **The game did NOT place the starter beds on Valley** (`starter_beds_placed_by_the_game` FAIL, 0 of 3, even after wiping the test save
  folder). The test spawned them itself so the rules could be checked. No cause is confirmed yet. My best guess: the starter plot is placed on
  `OnGameStarted`, and that event may not fire, or may fire before `Activate()` on the big map with `-DNIPlay`; or the
  `ValleyStarterPlot` milestone is already set.
  - **First thing tomorrow:** add a log line in `UDNIValleyFarm::Activate` / `PlaceStarterPlot` and check the order. Or spawn the starter
    beds in `Activate()` whenever none exists at the starter cells (simplest and robust).
- New first-run route (water → mark → radio → switch → aim from the ridge → switch back → stand in the light → pick → sell): not written.
  It needs SIBLINGS' switch and OPTICS' target marker APIs (asked in LOG).
- Automation route not run on Valley.
- Asked TERRAIN to turn Marker_Market to yaw 0 so a belt from the beds can enter the chute.

## Handed over
- Saves → SIBLINGS (LOG): the folder, `GetFolder()`, the gaps in the save compare, and the warning that a save made on another map
  carried its farm into Valley.
