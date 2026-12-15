# BUILDER status (2026-12-15)

Area: `Source/DNI/Factory/**`. API for other roles: `docs/design/BUILDER.md`.

## Landed (compiled green)
- Self-test crash fix (`DNIFactorySelfTest.cpp`: null saveable guard).
- `DNIGrid.h/.cpp`: one occupancy grid (100 cm cells, 100 cm levels), footprints, quarter turns, buildable and no-build zones from `Core/DNILayout3.h`.
- New `ADNIBuildable` base: footprint, deck, landing bounce, paid/bag refunds, pick-up rules, versioned save header, `SaveContents`.

## Landed 20:00 (compiled green; not yet run in game)
- Conveyors with no power, one speed (150 cm/s): straights, auto turns, ramps (1 level over 2 cells), raised belts, automatic supports
  (every 3 cells, turns, ends, ramps; straddling), real queued items, saved; merger, splitter, crate; sell chute at the home edge.
- Build subsystem: rules and menu data, drag lines, L-path belts with auto ramps, pricing (bag first, then coins), undo and pick-up refunds.
- Placement: real-class ghosts (tagged DNIGhost), green/red/orange, drag, R/Z/F, height wheel for belts, MPC grid overlay, HUD readout,
  tutorial bed snap, optics preview hook.
- Structures: scaffold, 2x2 platform, stairs; decor: lantern, sign, flower pot, bench, fence, path tile, rug.
- Tests: `dni.Factory.SelfTest` (rewritten), `dni.Factory.Bench N`, `dni.Factory.Showcase`, `dni.Factory.Clear`.
- Removed: Foundation, SolarPanel, Hopper, Footbridge, Water.

- Lift fix: ProduceLift keeps the level's placement (DNIHollow::LiftPos) instead of snapping to the old DNICavern::Lift (landing 20:0x).

## Not done or not verified
- Nothing of the new system has run in game yet. Picture/self-test/bench request filed in Saved/shot_requests/BUILDER.txt (INTEGRATOR batches it).
- Unwired art: SM_Crate_Fill, SM_Scaffold_Ladder, SM_Platform_Deck, fence corner and post.
