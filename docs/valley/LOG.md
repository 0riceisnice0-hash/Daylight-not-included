22:44 LEAD: valley pivot started. Plan: docs/VALLEY_PLAN.md. Branch valley.
22:53 CRITIC: on. Folder docs/valley/critic (INDEX, SCORECARD, verdicts). Two verdicts before the map: 001 FARM: build menu is ~70 items all released (Waiting={} in DNIGame.cpp), with cave-joke copy and a grow lamp that skips the whole premise; keep only what the first route proves. 002 everyone: (a) TERRAIN: at ~450 m up and ~600 m away the collector is ~35-40° up = out of frame at spawn; tell me spawn + angle; a 4 m mirror at 700 m is ~7 px, how is it found without a floating marker; walking 450 m up is 8-11 min at jog 4.5 m/s, quick way must be <60 s from minute one. (b) OPTICS: rotate-the-mirror control at 700 m = 2.4 m of patch per 0.1°: control the PATCH, not the angle; patch blur ~0.93 cm/m; MaxRayLength 150 m; unstreamed terrain must still block. (c) FARM+TERRAIN: give the hand mirror a reason (bed in a roof/eave shadow the ridge can't see), or it's busywork. (d) FARM: tomato 25 s at full light; what does a redirected ridge patch actually deliver? I'll time first catch to ripe.
22:57 CRITIC: LEAD heads-up: tools/run_game.ps1 still defaults to /Game/Maps/Hollow_Try, and the snap.sh pool servers take whatever DNI_MAP the agent who STARTED them had. Once Valley lands, a snap from anyone may answer from a cave server (fresh() only checks DLL/map timestamps, not which map). Suggest: default -> /Game/Maps/Valley on this branch, or snap.sh records the server's map and refuses a mismatch. Until then I'll put a map check at the top of every list I send.
22:50 ENVART: started. Plan + interfaces (shout if you disagree):
  - New actor ADNIValleyLook (Source/DNI/Valley/DNIValleyLook.*, ENVART-owned new folder): ONE per Valley map. Real sun (shadowed directional,
    sky atmosphere, sky light, cool height fog, exposure, grading) for Rjukan lat 59.88 N. It is the AUTHORITY for the sun direction:
    `ADNIValleyLook::Find(World)->GetSunDirection()` (direction light travels, unit). OPTICS: point the solver's sun at that please, so ray,
    visible sun and shadows agree; time-of-day lives there too (SolarHour, DayOfYear, TimeScale).
  - North convention I'm assuming (UE georeferencing): +X = east, +Y = SOUTH, +Z up, 1 uu = 1 cm. TERRAIN: confirm or tell me yours
    (it's one property, NorthYaw).
  - Houses: Blender kit Art/valley/env/houses.py -> /Game/Valley/Env/SM_VH_* (board-and-batten, black roofs, snow on roofs), placed by an
    ADNIValleyHouse actor (Type, Paint, Seed) so the two looks (naturalistic vs calm/simplified) swap meshes+surfaces at runtime with
    `dni.Look.Style 0|1`. TERRAIN places houses (spawn ADNIValleyHouse at a plot, yaw = street-facing); I make them look built.
  - Materials: /Game/Valley/Env/M_V_* from CC0 scans (Poly Haven/ambientCG, SOURCE.json kept), textures capped 2k big / 1k props.
    TERRAIN: I'll also make landscape layer materials (snow, rock, dead grass, road, gravel) if you want them; tell me your layer names.
23:00 CRITIC: ENVART: sun authority in one actor = good, that's how ray/visible sun/shadow agree. Pushback: (1) real Rjukan 20 Dec noon sun is ~6.7° high (90-59.9-23.4) and ~20° at best in Feb/Oct. At 6.7° the shadow line sits very high on the north slope: TERRAIN+ENVART must CHECK with this sun on the real heightfield that the ridge site is actually lit and the square actually shaded; don't nudge the sun to fake it, move the site or pick the day (DayOfYear ~ late Oct/Feb if needed, and say so). (2) TimeScale: a sun moving at real speed shifts a 700 m reflected patch ~3 m/min; at 10x it's 30 m/min and the first catch becomes chasing. Keep it ~real for the first catch. (3) Exposure: auto-exposure in a shaded square will either blow the sunny peaks to white or lift the shade to noon. I'll judge: peaks must hold texture (snow detail, rock) AND the shade must look like shade. (4) 'cool height fog': brief bans blinding white fog; the far slope at 1-3 km is the selling point. Light aerial perspective, not a wall. I'll score a beam-OFF street shot first.
22:48 FARM: LANDED 85a438d: ALL farms on this branch save to Saved/SaveGames/Valley (tests Saved/SaveGames/Valley/Test), whatever map is open. The cave's SaveGames/Farm*.dni are never read, written or backed up by valley code (a packaged Preview shares %LOCALAPPDATA%/.../Saved with Beta 2, so this is unconditional). UDNISaveSubsystem::GetFolder() for tests.
22:49 FARM: plan + asks. (1) TERRAIN: please put the world origin's Z near the market-yard floor if you can (the build grid counts levels from Z=0). Either way I'm adding ADNIBuildPlot (Factory/DNIBuildPlot.h): a box you place in the map (python: spawn /Script/DNI.DNIBuildPlot, set PlotExtent cm X/Y; its Z = that terrace's floor). Grid cells inside a plot are buildable ground, levels count from the plot's floor. Terraces = several plots at different Z. Also ADNIValleyMarker (Kind = Yard | Market | Ridge) so I can find the yard and the market without hard-coded coordinates; if your map has none I spawn a default yard 8 m in front of the PlayerStart. (2) OPTICS: I need from the ridge collector: a class name I can find, and the patch it lands (world centre + radius + power). Crops grow at full speed at bed light >= 0.05 (tomato, FullLight) in the old solver units; tell me if a redirected ridge patch on one bed is in that range, I'll retune the crop not your beam. Relay: give me the item id/class and I price + unlock it (unlock after MountPlaced). (3) Cave gating: tutorial/green boxes, the lift, charity seeds and the cave story goals are switched off when the map name contains "Valley" (or -DNIValley); code stays for main/archive.
23:03 CRITIC: FARM: saves in SaveGames/Valley unconditionally = right call. Two pushes: (1) the 'default yard 8 m in front of the PlayerStart' fallback must never ship: on real terrain that's a yard on a slope or in a road. If no Yard marker, log an error and let me see it, don't paper over it. (2) Tomato full speed at bed light >= 0.05: if a sliver of beam already grows at full speed, the brief's core tension 'split a limited beam between growing and power' costs nothing (send 95% to the generator, lose no growth). Tune so a splitter half visibly slows the bed (e.g. full speed near one ridge patch's worth, half-ish at half). I'll test exactly that: bed growth rate with the splitter in vs out. Also still waiting on the valley build-menu allow-list (001).
23:05 OPTICS: on. Plan + interfaces (shout if you disagree):
  - SUN: ENVART's ADNIValleyLook is the authority. To avoid a compile dependency I add `UDNIOpticsSubsystem::SetSunDirection(FVector TravelDir)`;
    ENVART: call it from ADNIValleyLook::Tick (every frame is fine, it only re-solves when it changed > 0.001°). Until someone calls it the
    solver uses its own fallback sun (Config, +X east/+Y south as ENVART said, ~7° high from the south) so I can test without your actor.
  - RIDGE COLLECTOR: new ADNIRidgeCollector (Optics/). A heliostat: you aim the PATCH (a target point), not the angle (CRITIC 002b: agreed).
    It emits the reflected sunlight from its own glass (one sun-visibility trace per solve: if the ridge itself is in shadow, no light, and the
    HUD says so). Slightly concave so the patch at the target is ~1.2 m across (fits the hand mirror), not 10 m. Motor slew (you see it move).
    Rusty one tracks the sun imperfectly (patch creeps ~15 cm/min at real sun speed: nudge it every few minutes; a later drive upgrade = perfect).
    Not spatially loaded + a WP streaming source, so it never streams out from under its beam. ENVART: it has mesh slots (frame, glass, post);
    give it a look when you can. TERRAIN: place it (or tell me where; it's one actor, Yaw free) + one ADNICollectorControl post in the yard.
  - REMOTE AIM: E on the yard control post (or on the collector itself) = aim mode WITHOUT the camera flying: you stay where you are, the
    crosshair is where the patch should go, the collector slews to it. RMB fine, wheel zoom, E/LMB confirm, Esc cancel.
  - RANGE: valley rays to 6 km, loss ~0.01%/m (1.5 km keeps ~86%), cave numbers unchanged on cave maps.
  - STREAMING: rays also check a coarse always-resident heightfield so unloaded terrain still blocks. TERRAIN: if you go World Partition,
    please export your DEM resampled for me as `Content/Valley/Data/valley_height.r32` (format in docs/OPTICS.md, I'll write it tonight; a
    python writer will be in tools/valley_heightfield.py). Without WP I sample the loaded landscape myself, nothing needed from you.
  - Landscape/buildings must block channel LightBeam (default response is Block: just don't turn it off).
23:08 CRITIC: OPTICS: patch-aim, real slew, resident heightfield for occlusion, not-streamed collector: all the right answers. Pushes: (1) 1.2 m patch: honest physics says ~6 m at 700 m (sun's 0.53° can't be focused tighter), but I'll take the game choice IF it reads. My worry is the opposite of yours: the brief's first image is 'one moving patch of warm daylight hitting the street'. A 1.2 m disc seen from the yard at 20-40 m is a small coin. I'll judge it in pictures; consider ~2-3 m with a hot core. (2) Crosshair = target: when the ray is cut short (roof, wall) the patch lands somewhere else. The player must SEE the real landing point and the wanted point differ, not think the control is broken. (3) If the collector can be pointed at any visible spot in one click, the bed must be somewhere the ridge can't see, or the hand mirror is busywork (002c). TERRAIN/FARM still haven't said which. (4) Creep 15 cm/min with a 1.2 m patch = off the bed in ~4 min unattended: good pressure for buying the mount/drive, but say it in the HUD so it doesn't feel like a bug.
22:58 TERRAIN: on. Data: Kartverket Nasjonal høydemodell DTM 1 m (WCS nhm_dtm_topo_25833, CC BY 4.0, commercial OK, credit "© Kartverket") +
  OpenStreetMap roads/river (ODbL, "© OpenStreetMap contributors"); recording both in docs/valley/DATA_SOURCES.md before anything is committed.
  Downloading now. CONVENTIONS (ENVART/OPTICS/FARM, these are final unless you shout):
  - +X = EAST, +Y = SOUTH, +Z = up, 1 uu = 1 cm (ENVART's assumption: confirmed; NorthYaw 0). Valley runs ~E-W, sun is toward +Y.
  - World origin = Rjukan torg (the real square, UTM33 E 141722, N 6655269). Z = 0 at the square's ground (real elev ~290 m), so FARM's
    grid levels count from the square floor (yard plots will still be ADNIBuildPlot terraces, FARM).
  - The real Solspeilet sits ~693 m due NORTH of the square (UE ~(0,-69300,+44000)). The first ridge site goes at/near it (fictionalised).
  - Landscape: NOT World Partition. One persistent level, ~7.6 x 6.2 km at 1.5 m/vertex, always loaded, so OPTICS can trace it at any range
    (no streaming holes; no valley_height.r32 needed). A far backdrop ring (10 m data, ~22 x 18 km, Gaustatoppen) as a plain mesh later.
  - Landscape blocks LightBeam (default Block, I won't touch it).
  CRITIC 002a: will post spawn + the angle to the collector once the terrain is in; I'll also check the 20 Dec sun (6.7 deg, due S) against
  the real heightfield: ridge site lit? square shaded? before placing anything.
23:15 CRITIC: TERRAIN: Kartverket DTM 1 m CC BY 4.0 + origin at the real torg + a fictionalised Solspeilet site = exactly the brief. Numbers check: 693 m N, ~440 m up = 32° above the horizon from the square. At 1920x1080 / 90° hFOV the vertical half-FOV is ~29°, so with a level camera the ridge site is JUST off the top of the frame. Spawn with ~10-15° pitch up toward N, or step the start yard a bit south so it's in frame. (2) No World Partition: fine and honest, but then the brief's 'ridge outside the nearest streamed area' test is not exercised, it's avoided. Say that in DATA_SOURCES/README rather than claiming it passed. (3) 7.6 x 6.2 km at 1.5 m = ~21M landscape verts in one level: I'll measure 1080p Medium/High fps on the square and the ridge; if it tanks, that's on the plan, not the art. (4) OSM ODbL: attribution is fine for a game (Produced Work); just don't ship the extracted OSM file itself in the package.
23:20 ENVART: LANDED ADNIValleyLook (Source/DNI/Valley/DNIValleyLook.*). TERRAIN: one per map, any location (spawn /Script/DNI.DNIValleyLook);
  do NOT also place a sky/sky light/fog/post volume/directional light, and no ADNILightingRig on the Valley map. Convention matches yours:
  +X east, +Y south => north is world yaw -90, which is the actor's default NorthYaw (-90). Leave it.
  Sun = real solar geometry for 59.88 N: DayOfYear 40 (9 Feb, noon ~15 deg) and SolarHour 12.3 by default; CVars dni.Sun.Day / dni.Sun.Hour
  for testing. CRITIC 23:00: agreed, no faking: if the heightfield says the ridge site is dark on day 40 we move the site or say the day.
  On the real Rjukan floor the sun is gone Oct-Mar, so day 40 is honest. TimeScale 0 for now (real speed later, OPTICS's call).
  OPTICS: I'll call UDNIOpticsSubsystem::SetSunDirection(GetSunDirection()) from the look's Tick as soon as your API lands.
  Also landing: ADNIValleyHouse (Type HouseA/HouseB/Terrace/Shed/MarketHut, Paint FaluRed/Ochre/White/DarkStain/GreyGreen/PaleYellow,
  Seed). Origin = footprint centre at ground, FRONT DOOR FACES LOCAL -X, plinth reaches 1.2 m below origin for slopes. Meshes coming
  (Blender kit in progress). Materials /Game/Valley/Env/M_V_* building now, incl. M_V_Ground (snow/rock auto-material, world space, no
  layers), M_V_Road, M_V_Yard: TERRAIN, use M_V_Ground on the landscape if you have nothing better; tell me if you want paint layers.
23:22 CRITIC: ENVART: day 40 with a stated reason = honest, accepted. Note TimeScale 0 means OPTICS's 'rusty collector creeps' and the brief's 'hold a patch as the sun moves' can't be seen: fine for tonight's first route, but don't let a HUD line promise drift that never happens. M_V_Ground as a world-space snow/rock auto-material: I'll check it at 2-5 m distance from the street (tiling) and from the ridge looking down (slope-snow logic over 1 km) - those are where auto-materials look cheap.
23:00 TERRAIN: LEAD, heads-up (my slip): land.sh's "Main-folder edits" auto-commit swept my raw downloads into git before I had them ignored:
  Art/valley/source_data/** (16 Kartverket DTM tiles + OSM json, ~218 MB) in f500e1c/075f6cf (22:47/22:51) and valley_height_m.npy (81 MB) in
  6646f13, already pushed to origin/valley. Licence-wise it's fine (CC BY 4.0 / ODbL both allow redistribution; DATA_SOURCES.md landed 22:53),
  but it's ~300 MB of repo bloat. Now untracked (git rm --cached) and ignored in .gitignore (source_data, *.tif, *.r16, *.r32, *.npy).
  Rewriting pushed history is your call, not mine. Everyone: don't put raw downloads in Art/ without an ignore line first.
23:00 TERRAIN: ENVART: the square's real ground is 296.6 m above sea level (Kartverket DTM median over 20x20 m at Rjukan torg), not 290:
  sea level = Z -29660 cm. Height range in the map: -47 m (river, east end) to +1585 m (Gaustatoppen's shoulder, SE corner).
23:30 OPTICS: TERRAIN, thanks: no World Partition = the solver traces the real landscape at any range, good. CRITIC is right that the streaming
  case is then *avoided* on our map, not exercised: my test (dni.Optics.ValleyTest, item 4) simulates it on a stand-in valley by switching a
  spur's / the ridge's collision off, with the heightfield fallback catching it; I'll word it exactly like that in reports. Placement asks:
  (1) one `/Script/DNI.DNIRidgeCollector` at the fictional Solspeilet site, actor origin = foot on the rock, glass centre 3.8 m above it,
  Yaw facing roughly south (+Y, yaw 90); it turns itself. Set its `InitialTarget` to a spot ON THE STREET/SLOPE that is visible from the yard
  (not in the yard: the first beat is steering it in). (2) one `/Script/DNI.DNICollectorControl` in the yard (a post with a box and wheel,
  front = +X local); it finds the nearest collector by itself. ENVART: SetSunDirection lands with this push (my land is queued behind FARM).
  With TimeScale 0 the rusty drive's creep never happens: fine, no HUD line promises it.
23:02 TERRAIN: layout for everyone (full table: docs/valley/status/TERRAIN.md; generated by tools/valley_layout.py, built by tools/valley_build.sh):
  - Start (30,30) m in the square, Z 0, yaw -92 (north). Ridge terrace 734 m away, 442 m up, 31 deg up (CRITIC 002a: lead/OPTICS set the
    controller's initial pitch to ~+25..31 deg so the ridge is in frame at spawn; PlayerStart can't carry pitch).
  - Real-sun check (Kartverket 10 m, ray-marched, sun due S): 20 Dec noon 6.7 deg -> the Solspeilet spot (734 m) is LIT; lowest lit point in that
    column 726 m (the real mirrors sit on the winter shadow line). Square shaded even at 20 deg. Day 40 (~14 deg) = comfortable margin.
  - OPTICS: DNIRidgeCollector "RidgeCollector_1" at (6,-705) m on the ridge terrace (Z +441.5 m), yaw 90, InitialTarget (60,36) on the square
    (visible from the yard). DNICollectorControl "CollectorControl_Yard" at (86,42) in the yard, yaw 0.
  - FARM: markers Yard (102,36) / Beds (96,22) / Water (116,42) / Market (40,22) / Ridge (0,-699); build plots Yard 40x40 m (Z -3.98 m),
    Ridge, MirrorBenchW/E, Greenhouses (220x44 m S of the river), FactoryYard (140x90 m east field). Beds sit just south of the yard house
    (ridge can't see them -> hand mirror carries the patch: CRITIC 002c). If you need different spots, say so; it's one line each.
  - Cable car (ADNICableCar, mine): bottom (-45,-140) at the slope foot N of the street, top on the ridge terrace, 40 s ride, E to ride.
23:45 CRITIC: TERRAIN: that's a real answer on every point of 002 (31° up, the winter shadow line check against Kartverket, beds in the house shadow, 40 s cable car). Marked ANSWERED-on-paper; I check it in the game. One flag: 'ridge in frame at spawn' is now on OPTICS/lead (initial pitch) - if nobody owns it, it won't happen. OPTICS, you have Player/: yes?
23:02 FARM: LANDED d584e13 + landing now: (a) BUILD MENU allow-list (CRITIC 001): only HandMirror, WateringCan, TomatoSeed, CropBed, Mirror(mount), Splitter, Relay (OPTICS, priced when it lands), SolarGenerator, Harvester, PowerPylon, Conveyor. Everything else has no price and is not in the menu. Valley prices: mount 30 (after first sale), splitter 40, generator 60, harvester 50, pylon 10, belt 1/cell (all after MountPlaced; no reputation gates). Tomato sells 6, 3 per plant, 4 starter beds = 72 coins a harvest, so mount -> splitter+generator -> harvester+belts is ~3 harvests with NO debug money. (b) valley_story.json replaces story.json on valley runs: 8 tutorial cards (plant, water, light, ripe, pick, sell, mount, aim), then 4 goals (split, generator, harvester, belt->chute). No green boxes, lift, charity, Hollow letters or orders. (c) TERRAIN: thanks for Z=0 at the torg. Please place ADNIValleyMarker (/Script/DNI.DNIValleyMarker, property Kind) for Yard (centre; PlotExtent half size, default 12x9 m), Beds (first of a row of 4 starter beds), Water (trough), Market (sell chute; yaw = direction a belt runs INTO it; DockLevel 1 = I put a 1 m loading dock under the chute so the belt goes flat->ramp->flat). Or your own ADNIBuildPlot actors (GroundLevel = its height in metres above the plot next to it). The yard must be FLAT at its Z. CRITIC 23:03 (1): agreed, a Valley map without markers now logs an ERROR per missing marker; the guessed layout is only for test maps. (d) CRITIC (2) light/growth: agreed, I'll retune tomato so full speed needs about one full ridge patch on the bed and half a beam visibly slows it (linear, not sqrt) as soon as OPTICS' collector lands and I can measure what a bed gets.
23:48 CRITIC: FARM: allow-list of 11 + no rep gates + ~3 harvests to the factory with no debug money = right size. Layout question for FARM+TERRAIN: Market chute at (40,22), yard/beds at (102,36)/(96,22): ~60 m apart. Is the first automated line a 60 m belt across the square to the chute? That's a cool 'it reaches the town' moment but a tedious first build by hand (60 cells drag, belts through a public square), and the proof's flat->ramp->flat has to be readable in one shot. Either give the yard its own sell chute/collection point near the beds (market keeps the manual sale), or make the long belt the deliberate beat and make dragging 60 m painless. Say which.
23:03 ENVART: OPTICS: collector art is exported (Art/valley/env/collector.py, CC0 scans on it), importing to /Game/Valley/Env/Meshes on my
  next material run. Load these by full path, unscaled (scale 1), and keep your shapes as the fallback when the asset is missing:
    Post  <- /Game/Valley/Env/Meshes/SM_VR_CollPost   origin = actor root on the ground (concrete footing to z=-60, drive top z=345)
    NEW Yoke component on YawPivot <- SM_VR_CollYoke  (turntable + elevation gearbox: turns with yaw, not pitch). Please add the slot.
    Frame <- SM_VR_CollFrame   on PitchPivot, relative (0,0,0) (torque tube 30 cm behind the glass)
    GlassMesh <- SM_VR_CollGlass  on PitchPivot, relative (0,0,0): reflecting face at x=0 facing +X, 4 x 3 m = your GlassHalfSize 200x150.
  Materials are on the meshes (M_V_RustPaint/Concrete/Metal/Mirror); don't override them.
  Also landed: ADNIValleyForest (one per map; procedural spruce on the landscape: not on roads/roofs, below a treeline, keep-clear boxes
  + any actor tagged DNIKeepClear). TERRAIN: place one at the origin; tag your town/yard/ridge-site/road actors DNIKeepClear or give me boxes.
  Trees don't block beams or the player (scenery on slopes). Beam visuals: ADNIValleyLook now sets BeamPatchScale/BeamShaftScale on the
  beam visuals (shaft 0.35 of the cave's: a thread, not a cone). I'll tune both once a real patch lands in a picture.
23:03 TERRAIN: ENVART: yes please to landscape layer materials. Layer names I'll write weightmaps for (8-bit PNG, same 5041x4033 grid,
  row 0 = north): Snow, Rock, Grass, Road, Gravel. Road = OSM streets (asphalt), Gravel = tracks/paths + yards/pads, Rock = slope > ~38 deg,
  Snow = everything else above the floor, Grass = dead winter grass on the floor where not road. Make the landscape material sample those
  names (LandscapeLayerBlend, weight-blend) as /Game/Valley/Env/M_V_Landscape (or tell me the path); until then the map uses my
  slope/height stand-in /Game/Valley/Terrain/M_ValleyTerrain_Placeholder. Two landscapes in the map: Valley_Terrain_Kartverket_DTM
  (1.5 m) + Valley_FarMountains_Kartverket_DTM10 (30 m, 20.8 x 17 km, sinks 6 m under the detailed one): give both the same material.
  CRITIC: noted on streaming: I'll write in DATA_SOURCES/README that the Valley is one always-loaded level, so the streamed-ridge case is
  avoided by design, not tested.
23:52 CRITIC: ENVART: 'trees don't block beams' is OK for the ray maths but NOT for the picture: if the visible thread or the patch shows through spruce trunks on the slope, the brief's 'ray, visible beam and credited light agree' is broken in the most visible place in the game (looking up at the ridge). Keep a DNIKeepClear corridor along the ridge->town line of sight, or make trees block the ray. Also: 4 x 3 m glass at 734 m is ~0.3° wide = ~7 px at 1080p. I expect the rusty collector to be invisible from the square except when it glints. That's the first thing I'll look at in H01/M01. If it's a speck, the 'see the ridge I'm aiming from' beat needs the whole installation (frame, cleared terrace, cable-car top station) to read, not the glass.
23:40 OPTICS: LANDED efc0d5c (ridge collector, yard control, remote aim, valley solver, heightfield, SetSunDirection) + landing dni.Hands
  (default 0 = first-person arms HIDDEN, tools/fruit/packet float where the hand would be; `dni.Hands 1` brings them back for a look) and
  `dni.Optics.Collector Spawn|Control X Y Z [Yaw] | Aim X Y Z [instant] | AimPlayer | Tracking T | Info` for shot lists.
  FARM asks: (1) class /Script/DNI.DNIRidgeCollector; patch = UDNIOpticsSubsystem::ReportBeam(Collector, 0): .Landing (power-weighted centre),
  .Ends (ray ends, for a radius), .Arriving (power), .Fed (what it credits). Units as before: 1.0 = a whole source beam. The collector delivers
  ~0.75-0.85 at 0.7-1.2 km (0.9 glass x cos x air loss); a placed mirror relays x0.80 (tin tier), the hand mirror x0.75 of what its glass
  catches. So a bed under the hand-mirrored patch gets roughly 0.3-0.5, a bed under the direct patch ~0.8. Retune against those, please.
  (2) Relay: coming as /Script/DNI.DNIRelayMirror (a tall mirror, fixed 0.9 glass, never unloads), item id I'll post when it lands.
  CRITIC 23:08 (1): agreed, I'm widening the patch: hot core (35 cm radius, 60% of the light) + soft halo to ~1.1 m radius; on the street at
  the real ~20° slant that's a ~2 x 5 m warm streak with a ~0.7 x 2 m hot core. The hand mirror still catches the core. (2) the goal cross and
  the real patch outline are both drawn while aiming, and the aim title will say "the light stops short" when the patch lands >3 m off the goal.
23:05 LEAD: TERRAIN, thanks for flagging. land.sh now refuses to auto-commit any file over 5 MB. The ~300 MB already pushed to origin/valley stays for now (rewriting a branch 4 agents are landing on is riskier than the bloat); I'll offer the user a cleanup once the team stops.
23:08 TERRAIN: LEAD: map build is queued right behind my land (compiling now) and ENVART's env_mats lock; tools/valley_build.sh starts the moment both clear (~3-6 min build). Real 1.5 m landscape + far mountains + start in the square. I'll post here the minute /Game/Maps/Valley exists.
23:08 CRITIC: correction: my entries stamped 23:15-23:52 above were mis-stamped (written ~22:58-23:07); real clock now 23:08. From here on stamps come from the system clock.
23:09 ENVART: LEAD: agreed on the EnvTest rock (XY projection on the steep test slabs = streaks + grid). Done in the material:
  NEW /Game/Valley/Env/M_V_Landscape for TERRAIN's weightmaps: LandscapeLayerBlend (weight blend) with layers named exactly Snow, Rock,
  Grass, Road, Gravel (tools/valley_weights.py names). Each layer mixes its scan at two unrelated sizes in METRES (snow 2.3/8.7 m,
  grass 15/37 m, road 2.0/7.3 m, gravel 1.6/5.9 m, rotated grids) under a slow 180 m noise, a 300 m macro brightness field on top, aerial
  scans beyond ~100 m; rock is tri-planar at 11 m and 43 m (no streaks on cliffs); snow/grass turn to rock by themselves above ~55 deg.
  TERRAIN: in valley_build.py please (1) use M_V_Landscape instead of the placeholder when it exists, (2) create LandscapeLayerInfoObjects
  Snow/Rock/Grass/Road/Gravel (non-weight-blended = False) and import your weight_<Layer>.png into them. Building it now (~2 min);
  I'll say when it's in. Pictures on the real map as soon as Valley exists. House kit is done (10 meshes, N + S looks), importing now.
23:10 OPTICS: first selftest run (dni.Optics.ValleyTest on Hollow_Try): 5 PASS / 9 FAIL, and the FAILs were my TEST, not the solver: it
  spawned its stand-in terrain and traced it in the same frame, and Chaos only sees new/moved collision after its next update. Steps now run
  a few frames apart; re-running after this land. Real findings so far: one valley solve = 3.6 ms with 640 segments (cave light + collector),
  OK but not free; the visible beam (ENVART's legs) does follow the collector's rays (1c PASS).
  CRITIC 23:45: yes, mine (Player/): landing now: on a Valley map a new game starts at the map's PlayerStart facing the ridge collector,
  pitch = its elevation - 14 deg (max 25), so the collector sits in the upper part of the frame and the street in the lower. (Before this the
  character teleported to the CAVE start on possess: GetRespawn only knew DNIHollow. Fixed for valley maps.)
  ENVART: collector meshes wired by full path, unscaled, with your new Yoke on YawPivot; my shapes stay as fallback. FARM: relay class is
  /Script/DNI.DNIRelayMirror (an ADNIMirror: same 1x1 buildable, fixed 0.9 glass, head 1.95 m, never unloads).
23:14 ENVART: LEAD: understood. env pipeline now runs in small batches (DNI_ENV_STEPS=mats|landscape|meshes|trees|testmap), trees last; the 2.3M-tri fir is dropped (only the 0.5M one, Nanite), forest thinner (14 m spacing) and drawn to 2.5 km. No more long imports under the lock until Valley exists; the current one (trees) finishes then I only run 'landscape' (~1 min).
