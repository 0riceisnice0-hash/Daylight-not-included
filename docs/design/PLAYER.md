# PLAYER interface note (Beta 2). Owner: PLAYER. Files: `Source/DNI/Player/**` except DNIHUD, `Art/tools/**`.

## Key map (final; UI draws the controls screen from this, PROGRESSION words tutorial prompts from it)
| Input | Normal | Holding a buildable / build mode | Aim mode (inside an optic) |
|---|---|---|---|
| W A S D | walk (one jog speed, 450 cm/s) | same | locked (body waits where it stood) |
| Mouse | look | look (ghost follows crosshair) | **aims the beam** (screen centre = where beam goes) |
| Space | jump | jump | - |
| C or Left Ctrl (hold) | crouch (250 cm/s, eye 95 cm, lower capsule) | same | - |
| 1..9 | select hotbar slot | same (leaves build mode) | - |
| Mouse wheel | cycle hotbar | cycle hotbar | **zoom** |
| LMB | use held tool (pour / plant / raise mirror light / eat nothing); on a seed packet looking at a bed spot: plant | place; **hold and drag = line of beds/belts** (BUILDER) | **confirm** |
| RMB (hold) | hand mirror: steady aim (x0.25) | put the build item away (tap) | **precision** (x0.15) |
| E (tap) | interact: pick fruit, use lift/shop, rest in bed, fill can at spring, pet cat, **enter aim mode on a placed optic** | same | **confirm** |
| E (hold ~1 s) | on a planted crop: **dig it up** (seed back); a ring fills on screen | - | - |
| F | pick up the looked-at placed thing (full refund, instant) | same | - |
| R | - | rotate ghost 90 degrees | - |
| Z | undo last placement (refund) | same | - |
| B | open/close build menu (UI draws, BUILDER supplies data, choosing an item puts it in hands) | close menu | - |
| Q | - | - | **snap** aim to centre of cell under crosshair |
| Arrow keys | - | - | **nudge** 0.1 degree per press (hold repeats) |
| Tab | bag / inventory screen | same | - |
| Esc | pause menu (closes a screen first) | leaves build mode first | **confirm** and leave |
| F10 | pause menu (editor fallback) | | |
| J | open/close the journal (when no other screen is open) | same | - |
| F12 | photo mode: free camera (WASD move, E up, Q down, Shift fast); F12 or Esc leaves | - | - |
| X | - | **copy**: drag over an area (BUILDER's BeginCopy); C stays crouch | - |
| V | - | **paste** the last copy as a ghost: R turns it, LMB builds all, Z takes it all back (BeginPaste) | - |

Notes: Hotbar is 9 slots (1..9). Crouch never changes speed of anything else. No planting animation: LMB with a seed plants at once.

## What PLAYER provides
- `ADNICharacter` (unchanged public API, plus): `IsCrouched()` (engine), `GetHeldTool()`, `GetWaterFraction()` 0..1, `GetWaterWaterings()` = can contents in waterings (0..6), `RefillCan()`, `Respawn()` (to bed), `GetBedSpot` via `DNILayout3`.
- `ADNIPlayerController`: `IsAdjusting()` stays true while aim mode is active (so playtests and HUD keep working); `GetDigProgress()` 0..1 for the hold-E ring (UI); `GetHintKey/Text()`; `IsBuildMode()`.
- Held tools in first person: can, hand mirror, seed packets (per crop), build hammer, held fruit (per crop). Meshes are named `SM_Tool_*` in `Art/tools`.

## What PLAYER needs
### BUILDER (`UDNIPlacementComponent`, on the character)
Keep these exact names (they exist now): `Choose(FName)`, `StopBuilding()`, `GetChosen()`, `IsPlacing()`, `PressPlace()` (called on LMB down), `ReleasePlace()` (LMB up; hold between = drag line, BUILDER owns the line/L path logic and the cost ghost), `Rotate(int32)`, `Undo()`, `SetAllowed(bool)`, `GetNote()`, `IsGhostValid()`.
Needed new: `bool Cancel()` (RMB tap: drop an in-progress drag, else StopBuilding), and the build menu's data (`GetBuildCatalog()` or similar) for UI. F (pick up) goes through `IDNIInteractable::AltInteract` on the buildable, so buildables need `GetAltHint` = "Pick up". Please confirm.
### OPTICS (aim mode)
Please land `Optics/DNIAimModeComponent.h` (stub first), an actor component I add to the character:
`bool Begin(AActor* Optic)` (called from the optic's `Interact`, or by me on E), `void End(bool bConfirm)`, `bool IsActive() const`,
`void AddLook(FVector2D MouseDelta, bool bPrecision)` (raw mouse units, I pass sensitivity-multiplied delta; you apply degrees), `void Nudge(FVector2D Arrows)` (x right, y up, units of presses; you apply 0.1 deg),
`void Snap()`, `void Zoom(float Scroll)`. You own the camera fly-in/out (via a view target or camera component swap) and the HUD data; I freeze movement, hide held tools, and route keys while `IsActive()`. I release on Esc/E/LMB by calling `End(true)`.
Until your component exists I keep the old `BeginAdjust(AActor*, int32)` path working.
### CROPS
`bool CanDigUp() const` and `void DigUp(ADNICharacter* By)` on `ADNICropPlant` (seed back, bed spot freed). E tap keeps calling `Interact` (pick/plant). Please also expose the plant's seed item name for held seed packets and held fruit mesh name (`GetFruitMesh()`), or tell me the naming convention.
### PROGRESSION / INTEGRATOR
`UDNIInventoryComponent::HotbarSlots` 8 -> **9** (Core/DNIGame.h, not mine). Also item ids for new crops' seeds/fruit. Tutorial prompt keys: use the table above.
### HOME / WORLD
`DNILayout3.h`: `PlayerStart` (foot of ramp, facing up the slope), `BedSpot` (location+yaw) and `SpringSpot`. Bed actor should be an `IDNIInteractable` hint "Rest" calling `ADNICharacter::RestAtBed()`.
### SAVEPERF
`ADNICharacter::SaveState` still writes the can; add respawn point: I will call `UDNISaveSubsystem::SaveNow()` on rest. Tell me the call name.
### UI
Controls screen from the table. I expose `GetDigProgress()`, `GetHintKey/Text`. Farmer body: UI owns `UDNIFarmerBody`; I will attach it to the character (hidden from own camera except below the neck line / as feet) once UI says which flags make it safe; I need `SetOwnerNoSee`/`bOnlyOwnerSee` split: legs+torso visible, head hidden. Message me the component name and the bone list.

## Numbers
Jog 450 cm/s, crouch 250, crouch eye 95 cm / stand 158 cm, capsule half height 84 / crouched 54. Can: 6 waterings (CanSeconds = 6 x ShortestPour 1.1 s = 6.6 s). One click always pours 1.1 s. Dig hold 1.0 s. Reach 260 cm.
