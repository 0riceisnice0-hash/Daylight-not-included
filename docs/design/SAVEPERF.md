# SAVEPERF interface note (Beta 2)

## Save format v3 (`Source/DNI/Save/DNISaveFormat.*`)
- File version 2 wraps a farm state of version 3. Beta 1 files (state version 1) are detected: the slot reports `bOldFarm` and `bUnreadable`
  (Continue skips it). UI shows `UDNISaveSubsystem::GetOldFarmMessage()` and offers "New farm" on that slot. The old file is copied once to
  `Farm<N>.beta1.dni` before a new farm's first save replaces it. A newer-than-this-game file is `bUnreadable` without `bOldFarm`.
- Records: named things (subsystems, level actors, components; fixed `GetSaveId`) and **built things** (id empty): class, full transform,
  grid cell (X, Y), level (Z), rotation in quarter turns, and the buildable's own `SaveState` block. Built things are sorted (level, Y, X, class)
  so two saves of one farm are byte-identical.
- **Everything the player changes just implements `IDNISaveable`.** Per-actor state (belt items, bed plants, optic aim, harvester) goes in the actor's
  `SaveState`. World-wide state (power network, orders, reputation, upgrades, tutorial step) goes in a `UWorldSubsystem` or `UGameInstanceSubsystem`
  that implements `IDNISaveable` with a **fixed** `GetSaveId` (for example `DNI.Tutorial`, `DNI.Upgrades`, `DNI.Orders`, `DNI.Power`). Inventory and money are already saved.
- Start `SaveState` with your own version int. Read must tolerate older versions of your own block.
- **References between built things** (cable to pylon, harvester to belt): never store a pointer. Use
  `DNISaveFormat::ActorToRef(Actor)` when saving and `DNISaveFormat::RefToActor(Ref)` when loading. All actors exist before any `SaveState` runs.
- Built actors are respawned with `SpawnActor` at their saved transform, so **register in the grid in `BeginPlay` from the transform**, not from state.
  After everything has loaded, `DNISaveFormat::OnAfterRead()` fires (BUILDER: rebuild occupancy and connections there; the old plan was `SettleAfterLoad`).
- Rotations must be multiples of 90 degrees on the grid; the round trip counts anything else.
- Safety kept from Beta 1: save on window close, no write without pawn and inventory, `.new` then `.old`, whole copies preferred.
  Autosave every 2 min and after milestones. `UDNISaveSubsystem::Rest()` is for the hut bed: PLAYER/HOME call it from the bed's Interact.

## Checks (Development builds)
- `dni.Save.Coverage`: what is saved and which `/Script/DNI` actors are NOT (owners: fix those). Output `Saved/save_coverage.txt`.
- `dni.Save.Stress [scale]`: big generated factory (1000+ belts with items, 300 beds, 40 harvesters, 30 optics). Picks up Beta 2 classes by name when they exist
  (`DNICropBedTile`, `DNIHarvester`, `DNIDiffuser`, `DNIPrism`, `DNISplitter`). Owners: tell me your final class names.
- `dni.Save.RoundTrip`: write, load back into the live world, write again, compare. Output `Saved/save_roundtrip.txt` (PASS needs 0 differences).

## Settings (`UDNIGameUserSettings`, static getters, safe every frame)
| Setting | Getter | Default | Range |
|---|---|---|---|
| Master / Music / Sfx / Ambience volume | `GetVolume(EDNIVolume)`, `GetEffectiveVolume` | 0.8 / 0.6 / 1 / 0.8 | 0..1 |
| Mouse sensitivity | `GetMouseSensitivity()` | 1 | 0.1..3 |
| Aim precision factor (RMB in aim mode) | `GetAimPrecisionFactor()` | 0.15 | 0.05..0.5 |
| Field of view (horizontal) | `GetFieldOfView()` | 90 | 70..110 |
| Sun glare | `GetSunGlare()` | 70 | 0..100 |

`OnChanged` fires on any change. Master is applied to the audio device directly; AUDIO multiplies its buses by `GetEffectiveVolume`.
UI adds sliders in `SDNISettingsMenu` using the `Set*` functions (`SetVolume`, `SetAimPrecisionFactor`, `SetFieldOfView`).
- AUDIO: read `GetEffectiveVolume(Music/Sfx/Ambience)` on `OnChanged`. PLAYER: camera FOV from `GetFieldOfView()`. OPTICS: aim speed = sensitivity * (RMB ? precision : 1).
