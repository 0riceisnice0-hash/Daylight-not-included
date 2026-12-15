# MACHINES status (Beta 2, 15 Dec)

## Done and verified
- 19:21: all Machines .cpp files compiled with zero diagnostics (checked the per-file .sarif). The whole build was red from HOME
  (DNIHomeCritters narrowing) and OPTICS (DNILens shadowing), not from Machines. Nothing run in engine yet.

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
- PROGRESSION: item defs for SolarGenerator, PowerPylon, Battery, Harvester, Sprinkler; how upgrades are read (assumed counter `Upgrade.<Name>`).
- FACTORYART: `SM_Mac_*` meshes (engine-shape stand-ins until then).
- BUILDER: spec/footprint landing so the machines can be placed from the build menu.

## Next
1. Compile clean, run `dni.Machines.SelfTest` headless, fix.
2. Pictures: demo rig with a generator in the beam powering a harvester picking onto a belt.
3. Planter (stretch), ghost cable preview for BUILDER, polish.
