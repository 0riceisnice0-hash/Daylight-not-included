# Daylight Not Included: team contract for Beta 2 (day 2, 15 Dec 2026)

This file replaces CONTRACT_V2 for **who owns what and how we work**. CONTRACT_V2's technical rules still hold where this file does not
change them: axes, FBX conventions, IDNISaveable, IDNIInteractable, "one solver, one truth", money never lost, and "no button that does nothing".
- **What we build:** `docs/BETA2_DESIGN.md`.
- **What the user said:** `docs/transcripts/2026-12-15/user_brief_beta2.md` (it wins over everything).
- **Background:** `CLAUDE.md`, `docs/HANDOVER.md`, and `docs/status/ROLE_1..5.md` (yesterday's roles, with useful facts about the existing code).

## The team: one lead and 14 agents
The lead (main session) orchestrates, decides, keeps the plan, and talks to the user. Addresses for SendMessage are in `docs/TEAM.md`.

| Name | Model | Owns (only the owner edits these) |
|---|---|---|
| **OPTICS** | Opus | `Source/DNI/Optics/**` (solver, sun source, hand mirror, mirror, splitter, prism, diffuser, lens, beam visuals, **aim mode** component and camera, beam preview, debug views), except DNILightingRig. `docs/OPTICS.md` |
| **BUILDER** | Opus | `Source/DNI/Factory/**`: grid and occupancy map, placement and ghost, drag-build, undo, pick-up, conveyors (ramps, bridges, auto supports), belt items, mergers, splitters, crates, **sell chute**, lift and shop logic, scaffolds, platforms, stairs, decor buildable classes. `docs/FACTORY.md` |
| **MACHINES** | Opus | `Source/DNI/Machines/**` (new): power network, solar generator, pylons and cables, battery, harvester ("grabber"), sprinkler. `docs/MACHINES.md` |
| **INTEGRATOR** | Opus | Build health and releases: `Source/DNI/Testing/**`, `Source/DNI/DNI.Build.cs`, `DNI.cpp`, `Core/DNIGame.h`, `Core/DNITypes.*`, `Config/**`, `tools/**` (except files owned below), packaging, `Builds/Beta 2`, numbered milestone folders in `Screenshots/`, git snapshots |
| **WORLD** | Sonnet | The new cave: `Art/cave3/**`, `Art/export/cave3/**`, `Source/DNI/Core/DNILayout3.h` (anchors, buildable mask, no-build zones), `tools/level_world.py` (the level-placement part, called by build_level.py) |
| **LOOK** | Sonnet | Lighting and mood: `Optics/DNILightingRig.*`, `tools/materials_light.py`, `Art/textures/**`, `Art/fx/**`, post-process, beam and patch *materials*, dust, fireflies, glare, cozy colour grade. `docs/LIGHTING.md` |
| **PLAYER** | Sonnet | `Source/DNI/Player/**` except DNIHUD: movement, input and keys, held tools, hotbar logic, interact, crouch, build-mode input (calls BUILDER), E for aim mode (calls OPTICS), first-person body hookup. `Art/tools/**` |
| **CROPS** | Sonnet | `Source/DNI/Crops/**`: crop types, growth, water, the crop bed as a grid buildable (derives from BUILDER's base), plant visuals, markers. `Art/crops/**` |
| **UI** | Sonnet | `Player/DNIHUD.*`, `Story/SDNI*.*`, `Story/DNIUIStyle.*`, `Settings/SDNISettingsMenu.*`, `Story/DNIMenuStage.*`, `Story/DNIFarmer*.*`, `Story/DNIAppearance.*`, `Content/UI`, `Content/Fonts`, `Art/character/**`. Every screen: build menu, shop, upgrades, goals panel, aim-mode HUD, notifications, main menu, pause, tooltips |
| **PROGRESSION** | Sonnet | `Story/DNIStorySubsystem.*`, `Story/DNIStoryData.*`, `Story/DNINoticeBoard.*`, new `Story/DNITutorial.*` and `Story/DNIUpgrades.*`, `Content/Story/story.json`, **`Core/DNIGame.cpp` (item table, prices, unlocks)**, `tools/econ_sim.py`, `docs/ECONOMY.md` |
| **FACTORYART** | Sonnet | Meshes and materials for everything buildable: belts (straight, turn, ramp, support), crop bed tiles (with merge pieces), harvester arm, generator, pylon, battery, sprinkler, scaffold, platform, stairs, mirror, splitter, prism, diffuser, lens, decor items. `Art/factory3/**`, `Art/export/factory3/**` |
| **HOME** | Sonnet | Home and set dressing: the hut and its furniture, bed, stove, workbench, board, mailbox, spring basin, lift and its shaft top, sell chute model, the **Perfect Mirror** and the outside portal (sky, town roofs), wall dressing (moss, roots, glowcaps, crystal veins), the cave cat. `Art/home/**`, `Art/export/home/**` |
| **AUDIO** | Sonnet | `Source/DNI/Audio/**` (new: a sound and music subsystem with `PlaySfx(Name, Location)`), `Art/audio/**`, `Content/Sounds/**`. Every action has a sound; cozy music loop; cave ambience |
| **SAVEPERF** | Sonnet | `Source/DNI/Save/**`, `Source/DNI/Settings/**` (except SDNISettingsMenu), `docs/PERFORMANCE.md`. Save format v3 for the grid world, frame rate, PSO cache, load time, scalability. Config rendering edits go through INTEGRATOR |

- **Need something in someone else's area?** Message the owner with exactly what you need: a function, a mesh, a socket, a number.
  Do not edit their files. If an owner is gone or silent for more than 30 minutes and you are blocked, tell the lead.
- Each owner writes **one interface note**, `docs/design/<NAME>.md`, within the first hour. It says what it provides (class names, functions,
  sockets, sizes) and what it needs from others. Update it as things change. Read the notes of the people you depend on.
- New source folders (Machines, Audio) need nothing in Build.cs (one module). Tell INTEGRATOR anyway.

## Shared rules
- **Grid:** cells of 100 cm and levels of 100 cm. BUILDER's `UDNIGridSubsystem` (or the existing BuildSubsystem, BUILDER's choice) is the only
  occupancy truth. Everything buildable derives from BUILDER's buildable base and declares its footprint.
  - **Mesh origins** sit at the footprint's bottom centre. A 1 x 1 is 100 x 100 x up to 100 per level.
  - **Belt surface height** is 30 cm above the level's floor. The harvester drops items at this height. FACTORYART, BUILDER and MACHINES agree
    on it in `docs/design/FACTORYART.md`.
- **Light:** any receiver (crop, generator, diffuser) gets light only through OPTICS' solver API: one call that registers a receiver volume and
  reads its credited power. Nobody else traces light.
- **Power:** machines get power only through MACHINES' network API.
- **Sounds:** everyone calls AUDIO's `PlaySfx("Name", Location)`. Ask AUDIO for a name; AUDIO makes the sound.
- **Items and prices:** only PROGRESSION edits `Core/DNIGame.cpp`. Ask PROGRESSION for an item definition.
- **Saving:** everything the player changes implements IDNISaveable. SAVEPERF owns the format. Old Beta 1 saves need not load into the new cave.
  They must not crash the game: offer "New farm" with a kind message.

## Building and running
- **Compile only with `sh tools/compile_locked.sh`** (it waits for the shared lock). Batch your changes, compile, then read `Saved/compile.log`.
- **Never leave the tree broken.** If your change breaks the compile, fix it or take it back within 15 minutes. Land headers with working stubs
  first, so others can build against them.
  - If the build breaks in someone else's file, tell them and INTEGRATOR, then carry on.
- **Anyone may run the editor, level build, game or tests**, always through the shared lock (`tools/lock.sh`, `tools/rebuild.sh`, `tools/shots.sh`,
  `tools/playtest.sh`, `tools/run_game.ps1`).
  - Hold the lock for as short a time as you can; others are queued.
  - Off-screen or windowed. Never grab the user's mouse or screen. Never close a process you did not start.
  - Wait while the user plays (`tools/user_playing.sh`).
- **Heavy Blender jobs** (a sculpt or a big bake, over about 3 GB) take `tools/blender_lock.sh` (`take_blender_lock NAME`).
  Run Blender at below-normal priority. Small exports need no lock.
- Level content: `tools/build_level.py` (INTEGRATOR) imports `Art/export/*` areas. WORLD's placement code lives in `tools/level_world.py`.
  New export areas (`cave3`, `factory3`, `home`, `crops`, `audio`, `fx`) need INTEGRATOR to add them once; ask early.
- **Snapshots:** the folder is a local git repository (no remote; it is a safety net). Only INTEGRATOR commits, after each green compile.
  Others never run git commands that change anything. Read-only `git diff` and `git log` are fine.
- **Memory:** 32 GB RAM. The editor plus a compile plus Blender is tight. Do not run two editors.

## Pictures
- Every agent proves visible work with in-engine pictures. Put them in `Screenshots/_agents/<NAME>/` with plain names
  (`belt ramp over belt - 1.png`).
- INTEGRATOR makes the numbered milestone folders (`Screenshots/06 - ...`), never edits pictures, never deletes old folders.

## Honesty
Say what ran and how, and what did not run. "Compiled" is not "worked in game". "Scripted input" is not "a person played it".
Never claim a picture shows something it does not.

## Status and hand-over
Keep `docs/status/<NAME>.md` current, and rewrite it at least every hour. It says:
- what is done and verified (and how);
- what is in Source but unverified;
- what is next;
- what you are waiting on.
If the session ends, this file is how the next agent continues.

## Pace and stop rule
**Beta 2 is not a demo.** It is the first build of a finished game, aimed at 20 great minutes.
- Work continuously. When your list is done, polish, add features from the design that fit your area, and propose more (to the lead).
- Do not stop until the lead says Beta 2 has shipped, or you are truly blocked. If blocked, write your status file, message the lead and say
  exactly what you are waiting on.
