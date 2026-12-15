# Tutorial wiring desk-check (PROGRESSION, 15 Dec 2026, evening)
Method: grep of `Source/DNI` for the call that fires each counter, read in context. This is a desk-check: **nothing here was run in game**.
Steps live in `Content/Story/story.json` (`"tutorial": true`). The story only reads `UDNIFarmState` counters and milestones (plus two live world counts from `UDNITutorial`).

| Step | Player does (the user's beat) | Advances when | Fired by (file:line) | Exists today |
|---|---|---|---|---|
| start | stands at the foot of the slope, mirror at the top | story must be running | `Player/DNIHUD.cpp:514` `Story->SetRunning(true)` when play begins from the menu | yes |
| t01_look | looks up the slope | 7 s on the step | `UDNIStorySubsystem::Tick` (mine) | yes |
| t02_bed | places a crop bed in the green box (3 cells, not in the sun) | `bedsinbox:3`, or `BedPlaced>=6` | box count: `Story/DNITutorial.cpp CountBedsInBox` (actors whose class name contains `CropBed`, ghosts tagged `DNIGhost` ignored); skip: `Crops/DNICropBed.cpp:118` `Farm->Count("BedPlaced")` (only after 3 s of world time, not for ghosts or loaded beds) | yes |
| t03_plant | plants the 3 tomato seeds | `Planted.Tomato>=3` | `Crops/DNICropPlant.cpp:463` `Count("Planted.<Crop.Id>")`, id `Tomato` from `Crops/DNICropDefs.cpp:16` | yes |
| t04_water | fills the can at the spring, waters the beds | `Watered>=3` | `Crops/DNICropPlant.cpp:399` (a planted bed goes dry to wet) and `:467` (planted while already wet) | yes |
| t05_light | stands in the Sunspot, lights the beds with the hand mirror | `Lit>=3` | `Crops/DNICropPlant.cpp:629` `Count("Lit")`, once per planting, when the plant is first fed light (`bLit = ... IsBeingFed()`, line 613) | yes (needs the hand mirror to feed beds through OPTICS) |
| t06_grow | keeps the light on until a tomato ripens | `Ripe.Tomato>=1` | `Crops/DNICropPlant.cpp:703` (first ripening) and `:675` (regrowth) | yes |
| t07_pick | picks the ripe tomatoes | milestone `FirstHarvest` | `Crops/DNICropPlant.cpp:1301` `Farm->Reach(FirstHarvest)` | yes |
| t08_sell | sells at the chute | milestone `FirstSale` | `Factory/DNISellChute.cpp:183 Interact` -> `SellAll` -> `Sell` -> `Lift->CreditHandSale` -> `Factory/DNIProduceLift.cpp:255` `Farm->Reach(FirstSale)` (also `Count("Sold.<item>")` at `:246`) | yes |
| t09_buy | buys the Mirror at the lift | `Bought.MirrorMount>=1`, **or** `Placed.MirrorMount>=1` (skip added tonight) | `Factory/DNIProduceLift.cpp:370` `Count("Bought.<item>")` | yes, but see gap 1 |
| t10_place | puts the Mirror in the Sunspot | `Placed.MirrorMount>=1` | `Factory/DNIBuildSubsystem.cpp:548` `Count("Placed.<Piece.Item>")` | yes |
| t11_aim | E on the mirror, aims at the beds, E to confirm | milestone `FirstAim` | `Optics/DNIAimModeComponent.cpp:104` `Farm->Reach(FirstAim)` on `End(true)` (confirm). Cancel (`End(false)`) does not count | yes |
| t12_auto | "Your farm now grows on its own" | 9 s, then `TutorialDone` | mine | yes |

After the tutorial (goals, not blockers): `Placed.Splitter/Conveyor/Diffuser/Prism/...` (BuildSubsystem:548 for every item), `SoldByBelt.Tomato` (`DNIProduceLift.cpp:253`), `FirstPower` (`Machines/DNIMachine.cpp:216`, `DNISolarGenerator.cpp:200`), `FirstAutoHarvest` (`Machines/DNIHarvester.cpp:461`), `Fertilise` (`Crops/DNICropBed.cpp:242`), `Harvested.<Crop>` (`DNICropPlant.cpp:1298`). All exist.

## Gaps found
1. **t09 could stall (fixed, my side).** The build menu pays on placement, so a player who builds the Mirror from the B menu never fires `Bought.MirrorMount`, and the strictly ordered tutorial would wait forever at t09 although the Mirror is in the Sunspot. t09 now also passes on `Placed.MirrorMount>=1`. No change needed from BUILDER.
2. **Double charity (fixed, my side).** `ADNIProduceLift::CheckCharity` already gives free seeds; my `CheckStuck` did the same. I switched mine off (kept in source, call commented out). BUILDER owns the lift's rule; the lift should fire `Count("Charity")` so the letter `dot_free` can arrive (optional).
3. **Soft risks, not blockers:**
   - `Lit` only fires if the hand mirror's patch really feeds a bed through OPTICS' solver (`IsBeingFed`). Needs an in-game look (pending INTEGRATOR's picture run).
   - `BedPlaced` ignores beds placed in the first 3 s of world time (a scripted test that places a bed instantly at start would not count; `bedsinbox` still does).
   - `t02` counts a bed by position only: if a bed ghost is not tagged `DNIGhost` while hovering inside the box it would count early. BUILDER tags ghosts at `Factory/DNIPlacementComponent.cpp:311` after spawn, so it is correct once settled.

No missing call needs another owner's code change, so no per-owner messages were needed.
