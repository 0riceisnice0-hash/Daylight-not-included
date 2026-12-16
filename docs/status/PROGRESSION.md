# PROGRESSION status (15 Dec 2026, evening)

## Done and verified
- **Item table** rewritten (`Core/DNIGame.cpp`, 40 items), ids in `Core/DNIItemIds.h`. Verified: `python tools/econ_sim.py --check` parses it; the compile log shows `DNIGame.cpp`, `DNIStoryData.cpp`, `DNIStorySubsystem.cpp`, `DNITutorial.cpp`, `DNIUpgrades.cpp` compiling with no errors of their own (the whole build still fails in other agents' files: DNIHomeCritters.cpp, DNILens.h).
- **`tools/econ_sim.py`**: reads the real data, `--check`, `--runs N`, `--csv`. Result: PACING OK, all eight moments inside tolerance (`docs/ECONOMY.md`). A model, not a playthrough.
- **`docs/ECONOMY.md`, `docs/design/PROGRESSION.md`** written.
- **Story rewrite** (`Content/Story/story.json`): 12 tutorial steps, 12 goals, 13 notes, 20 orders in the voices of Dot, Mrs Finch, Pim and Gil Tapsell.
- Code (compiles, not run in game): multi-order system (3 open, filled from sales), reputation levels with milestones Rep2..Rep5 and unlock text, goals list API, tutorial state machine (saved step, never goes back), `UDNITutorial` green guide box and bed-cell counting, `UDNIUpgrades` (7 ladders, getters, Buy, list), start grant of 30 coins. Save format of the story is v2 (v1 saves load with the tutorial marked finished).

## Added after the lead's "unblocked" list (same evening)
- **Content:** 44 orders (4 are multi-crop boxes such as "salad box 4 tomato, 4 carrot"; 5 are timed rush orders with a bonus), 29 notes/letters (2 to 4 lines each, unlocked by reputation, order counts or events), 17 achievements (100 tomatoes, 1000 coins sold, first prism, ...) each paying a little and firing `OnAchievement` for a toast. `python tools/econ_sim.py --check` passes (also checks duplicate ids, missing orders and persons, total reputation available).
- **Stuck check:** with no coins, seeds, produce or plants after tutorial step 3, three free tomato seeds go into the bag with Dot's kind note (`OnCharity`, counter `Charity`, 2 minute cooldown).
- **Fertiliser:** goal `g_fert` and achievement `a_fert` wait on CROPS' `Fertilise` counter. CROPS confirmed it fires; PLAYER must route LMB with Fertiliser in hand to the bed's Interact.
- **Notice board in the world** pins up to 3 order sheets; **board screen** (SDNIScreens) is UI's, messaged with the API (`GetOpenOrders`, `GetLineProgress`, `GetRushSecondsLeft`, rewards).
- Story save is v3 (rush timers, achievements, play time).
- econ_sim handles multi-crop orders and rush bonuses; pacing still OK with the 44 orders.
- The last compile was queued behind another agent's lock and had not finished when I wrote this: the new code (rush, achievements, charity, board sheets) is NOT compile-checked yet.

## After the second "next" list
- Planter row checked: MACHINES' class is `ADNIPlanter`, so `/Script/DNI.DNIPlanter` is right. Lantern class is now `/Script/DNI.DNIDecorLantern` (BUILDER).
- INTEGRATOR has the exact step and counter list (also in `docs/design/PROGRESSION.md` section 3).
- **Goal chain for about an hour after the tutorial:** 12 early goals plus 41 `h_*` goals gated by reputation level (beds, belts, crates, sprinklers, splitters, harvesters, lenses, prisms, batteries, planters, all upgrade ladders, decor, new crops, coins sold, orders). Up to 3 show at once; each pays 1 to 6 reputation once. `econ_sim.py --check` and the pacing run still pass.
- **Console aids** (compiled, build green at 19:37): `dni.Story Status | Count <name> [n] | Reach <name> | Money <n> | Rep <n> | Skip`. Picture script: `tools/shots_progression.txt` (`sh tools/shots.sh tools/shots_progression.txt`), pictures go to `Saved/Shots`; copy the good ones to `Screenshots/_agents/PROGRESSION/`. It was queued behind other agents' lock when this was written, so no pictures exist yet.

## In source but unverified in game
Everything above that is code: no one has run it. Needs the tree to build, then INTEGRATOR's scripted playthrough: check `GetTutorialStepId()` goes t01..t12, the box appears at cells (11,14..16), orders fill, rep toasts fire.

## Waiting on others
- BUILDER: snap/amber ghost using `UDNITutorial::GetGuideCells`; `Placed.<Item>` counters; class names for ActorClass.
- CROPS: counters `BedPlaced`, `Planted.<Crop>`, `Watered`, `Lit`, `Ripe.<Crop>` (tutorial steps stall without them).
- OPTICS: milestone `FirstAim` (t11_aim and the splitter unlock wait on it). MACHINES: `FirstPower`, `FirstAutoHarvest`.
- UI: draws prompt card, goals, orders, reputation, upgrades screen. LOOK: optional `M_GuideBox`.
- INTEGRATOR: scripted playthrough and pictures in `Screenshots/_agents/PROGRESSION/`.

## Next
Retune after real crop and light numbers; marble and old Beta 1 notes were dropped; notice board mesh still shows one order (`GetOrder()`); more orders and decor-driven goals; fertiliser use; watch for the old HUD calling removed functions.

## 15 Dec, late evening (merged: PR #3 green at 21:33)
- Merged to main: `dni.Story.TutorialSelfTest` (headless step driver) and `tools/tutorial_check.py` (fails if a tutorial counter is never fired in Source);
  wave 2, 4, 5 decor and machines (CompostBin, RainBarrel, Trellis, HangingLantern, Signpost, FarmSign, CatBed, BeltLamp, BeltSorter, MirrorMotor 150/Rep4,
  SeedRack, ToolBoard, Radio, Kettle, Armchair, WallClock, HerbBundle, WindowBox, Bunting, FestivalTable, Scarecrow, WindChimes, VillageMailbox);
  `BeltTier` ladder (130/L3, 300/L4, 600/L5; counter `Upgrade.BeltTier`, `GetBeltSpeed()`); four crops (Mushroom 3/4 Rep2, Potato 4/9 Rep3, Glowberry 16/11 Rep4, Sunflower 25/120 Rep5).
- story.json: 50 orders (6 mention the village), 8 orders gift hut decor, Harvest Festival letter and goal, two new letters, goals g_100tom and g_earn300, 10 `c2_*` chapter 2 goals.
- `docs/design/FIRST_20_MIN.md` written: minute by minute table, gaps found and fixed. Sim: PACING OK (20 players).
- Pictures: INTEGRATOR's 9 tutorial shots caught the pause menu, so they show nothing. Re-run requested. The game log did show steps t02 to t11 advancing with guide=beds/sunspot.
- Open: sim timings for the four new crops are guesses until CROPS gives theirs; nothing here is seen in game by a person.

## MIDNIGHT STOP, 15/16 Dec: state and next steps for a fresh agent
State (all merged green in main by 23:39, nothing run by a person in game):
- Tutorial: t01..t12, guide boxes; bed cells (12,14..16); Mirror cell (14,21) (`GetSunspotCell()`), placement check `dni.Tutorial.PlacementCheck` and `dni.Story.TutorialSelfTest` (headless, also runs the placement check).
- Items: about 85 in `Core/DNIGame.cpp` (crops incl. Mushroom/Potato/Glowberry/Sunflower, wave 2/4/5 decor, town decor, GrowLamp, Composter, belt counter and tunnels). Ladders incl. BeltTier.
- Story data (`Content/Story/story.json`): 86 orders (27 daily, rotating 3 per 480 s of play: `GetDailyOrders`, `GetDay`, `GetSecondsToNextDay`), 43 letters, 87 goals (incl. `c2_*` chapter 2), 36 achievements, people incl. Crumb, Quill, Wren; Harvest Festival at Rep3 (`festival_basket`, bunting gift).
- Sim: `python tools/econ_sim.py --check` and `-q --runs 20` (add `--src <worktree>` to read a worktree). PACING OK. It ignores daily orders.
Next steps:
1. Check INTEGRATOR's pictures in `Screenshots/_agents/PROGRESSION/tutorial` (box at beds and Mirror cell) and the playthrough log for `TutorialPlacementCheck` and `TutorialSelfTest` PASSED/FAILED.
2. UI adds a "Today's board" heading and countdown (waiting on my merged PR, now merged).
3. First real playthrough: retune prices and pacing; the sim uses relative light and CROPS' real timings.
4. Possible: the lift's charity check does not fire the `Charity` counter, so letter `dot_free` may never arrive (BUILDER).
