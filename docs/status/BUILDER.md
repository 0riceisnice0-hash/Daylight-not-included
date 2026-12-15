# BUILDER status (2026-12-15, 22:05)

Area: `Source/DNI/Factory/**`. Worktree `D:/DNI_wt/BUILDER` (branch builder); ship with `bash tools/pr.sh "..." --wait`. API: `docs/design/BUILDER.md`.

## In main (green)
- Grid (`DNIGrid`): 100 cm cells and levels, footprints, quarter turns, zones from `Core/DNILayout3.h`. Save-load: no neighbour calls while
  `DNISaveFormat::IsLoading()`, one pass in `OnAfterRead`.
- `ADNIBuildable` base: footprint, deck, landing bounce, paid/bag refunds, F pick-up, `SaveContents`.
- Belts, no power: straights, auto turns, ramps (1 level / 2 cells), raised belts and bridges, auto straddling supports, queued saved items,
  merger, splitter, BeltSorter (E picks the kind; match straight on, rest right), crate, sell chute at the home edge. Speed 150 cm/s,
  times 1/1.25/1.5/2 from PROGRESSION's `Upgrade.BeltTier`; tier 2+ shows `SM_Belt_Straight_T2`.
- Build subsystem: rules and menu offers, drag lines, L-path belts with auto ramps, bag-then-coins pricing, undo and pick-up refunds.
- Placement: real-class ghosts (tag DNIGhost) green/red/orange, drag, R/Z/F, wheel height, MPC grid overlay, HUD readout, tutorial bed snap.
- Structures: scaffold, 2x2 platform, stairs. Decor (34): lantern, sign, flower pot, bench, fence, path tile, rug (1x1, drag), compost bin,
  rain barrel, trellis, hanging lantern, belt lamp, signpost, farm sign (named; `ADNIFarmSign::OnNameRequested` for UI), cat bed
  (`ADNICatBed::FindNearest` for HOME), seed rack, tool board, radio, kettle, armchair, wall clock, herb bundle, window box, bunting,
  festival table, scarecrow, wind chimes, village mailbox.
- Console: `dni.Factory.SelfTest`, `dni.Factory.Bench N [keep]`, `dni.Factory.Showcase`, `dni.Factory.Clear`, `dni.Factory.Hold/Aim/Money`,
  `dni.Factory.Kit [group|clear]` (FACTORYART's whole mesh set in lit, labelled rows, row lines in the log).

## Verified
- Headless (-nullrhi -unattended) on c70e882: SelfTest PASSED 49/49; Bench 1200: 1201 pieces, 3600 items, 225 supports, step 0.69 ms avg
  (8.7 worst), draw 1.98 ms, none lost. Pictures: Screenshots/_agents/BUILDER (20:10 batch: bridge, supports, splitter, ghosts, bed drag).

## Open
- Bed not placed in INTEGRATOR's playthrough: PLAYER's PressUse only places when the hotbar holds a buildable; fix sent to PLAYER.
- Not seen in game yet: wave 2/4/5 decor, sorter, T2 belt. Unwired art: SM_Crate_Fill, Scaffold_Ladder, Platform_Deck, fence corners/posts.

## 22:30: wave from the coordinator (PR in the train)
- Crate: SM_Crate_Fill heap, scaled in Z by count/50; the fruit pile is now only the fallback.
- Scaffold: SM_Scaffold_Ladder on its +X face (turn the scaffold to move it). Platform above level 0 uses SM_Platform_Deck (no legs).
- Fence: picks straight, corner (turned to its two neighbours) or a crossing (two straights) from the fences beside it, through OnNeighbourChanged.
- Town decor in the cave: TownBench (1x2), TownPlanter, TownLampPost (lit, 3 levels), PicketFence (drag). Classes are DNIDecor<Id>. The items still need DNIItems defs from PROGRESSION (asked).
- Blueprints: BeginCopy (C) and BeginPaste (V) on the placement component. API in docs/design/BUILDER.md. PLAYER binds the keys (asked).
- Not yet seen in game: all of the above.

## 22:45
- PR #32 (art wiring, town decor, blueprint API), #38 (blueprint self-test) and #51 (sell chute aim box for E) are all GREEN and merged.
- Headless on the newest DLL: SelfTest PASSED 62/62, including the blueprint checks (copy 3 belts and a splitter, paste turned, pay, refuse a second paste, undo with a full refund) and the four town items being in the menu. Bench 1200: step 0.564 ms average, 4.18 ms worst; draw 1.80 ms; none lost.
- INTEGRATOR cycle 5: the chute E prompt never showed. Fix shipped (#51), unconfirmed until their next run. Bed 2 and the lift standing points are waiting on their logs. The lift points are not blocked by the lift itself.
- My pictures: no new INTEGRATOR batch yet. BUILDER.txt is still filed.
- 22:47: PR #56 is GREEN: no supports under belts on the floor. The 22:19 pictures showed lone foot plates beside ground belts and ramp feet. PR #57 is GREEN: `dni.Factory.Yard` builds scaffolds under a platform, a ladder, a fence corner and T, TownBench, TownPlanter, TownLampPost, PicketFence, and a full and a third-full crate at cells x 12..21, y -6..0. BUILDER.txt is re-filed with 4 yard views.
- Review of the 22:19 batch: exposure is fixed, the bridge and supports read well, and the ghost colours and price tag work. The shots made while holding a buildable also show the mirror HUD panel ("Mirror - reflects 80%", Target cell/Arrives), which looks like PLAYER/HUD state leaking into placement. Reported.
