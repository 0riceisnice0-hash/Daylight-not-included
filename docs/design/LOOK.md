# LOOK interface note (Beta 2)

Owner of lighting, mood, post-process, beam/patch materials, dust, glare, fireflies, Art/textures, Art/fx. Files: `Optics/DNILightingRig.*`,
`tools/materials_light.py`.

## Materials (built by `tools/materials_light.py`, run first by the level build)
Name a mesh slot exactly like this and the importer uses it (they are in `ROCK_SLOTS`):

| Slot / asset | For | Notes |
|---|---|---|
| `M_Hollow_Rock` | cave walls, ceiling, ramp, pillars (WORLD) | World-aligned (needs no UVs). Warm honey/umber layers, cool shade high up, moss on damp up-facing rock. Vertex colour: R baked AO, G earth, B wetness/moss, A worn edges (same as M_Cavern) |
| `M_Hollow_Floor` | the farm floor and home floor (WORLD) | No UVs, vertex colour not needed. Faint 100 cm cell seams, the Sunspot bleached with a worn ring (drawn from world position, so any floor mesh gets it), grid-on-demand and home-zone tint |
| `M_Hollow_Crystal` | crystal veins (HOME) | Glints rise within ~2.6 m of the beam line |
| `M_Hollow_Glowcap` | glowcap mushrooms (HOME). Scalar `Strength` (2.2) | |
| `M_Hollow_Lantern` | lantern glass (HOME/FACTORYART decor). Scalars `Strength` (6), `Phase` | Light itself comes from the rig; this is the glowing glass only |
| `M_DNI_Sun` | blazing Perfect Mirror: put on a camera-facing plane, `Strength`/`Colour` | OPTICS' SunDisc already uses it |
| `M_DNI_Mirror` | the Perfect Mirror's glass | existing |

## MPC_DNI_Light (`/Game/Materials/Light/MPC_DNI_Light`), parameter collection
Scalars `GridOn` (0..1), `GridRadius` (cm, 900), `PaintedReflection`. Vectors `GridCentre` (xyz), `HomeMin`/`HomeMax` (xy, cm; equal = no zone),
`SunspotCentre`, `SunspotRadii`, `BeamPoint`, `BeamDir`.
- **BUILDER's overlay** writes `GridOn`, `GridCentre`, `HomeMin`, `HomeMax` each frame it builds (Set...ParameterValue on the world's
  `UMaterialParameterCollectionInstance`). `GridOn` 0 costs nothing visible. The floor draws the cell lines near `GridCentre` and tints the home zone red.
- **The rig** writes `SunspotCentre/Radii`, `BeamPoint`, `BeamDir` at BeginPlay from its properties below.

## ADNILightingRig (one per level, origin; INTEGRATOR spawns it if WORLD does not)
- Hollow frame properties, defaults from BETA2_DESIGN s1: `SunDirection` (0.866, 0, -0.5), `TunnelMouth` (-3000, 2100, 2400), `HomeCentre` (3100, 2100, 0),
  `Sunspot` (1550, 2100, 0), `SunspotRadii`. **WORLD: tell me the final numbers (DNILayout3.h) and I will set the defaults to match.**
- Lanterns (`Lanterns`, `LanternScale`, `LanternFlicker`): warm honey point lights round HomeCentre, a slow candle breath. They are lights only and
  never credit a plant or generator (only OPTICS' solver does).
- Fireflies (`dni.Fireflies`, default 24, Low 8): glowing sprites drifting over the farm side of home.
- Cool blue-green pool lights over the hall; the far -X end is dimmer. Warm/teal grade in post. Glare clears in ~0.3 s (kept).
- CVars: `dni.Fireflies`, `dni.LanternShadows`, plus the existing `dni.Beam.*`, `dni.SunGlare`.

## Needs
- WORLD: material slot names above; final Layout3 numbers; mesh vertex colour as in M_Cavern (or none: floor does not need it).
- BUILDER: write the MPC params for the grid overlay.
- OPTICS: tell me if the beam line differs from `Sunspot`/`SunDirection`; retire the old DNICavern::Crack sun placement for the new cave.
- HOME: use the Hollow materials; the Perfect Mirror blaze is `M_DNI_Sun` on a billboard.
