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
