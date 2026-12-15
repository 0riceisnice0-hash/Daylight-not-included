# Handover at the end of day 1 (14-15 Dec 2026, about 01:00)

Written by the lead for the next session. Read `CLAUDE.md` first. Each role's own end-of-day state is in `docs/status/ROLE_N.md`
(written by the agents themselves as they stopped; if one is missing, that agent did not finish writing it, so check its transcript in
`docs/transcripts/2026-12-14/raw/subagents/`).

## Where the game is
- **v1** (first demo, one small cave, mirror grows tomatoes): done, played, frozen in `Archive/v1`. Launcher in `Builds`.
- **v2** is the real game, in this folder. One level `/Game/Maps/Cavern`, one C++ module `DNI`.
- **Beta 1** shipped to the user at about 00:37 on 15 Dec: `Builds\Beta 1\DaylightNotIncluded.exe` (Development package, 1.4 GB).
  The user played it and gave feedback (`docs/FEEDBACK_BETA1.md`). Its README lists what was tested.
- `Builds\Early Beta` is an older editor-run copy (opens through Unreal). It can be deleted once the user no longer wants it.
- `Builds\_staging` is role 5's packaging area.

### Beta 1 contains
Hand mirror, watering can (one click soaks a spot), 3 seeds, crop bed with 6 spots, 15 s growth, regrowing fruit, picking, selling at the
produce lift, orders from the village with bonuses, buying and placing the mounted mirror (F picks it up free), one jog speed (450 cm/s),
far-visible markers with "Needs water" and "Growing", a visible sun in the crack with glare (Settings: Sun glare), Astra's farmer
(customisation screen, first-person hands), main menu, up to five farms, saving (autosave, menu, quit, and window close all keep the bag).
Factory items (foundation, solar, conveyor, hopper, crate, splitter, footbridge) are hidden: `DNIItems::IsReleased` in `Core/DNIGame.cpp`.
Release an item only once role 5 has seen it work in the game.

### Measured
- Scripted player, real key and mouse input, packaged game: all 15 steps passed, including close and quit with Continue.
- Slow-learner run (editor): first ripe 41 s after planting, 60 coins at 138 s, no plant dried out.
- Frame rates (package, 4K desktop): the game picks High at 67%, average 66 fps; Medium about 111 fps. High has stutters in one view
  (lookout side); this is probably shader pipelines compiled on first sight. Unproven; the fix is to warm pipelines up while loading.

## What the user said, in short (details in the two feedback files)
- **After Early Beta** (`docs/PLAN_BETA2.md`): one jog speed; faster growth; markers visible from afar; spectacular reflections and beams;
  a visible, dazzling sun; a build menu; **one huge open cave floor for a mega factory** (no chasms, platforms or staged expansion);
  an underground river and automatable water (pump, pipes, sprinklers); no stalactites; a way out to a village above.
- **After Beta 1** (`docs/FEEDBACK_BETA1.md`): the **beam doesn't land where it looks**, and they want the beam physics "stupidly in-depth
  and good" (top priority). Also: hard to see where a mounted mirror points; nudge placed mirrors; the customisation screen is far too bright,
  badly titled ("Who bought the cave?") and "horrendous"; the glare lingers too long; growth stages pop; regrowth and removing plants are
  confusing; money comes too easily; never needed to refill the can; no crouch; slow loading; the order counter seemed wrong; the lift
  "goes into nothing"; they want to see their feet; nothing to do after the mount; they want a crop bed in the build menu.
- They liked: sounds, the growing icon, picking ("very satisfying"), the mounted mirror, light being blocked by plants, the farmer.

## Open question to the user (unanswered when the day ended)
**What should sleeping in a bed do?** Astra made bed animations. The lead suggested a day cycle: the sun moves, so the beam shifts and fades,
night has no light, you sleep through it, and you re-aim mirrors in the morning. The alternative is something simpler, such as a place to save.
This affects the light design, so ask early.

## Plan, in order
1. **Beta 1.1** (current cave), everything in `docs/FEEDBACK_BETA1.md` under "Beta 1.1". First the beam accuracy proof: the drawn beam,
   the landing patch and the solver's credited light must match exactly for both mirrors at many angles, with a debug view and pictures
   to show the user. Then the aim preview, nudging mirrors, the customisation screen redesign and colours (round 1 compiled, not yet seen),
   the pour-hand fix, glare clearing in about 0.3 s, smooth growth, regrow and dig-up, water per harvest with a smaller can, crouch,
   the order counter, load time and the stutter.
2. **Beta 2:** build menu (role 3 logic in the source and compiled; role 4 screen `docs/pending/ui_beta2.patch`; role 2 wires the B key),
   self-test and the belt line test (`Art/factory/LINE_TEST.md`), release the factory items one by one as they are seen working,
   crop bed in the build menu, mirrors with true reflections (nearest mirror gets a live picture), the new open cave
   (greybox `Art/export/cave_beta2`, kept out of the live level by `build_level.py` until it goes live), river, lift shaft, the farmer's
   feet and body, things to spend money on, and goals.
   **When the new cave goes live,** the lead edits `Source/DNI/Core/DNILayout2.h` (new Lookout (-1950, 3500, 320), ramp (-1860, 1500, 0)
   to (-1860, 2720, 320), River box x -1600..7200, y -2050..-1550, water z -20; DripPool, bridge, lake and ledge anchors go) and removes
   Footbridge and LedgeOpened from Core, in the same step as role 3's `docs/pending/factory_newcave.patch`, role 4's `ui_newcave.patch`,
   role 2's river texts and role 5's playtest and level changes.
3. **Beta 3:** pump, pipes, sprinklers, placeable planters (`Art/factory/BETA3_DESIGN.md`, `docs/pending/plants`), drag-to-build in long
   runs, village stairs and the yard (role 4's sketch: Dot's stall, Mrs Finch, Pim, Gil Tapsell), later ray-traced reflections if measured
   worth it (target 60 fps at 1920x1080 High on this 8 GB card).

## Decisions already made (don't reopen without the user)
- UE5, C++, one light solver: visuals must read the same solve. Light stops at rock. Plants block light (the user likes this).
- One jog speed of 450. Growth needs light and water. Money spent is never lost: picking up returns the item; undo refunds what was paid.
- Prices (`Core/DNIGame.cpp`): tomato sells 5, seed 3, mount 60, splitter 90, foundation 4, solar 80, conveyor 6, hopper 25, crate 20.
  Beta 3, provisional: pump 60, pipe 3, sprinkler 30, planter 40. A pump uses as much power as 6 belts; a small panel runs 12 belts.
- Reflections: the nearest mirror gets a real picture at every quality level; others use a fallback. Water uses Lumen first; ray tracing
  is a later trial. The player sees their own farmer in mirrors (body hidden from their own camera).
- The farmer: Astra's Carved set, driven from Astra's motion JSON (converted to `Content/Story/FarmerMotion.bin`), not the skeleton FBX.
  The old rejected meshes are deleted.
- The first player-facing packaged build was named Beta 1. Next is Beta 1.1, then Beta 2.

## Lessons from day 1
- Agents' messages arrive late and out of order; trust files and logs, and check with `Saved/.ue_lock/who`, `Saved/*.log`, `Saved/Playtest/report.json`.
- The user's running game halves build speed and blocks editor compiles. Ask them to close it when a build is urgent.
- Real player data beat estimates: the user's save showed they never harvested, because a quick click of the can poured nothing.
  Read the user's save and log after they play (`Builds\<build>\...\Saved`), with care: copy first, never change them.
- Closing the window used to lose the bag; that is fixed and tested. Keep the close and quit tests in every release.

## State of the source at shutdown (added as the agents stopped)
- Role 3's build-menu factory code is in Source and compiles, but has never run. The self-test, benchmark and level rebuild are still to do.
- Role 1's beam-accuracy and short-glare edits were saved into Source at 00:52 and **have not been compiled**. Tomorrow, compile
  before anything else. If the compile fails, fix it or set those edits aside first (see ROLE_1.md).
- Role 4's colour round 1 is compiled and imported but unseen. ui_beta2 waits in docs/pending.
- The "10 of 60 sent" order: the counter is right. Three orders finished without the screen saying so, so the HUD should announce a
  finished order and its bonus (roles 3 and 4).
- Lead decisions waiting (from ROLE_3): does the fixed crop bed become movable, or is it replaced by planters (price 40)? Should a purchase
  go straight into the bag and hand with a "left click to place" hint? (The lead leans yes to both. Confirm with the user if unsure.)
  Mirror nudge: role 3 checks whether a move is allowed, role 2 handles the key.
- Role 1's undo for the 00:52 edits: copy Art/cave2/draft/base back. `sh Art/cave2/draft/undo_1.sh` undoes the 23:53 stage.
  The user's Beta 1 save showed 80 tomatoes sold and 3 orders completed in one short session: the economy is too generous.
- **Beam accuracy, role 2's lead (ROLE_2.md):** the plants' invisible light boxes are larger than the plants and stop rays, so the first plant
  in a row takes all the light and casts a box-shaped shadow. Careful: the user said they **prefer light being blocked by plants**.
  So the fix should make blocking match what is seen (light boxes fitted to the visible plant, a soft shadow that matches it),
  not let light pass through freely, unless the user agrees. Prove it with `dni.Beam.ShowRays 1` pictures.
- **Factory self-test crashed** (null access at `Source/DNI/Factory/DNIFactorySelfTest.cpp:295`; evidence in `Saved/factory_selftest_crash.txt`).
  Most likely the new "no longer fits the cave" check removed pieces the test had made. Role 3 hasn't heard about it yet. Give it to role 3 first
  thing. The benchmark ran fine: whole factory tick 0.74 ms a frame with about 1000 belts (`Saved/factory_bench.txt`).
- The last compile and level build (00:50) came before role 1's 00:52 edits, so those edits are still uncompiled.

## First moves for tomorrow's lead
1. Read this file, the five `docs/status/ROLE_N.md` files and `docs/FEEDBACK_BETA1.md`. Ask the user whether they've played more, and what
   sleeping in the bed should do.
2. Start five fresh agents with their status files and `docs/CONTRACT_V2.md`.
3. Role 5 compiles (role 1's edits), role 3 fixes the self-test crash, role 5 takes the farmer round 1 pictures.
4. Beam accuracy (role 2's light-box finding, keeping blocking as the user likes), then the rest of Beta 1.1, then package to
   `Builds\Beta 1.1` with the full playthrough and close and quit tests.
- Role 1 may run the full cave sculpt, and role 5's play pictures for it are in `Saved/Shots_play`. Role 5's proposed beam proof test (hand mirror at 5 angles, mount at 6, with a crop row) is in ROLE_5.md.
