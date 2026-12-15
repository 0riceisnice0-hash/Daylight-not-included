# Role 3 (building and factory): state at end of day, 15 Dec about 01:00

Owner of `Source/DNI/Factory/`, `Art/factory`, `Art/export/factory`. Plans: `docs/PLAN_BETA2.md`, `docs/FEEDBACK_BETA1.md` (wins where they differ).

## Done and verified
- Compiled: `factory_beta2.patch` and `factory_menu_scale.patch` were applied to `Source/DNI/Factory` and `Art/factory/import_factory.py` at 00:47.
  `tools/compile_locked.sh` said "Result: Succeeded" at the first try, with no Factory warnings. That is the only check they have had.
  The shared Factory folder is byte-identical to the planned "step 2" tree.
- Earlier, with role 5 by key input in the editor build: selling, buying the mounted mirror, delivery, collecting, ghost, placing on bare ground.
- Level build 23:20: factory meshes, materials and sounds import with no problems.
- Python belt simulation (`docs/pending/factory_scratch/belt_sim.py`): no loss or overlap. Crate line: first tomato 10.7 s, tenth 20.3 s.

## In the source, not yet run
- Build menu logic:
  - `UDNIBuildSubsystem::GetOffers/GetOffer` (FDNIBuildOffer, EDNIOffer).
  - `UDNIPlacementComponent::Choose/StopBuilding/GetChosen`.
  - Bag stock first, otherwise coins, taken only after the spawn.
- Undo rules (agreed with the lead):
  - Z reverses a placement exactly, refunding the price actually paid.
  - A piece picked up with F leaves the undo list.
  - Undo returns contents too, or refuses with a reason.
  - History holds 100 entries, for this session only.
- Solar panel keeps its state across a save (v2). Decks ignore machines overhanging their edge. The placement ghost is hidden in scene captures (mirrors).
- Scale work:
  - Panels look outwards ring by ring.
  - Power is shared only when it changes.
  - Line order is worked out in one pass.
  - The belt tread moves in the material: Tread + Speed * Time, custom data 0 and 1.
  - Rollers turn only within 18 m.
- `Factory/DNIWater.h`: IDNIWaterUser, agreed with role 2.
- Console commands, never run yet:
  - `dni.Factory.SelfTest` writes `Saved/factory_selftest.txt`. It covers money and undo, including a price change and a full bag, settling after load, edge panels, the belt line and the lift.
  - `dni.Factory.Bench 1000` writes `Saved/factory_bench.txt`.
- **The level must be rebuilt** (new M_Fac_Rubber from import_factory.py) before belts look right. Role 5 said they would do that, then run SelfTest and Bench headless.
- Not visible in Beta 1 play without the build menu. All factory items are still unreleased, in Waiting in `Core/DNIGame.cpp`, owned by the lead.

## Pending
- `docs/pending/factory_newcave.patch`, for the new cave step only:
  - Deletes DNIFootbridge.h/.cpp and the bridge keep-clear entries.
  - Adds the River box (y -2050..-1550) as ground nobody can build on.
  - In the same step: role 5 removes place_class DNIFootbridge and LedgeOpened, and adds the `SettleAfterLoad(Player)` call at the end of DNISaveFormat::ReadWorld. Role 4 lands `ui_newcave.patch`. The lead then deletes the Footbridge item, LedgeOpened, BridgeFrom and BridgeTo, and adds River to DNILayout2.h; my local River copy then goes.
- `factory_beta2.patch` and `factory_menu_scale.patch`: already applied, kept for the record.
- `docs/pending/factory_scratch/`:
  - `Factory_before_beta2_landing`: the backup of the Factory folder before the 00:47 landing.
  - `Factory_after_newcave`: the full tree after the new cave patch.
  - `belt_sim.py`, `measure.py`.
- Role 4's `docs/pending/ui_beta2.patch` (build menu screen) waits for role 5's word. Then role 2 binds B and handles a chosen item. Until both are in, the build menu cannot be reached.

## Next steps, in order
1. Read `Saved/factory_selftest.txt` and `Saved/factory_bench.txt` after role 5's run; fix what they show.
2. The visual belt line test, `Art/factory/LINE_TEST.md`, after Beta 1.1 is out. Factory items stay unreleased until role 5 has seen the line work.
3. Feedback items below.
4. Beta 3 water: `Art/factory/BETA3_DESIGN.md`.

## Decisions
- Prices, from the lead, provisional until played: pump 60, pipe 3, sprinkler 30, planter 40.
- Power: a pump uses as much power as 6 belts; a lit panel runs 12 belts.
- The first mounted mirror is still bought at the lift. The build menu offers it only after MountPlaced.
- Pipes run under belts, centred at z 7, radius 4.3. Role 2's sprinkler sockets are at z 7. The motor under the straight belt must move aside: x 8..30, y 7..27.
- Planter (role 2): ADNIPlanter derives from ADNIBuildable, item "Planter", 1 x 2 cells, spec Either (50,100,55), Snap 100, YawStep 90. It needs a 2D snap offset that turns with the yaw; not written yet.

## Open feedback items (FEEDBACK_BETA1.md), all mine, none started in code
- **#9 "Order 10 of 60 sent".** Found, not fixed: the counter is right, the screen is unclear.
  - The user's Beta 1 save (`Builds/Beta 1/DaylightNotIncluded/Saved/SaveGames/Farm1.dni`) has Sold.Tomato 80 and Orders.Done 3.
  - Orders 10 + 20 + 30 finished one after another without being noticed. The HUD then counts only the 60-tomato fete order, from 60 sold.
  - Fix, with role 4 (owns SDNIHudLayer, SDNIShop, SDNIScreens):
    - A clear notice when an order completes ("Order done: ... +15").
    - The order's title next to the count ("Fete: 20 of 60").
    - Possibly "80 sent in all".
  - Also note: 80 harvested in a short session supports feedback #8, money comes too easily.
- **#3 nudging a placed mirror (hold E).** With role 2, who owns the input. Proposed:
  - Role 3 adds a build check that a move is allowed, using the existing IsFree logic with the actor itself ignored.
  - Role 2 does the hold-E handling and calls it.
- **Crop bed in the build menu**, brought forward to Beta 2:
  - Add Planter to my Menu (category "Farm") and to the Specs table.
  - The lead adds the item def: price 40, class /Script/DNI.DNIPlanter.
  - Moving it is F plus re-place, or the nudge.
  - Decide with the lead whether the old fixed CropBed becomes movable or is replaced by planters.
- **From buying to placing.**
  - Proposal, not agreed: anything bought at the lift goes straight into the bag when there is room, gets selected in hand, and a notice says "In your hand: left click to place, R turns, B for more". The cage is used only when the bag is full.
  - After the first mirror, buildables are bought from the build menu and paid for on placement, with no lift trip.
  - This changes what Beta 1 players see, so it needs the lead's and role 5's agreement.

## Not verified at all
- Self-test, benchmark, the belt line in game, the sounds by ear, and the settle-after-load against the real new cave.
