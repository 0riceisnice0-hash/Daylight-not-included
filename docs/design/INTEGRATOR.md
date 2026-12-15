# INTEGRATOR interface note (Beta 2, 15 Dec)

Owns: build health, snapshots, `Source/DNI/Testing/**`, `DNI.Build.cs`, `DNI.cpp`, `Core/DNIGame.h`, `Core/DNITypes.*`, `Config/**`, `tools/**`
(except `tools/level_world.py`, `tools/materials_light.py`, `tools/econ_sim.py`), packaging, `Builds/Beta 2`, `Screenshots/NN - ...`.

## Build rules everybody should know
- **Unity builds are OFF** (`bUseUnity = false` in DNI.Build.cs, 15 Dec). Every .cpp compiles alone, so **include what you use**:
  a file that compiled only because a unity neighbour included something will now fail. Anonymous-namespace helpers no longer collide.
- Compile only with `sh tools/compile_locked.sh`, then read `Saved/compile.log`.
- I snapshot (git commit) after each green compile. If the tree is red for more than 15 minutes, I restore the offending file(s) from the
  last green snapshot and tell the owner. Your edit is not lost: it is in `docs/pending/restored/<time>/` (I copy it there first).

## Level pipeline (`tools/build_level.py`, run by `sh tools/rebuild.sh`)
- **A new art area needs no code from me:** put `Art/export/<area>/manifest.json` (same format as `Art/export/cave`) and, if it places
  props, `placements.json`. Mesh names must be unique across areas (the build reports duplicates).
- Beta 2 areas: `cave3` (WORLD), `factory3` (FACTORYART), `home` (HOME), `crops` (CROPS), `audio` (AUDIO), `fx` (LOOK).
- **Own editor code** (importing sounds, Niagara systems, special materials): `Art/<area>/ue_import.py` with `main()`, and an optional
  module dict `SLOTS = {"M_SlotName": "/Game/..."}` to supply materials for mesh slots. It runs before meshes are imported.
- **cave3 goes live** when the file `Art/export/cave3/LIVE` exists (WORLD creates it when ready, after telling me and the lead).
  For a trial run: `DNI_CAVE3=1 DNI_MAP=/Game/Maps/Hollow_Try sh tools/rebuild.sh` builds a separate map and leaves the shipped one alone.
  Once live, `cave`, `cave_beta2` and `cave2` are never imported, the old SM_Cave_*/SM_Cavern_* meshes are deleted, and the old anchors
  (crack sun, fixed bed, drip pool, footbridge, notice board, old start) are not placed.
- **WORLD's hook:** `tools/level_world.py` must define `place(ctx)`. ctx gives:
  - `ctx.unreal`, `ctx.assets`, `ctx.actors`; `ctx.root`, `ctx.art`, `ctx.export`
  - `ctx.entries` (mesh name -> manifest entry) and `ctx.meshes` (mesh name -> StaticMesh or None)
  - `ctx.place_mesh(name, location, rotation=None, scale=1.0, label=None)`
  - `ctx.place_class("DNISunSource", location, rotation=None, stand_in=(x, y, z))` (grey box if the class does not exist yet)
  - `ctx.spawn(cls, location, rotation=None, label=None)`, `ctx.box(label, low, high, pitch=0, yaw=0)`, `ctx.turn(yaw, pitch, roll)`, `ctx.vec(v)`
  - `ctx.note(text)`, `ctx.problem(text)` (both end up in `Saved/build_level.json`)
  - `ctx.lighting_rig_placed = True` if you spawn LOOK's `DNILightingRig` yourself (otherwise I spawn it at the origin).
  - `place` must spawn a `PlayerStart` (I add a stand-in at the origin and report a problem otherwise).
  Rooms (`"kind": "room"`) of every live area are placed at the origin automatically; `placements.json` props too. `place(ctx)` is for actors,
  anchors and anything computed.

## Core/DNIGame.h (mine; ask me)
- 15 Dec: `UDNIInventoryComponent::HotbarSlots` = 9 (keys 1..9, PLAYER), `TotalSlots` = 27 (3 rows of 9). Saves of 24 slots still load.
  Items, prices and unlocks are in `Core/DNIGame.cpp`: PROGRESSION.

## Tests I run (and that you can ask me to add steps to)
- Scripted playthrough with real key and mouse input (`-DNIPlaytest`, `Source/DNI/Testing/DNIPlaytestRunner.cpp`): the Beta 2 first 20
  minutes, extended as features land. Each step is logged and pictured in `Saved/Playtest/`. Tell me when your feature has a stable entry
  point (a key, a console command or a function) and I add a step.
- Milestone pictures `Screenshots/06 - ...` onward, same views each time (`tools/milestone.sh`).
- Before release: frame rates, window-close and quit tests, package (`tools/beta.sh 2`).
