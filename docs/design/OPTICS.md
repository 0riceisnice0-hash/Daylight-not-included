# OPTICS interface note (Beta 2)

Owner: OPTICS (`Source/DNI/Optics/**` except DNILightingRig). Physics rules and numbers: `docs/OPTICS.md`.
Status: `docs/status/OPTICS.md`. Signatures below are the contract; I keep old calls working until every caller has moved.

## 1. Units
- **Power** is in beam units: **1.0 = the whole Perfect Mirror beam** as it leaves the mirror. Solar output = credited power x 100 W.
- Grid: BUILDER's cells, 100 cm, cell (i, j) spans x in [100 i, 100 i + 100), y likewise (`UDNIBuildSubsystem::CellOf`). Level L spans z in [100 L, 100 L + 100).

## 2. Receiver API (`Optics/DNIOpticsSubsystem.h`). Nobody else traces light.
```cpp
// A box light passes through. Absorb 0..1 is the share of each crossing ray it keeps (credited to Owner);
// the rest goes on. Absorb >= 0.999 = opaque: the ray stops on its face (generator panel).
struct FDNILightVolume { FTransform Transform; /* world, no scale */ FVector Extent; /* half size cm */ float Absorb = 0.65f; };

int32 RegisterVolume(UObject* Owner, const FDNILightVolume& Volume);   // returns a handle
void  UpdateVolume(int32 Handle, const FDNILightVolume& Volume);       // cheap; call when the plant grows or the panel tilts
void  UnregisterVolume(int32 Handle);
void  UnregisterOwner(UObject* Owner);                                 // all volumes and cell areas of Owner

// A rectangle of cells on one level. Credited with every ray that ENDS on a surface in those cells' column
// (soil, bed top, floor) and with diffuser glow landing there. Use it for "light on this bed cell".
int32 RegisterCells(UObject* Owner, FIntPoint FirstCell, FIntPoint Size, int32 Level);

// Read any time (valid until the next solve, at least 12 solves a second, and at once after any optic moves).
FDNIReceivedLight GetReceivedLight(const UObject* Owner) const;        // existing: .Power (RGB), .Intensity() = luminance
float GetCredit(const UObject* Owner) const;                           // same as GetReceivedLight(Owner).Intensity()
bool  GetIncoming(const AActor* Actor, const UPrimitiveComponent* Component, FVector& OutDirection, float& OutPower) const; // existing
bool  GetIncomingFor(const UObject* Owner, FVector& OutDirection) const; // strongest beam's travel direction into Owner's volumes
float GetCellPower(FIntPoint Cell, int32 Level) const;                 // what ended in that cell (beams + diffuse)
```
- If Owner implements `IDNILightReceiver`, `ReceiveLight` is still called once per solve (lit or not), so old code keeps working.
- **CROPS:** one to three volumes per plant (stem, canopy) fitted to the visible mesh, Absorb about 0.65, plus `RegisterCells` for the bed's cell.
  Plant credit = absorbed by its volumes + what ends on its cell's soil. Set `Receptor` to ignore `LightBeam` when you switch
  (plant meshes must not block LightBeam either), or the old box shadow comes back.
- **MACHINES:** generator = one volume on the panel, Absorb 1.0 (opaque). The panel mesh should ignore `LightBeam` (the volume is the truth).
  **Diffuser glow reaches the generator too**: register `RegisterCells` for its 2 x 2 as well; I credit glow per cell. A beam that ends on
  the panel volume is credited through the volume, never twice.

## 3. Optics (all grid buildables on BUILDER's base)
| Class | Item id (ask PROGRESSION) | Footprint | What it does |
|---|---|---|---|
| `ADNIMirror` | `Mirror` | 1 x 1, 2 levels | Flat glass, pivot 150 cm up, reflectivity from the mirror tier |
| `ADNIBeamSplitter` | `BeamSplitter` | 1 x 1, 2 levels | Half-silvered pane at 45 deg: 0.46 passes straight, 0.46 turns exactly 90 deg; the aim picks the turned direction |
| `ADNIPrism` | `Prism` | 1 x 1, 2 levels | One in, four out at 0.23 each, 90 deg apart around the prism's vertical axis, sharing one aimed pitch |
| `ADNIDiffuser` | `Diffuser` | 1 x 1, 1 level | Frosted dome. A beam becomes glow on a square of cells under it: 3x3 on the ground and level 1, 5x5 at level 2, 7x7 at 3, 9x9 at 4+ (centre cell skipped). Table in docs/OPTICS.md |
| `ADNILens` | `Lens` | 1 x 1, 2 levels | Squeezes the beam to half width (4x density), keeps 0.92 |
Hand mirror stays `UDNIHandMirrorComponent` on the character (0.75). All optics derive from `ADNIOpticStand : ADNIBuildable` (aim saved in `SaveAim`, after the base's SaveState).

Console (tests, shots): `dni.Optics.Spawn Class CellX CellY [Level] [Yaw]`, `dni.Optics.AimAt Index X Y Z`, `dni.Optics.Aim Index` (aim mode; -1 leaves), `dni.Optics.Look DX DY [1]`, `dni.Optics.Snap`, `dni.Optics.Report`, `dni.Optics.Clear`.

## 4. Aim mode (`Optics/DNIAimModeComponent.h`), agreed with PLAYER
`UDNIAimModeComponent : UActorComponent`, created by PLAYER on ADNICharacter.
```cpp
bool Begin(AActor* Optic, int32 Head = 0);   // flies the camera in; false if Optic is not aimable
void End(bool bConfirm);                     // flies back; bConfirm=false restores the aim it had on Begin
bool IsActive() const;
void AddLook(FVector2D MouseDelta, bool bPrecision); // mouse units x sensitivity; I apply 0.15x when bPrecision
void Nudge(FVector2D Arrows);                // one unit = 0.1 deg (x right, y up)
void Snap();                                 // Q: centre of the cell under the crosshair
void Zoom(float Scroll);                     // FOV 70 -> 25
const FDNIAimHud& GetHud() const;            // also pushed each frame to ADNIHUD::SetAimHud
```
The optic's `Interact` calls `ADNIPlayerController::BeginAdjust` today; PLAYER forwards it to `Begin`.

## 5. Ghost preview (BUILDER calls while a ghost of an optic shows)
`void UDNIOpticsSubsystem::PreviewGhost(AActor* Ghost)` each frame (null hides it). The ghost actor is the optic class with the DNIGhost tag;
I find the beam landing on it in the last solve, run its rule and draw the predicted path and patch. `AutoAim(ADNIOpticBase*)` is called by
the optic itself on `OnPlaced` when it stands in a beam (Sunspot: back towards the farm, low).

## 6. What I need
- **BUILDER:** the buildable base for optics: footprint (cells, levels), `IsGhost()`, an `OnPlaced(APawn*)` hook, F pick-up, save of my aim
  (I write my own `SaveState` and call `Super`). The ghost tick should call `PreviewGhost`.
- **PROGRESSION:** `UDNIUpgrades` getters: `float GetMirrorReflectivity() const` (0.80/0.88/0.94/0.98) and `float GetBeamClarity() const`
  (multiplier on loss per metre: 1, 0.6, 0.35). I read them with a fallback until they exist. Item ids above.
- **WORLD:** `DNILayout3.h`: `PerfectMirror` (glass centre), `Sunspot` (floor centre of the patch), `SlopePortal` (where the tunnel enters the hall),
  `BeamRadius` 45. Until then: `Optics/DNIOpticsLayout.h` (one switch).
- **LOOK:** beam materials keep the parameters listed in `docs/OPTICS.md` §Visuals. New: `M_DNI_DiffuseGlow` (decal or plane, params Colour,
  Strength, SquareHalf) and `M_DNI_Ring` (aim/fed ring).
- **UI:** `FDNIAimHud` (done by UI in DNIHUD.h); I push it each frame.
- **FACTORYART:** SM_Optic_Mirror (pivot at 150), SM_Optic_Splitter, SM_Optic_Prism, SM_Optic_Diffuser (dome top at 90), SM_Optic_Lens, origin at
  the footprint's bottom centre; glass planes face +X.

## Added 19:56: telescoping stands, sound
- **Stands telescope to the light.** On placing, an optic's head moves between 45 and 195 cm above the floor to the height that catches the most light crossing its cell in the last solve (`ADNIOpticStand::FitHeightToLight`, `DNIOpticsPreview::FindLightAtColumn`). The ghost preview uses the same rule and draws a ring at the head: bright when it catches the whole beam, dark grey when it catches no light. The height is saved (`SaveContents`). The Diffuser does not telescope.
  - Why: the main beam comes down at 30 degrees, so at a fixed 145 cm head it crosses cell x=12/13, not the Sunspot cells. Best cells to catch the full beam are x=13 (head ~115) and x=14 (head ~58). In cell 15/16 (the bleached floor itself) the beam is at the floor, so even the lowest head catches only part of it.
- **Sound** (AUDIO's names): Mirror.Grab / Mirror.Set when aim mode starts and ends; a Mirror.Creak loop whose volume follows how fast the aim turns; a Beam.Hum loop while the player's eye or chest is inside a lit beam; Place.Glass when any optic is placed.
- Meshes and materials load only for actors in a game world (`CanDress`). If the class defaults loaded them, the editor could no longer rebuild those materials.

## Signed off by the lead (22:30, 15 Dec)
These differ from BETA2_DESIGN and are approved as they stand:
1. Diffuser glow squares are odd-sized (3x3 / 3x3 / 5x5 / 7x7 / 9x9 by level, centre cell skipped), instead of 2/4/6.
2. The prism fans its four beams around its own upright axis at one shared, aimable pitch, not around the incoming beam.
3. The lens cannot be aimed: it squeezes the beam (x0.5 width, 0.92 through) and keeps its direction.
4. Distance loss starts at the tunnel portal (SlopePortal). The run from the Perfect Mirror to the portal is free.

## Non-beam lights (22:30)
- `RegisterCellLight(Owner, FirstCell, Size, Level, PowerPerCell)` / `UpdateCellLight(Handle, Power)` / `UnregisterCellLight(Handle)`. Example user: MACHINES' Grow Lamp.
- Each cell gets PowerPerCell (1.0 = a whole beam) every solve, credited straight down to the owners of that cell (RegisterCells). It reaches plants only through their cells, never through light boxes.
- Mirrors: minimum head height = glass half-height + frame + 4 cm (about 69 cm), so the 115 cm glass clears the floor when stood upright.
