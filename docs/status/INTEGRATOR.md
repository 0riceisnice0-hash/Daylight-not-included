# INTEGRATOR status (Beta 2, 15 Dec, 19:40)

## Build health
| Time | Compile | Snapshot | Note |
|---|---|---|---|
| ~18:55 | RED | - | Unity-file collisions exposed when the folder became a git repo (adaptive unity changed). Not role 1's edits. |
| ~19:00 | GREEN | 3a40818 | `bUseUnity = false`. Role 1's 00:52 Optics edits compile (compile only, not run in game). |
| 19:07-now | RED (rolling) | - | In turn: UI (SDNIHudLayer, DNIHUD), BUILDER (Body shadowing; reverted by owner), OPTICS (base reverted under them; fixed), HOME (narrowing), CROPS (DNICropBed Footprint, waits on BUILDER base), PROGRESSION (DNIStorySubsystem), UI (SDNISettingsMenu.cpp:206). |

## Tools I run (all in tools/)
- `health.sh`: compile under the lock into my own log; green -> git snapshot; red -> files, owners, minutes red; `health.sh restore` (keeps copies in docs/pending/restored/). Also runs PROGRESSION's `econ_sim.py --check`.
- `health_watch.sh`: passive; one line per finished compile by anybody (Monitor). Tags green_build greens (not snapshot states).
- `green_build.sh [cmd]`: runnable DLL with broken files held back from HEAD (up to 3 rounds), owners' copies put back (fresh timestamp; conflicts kept), then runs cmd under the same lock. Report `Saved/green_build.txt`.
- `level_build.sh`: level only. Only INTEGRATOR runs level builds (build_level.bat skips without DNI_LEVEL_OK).
- `lock.sh`: FIFO ticket queue `Saved/.ue_queue`, `DNI_LOCK_PRIORITY=1`, re-entrant with DNI_LOCK_HELD.
- `compile.bat` + `compile_fp.py`: no source change since the last finished compile -> that result at once (coalesces duplicate compiles).
- `run_game.ps1`/`shots.sh`/`playtest.sh`: `DNI_MAP` for trial maps (passes -DNIMap to the game; SAVEPERF reads it). `DNI_PLAYTEST=b2` for the Beta 2 route.
- `milestone.sh`: Beta 2 views in `milestone_shots_b2.txt` (used once Art/export/cave3/LIVE exists).

## Level pipeline
- build_level.py: Beta 2 areas need only a manifest; `Art/<area>/ue_import.py` hook; `Art/export/*/icons/T_Icon_*.png` -> /Game/UI (UI);
  cave3 LIVE switch drops the old caves; WORLD's `level_world.place(ctx)`; trial mode (DNI_MAP or DNI_CAVE3=1) never deletes the shipped map's meshes.
- First combined Hollow_Try build: queued with priority at 19:37 (green_build -> level_build -> WORLD's Art/cave3/shots.txt). Log `Saved/hollow_try_run.txt`.
  Then every ~40 min; message WORLD, HOME, FACTORYART, CROPS, LOOK, AUDIO after each.

## Beta 2 scripted playthrough (`Source/DNI/Testing/DNIPlaytestBeta2.cpp`, `-DNIPlaytest -DNIBeta2`)
Written, not yet compiled clean or run: start view and Perfect Mirror, beds in the green box (B menu), plant, water + spring refill,
hand mirror from the Sunspot until ripe, pick, sell at the chute, buy the Mirror at the lift, place it in the Sunspot, aim mode (RMB precision),
grows unattended; PROGRESSION's tutorial step ids checked (t01_look .. t12_auto). Pacing times logged (t_first_bed_lit etc.).
Next steps to add as they land: splitter + more beds, belts to the chute (drag/L path), generator + harvester, diffuser on scaffold, prism, upgrade.
Old Beta 1 line test (-DNILineTest) retired with the old factory.

## Waiting on
- A green moment to snapshot (BUILDER reported a green landing ~19:30 under the lock; I have not seen it myself).
- BUILDER's next landing (belts, sell chute, drag placement) for the belt steps; MACHINES for generator/harvester steps.
