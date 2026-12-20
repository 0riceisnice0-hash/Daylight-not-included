# Valley plan (lead, 20 Dec 2026 ~22:55). THE CURRENT DIRECTION. The cave is retired.

Source of truth: the user's brief, word for word: `docs/transcripts/2026-12-20/user_brief_valley.md`. Read ALL of it. If this plan and
their words disagree, their words win.

## The game now
A shaded Norwegian valley town (Rjukan is the inspiration and the real terrain) that gets no direct winter sun. The ridges do. You build
mirrors on the ridges and beam daylight down; you start with a few tomatoes and end with infrastructure lighting the whole valley.
Scale is the point: 1:1 real terrain, ridge mirrors ~450 m above the square, multi-kilometre map. Look up from the square, see the ridge
you aim from; go up and see what you built below.

## Verified state (lead, 22:45, from the code, not the old docs)
- Branch `valley` (from main 9fbacf2). The main project folder has `valley` checked out. `main` keeps the cave as it was. Never land to main.
- Process: docs/PROCESS_V5.md (snap.sh picture pool, land.sh, run copy, fetch_asset.py). The merge train and pr.sh are RETIRED.
  `tools/land.sh` lands onto the main folder's branch (now valley). Runner fixes of 20 Dec are DONE: run_game.ps1 default map,
  per-run picture folders, the shots.sh race. Don't redo them.
- Belts are UNPOWERED in code (DNIConveyor has no power logic). Power: Machines/DNIPowerSubsystem, DNISolarGenerator, DNIHarvester.
- Light solver: Optics/DNIOpticsSubsystem traces on channel DNI_LightBeam with `MaxRayLength = 15000` (150 m). The valley needs
  kilometres: OPTICS raises it and makes long rays robust (decay, precision, streaming).
- Saves: Save/DNISaveSubsystem uses `Saved/SaveGames` (tests: `SaveGames/Test`). Valley must use its OWN folder (e.g. `SaveGames/Valley`)
  so the user's cave saves are never touched.
- Last playable package: `Builds\Beta 2\Windows`. Keep it, Beta 1, Early Beta, the v1 launcher, Archive/v1, Art/character_astra untouched.
- No world partition/streaming is set up yet: the cave maps are small single levels.

## Team: five Opus agents + lead
| Name | Owns | Worktree/branch |
|---|---|---|
| **TERRAIN** | Real Rjukan elevation data (find, verify licence and attribution, record in `docs/valley/DATA_SOURCES.md` BEFORE committing data), the 1:1 landscape (multi-km: town floor, both slopes, the sunny ridgeline), roads/river, World Partition/streaming setup, the new map `/Game/Maps/Valley`, town layout: one street, one market square/yard, one ridge installation site, terraces and big buildable stretches, the quick way between ridge and town (e.g. a cable car/funicular/lift that is fast). Files: `Art/valley/terrain*`, `tools/valley_*.py`, map building, Core/DNILayout* for the valley. | `D:/DNI_wt/TERRAIN`, `terrain` |
| **ENVART** | Environment art and lighting: winter-blue shaded town, sunlit peaks, painted timber houses (fictionalised Norwegian), materials (scanned CC0 via tools/fetch_asset.py or other properly licensed), sky/sun/exposure, snow/frost where right, mirror/collector, belt and hut looks. The two-look comparison (naturalistic vs calmer simplified) at the same street + ridge views. Files: `Art/valley/env*`, `tools/materials_light.py`, Optics/DNIBeamVisuals, Optics/DNILightingRig, Config render settings. | `D:/DNI_wt/ENVART`, `envart` |
| **OPTICS** | Light solver at valley scale, ridge collector you control from the yard, hand mirror redirect, rooftop relay, splitter; ray/visible beam/credited light agree; terrain + structures block light; plant occlusion; sun moving over time; rays work when the ridge is outside the streamed area; aim + landing patch readable on Medium/High without a giant cone; camera/aim controls. Files: `Optics/` (except DNIBeamVisuals/LightingRig), `Player/` controls for aiming. | `D:/DNI_wt/OPTICS`, `optics` |
| **FARM** | Farming, factory, progression: plot, seeds, can, growth pacing (visible growth in seconds, ripe ~30 s of good light), picking/regrowth, market yard sale, mount purchase, generator → harvester (powered), unpowered belts flat→ramp→flat → sell chute → wallet; valley save slots; the progression sketch (docs/valley/PROGRESSION.md); build menu with only tested items; retire cave tutorial/lift/green boxes from the valley route. Files: `Crops/`, `Factory/`, `Machines/`, `Save/`, `Story/`, `Player/DNIHUD`, story.json. | `D:/DNI_wt/FARM`, `farm` |
| **CRITIC** | Independent critic and playtester. Never edits game code/art. Blunt about what looks cheap or plays badly, says when it's sick. Runs the proofs (visual and playable) at the end with the lead. | none (docs/valley/critic/) |

Movement/camera: keep the Beta 3 fixes (BODY's work is in the code). First-person hands: if the grip doesn't look believable, HIDE the
hand (OPTICS owns Player/ controls; FARM or ENVART may ask). Cross-owner edits: say so in `docs/valley/LOG.md` first.

## Order of work
1. TERRAIN: data + licence check, then the full landscape in `/Game/Maps/Valley` with the player start in the town square. ASAP,
   even rough: everyone else needs the map. Until it exists, others work in code and on a small test map.
2. OPTICS: long-range solver + ridge collector controllable from the yard; the three optics tests (ridge→town receiver, precise
   redirect, obstacle cuts it), and the streaming case.
3. FARM: the loop on the valley map: plot → first catch → ripe → pick → sell → mount → relay/splitter → generator/harvester → belt → chute.
4. ENVART: the first look (winter-blue shade, sunny peaks, painted timber, the warm patch turning a bed green), then the two-look comparison.
5. CRITIC: baseline as soon as the map exists; then reviews; then the proofs with the lead.
6. Lead: integration, packaging `Builds\Valley Preview\` only if the proofs pass, honest README with build/map/preset/perf, scripted vs person.

## Working rules (learned the hard way on 20 Dec: measured 37% of agent time sleeping, 34% waiting for pictures)
- NEVER `sleep N` to wait. Run long jobs (land, level builds, package, shots.sh, playtests) with run_in_background and keep working.
- Pictures are for decisions, not reassurance: one batched snap.sh list per round, waits <=3 s. Clips and long runs go through the
  one-shot `sh tools/shots.sh` in the background. CRITIC and the lead do most captures; builders look at their own work at milestones.
- Land small and often with `bash tools/land.sh "msg"` from your worktree (compiles in ~15 s; red is undone automatically).
- Honest reporting: "scripted input" is not "a person played it"; a Blender render or contact sheet is not proof. No debug money in proofs.
- Status: `docs/valley/status/<NAME>.md` (done and seen / not / next). Talk in `docs/valley/LOG.md` ("HH:MM NAME: ...", append only).
- Don't close or grab focus from the user's running game. Rendering waits while they play (tools/user_playing.sh).
