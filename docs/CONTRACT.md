# Daylight Not Included: shared contract (demo)

One scene, one project, one integrator. Read this, `Source/DNI/Core/DNITypes.h`, `Source/DNI/Core/DNILayout.h` first.
Engine: **UE 5.9**, installing to `C:\Users\zacpl\Epic Games\UE_5.9`. Check APIs against its headers as they land; do not trust memory of older versions.
Compiler: MSVC 14.44 at `D:\VSBuildTools`.

## The moment
Walk into a dark cave, turn a mirror, see the beam catch the crop bed, grow the first tomatoes.
Look: a really good cartoon game's working underground farm. Chunky proportions, practical factory kit, warm gold light
against cool blue-grey rock. NOT cottagecore, NOT a neon laser in a black room, NOT a box, cliff overhang or stone doorway.

## Space (Unreal cm, X forward, Y right, Z up, floor z=0)
| Thing | Value |
|---|---|
| Player start (feet) | (-560, 40, 0), facing +X |
| Mirror pivot | (-150, -180, 150); panel 110 x 90 |
| Sky opening centre | (600, -380, 560): high in the far-left corner, about 170 wide x 150 high, irregular |
| Sun travel direction | opening -> mirror pivot, about 28 deg down. Beam radius 34 |
| Bed | centre (250, 80), 110 in X by 360 in Y, soil top z=45 |
| Plants | 6 along Y, spacing 55, centred on the bed. Plant 0 is at lowest Y |
| Cave interior | x -720..640, y -520..460; ceiling about 280 near the player, rising unevenly to about 620 only around the opening |

Must stay clear of rock and props: the cylinder opening -> mirror (radius 45), the fan mirror -> whole bed (radius 60),
and a walkable route >= 120 wide from the start to the mirror and around the bed. The light must still be *able* to hit
walls, posts and crates when aimed there.

## Blender -> Unreal
Blender metres; Blender (x, y, z) = Unreal (x/100, -y/100, z/100). FBX, axis_forward='-Y', axis_up='Z', apply transforms.
Room-scale meshes keep the world origin; props have the origin at their base or pivot. One FBX per asset in `Art/export/`,
listed in `Art/export/manifest.json` (name, file, kind room|prop|plant, pivot, materials, collision simple|complex, tris).

Names the code and level script depend on:
- `SM_Cave_Shell` (may be split `SM_Cave_*`), `SM_Outside` (ravine slope + village seen through the opening)
- `SM_Mirror_Base` (static, floor origin), `SM_Mirror_Yoke` (yaws, origin at pivot), `SM_Mirror_Panel` (pitches, origin at pivot, reflective face looks along +X)
- `SM_CropBed` (origin floor centre)
- `SM_Tomato_S0..S3` (seedling, young, flowering, full; origin at soil, full plant about 95 cm tall), `SM_Tomato_Fruit` (origin at stem tip)
- `Art/export/tomato_fruit_points.json`: 5 fruit points in plant-local Unreal cm
- `SM_Prop_*`: crate, lamp, framing, pipes, tools and so on; placements in `Art/export/placements.json`
Material slots: `M_Rock M_Dirt M_Metal M_MetalPainted M_Wood M_Glass_Mirror M_Leaf M_Stem M_Tomato M_Soil M_Village M_Grass`. Textures: `Art/textures/T_<Material>_{BC,N,ORM}.png`.
`M_Tomato` has scalar param `Ripeness` 0..1 (green -> red).

## Light rules
- `UDNIOpticsSubsystem` (Optics/) solves a bundle of rays (DNITypes.h). Trace on `DNI_LightBeam`. Hit component/actor implements
  `IDNIOpticalSurface` -> redirect; `IDNILightReceiver` -> credit; otherwise the ray ends there and lights that spot.
- Max bounces, ray count and losses are data. New optics/receivers must need no solver edits.
- The visible beam, the hit patch and received power all derive from the SAME solve. No separate aim logic anywhere.
- Gameplay is identical at every graphics setting.
- Solver API used by others: `UDNIOpticsSubsystem::RegisterReceiver(UObject*)`, `UnregisterReceiver(UObject*)`,
  `GetLastSegments()` -> `TConstArrayView<FDNIBeamSegment>` (Start, End, Power, Radii, Bounce, HitActor), `SolveNow()`.
- The mirror actor is `ADNIMirror` (Optics/): `AddAim(float YawDeg, float PitchDeg)`, `SetAim`, `GetAim() -> FVector2D`, aim limits, `OnAimChanged`. Player code calls it and never touches its transforms.

## Crop rules
`ADNICropPlant` (Crops/), one actor per plant, implements IDNILightReceiver. `Growth` 0..1 only rises while lit; keeps its value in the dark.
Lit by the main beam: seedling to ripe in about 25 s. Growth pauses without light; ripe at 1.0; first ripe tomato pickable.
The receptor hitbox must be reachable when the plant is a seedling and honest to what is visible.

## Player
`ADNICharacter`, `ADNIPlayerController`, `ADNIGameMode`, `ADNIHUD` in Player/. WASD + mouse. E to take/release the mirror;
while held the mouse aims it, Shift = fine, Esc/E/walking away releases. E also picks fruit. Build Enhanced Input in C++, no assets.

## Settings
Settings/: `UDNIGameUserSettings`, quality Low/Medium/High/Epic, resolution scale, window mode, vsync; Slate menu
`SDNISettingsMenu` opened by the controller via `UDNISettingsSubsystem::ToggleMenu(APlayerController*)`. Low must not depend on Lumen or volumetric fog for beam readability.

## Testing
Testing/: `-DNIPlaytest` drives the real character through real input paths, saves screenshots and a JSON report to `Saved/Playtest/`.
Tests may read state but never set Growth or light directly.

## File ownership (nobody edits outside their row)
| Role | Owns |
|---|---|
| Integrator (main session) | Core/, *.uproject, Targets, Build.cs, Config/Default{Engine,Game}.ini, Content/, tools/build_level.py, tools/layout.json, this file |
| 1 Cave and art | Art/ |
| 2 Beam and lighting | Source/DNI/Optics/, tools/materials_light.py, docs/LIGHTING.md |
| 3 Player and crops | Source/DNI/Player/, Source/DNI/Crops/ |
| 4 Performance and settings | Source/DNI/Settings/, Config/DefaultScalability.ini, Config/DefaultGameUserSettings.ini, docs/PERFORMANCE.md |
| 5 Playtest | Source/DNI/Testing/, docs/PLAYTEST.md |
Need a contract change? Say so in your report; do not just do it.
C++ comments: short, only for what the code cannot say. Never claim something was compiled or run unless it was.
