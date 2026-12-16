# INTEGRATOR status (Beta 2, 15 Dec, 23:59)

## Build health
| Time | Compile | Snapshot | Note |
|---|---|---|---|
| ~18:55 | RED | - | Unity-file collisions exposed when the folder became a git repo (adaptive unity changed). Not role 1's edits. |
| ~19:00 | GREEN | 3a40818 | `bUseUnity = false`. Role 1's 00:52 Optics edits compile (compile only, not run in game). |
| 19:07-19:37 | RED (rolling) | - | In turn: UI (SDNIHudLayer, DNIHUD), BUILDER (Body shadowing; reverted by owner), OPTICS (base reverted under them; fixed), HOME (narrowing), CROPS (DNICropBed Footprint, waits on BUILDER base), PROGRESSION (DNIStorySubsystem), UI (SDNISettingsMenu.cpp:206). |
| 19:37 / 19:43 / 19:56 | GREEN | 2c17c1a / db7a90f / d77d8ea | each verified: tree unchanged since that compile. Watcher now auto-snapshots such greens. |
| 19:50 | RED | - | PLAYER DNICharacter.cpp (story subsystem on game instance); fixed in minutes. |
| 20:00 | GREEN | - | BUILDER factory landing; tree moved on before it could be verified. |

## 21:25: new process (docs/PROCESS_V4.md)
- The lead's merge train compiles and pushes green `main` to GitHub; my snapshot watcher is retired. My C++ (Testing/) goes via D:/DNI_wt/INTEGRATOR + tools/pr.sh.
- My job: play, repeat. `tools/combined.sh` = level build (Hollow_Try, all areas) + Beta 2 scripted playthrough + every `Saved/shot_requests/*.txt`, in ONE lock hold, after each train GREEN. Logs: Saved/combined_run.txt, Saved/b2_playtest_run.txt, Saved/shot_requests/run_HHMM/.
- 21:00 cycle (new 38 m downhill cave, seed DLL): level build ok (0 problems); playthrough ran for the first time and failed all 11 steps
  (script used "Sign the deed", now "Start farming"; start view pitch -2 yaw -18: PLAYER fixed in a PR, WORLD set PlayerStartYaw/Pitch; game stopped by run_game's "user started playing" check, likely another agent's untagged game). 77 pictures delivered to 8 owners.
- My PR "integrator": playtest follows UI's labels (Start farming; Quit to menu then Quit). Pause menu no longer has "quit to desktop".
- Lessons: replace running scripts with write-new + mv; Saved/train/status.txt must stay shell-safe; MSYS_NO_PATHCONV breaks `cmd //c`.

## Play-repeat cycles (since 21:25)
| Cycle | DLL | Level | Playthrough (Beta 2 route) | Pictures |
|---|---|---|---|---|
| 2, 21:29 | c70e882 | ok | 11 of 11 failed: old "Sign the deed" label, start pose pitch -2 | 76 of 76; OPTICS frozen (game left paused) |
| 3, 21:50 | d45e2c6 | ok | Step 2 (start pose, Perfect Mirror, beam on Sunspot) PASSED; window close + save works; quit to desktop PASSED. Step 3 bed click places nothing (PLAYER: PressUse ignored build-menu items; fix in PR) -> rest knock-on | PLAYER 8, PROGRESSION 9; TutorialSelfTest PASSED 12/12 |
| 3b, 22:03 | 44141bf | - | - | LOOK EV sweep 8, OPTICS run3 26 (unfrozen) |
| 4, 22:10 | 01527fb | ok | 1-2 pass; 1 bed only; E on ripe tomato did nothing (PLAYER fixed); spring had no DripPool (WORLD/CROPS fixed); close/continue/quit chain PASSED first time | 80; Factory SelfTest 49/49 |
| 5, 22:31 | 7c086f6 | ok | pick + spring pass; chute had no E prompt (BUILDER aim box) | LOOK shaft (not visible yet) |
| 6, 22:42 | 425e9fa | - | sell passes; bed 2 off buildable floor (PROGRESSION moved cells to x 12); lift unreachable (my grid saw the yard deck; fixed) | MACHINES 05 (0 W) |
| 7, 22:57 | 6ba1e1e | ok | 1-5, 7, 8 pass; buy clicked first "Buy" (my bug; now #Buy.Mirror tag) | golden shaft visible (OPTICS run7), BUILDER Yard 15 |
| 8, 23:12 | b86bf7e | ok | buy pays; E before cage back reopened shop (my bug; wait for "Take the delivery") | MACHINES 06: generator Base blocked beam |
| 9, 23:27 | d1b8244 | ok | buy + delivery + place pass; glass 0.00 at (15,21); run stopped by a false "user playing" (headless agent test) -> filters now skip -unattended/-nullrhi | OPTICS #77: 100% of sun reaches floor/glass |
| 10, 23:38 | 653b7e1 | ok | Esc after placing paused the game (my bug, fixed) | MACHINES 07: generator 88 W, harvester picked 8 |
| 11, 23:50 | 3c79f0b | ok | ALL route steps reach t12_auto: Mirror at (14,21) gets 0.88, aimed Mirror lights bed 0.13, FirstAim. Left: hand mirror 0.05 (<0.06, OPTICS/PLAYER tuning); unattended-growth check fixed in my PR | TutorialSelfTest 12/12 every batch |
- Batch now runs `DNI.Screen none` + `dni.Optics.Unpause` before every request; combined.sh adds `dni.Story.TutorialSelfTest` each batch.
- Requests are consumed by each batch (moved to run_HHMM/): owners re-drop to re-run. `Saved/shot_requests/hold/` = parked until a DLL lands.
- My PR "integrator" (22:00): Beta 2 start kit is 30 coins, no old-cave start check, Continue no longer waits for the old Bed.
- playtest.sh: the day-1 damaged-save fixture is Beta 1 format (Beta 2 reads it as an old farm), so the b2 route skips it; needs a v3 pair (SAVEPERF).

## Tools I run (all in tools/)
- `health.sh`: compile under the lock into my own log; green -> git snapshot; red -> files, owners, minutes red; `health.sh restore` (keeps copies in docs/pending/restored/). Also runs PROGRESSION's `econ_sim.py --check`.
- `health_watch.sh`: passive; one line per finished compile by anybody (Monitor). Tags green_build greens (not snapshot states).
- `green_build.sh [cmd]`: runnable DLL with broken files held back from HEAD (up to 3 rounds), owners' copies put back (fresh timestamp; conflicts kept), then runs cmd under the same lock. Report `Saved/green_build.txt`.
- `level_build.sh`: level only. Only INTEGRATOR runs level builds (build_level.bat skips without DNI_LEVEL_OK).
- `lock.sh`: FIFO ticket queue `Saved/.ue_queue`, `DNI_LOCK_PRIORITY=1`, re-entrant with DNI_LOCK_HELD.
- `compile.bat` + `compile_fp.py`: no source change since the last finished compile -> that result at once (coalesces duplicate compiles).
- `run_game.ps1`/`shots.sh`/`playtest.sh`: `DNI_MAP` for trial maps (passes -DNIMap to the game; SAVEPERF reads it). `DNI_PLAYTEST=b2` for the Beta 2 route.
- `shot_batch.sh`: ALL picture requests (`Saved/shot_requests/<NAME>.txt`, shots list + optional `out` line) in one game session; pictures routed to each owner's folder; game log kept. Agents no longer run shots.sh.
- `milestone.sh`: Beta 2 views in `milestone_shots_b2.txt` (used once Art/export/cave3/LIVE exists).

## Level pipeline
- build_level.py: Beta 2 areas need only a manifest; `Art/<area>/ue_import.py` hook; `Art/export/*/icons/T_Icon_*.png` -> /Game/UI (UI);
  cave3 LIVE switch drops the old caves; WORLD's `level_world.place(ctx)`; trial mode (DNI_MAP or DNI_CAVE3=1) never deletes the shipped map's meshes.
- Hollow_Try first built 19:54 (5th attempt). Fixed on the way: C++-held materials emptied -> editor assert (now skipped + reported); Git Bash rewrote /Game/... paths (fixed in build_level.py, run_game.ps1); engine-header errors attributed to the compiling file in green_build.
  WORLD pictures: Screenshots/_agents/WORLD/hollow_try 1955/. Seen: blocky ramp surface, old lift tower mid-floor (BUILDER fixed), home blown out (LOOK tuned), Perfect Mirror not readable.
  Then every ~40 min; message WORLD, HOME, FACTORYART, CROPS, LOOK, AUDIO after each.

## Beta 2 scripted playthrough (`Source/DNI/Testing/DNIPlaytestBeta2.cpp`, `-DNIPlaytest -DNIBeta2`)
Compiles (green since 19:37); NOT yet run: start view and Perfect Mirror, beds in the green box (B menu), plant, water + spring refill,
hand mirror from the Sunspot until ripe, pick, sell at the chute, buy the Mirror at the lift, place it in the Sunspot, aim mode (RMB precision),
grows unattended; PROGRESSION's tutorial step ids checked (t01_look .. t12_auto). Pacing times logged (t_first_bed_lit etc.).
Next steps to add as they land: splitter + more beds, belts to the chute (drag/L path), generator + harvester, diffuser on scaffold, prism, upgrade.
Old Beta 1 line test (-DNILineTest) retired with the old factory.

## Waiting on
- STOPPED at midnight (16 Dec 00:00) at a safe point: no INTEGRATOR run in progress, lock not mine, all my C++ pushed (branch integrator, 83d8b53; the unattended-growth fix awaits the train).
- To resume: after each train PUBLISH (Saved/train/published_head.txt), `DNI_LOCK_PRIORITY=1 bash tools/combined.sh > Saved/combined_run.txt 2>&1` (level build + Beta 2 playthrough + all Saved/shot_requests, ONE lock hold). Held requests: Saved/shot_requests/hold/ (release when the owner's PR is live).
- Beta 2 release steps still to do: frame rates (tools/bench.sh), close + quit tests (now green in playtest), `tools/beta.sh 2` packaging, then a packaged-build playthrough (`DNI_PLAYTEST=b2 sh tools/playtest.sh <exe>`), README docs/beta_readme/2.txt from PROGRESSION's 2_draft.txt (verify its 18 [check] marks). ASK THE LEAD before copying to Builds\Beta 2.
- Next: extend the Beta 2 route past t12_auto: belts to the chute, generator + harvester from the B menu, splitter, upgrades.
- Hand-mirror light 0.05 on the middle bed (OPTICS convex glass / PLAYER soil snap) - recheck.
- Scripted route timings (cycle 11): beds 27 s, first lit 56 s, harvest 160 s, sale 165 s, Mirror aimed 196 s (game time).
- Then: belts to the chute, generator + harvester steps; frame rates; tools/beta.sh 2; README from PROGRESSION's draft (18 [check] marks). Ask the lead before Builds\Beta 2.
