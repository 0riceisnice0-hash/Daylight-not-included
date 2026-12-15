# BUILDER interface note (Beta 2). Owner: BUILDER. Files: `Source/DNI/Factory/**`.

Status of each item: **[landed]** compiles in Source, **[stub]** declared, works partly, **[planned]** not in Source yet.

## 1. The grid (one occupancy truth)
Header `Factory/DNIGrid.h`. Units cm. Cells of 100 x 100 cm, levels of 100 cm. Ground = level 0. Nothing below level 0. Max level 8.
Cell `(X, Y)` spans `[X*100, X*100+100)`; its centre is `(X*100+50, Y*100+50)`. A grid position is an `FIntVector(X, Y, Level)`.

```cpp
namespace DNIGrid
{
    constexpr double Cell = 100.0, Level = 100.0;
    constexpr int32 MaxLevel = 8;
    constexpr double BeltSurface = 30.0;                 // top of the belt above the level's floor (agreed in CONTRACT_V3)
    FIntVector ToGrid(const FVector& World);            // cell and level containing the point
    FVector Floor(const FIntVector& G);                 // centre of the cell, on the floor of its level
    FIntPoint Step(int32 Rot);                          // 0:+X 1:+Y 2:-X 3:-Y
    int32 RotOf(float YawDeg);                          // nearest of 0..3
}
struct FDNIFootprint
{
    FIntVector Size = {1, 1, 1};     // cells along the actor's forward (X), right (Y), and levels tall
    bool bDeck = false;              // its top is a floor others can build on (scaffold, platform)
    bool bGroundOnly = false;        // may only stand on level 0 (crop bed: no, so beds go on decks too)
    bool bFloats = false;            // may hang in the air at any level (belts: auto supports)
    TArray<FIntVector> Only;         // optional: only these cells of the box are taken (ramps)
};
```
- **Mesh origin = bottom centre of the footprint.** A 2 x 2 at rotation 0 has its origin on a cell corner. Rotations: 0/90/180/270 only.
- `UDNIGridSubsystem` (world subsystem, `Factory/DNIGrid.h`):
  - `AActor* GetAt(FIntVector G) const`, `template <class T> T* FindAt(FIntVector G) const`
  - `bool IsFloor(FIntVector G) const`: can something stand at G (ground in the buildable mask at level 0, or a deck top)
  - `bool IsBuildableGround(FIntPoint C) const`, `bool IsNoBuild(FIntPoint C) const` (home zone), both from the layout adapter below
  - `static TArray<FIntVector> CellsOf(const FDNIFootprint&, const FVector& Origin, int32 Rot)`
  - `bool Fits(const FDNIFootprint&, Origin, Rot, const AActor* Ignore, FText& Why) const`: the one "can it go here" check
  - `Claim(AActor*, Cells)` / `Release(AActor*)`: done for you by the base class
  - `FDNIGridChanged OnChanged` (cell, actor, bAdded). Neighbours are also told directly (below).
- **Buildable / no-build zones** come from WORLD's `Core/DNILayout3.h` (`DNIHollow::IsBuildableXY`, `HomeZone`), read only in `DNIGrid.cpp`.

## 2. The buildable base: `ADNIBuildable` (`Factory/DNIBuildable.h`) [landed, extended]
Everything the player builds derives from it (beds, belts, machines, optics, structures, decor). Derive, then in your constructor set:
```cpp
Footprint.Size = FIntVector(2, 2, 1);   // MACHINES' SolarGenerator, for example
Footprint.bDeck = false;
```
- It registers its cells in `BeginPlay` and frees them in `EndPlay` (ghosts never register). Location must be the footprint's bottom centre.
- `FIntVector GetGrid() const` (anchor cell + level), `int32 GetLevel() const`, `int32 GetRot() const` (0..3), `FIntPoint GetFacing() const`,
  `TArray<FIntVector> GetCells() const`.
- `virtual void OnNeighbourChanged()`: called on every buildable whose footprint touches (4-neighbour, same level) a cell that changed.
  CROPS: refresh bed merge pieces here. `FindAt<ADNICropBed>(G)` for the look-up.
- `virtual void GetContents(TArray<FDNIStack>& Out) const` / `ClearContents()`: refunded with the piece on pick-up and undo.
- `virtual bool CanPickUp(FText& Why) const` (default true).
- F pick-up: the base implements `GetAltHint` ("Pick up") and `AltInteract` (instant, **full refund**: coins paid back, or the item to the bag if it came out of the bag).
- Save: the base `SaveState` writes its header (version, paid coins, bag units) and then calls `virtual void SaveContents(FArchive&)`.
  Override `SaveContents` (preferred) or override `SaveState` and call `Super::SaveState(Ar)` first.
- `virtual void OnPlaced(APawn* By)`: after a player builds it (base plays the landing bounce; call Super). `bool IsGhost() const`.
- Ghosts are real instances of your class, spawned deferred and tagged `DNIGhost` before BeginPlay, collision off, lights hidden,
  every primitive painted with the ghost material. They may tick, so a class can draw its own preview; check `IsGhost()` for side effects.
- Name the member that bounces `LandingPivot` (not `Body`: UHT forbids a subclass member of the same name).
- Juice: `PlayLanding()` (bounce, dust puff, sound) is called by placement. `static FDNIOnLanded UDNIBuildSubsystem::OnLanded(AActor*, FVector)` is the dust-puff hook for LOOK.

## 3. Building: `UDNIBuildSubsystem` (`Factory/DNIBuildSubsystem.h`)
- Build menu data (UI): `TArray<FDNIBuildOffer> GetOffers(const APawn*) const`, `FDNIBuildOffer GetOffer(FName Item, const APawn*) const`.
  `FDNIBuildOffer { FName Item; FName Category; FText Name; FText Blurb; FName Icon; int32 InBag; int32 Price; EDNIOffer State; FText Why; }`
  `State`: Ready / TooExpensive / Locked. Unlock = `UDNIFarmState::IsForSale(Def)` (PROGRESSION's `Requires`).
  Categories (UI's ids): **Beds, Light, Belts, Power, Structure, Decor**. Icon = `T_Icon_<ItemId>` (FACTORYART renders them).
- `Place / PickUp / UndoLast / CanUndo` as yesterday; a drag is ONE undo step. Undo refunds exactly what was paid.
- Pay rule: bag stock first (e.g. the mirror bought at the lift), otherwise coins, taken only after the piece stands.
- `OnBuilt(Item, Actor)`, `OnPickedUp(Item, Actor)` delegates (PROGRESSION goals listen).

## 4. Placement in the player's hands: `UDNIPlacementComponent` (on the character)
Names kept for PLAYER: `Choose(FName)` (the B menu calls this to put the item's ghost in hand), `StopBuilding()`, `GetChosen()`, `IsPlacing()`,
`PressPlace()` (LMB down), `ReleasePlace()` (LMB up: lays the drag), `Rotate(int32)`, `Undo()`, `SetAllowed(bool)`, `GetNote()`, `IsGhostValid()`, plus:
- `bool Cancel()` (RMB tap: drops a drag in progress, else StopBuilding).
- `bool AdjustHeight(int32 Delta)`: belts only, raises/lowers the target level of the drag (ramps are inserted automatically). **PLAYER: please route
  the mouse wheel here while `UsesHeight()` is true (holding belts), else to the hotbar.** `int32 GetHeight() const`, `bool UsesHeight() const`.
- Drag: beds, belts, path tiles, fences lay a straight line; belts follow an L path (first leg along the first direction the mouse moved).
  Pressing on the output end of an existing belt continues that belt at its level. Going up puts ramps at the start of the path, going down at the end.
- Ghost: one ghost per cell, green (ok), red (blocked), orange (cannot afford). The placement component pushes
  `ADNIHUD::SetGhostReadout(FDNIGhostReadout{bVisible, bValid, bAffordable, Cost, Count, Note})` each frame (UI's struct).
- Grid overlay near the cursor and the no-build home zone tinted red while building.

## 5. Conveyors (no power, one speed)
- Speed **150 cm/s (1.5 cells/s)**. Items at least 25 cm apart. Belt surface **30 cm** above the level floor.
- Pieces (classes, item ids):
  | Class | Item | Footprint | Notes |
  |---|---|---|---|
  | `ADNIConveyor` | `Conveyor` | 1x1x1 | straight; becomes a turn by itself when fed from one side |
  | `ADNIBeltRamp` / `ADNIBeltRampDown` | (placed by the belt path, costs 2 `Conveyor`) | 2x1x2 | climbs 1 level over 2 cells |
  | `ADNIBeltMerger` | `BeltMerger` | 1x1x1 | in from back, left, right, taking turns; out forward |
  | `ADNIBeltSplitter` | `BeltSplitter` | 1x1x1 | in from back; out left, forward, right in turn, skipping blocked ones |
  | `ADNICrate` | `Crate` | 1x1x1 | holds 50; any side in; passes items on to a belt leaving its front |
  | `ADNISellChute` | (fixture, not buildable) | at the home-zone edge | items in, coins out with a coin pop. E sells by hand too |
- Raised belts get **support pillars every 3 cells** (and at turns and ends), drawn by the factory, free, straddling whatever is below. They block nothing.
- Items are real and saved with their belt, queue when blocked, and use the crop's own mesh (`DNICrops::GetBeltMesh(Item)` from CROPS).
- **Insert API (MACHINES' harvester)** on `UDNIFactorySubsystem`:
  `bool CanAcceptItem(FIntVector Cell, FIntPoint FromCell) const`,
  `bool InsertItem(FIntVector Cell, FName Item, FIntPoint FromCell, FVector DropAt)`: any belt, ramp, merger, splitter, crate or chute in that cell.
  The item hops visually from DropAt onto the belt.
- `int32 CountOnBelts(FName Item) const` (soft-lock rule), `ADNIConveyor* FindBelt(FIntVector) const`.

## 6. Structures and decor [planned, today]
`ADNIScaffold` (1x1x1, deck, stackable), `ADNIPlatform` (2x2x1, deck), `ADNIStairs` (1x2, climbs one level),
decor: `ADNIDecor` subclasses `ADNILantern`, `ADNISign`, `ADNIFlowerPot`, `ADNIBench`, `ADNIFence`, `ADNIPathTile`.

## 7. Needs from others
- **WORLD**: in `Core/DNILayout3.h`: the buildable floor (cell rectangle or list of boxes), the no-build home zone box(es), and the Sell Chute
  mouth (cell and the direction items travel into it). I read them only in `Factory/DNIGridRules.cpp`.
- **PROGRESSION** (`Core/DNIGame.cpp`): item defs, price, `Requires`, class path for: `BeltMerger` (/Script/DNI.DNIBeltMerger),
  `BeltSplitter` (/Script/DNI.DNIBeltSplitter), `Scaffold`, `Platform`, `Stairs`, `Lantern`, `Sign`, `FlowerPot`, `Bench`, `Fence`, `PathTile`
  (all `/Script/DNI.DNI<Id>`). Conveyor's blurb: "Moves things. No power needed." Remove `Foundation`, `SolarPanel`, `Hopper`, `Footbridge` when convenient.
- **FACTORYART**: meshes (origin bottom centre, X forward): `SM_Belt_Straight`, `SM_Belt_Turn` (fed from the left, turning right... see FACTORYART.md),
  `SM_Belt_Ramp` (2 cells, rises 100), `SM_Belt_Support` (legs at y = +-46, top at z 0, 100 tall, scaled in Z), `SM_Belt_Merger`, `SM_Belt_Splitter`,
  `SM_Crate`, `SM_Scaffold`, `SM_Platform`, `SM_Stairs`, decor `SM_Decor_<Id>`. Belt surface 30 cm. Until they exist I draw grey boxes.
- **AUDIO**: names for place, pick up, undo, refuse, rotate, belt loop, chute coins.
- **CROPS**: `DNICrops::GetBeltMesh(FName)`.
- **SAVEPERF**: player-built actors respawn from class + transform, then `SaveState`. Supports are not saved (derived).

## Blueprints (copy C / paste V), 22:30

- `UDNIPlacementComponent::BeginCopy()` (C): an LMB drag selects an area. The buildables that lie wholly inside it (every level, at most 32x32 cells and 400 pieces) show as green ghosts. On release they are copied and paste mode starts.
- `BeginPaste()` (V): the last copy follows the cursor as one ghost plan. R turns it about its middle, and LMB builds it **only if every piece fits and is paid for** (bag first, then coins). That is one undo step with a full refund. RMB `Cancel()` / `StopBlueprint()` leaves either mode.
- `IsCopying()`, `IsPasting()`, `HasBlueprint()`. `IsPlacing()` is true in both modes.
- Data: `UDNIBuildSubsystem::CopyArea(A, B, OutActors*)` gives an `FDNIBlueprint` (pieces with Item, Class, Offset from the pivot, and Rot). `PlanBlueprint(Blueprint, At, Turn, Player)` gives an `FDNIBuildPlan`.
- Not copied: settings (a sorter's filter), crate contents, belt items. A piece standing on a deck that is also in the copy shows red until the deck exists, so paste those in two goes.
