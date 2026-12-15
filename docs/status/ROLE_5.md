# Role 5 status: integration, performance and playtesting (end of day 15 Dec, about 00:55)

## State right now
- Source compiles. The last compile and level build (15 Dec 00:50, `sh tools/rebuild.sh`) succeeded. It includes role 3's `factory_beta2` and `factory_menu_scale` patches. Level: 53 cave tiles, 23 props, no problems.
- No job of mine is running. `Saved/.ue_lock` is released.
- The user's `Builds/Beta 1` game was still open (PIDs 25232 and 6260). I did not touch it.
- `Builds/Beta 1` is the current release: package of 15 Dec 00:20, with the full packaged playthrough passed.
- `Builds/_staging` holds that same candidate.

## Done and verified
- **Save fix.** Closing the window no longer writes a save without the bag and player. This was the cause of the user's save shrinking from 2042 to 1491 bytes.
  - The save is written on `OnCloseRequested`.
  - `WriteWorld` refuses to write without a pawn, inventory or FarmState.
  - `.old` is kept only if it is complete, and `ReadSlot` prefers whole copies.
  - Proven in the editor and in the package:
    - window close, then Continue: 17 of 17 lines back, 0 cm off;
    - quit to desktop, then Continue: 17 of 17;
    - the damaged pair loads the good copy (1560 s).
- **Beta 1 released** (farmer, jog, sun and glare, notes, save fix). Contents:
  - README: `docs/beta_readme/1.txt`.
  - Pictures: `Screenshots/05 - Beta 1 - farmer, sun and glare`.
  - Evidence: `Saved/Shots_farmer` and `Saved/Shots_play`.
  - Frame rates: `Saved/Perf/Perf_2026.12.15-00.36.25.json`, also in `docs/PERFORMANCE.md`.
- **Frame rates, Beta 1 package** (4K output, off-screen):

  | Preset | Avg fps | 1% low |
  |---|---|---|
  | Low | 88 | 48 |
  | Medium | 111 | 63 |
  | High | 66 | 10 |
  | Epic | 33 | 3 |

  The High and Epic stutter comes from one view, `lookout_side`: worst frame 145 ms on High and 447 ms on Epic, with RHI time jumping. The cause is NOT yet proven.
- **Role 2's harvest run 1** (`-DNIHarvest=1`) passed: first ripe at 41 s, all three at 118 s, 60 coins at 138 s. Already sent to role 2.
- **Role 4's farmer round 1** compiled and imported. Its pictures are NOT taken yet.
- **Role 3's patches:**
  - `dni.Factory.Bench 1000` result is in `Saved/factory_bench.txt`: belts 984, items 1968 to 1640, panels 82, building 331 ms, connections 1.43 ms per change, movement 0.047 ms a frame (worst 0.84), whole factory tick 0.739 ms a frame.
  - `dni.Factory.SelfTest` **CRASHED** (null access) at `Source/DNI/Factory/DNIFactorySelfTest.cpp:295`. There, `Cast<IDNISaveable>(Entry.Get())` is null in the save loop of `TestLine`.
    - Just before the crash the log says "Build: 2 things no longer fit the cave and were handed back". So the new fit check probably removed parts the test had made, and `R.Made` then holds dead entries.
    - Evidence: `Saved/factory_selftest_crash.txt` and the full log `Saved/factory_selftest_crash_full.log`.
    - **Not yet sent to role 3** (`a200d6fdf35e6836e`). Players cannot reach this code, so the source is left as is (it compiles). To undo role 3's patches: `docs/pending/role5_scratch/beta2/backup_004642`.

## In the source but not run
- `Source/DNI/Testing/DNIPlaytestLine.cpp` (`-DNILineTest`): role 3's belt line test, steps 2 to 10. It compiles. It was written against the factory code from before role 3's patches, so check it against their new API (and the fit check above) before the first run.
- `Source/DNI/Testing/DNIPlaytestHarvest.cpp` `-DNIHarvest=2`: role 2's notes, sloppy aim and stays-wet checks. Results go to `Saved/Shots_harvest2`.
- `DNIPerfRunner`:
  - `-DNIPerfPresets=2,2` (presets in a chosen order);
  - `[Perf] hitch` log lines (preset, view, time, and game, render, RHI and GPU times).
- `tools/shots_round.sh` with `shots_round_farmer.txt` and `shots_round_can.txt`: role 4's round 1 pictures.

## Beta 1.1 plan (from docs/FEEDBACK_BETA1.md; that file wins)
1. **Beam accuracy proof. Top priority, my part.** Add a harness mode (suggested `-DNIBeamProof`) that sets these up in turn:
   - the hand mirror at about 5 angles;
   - the mount at about 6 yaw and pitch pairs, including a line of crops.

   For each setup, log a table and take a picture:
   - the solver segments (`UDNIOpticsSubsystem::GetLastSegments()`: Start, End, bHit, HitActor, Bounce);
   - the beam visuals' leg ends (`ADNIBeamVisuals` FLeg Origin, Axis and Length; this needs a test accessor from role 1);
   - the expected mirror law, `R = D - 2(D.N)N`, from `ADNIMirror::GetFacing()` and the incoming direction;
   - which plants `GetReceivedLight` credits, compared with the plants the drawn patch covers.

   Report the angle error between the drawn and the solved beam, the landing distance error in cm, and credited versus covered plants. Role 2 adds the console debug view that draws solver rays. Pictures go with and without that view.
2. **Start times.** Time the package start (process start to the first playable frame; log `[Perf] ready`) cold (after a reboot, or with the DerivedDataCache and PSO caches cleared) and warm. Then build a PSO cache (bundled pipeline cache: `-logPSO` run, then `ShaderPipelineCacheTools expand`), and measure again. The same work should remove the first-sight hitches. After that, do a traced High run (`-trace=default,frame,cpu,gpu,loadtime,file -statnamedevents`; the old command is in the section below) to name the `lookout_side` stutter: shader compiles, streaming, the beam, or Lumen.
3. Take role 4's round pictures and iterate the dressing room (dimmer; title "Your farmer"; new panel), plus the pour hand. Then harvest run 2.
4. Land the other roles' 1.1 items as they arrive:
   - role 2: aim preview, nudge with hold E, smooth growth, dig up, soil dries on harvest, smaller can, crouch;
   - role 1: glare clears within 0.3 s;
   - roles 3 and 4: the order counter.
   - Add a playtest step or picture for each.
5. Package: `bash tools/beta.sh 1.1`. This needs `docs/beta_readme/1.1.txt`, the full playthrough passed, and frame rates. Then `bash tools/beta.sh 1.1 release` copies it to `Builds/Beta 1.1`. Then add a milestone screenshot folder, and update `docs/PLAYTEST.md` and `docs/PERFORMANCE.md`.

## After 1.1, in order
1. Role 3's build menu and role 4's `ui_beta2`. Role 4 is waiting for my word.
2. Fix the self-test, then the belt line test (`-DNILineTest`, `Art/factory/LINE_TEST.md`).
3. Role 1 stage 2 (mirrors), with `DefaultScalability.ini` `[ReflectionQuality@0..3]` settings:
   - `dni.Mirror.Size` 384/512/768/1024;
   - `dni.Mirror.Every` 2/1/1/1;
   - `dni.Mirror.Range` 900/1200/1400/1800.
4. The new cave: remove `cave_beta2` from `NOT_LIVE` in `tools/build_level.py`, then tell the lead. In the same step:
   - remove `place_class("DNIFootbridge")` from `build_level.py`;
   - remove `LedgeOpened` from `Describe()` in `DNIPlaytestRunner.cpp`;
   - add `UDNIBuildSubsystem::SettleAfterLoad(Player)` at the end of `DNISaveFormat::ReadWorld`, after the SaveStates and before the player is placed.

   The lead edits `DNILayout2.h` and lands role 3's `factory_newcave.patch` together with this. Then write new playthrough routes.
5. Tell role 1 that the package is done and they may run the big sculpt. **Not yet sent.** Role 1's pictures are already taken in `Saved/Shots_play` but not yet sent.

## Commands (run from the project folder, in Git Bash)
- **Rules:** take the lock (`tools/lock.sh`) for anything that runs the editor. Rendering tests must wait while the user plays (`tools/user_playing.sh`: `user_playing`, `wait_for_user`). Never stop a process I did not start.
- **Compile:**
  - `sh tools/compile_locked.sh`;
  - compile plus level build: `sh tools/rebuild.sh`. Logs go to `Saved/compile.log` and `Saved/level.log`; the result goes to `Saved/build_level.json`.
- **Playthrough:** `sh tools/playtest.sh` (the editor build; a package with `-Exe`, see `beta.sh`). It includes the window-close and quit runs, then Continue. The report is in `Saved/Playtest/report.json`.
- **Pictures:**
  - `sh tools/shots.sh <list.txt>`;
  - role 4's rounds: `bash tools/shots_round.sh` (output in `Saved/Shots_round_HHMM`);
  - milestone pictures: `tools/milestone.sh`.
- **Frame rates:** `powershell -File tools/run_game.ps1 -GameArgs "-DNIPerf -DNIPerfSeconds=6 [-DNIPerfPresets=2,2] -DNITestSaves" [-Exe <package exe>] -Width 3840 -Height 2160`. Results go to `Saved/Perf/*.json`.
- **Factory checks** (headless; safe while the user plays):
  - `sh tools/selftest.sh` writes `Saved/factory_selftest.txt`;
  - `sh tools/bench.sh` writes `Saved/factory_bench.txt`.
- **Harness modes:** `-DNIPlaytest`, `-DNIAfterClose`, `-DNILastStart`, `-DNIHarvest=1|2`, `-DNILineTest`, `-DNIShots=<list>`, `-DNIPerf`.
- **Packaging:** `bash tools/beta.sh <N>` packages Development and runs the playthrough on the package. It writes `Saved/beta_passed.txt`. Then `bash tools/beta.sh <N> release` copies the package to `Builds/Beta N` with `docs/beta_readme/<N>.txt`. Never write to `Builds/Early Beta`.
- **Level areas:** `NOT_LIVE` (env `DNI_NOT_LIVE`, default `cave_beta2`) keeps unfinished areas out. An `IMPORT_HOLD` file or `DNI_HOLD` keeps an area's existing import.

## Known problems, most noticeable first
1. The beam does not visibly match where the light goes (user feedback #1). Not measured yet.
2. Stutter on High and Epic at the lookout (1% lows of 10 and 3 fps). Cause not proven.
3. Slow loading. Not measured yet.
4. Dressing room: the farmer looks washed out, the hat is cut off, and the screen is too bright. The pour hand floats above the can.
5. The factory self-test crashes (not reachable by players).
6. The farmer cannot fade: "no DitherTemporalAA" (import warning).

## Scratch kept
`docs/pending/role5_scratch/`; see `WHAT_THIS_IS.txt` there.
