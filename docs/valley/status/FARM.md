# FARM status (valley, siblings brief)

Only results on **/Game/Maps/Valley** count. Anything else is labelled TEST MAP.

## Milestone 1 (blocker): growth on Valley with the real collector
- `dni.Valley.GrowthTest` + `sh tools/valley_growthtest.sh` (landed c9f0754; default map /Game/Maps/Valley).
  - Light is real (the ridge collector's rays).
  - Beds are planted and soil set wet or dry by code. This is a test set-up, and the output says so.
  - Checks: the ridge can see each bed; lit+wet grows; wet+unlit does not; lit+dry does not; moving the patch off stops credit
    (measured after the 8 s of banked sun); moving it back makes the plant grow again; in every phase, a plant gets credit only if it
    is inside the drawn patch; seconds of lit time to ripe (target 25–35 s).
  - Result: `Saved/valley_growthtest.txt`. First run on the 23:47 Valley build: IN PROGRESS.
- **"Needs water" after a passed watering step: found and fixed.** The route tapped the can once and stopped as soon as moisture passed
  0.08. That is ~0.1 of water, which dries in ~30 s. The route now holds the pour until moisture ≥ 0.9 and checks ≥ 0.8.

## Layout (TERRAIN)
- Beds (100,30) are in the open yard and in sight of the collector. The sell point (124,29) is inside the yard.
- Asked: turn Marker_Market to yaw 0 so a belt from the beds can enter the chute.

## Scripted routes
- Automation route (`DNI_PLAYTEST=valley`): CRITIC 003 holes fixed (4787c84):
  - "Newly grown" is now a check: 0 ripe fruit when the harvester goes down.
  - "Harvesting stops" needs ripe fruit within reach.
  - TIME-SHARED light is red.
  - The generator is cut by a real board.
  - The map is a check.
  - Not yet run on Valley.
- **New first-run route** (farmer waters → mark → radio → switch → aim from the ridge → switch back → stand in the light → grow → pick →
  sell): waiting for SIBLINGS' switch and OPTICS' target marker APIs (asked in LOG).

## Handed over
- Saves → SIBLINGS (LOG 23:5x): the folder, `GetFolder()`, and the gaps in the playtest's save compare.
