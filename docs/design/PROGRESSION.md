# PROGRESSION interface note (Beta 2). Owner: PROGRESSION.
Files: `Story/DNIStorySubsystem.*`, `Story/DNIStoryData.*`, `Story/DNINoticeBoard.*`, `Story/DNITutorial.*`, `Story/DNIUpgrades.*`,
`Content/Story/story.json`, `Core/DNIGame.cpp` (item table), `Core/DNIItemIds.h` (new item ids and milestones), `tools/econ_sim.py`, `docs/ECONOMY.md`.

## 1. The one rule for everybody: counters and milestones
Goals, notes and orders read **`UDNIFarmState` counters and milestones**. Nobody calls the story. To make a goal tick, `Count(name)` or `Reach(name)`.
Names are in `Core/DNIItemIds.h` (milestones, `DNICounters`) and here. Counters already fired by existing code are kept.

| Counter or milestone | Who fires it | When |
|---|---|---|
| `BedPlaced` (Count) | CROPS | each crop bed placed (not undo) |
| `Planted.<Crop>` (Count) | CROPS | a seed is planted. Crop = Tomato, Carrot, Strawberry, Chili, Pumpkin, Glowcap |
| `Watered` (Count) | CROPS | a plant is watered |
| `Lit` (Count) | CROPS | **a plant is lit for the first time since planting** (hand mirror or beam). The tutorial needs 3 |
| `Ripe.<Crop>` (Count) | CROPS | a plant becomes ripe |
| `Harvested.<Crop>`, `FirstHarvest` | CROPS | picked (by hand or machine) |
| `Sold.<Item>`, `SoldByBelt.<Item>`, `FirstSale` | BUILDER (chute) | exists today. Orders fill from `Sold.<Item>` deltas |
| `Bought.<Item>` | BUILDER (lift) | exists today |
| `Placed.<Item>` (Count) | BUILDER | exists today; keep it: one per piece placed, with ItemId (`Placed.MirrorMount`, `Placed.Splitter`, `Placed.Diffuser`, `Placed.Prism`, `Placed.Conveyor`) |
| milestone `FirstAim` | OPTICS | the player leaves aim mode once (also gives the goal "Aim it at your beds") |
| milestone `FirstPower` | MACHINES | a generator produced power |
| milestone `FirstAutoHarvest` | MACHINES | a harvester put a fruit on a belt |
| `Upgrade.<Id>` (tier), `Upgrade.Bought`, `NewCrop`, `Rep.Points`, `Orders.Done`, `Start.Granted` | PROGRESSION | internal; read-only for others |
| milestones `Rep2..Rep5`, `FertiliserUnlocked`, `TutorialDone` | PROGRESSION | |

## 2. Item ids and the table (`Core/DNIGame.cpp`)
- Every buildable, seed, produce and fertiliser is one line of the table; `python tools/econ_sim.py --check` reads it. Ids in `Core/DNIItemIds.h`.
  Include `Core/DNIItemIds.h` to use `DNIItems::Prism`, `DNIItems::Harvester` and so on. Aliases: `DNIItems::Mirror` is `"MirrorMount"` and
  `DNIItems::BeamSplitter` is `"Splitter"` (the ids never change; old code keeps working).
- ActorClass for each Buildable is `/Script/DNI.DNI<Class>`: CropBed `DNICropBed`, MirrorMount `DNIMirror`, Splitter `DNIBeamSplitter`, Prism `DNIPrism`,
  Diffuser `DNIDiffuser`, Lens `DNILens`, Conveyor `DNIConveyor`, BeltMerger, BeltSplitter, Crate, PowerPylon `DNIPowerPylon`, SolarGenerator `DNISolarGenerator`,
  Harvester, Sprinkler, Battery, Scaffold, Platform, Stairs, Sign, Fence, PathTile, Lantern, FlowerPot, Bench, Rug: `DNI<Id>`. **Tell me if a class name differs.**
- Retired and removed from the table: Foundation, SolarPanel, Hopper, Footbridge (the `DNIItems::` names stay in DNIGame.h until INTEGRATOR drops them).
- Unlock (`Requires`): none; `FirstSale`; `FirstAim`; `Rep2`..`Rep5` (reputation level milestones); `FertiliserUnlocked`. Shop and build menu use `UDNIFarmState::IsForSale`.
- Money: **30 coins at the very start** (granted once, counter `Start.Granted`); 3 tomato seeds come from the character. Three beds cost 24.
- Prices and what each unlock opens: `docs/ECONOMY.md`.

## 3. Tutorial (stable step ids; INTEGRATOR's scripted playthrough checks them with `UDNIStorySubsystem::GetTutorialStepId()`)
Steps run strictly in order and never go back. Defined in `story.json` (`"tutorial": true`).

| Id | Player does | Done when | Green box |
|---|---|---|---|
| `t01_look` | looks up the slope | 7 s | |
| `t02_bed` | places 3 crop beds in the green box | `bedsinbox:3` (or any 6 beds placed) | beds |
| `t03_plant` | plants the 3 seeds | `Planted.Tomato>=3` | beds |
| `t04_water` | fills the can at the spring, waters | `Watered>=3` | |
| `t05_light` | stands in the Sunspot, lights beds with the hand mirror | `Lit>=3` | sunspot |
| `t06_grow` | keeps them lit | `Ripe.Tomato>=1` | sunspot |
| `t07_pick` | picks | `FirstHarvest` | |
| `t08_sell` | sells at the chute | `FirstSale` | |
| `t09_buy` | buys the Mirror at the lift | `Bought.MirrorMount>=1` | |
| `t10_place` | puts the Mirror in the Sunspot | `Placed.MirrorMount>=1` | sunspot |
| `t11_aim` | E on the mirror, aims at the beds | milestone `FirstAim` | |
| `t12_auto` | "Your farm now grows on its own" | 9 s, then `TutorialDone` (+4 reputation) | |

Then the goals panel (up to 3 at once): village order, 6 beds, splitter, belts to the chute, generator, harvester, diffuser on a scaffold, prism,
first upgrade, a new crop, reputation 3 and 5. They come from `story.json`; each can pay reputation.

### The green box (`UDNITutorial`, `Story/DNITutorial.h`)
- `GetGuideId()` is `beds`, `sunspot` or None, following the current step. The box actor `ADNIGuideBox` is spawned by me (wire cells and a thin slab, breathing slowly).
  LOOK may provide `/Game/Materials/M_GuideBox` (vector param `Color`); I load it if present, otherwise the engine basic material.
- **Bed cells** (grid cells X,Y; a cell spans [X*100, X*100+100)): **(12,14) (12,15) (12,16)** (x 1200 to 1300 lies in FloorStripB; x 1100 to 1200 above y 1500 is rubble), about 5 m from the Sunspot (cell 15,21), off the ramp and outside the beam.
  They are three constants at the top of `DNITutorial.cpp`. If WORLD moves the Sunspot, tell me the new centre and I move them.
- BUILDER: while the bed ghost is in hand and `UDNITutorial::Get(this)->GetGuideCells(Cells)` is true, snap the ghost to the nearest free guide cell
  when the crosshair is within about 1.5 cells of it. Elsewhere allow the build but show it amber with `GetNotRecommendedText()` ("hard to reach with the hand mirror").
  `IsRecommendedCell(FIntPoint)` is true when there is no guide.
- `bedsinbox:N` counts actors whose class name contains `CropBed` standing in those cells (ghosts tagged `DNIGhost` are ignored).
- UI draws the prompt card: `GetTutorialPrompt()` and `GetTutorialKey()`.

## 4. For UI (landed in `Story/DNIStorySubsystem.h`)
`GetGoals(TArray<FDNIGoalView>&, Max)` (`Text`, `Progress` "2 of 3", `bTutorial`, `Icon`); `GetTutorialPrompt()`, `GetTutorialKey()`;
`GetOpenOrders(TArray<const FDNIStoryOrder*>&)` (up to 3), `GetOrderProgress(const FDNIStoryOrder&)`, `GetOrderProgressText(order)` ("Fete: 20 of 60");
reputation: `GetReputation()`, `GetReputationLevel()` 1..5, `GetReputationTitle(level=0)`, `GetNextLevelAt()`, `GetReputationFraction()`, `GetUnlocksText(level)`;
delegates `OnOrderDone(order)`, `OnReputationGain(points, total)` (a "+6 reputation" toast), `OnReputationLevel(level, title, unlocksText)` (the "Trusted! New: ..." toast),
`OnNoteArrived`. The old `GetOrder()` and `GetGoal()` still work (first open order, first goal).
Upgrades: `UDNIUpgrades::Get(this)->GetList(TArray<FDNIUpgradeView>&)` (one row per ladder, showing the next tier) and `Buy(Id)` / `Buy(Id, OutWhyNot)`.
Ids: `MirrorTier`, `BeamClarity`, `CanSize`, `HarvesterSpeed`, `GeneratorEfficiency`, `Fertiliser`, `WarmHome`. Icon names are item-like (`MirrorTier`, `WateringCan`, `Harvester`, ...).
Upgrades are bought on the upgrades screen, not at the lift cage (the lift refuses `Kind == Upgrade`).

## 5. For everyone who reads an upgrade (`UDNIUpgrades::Get(this)`, a world subsystem; read every time, cheap)
- OPTICS: `GetMirrorReflectivity()` 0.80 / 0.88 / 0.94 / 0.98; `GetBeamClarity()` 1.0 / 0.6 / 0.35 (multiplier on loss per metre). `OnChanged` fires when anything is bought.
- PLAYER: `GetCanWaterings()` 6 / 9 / 14 / 20.
- MACHINES: `GetHarvesterSpeed()` 1.0 / 1.25 / 1.5 / 1.75 (divide the cycle time by it); `GetGeneratorEfficiency()` 1.0 / 1.2 / 1.4 / 1.6 (multiply output).
  (Your `1 + 0.25 n` and `1 + 0.2 n` give the same numbers; read the getter or the counter `Upgrade.HarvesterSpeed`, whichever you prefer.)
- CROPS: `IsFertiliserUnlocked()`. The item `Fertiliser` is sold at the lift once the upgrade is bought (milestone `FertiliserUnlocked`).
- HOME and LOOK: `GetWarmHomeLevel()` 0..3 (lantern set, rug and curtains, hearth glow). Purely cosmetic; show it in the hut.

## 6. Reputation
Points are the farm counter `Rep.Points`. Level thresholds (`DNIReputation::Thresholds`): 0, 8, 24, 50, 90 = Newcomer, Known Face, Trusted, Regular, Pillar of the Hollow.
Points come from orders (4 to 16 each) and goals (2 to 5 each, once). Each level opens things (the lists are in the item table `Requires` and in `docs/ECONOMY.md`):
- Rep2: carrots, belts, merger, splitter, crates, scaffold, sign, fence, path; can upgrade 1, warm home 1.
- Rep3: strawberries, power (pylon, generator, harvester, sprinkler), platform, stairs, lantern, flower pot; can 2, clarity 1, harvester speed 1, generator 1, fertiliser, warm home 2.
- Rep4: chili, diffuser, prism, lens, battery, bench, rug; polished mirrors, can 3, harvester 2, generator 2, warm home 3.
- Rep5: pumpkin, glowcap; sunglass mirrors, clarity 2, harvester 3, generator 3.

## 7. What I need
- CROPS: fire the counters in section 1 (`BedPlaced`, `Planted.<Crop>`, `Watered`, `Lit`, `Ripe.<Crop>`); item ids as in `DNIItemIds.h`; read `IsFertiliserUnlocked()`.
- BUILDER: keep firing `Placed.<ItemId>`, `Sold.*`, `Bought.*`; snap the bed ghost to the guide cells; class names (section 2).
- OPTICS: milestone `FirstAim`; read the getters.
- MACHINES: milestones `FirstPower` and `FirstAutoHarvest`; read the getters.
- WORLD: the Sunspot cell and the bed cells (section 3) if you move them; a clear patch there. Also a visible "worn ring" at the Sunspot.
- UI: the prompt card, goals list, orders list, reputation bar and toasts, upgrades screen (all from section 4).
- LOOK: optional `M_GuideBox`.
- INTEGRATOR: step ids (section 3). `tools/econ_sim.py --check` can run in your health check (exit 1 on bad data).
