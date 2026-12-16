# MACHINES status (Beta 2, stopped at midnight 15/16 Dec)

**Stopped cleanly at the midnight stop.** Worktree `D:/DNI_wt/MACHINES` (branch `machines`) is clean; last PR #86 (0a69e74) is green
and on main. Nothing is half-done in Source. The LampTest rerun for the 0.028 grow lamp was queued behind the shared lock and was
cancelled before it started, so **the 0.028 balance is compiled but not yet tested**.

## Done and verified
- **Big fix, PR #80 (23:26) + #83 (23:35):** machines did NOT tick in a real game. BUILDER's base started buildables without ticking and
  switched ticking off after the landing bounce, so the generator never read its light, the harvester never moved, and so on. Headless
  self-tests missed it because they step machines by hand (`Simulate`). Now ADNIMachine sets BUILDER's `bKeepsTicking` and
  `bGhostTicks` (BUILDER PRs #81, #82), and the Composter sets `bKeepsTicking`. PR #80 also made every generator part ignore LightBeam
  (the base and cabinet caught 0.26 of the beam before the panel's light box) and moved the demo battery out of the beam.
  **Seen working in game (INTEGRATOR's rendered batch `07 machines ticking`, DLL 653b7e1):** demo generator light 0.88, 88.4 W;
  DNIHarvester_0 picking, 8 picked onto the belt; network 88 W made, 16 W used, batteries charging (6%). DNIHarvester_1 at
  (2350,1550) is unplugged on purpose (the no-power icon demo). I checked `gen_in_beam.png` (lit panel facing the beam, pylon cables
  live) and `harvester_close.png` (arm mid-pick, tomatoes on the belt) in `Screenshots/_agents/MACHINES/07 machines ticking`.
- `dni.Machines.LampTest` (PR #68): real-time test, grow lamp alone must ripen a tomato in the rules' time, an unlit control bed must
  not grow. **23:38 headless run on the fixed DLL: 3 of 3 pass**: tomato under the lamp, no beam, ripened in 8.0 s at growth speed 8
  (rules: 7.5 s, i.e. 60 s at normal speed); control bed growth 0.000. Same run: self-test 25 of 25.
  **Lead's decision, PR #86 (23:42):** the lamp grows tomatoes at about half their sunlit speed: `LightPerCell` 0.5 -> 0.028
  (CROPS' curve: tomato 53%, carrot ~55%, mushroom and strawberry near full, pumpkin ~37%, potato ~28%, chili and sunflower 0;
  Glowcap is a dark crop and sits just under its wilt start). LampTest now expects about 14 s at growth speed 8; rerun queued.
- **New machines (PR #45 GREEN 22:26):** Grow Lamp (`ADNIGrowLamp`, 25 W, 0.5 beam per cell on the 3 x 3 through OPTICS'
  `RegisterCellLight`), Composter (`ADNIComposter`, unpowered belt end, 4 produce -> 1 Fertiliser in 20 s, sacks out of its front or E),
  Planter now holds fertiliser and feeds each bed it plants (CROPS' `FertiliseAuto`). PROGRESSION: GrowLamp 140 / Rep4, Composter 60 / Rep3.
  FACTORYART exported SM_Mac_GrowLamp(+Glow), SM_Mac_Composter, SM_Mac_CompostFill, SM_Item_Fertiliser (not yet imported).
- **22:56 headless self-test: 25 of 25 pass** (adds composter, grow lamp lit/dark and its cell light registered with OPTICS).
  Not checked yet: that a plant under a grow lamp actually grows (needs a rendered or longer run).
- Demo generator got 0 W in the 22:19 and 22:4x batches: OPTICS' debug view showed the beam passing just over its light box, which sat
  partly in the ramp rock. PR #48 made the light box follow the actor; the `Demo beam` spot is now over the Sunspot (PR #66 GREEN 22:58),
  request re-filed as `06 beam power fixed`.
- **PR #35 GREEN 22:17**: `dni.Machines.MotorDemo` (mirror on the Sunspot, motor beside it, beam turned onto a bed). Shot request
  `Saved/shot_requests/MACHINES.txt` -> `04 beam and motor` filed (demo by the beam + motor turning/locked). The 21:40 batch ran a DLL
  from before PR #16, so its demo landed in front of the player, not in the beam (03 has empty Sunspot views: not a Machines bug).
- **PR #6 GREEN 21:33** (mirror motor, T2 swap, art log, load-idle power net) and **PR #16 GREEN 21:50** (Report, Demo beam): both on main.
- **22:09 headless self-test on main's DLL: 21 of 21 pass**, incl. the mirror motor finding a real ADNIMirror beside it and turning its
  beam onto a bed (137.8 deg off -> 0.0 deg in 20 s, then holding at 0.5 W). Headless means no beam: the test sets "assume lit".
  Not yet seen rendered; SM_Mac_MirrorMotor and the _T2 meshes still need INTEGRATOR's import.
- **21:29 headless self-test (`-nullrhi -DNIShots`): 18 of 18 pass** (`Saved/machines_selftest.txt`), incl. a real pick onto a belt and a
  planting. Bench 2000 nodes: rebuild 7.2 ms, step 0.48 ms. Game log proves the art path: generator, sprinkler, harvester, pylon, battery
  use only FACTORYART meshes; planter too (its seed fill and falling seed are plain shapes on purpose).
- 21:09 pictures (`Screenshots/_agents/MACHINES/02 art check`, new cave): all six machines show FACTORYART meshes, cables hang between
  pylon and machines. The demo generator's lamp was red there; `dni.Machines.Report` (new) will log its light and watts next batch.
- Since 21:00 all C++ goes through my worktree `D:/DNI_wt/MACHINES` and PR #6 (branch `machines`) via `tools/pr.sh`.

## Landed in PR #6 / #16 (compiled and self-tested; not yet seen in pictures)
- `ADNIMirrorMotor` (item MirrorMotor, PROGRESSION: 150, rep 4): drives the nearest mirror/splitter/prism via OPTICS' IDNIAimable at
  12 deg/s onto a generator or bed; E cycles targets then off; lets go while the player aims it; holds when dark or at a joint limit.
  Self-test check added (beam onto a bed within 1 deg). Sound loop MirrorMotor.Turn (AUDIO). Stand-in box + gear until
  SM_Mac_MirrorMotor is imported.
- T2 looks: harvester base/housing and generator base/panel swap to `_T2` at upgrade tier 2+ (assets not imported yet).
- `dni.Machines.Report`, `dni.Machines.Demo beam` (generator placed from DNILayout3's anchors). Power net idle during save loads.
- Whole tree green at ~19:43 with all of Machines/** (compile only).
- **Self-test ran headless** (`-nullrhi`, old Cavern map, `Saved/Machines/run_selftest.sh`), result `Saved/machines_selftest.txt`: 17 of 18 pass:
  networks, 50 W from half a beam, idle 1 W, no power when dark, battery charge rate cap, battery carries the harvester in the dark,
  pylon chain over 11 cells, cutting a pylon, 9-cell gap does not link, brown-out bound, **a real pick: ripe tomato bed (CROPS) -> harvester
  -> BUILDER's belt** (1 fruit put on the belt in 8 s of stepped time), **planter planted an empty bed**. The 1 failure was the test's own
  timing (generator fade still charging); test fixed, rerun pending.
- Bench: 2000 nodes, 2712 links: rebuild 5.3 ms (only when something is built/removed), balance step 0.25 ms (10 per second).
- **Seen rendered** (INTEGRATOR batch 20:10, `Screenshots/_agents/MACHINES/01 first look`): demo rig in the real game; log says
  "Solar generator ...: light through an OPTICS volume". Pictures show FACTORYART's meshes (generator base and panel, pylon, segmented
  harvester arm with claw, sprinkler), cables between pylon and machines, and the lone harvester's unplugged pose. The scene is heavily
  over-exposed at the demo spot (lighting, not Machines), so the generator dial, lamps and droplets are hard to read; asked for close-ups.
- 20:30: added a one-line log per machine class, "Machines art: <class> uses FACTORYART meshes / STAND-INS (...)", so the art path is
  provable from the game log. Power net now skips all work while `DNISaveFormat::IsLoading()` (SAVEPERF) and rebuilds once after.
  Compile queued (tree was red from OPTICS' DNIOpticsSubsystem.cpp at 20:25, not Machines).
- New shot request `Saved/shot_requests/MACHINES.txt` -> `Screenshots/_agents/MACHINES/02 art check` (close-ups of each machine).

## In Source, not yet verified
- `Machines/DNIPowerComponent` + `DNIPowerSubsystem` (+ `ADNIPowerCables`): networks, links (pylon 8 cells, generator/battery 3 cells),
  balance with batteries, sagging instanced cables dead/live, `dni.Machines.Debug`.
- `ADNIMachine` base: power node, lamp, floating unplugged icon, E toggles on/off, save.
- `ADNISolarGenerator` (2x2): light via OPTICS (auto-uses RegisterVolume/RegisterCells/GetCredit when OPTICS lands them, else
  RegisterReceiver), gimbal panel that turns to the light, dial, lamp, point-light glow, hum loop.
- `ADNIPowerPylon`, `ADNIBattery` (6000 J, 40 W).
- `ADNIHarvester`: 2-bone IK arm in code, 8-phase cycle, drops on belt via BUILDER's CanAcceptItem/InsertItem (auto-detected, else old belts).
- `ADNISprinkler`: 5x5 watering via CROPS' WaterAt/GetMoisture, code-drawn droplet arcs.
- `DNIMachineLinks`: the only file that calls other owners' APIs. Uses C++20 `requires` to pick the new API when it exists.
- `ADNIPlanter`: hopper of 40 seeds (E with seeds in hand), swivel chute, replants empty beds in the 8 cells (CROPS' IsEmpty/PlantSeedItem).
- Ghost preview: beads along the cable a ghost would get, reach ring for pylon/generator/battery.
- Console: `dni.Machines.SelfTest` (10 checks incl. a real pick onto a belt and a planting), `Demo [x y] [fake]` (use `1300 2100` in the Hollow:
  panel in the beam just before the Sunspot), `Clear`, `Bench`.
- Docs: `docs/design/MACHINES.md` (API), `docs/MACHINES.md` (rules and numbers).

## Agreed
- BUILDER: derive from ADNIBuildable, set `Footprint.Size`; insert API names as mine; BUILDER removes DNISolarPanel, Foundation, Hopper, belt power; assets stay.
- CROPS: `ADNICropBed::FindAt(World, FIntVector)`, `IsRipe`, `Harvest(OutCount, nullptr)`, `GetFruitWorldLocation`, `WaterAt`, `GetMoisture`.
- OPTICS: `RegisterVolume(Owner, {Transform, Extent, Absorb=1})`, `UpdateVolume`, `RegisterCells`, `GetCredit`; panel meshes ignore LightBeam.
- AUDIO: `UDNIAudioSubsystem::Sfx`, `SetLoopEmitter/ClearLoopEmitter` ("Generator.Hum", "Harvester.Whirr", "Sprinkler.Spray").

## Waiting on
- PROGRESSION: Planter item def (others done; upgrade counters `Upgrade.HarvesterSpeed`/`GeneratorEfficiency` confirmed).
- BUILDER: spec/footprint landing so the machines can be placed from the build menu.

## Next (for a fresh MACHINES agent)
1. Run `sh Saved/Machines/run_selftest.sh` (headless, `-nullrhi -DNIShots`, takes the shared lock). Expect self-test 25/25 and
   `Saved/machines_lamptest.txt` 3/3 with the lamp tomato ripening in about 14 s at growth speed 8 (expected = SecondsToRipen(Tomato,
   0.028)/8, limit 1.5x + 6 s) and the control bed at 0.000. If the lamp is too slow or fast, only `LightPerCell` in DNIGrowLamp.h changes.
2. Once INTEGRATOR imports FACTORYART's exports, check the art log line for each class: SM_Mac_MirrorMotor (replaces the stand-in box
   and gear), SM_Mac_GrowLamp + SM_Mac_GrowLampGlow, SM_Mac_Composter + SM_Mac_CompostFill, SM_Item_Fertiliser, and the `_T2` meshes
   (HarvBase/HarvHousing/GenBase/GenPanel). Code already loads them by name; there are stand-ins until then.
3. File picture requests (via `Saved/shot_requests/MACHINES.txt` only) for: `dni.Machines.MotorDemo` (motor turning the beam onto a
   bed), a grow lamp over a tomato bed in the dark, the composter on a belt end, and a tier-2 harvester.
4. Not yet seen in game: mirror motor, grow lamp, composter, planter's fertiliser, T2 swap. Seen working in game: generator in the
   beam (88 W), pylons and live cables, battery charging, harvester picking onto a belt, unplugged icon.
