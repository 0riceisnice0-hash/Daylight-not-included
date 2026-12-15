# CROPS interface note (Beta 2). Owner: CROPS. Files: `Source/DNI/Crops/**`, `Art/crops/**`, `Art/export/crops/**`.
Status file: `docs/status/CROPS.md`.

## Classes
- `FDNICropDef` / `DNICrops::` (`Crops/DNICropDefs.h`): one data row per crop. `All()`, `Find(CropId)`, `FromSeed(Item)`, `FromProduce(Item)`,
  `GetFruitMesh(Def or ProduceItem)`, **`GetBeltMesh(FName ProduceItem)`** (UStaticMesh*, origin at the underside centre, fits in 25 cm; null if unknown).
- `ADNICropBed : ADNIBuildable` (`Crops/DNICropBed.h`): 1 x 1 x 1 cell, one plant. Item id `CropBed` (BUILDER menu, category Beds, drag).
  Merges with neighbours: a plank wall on each side with no bed next to it, posts at corners. `UDNICropSubsystem` knows beds by cell.
- `ADNICropPlant` (spawned by the bed at the soil top): growth, water, light, markers, label, pick.
- Dev: `DNI.Crop.Row <Crop> x y z [light] [wet]`, `DNI.Crop.Bed <Crop|Empty> x y z growth [light] [wet]`, `DNI.Crop.Clear`; `dni.Crop.GrowthSpeed`, `dni.Crop.LightScale`.

## For MACHINES (harvester, sprinkler)
```cpp
static ADNICropBed* ADNICropBed::FindAt(const UWorld*, const FIntVector& Cell /*x,y,level*/);   // or FindAt(World, FVector)
bool  IsRipe() const;                                    // at least one ripe fruit
FName Harvest(int32& OutCount, APawn* PickerOrNull);     // picks every ripe fruit now; returns the produce item id (None if nothing). Dries the soil, uses fertiliser.
                                                         // Single-harvest crops (carrot, pumpkin) are cleared by it (no seed back for machines).
FVector GetFruitWorldLocation() const;
static void ADNICropBed::WaterAt(const UWorld*, FVector Where, float Amount); // Amount = soil moisture added (1 = soaked). Per tick: Amount = Rate * dt. Soil dries in 5 to 8 minutes.
```
Beds work on any level (the cell is x, y, floor(z / 100)). A harvested fruit disappears at once; draw yours in the claw.

## For BUILDER
Item `CropBed`: class `/Script/DNI.DNICropBed`. Ghost: the same class with the DNIGhost tag. It ticks while a ghost so its walls follow the neighbours under the cursor.
Pick-up (F): `GetContents` returns the seed (refund); `ClearContents` removes the plant. Belt items: `DNICrops::GetBeltMesh(Item)`.

## For PLAYER
- Hold E: `ADNICropPlant::CanDigUp()` and `DigUp(APawn*)` (seed back, plant gone). Tap E: `Interact` (plant the held seed, spread held fertiliser, or pick the fruit nearest the crosshair).
- The look target is the plant actor over the whole bed cell (walls ignore the Visibility trace); F on it forwards to the bed (pick up).
- Held seed / fruit: `DNICrops::FromSeed(item)->Mesh`; fruit mesh `DNICrops::GetFruitMesh(ProduceItem)` (`SM_<Crop>_Fruit`); seed packet is the shared `SM_Tool_SeedPacket`.
- Pouring: `ADNICropPlant::AddWater(Amount)`; hitting the plant actor or `ADNICropBed::AddWaterAt(point, Amount)` both work (unchanged).
- Plant info for the HUD: `GetStatusText()` ("Tomato: growing 43%\nLight 72%   Water 80%"), `GetLightPercent()`, `GetMoisture()`. A world label also shows over the plant that is looked at.

## For PROGRESSION (items, tutorial)
Item ids. Seeds: `TomatoSeed CarrotSeed StrawberrySeed ChiliSeed PumpkinSeed GlowcapSeed`. Produce: `Tomato Carrot Strawberry Chili Pumpkin Glowcap`. `Fertiliser`. `CropBed` (class `/Script/DNI.DNICropBed`).
Counters via `UDNIFarmState::Count`: `Planted`, `Planted.<Crop>`, `Watered` (a planted bed got wet), `Lit` (first light on a planted bed, then again after each loss),
`Ripe`, `Ripe.<Crop>`, `Harvested`, `Harvested.<Crop>`, `DugUp`, `Fertilise`. Milestone `FirstHarvest` is still reached. "Bed placed" = `UDNIBuildSubsystem::OnBuilt` with item `CropBed`.

### Growth numbers for the economy sim (seconds at FULL light and wet soil, one plant, no fertiliser)
| Crop | Seed to first ripe | Regrow (per fruit) | Fruit per plant | Light needed | Notes |
|---|---|---|---|---|---|
| Tomato | 60 | 30 | 3 | min 1.2%, full 7% of the beam | regrows |
| Carrot | 35 | single harvest | 1 | min 1.5%, full 6% | 25% seed back |
| Strawberry | 50 | 20 | 5 (small) | min 0.6%, full 3% (fine in low light) | regrows |
| Chili | 70 | 35 | 3 | min 4.5%, full 10%, rate is linear (strong light only) | regrows |
| Pumpkin | 180 | single harvest | 1 (huge) | min 2%, full 8% | no seed back |
| Glowcap | 80 | 40 | 2 | full speed in darkness (under 0.8%); stops at 3%, wilts to 8% | lights its corner |
Growth rate below full light: `((I - Min) / (Full - Min)) ^ Exponent` (exponent 0.5, chili 1.0). Speed at less than full light is therefore less than 1.
Fertiliser: +25% growth for 5 harvests (counted per fruit picked). Picking dries the soil by Tomato 0.30, Carrot 0.25, Strawberry 0.20, Chili 0.35, Pumpkin 0.45, Glowcap 0.20
(shared by the fruit on the plant). Soil dries from soaked in 300 to 480 s depending on the crop. Light numbers are in beam units (1.0 = whole Perfect Mirror beam)
and will be retuned once OPTICS credits real cells; all of them live in `DNICropDefs.cpp`.

## For OPTICS
Today the plant registers as an `IDNILightReceiver` and has a `Receptor` box fitted to the drawn plant (blocks LightBeam). When your volumes land
(`RegisterVolume`, `RegisterCells`, `GetCredit`) I switch: one to three volumes fitted to the visible plant, Absorb 0.65, plus the bed cell, and `Receptor` ignores LightBeam.
I read `GetCredit` / `GetReceivedLight` and `GetIncomingFor` for the lean. Growth reacts within a second (eased 0.35 s).

## Art (Blender, `Art/crops/crops.py` -> `Art/export/crops`)
Meshes: `SM_Bed_Soil`, `SM_Bed_Wall` (the +X side, turned in 90 degree steps), `SM_Bed_Post` (the +X+Y corner); per crop `SM_<Crop>_S0..S3`, `SM_<Crop>_Fruit`, `SM_<Crop>_Belt`
for Carrot, Strawberry, Chili, Pumpkin, Glowcap; `SM_Tomato_Belt` (tomato plants and fruit are the day-1 meshes); `SM_Marker_Shade`.
Fruit origin: stem tip for hanging fruit (tomato, strawberry, chili, pumpkin, carrot), base for the glowcap. Belt origin: underside centre.
Material `M_Crop` -> `/Game/Materials/Crops/M_DNI_Crop` (`Art/crops/ue_import.py`): vertex colour RGB ripe colour, A = unripe tint mask; params Ripeness, Unripe, Glow.
