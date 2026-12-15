# Lighting

One solve decides where light goes. Crops, the visible beam, its landing patch and the glow all read that solve.

```
ADNISunSource --rays--> UDNIOpticsSubsystem --segments--> ADNIBeamVisuals   (what you see)
                              |   ^
                              |   +-- IDNIOpticalSurface (ADNIMirror) redirects rays
                              +-----> IDNILightReceiver  (crops) gets summed power, every solve
```

## What the level needs

Anchors are in `Core/DNILayout2.h` (`DNICavern`).

| Actor | Where | Notes |
|---|---|---|
| `ADNISunSource` | `Crack` | Shines at `LightPool`. The cylinder between them, radius 110, must stay clear of rock. |
| `ADNILightingRig` | (0, 0, 0), one only | Sky, fog, exposure, sky glow from the crack, dim pools of light across the cavern. Do not add other fog, sky light or post-process volumes. |
| `SM_Cavern_Outside` | origin | **Lighting channel 1 only.** The outdoor sun is on channel 1, so it cannot leak into the cave. |
| `SM_Cavern_Backing` | origin | Hidden shell that blocks light. Casts shadows; keep it out of Lumen, distance fields and the light trace. |
| `ADNIBeamVisuals` | optional | Spawned automatically. Place one only to tune its look in the level. |

Everything else stays on lighting channel 0. `tools/materials_light.py` builds the beam materials and the cavern's rock, water and glow-worm
materials; the level build runs it. The beam only exists while the game runs, so the editor viewport looks dark.

## The solver

- 256 parallel rays in a fixed pattern, equal power each and packed closer towards the middle.
- Ray count, bounces (6) and losses are gameplay data, never graphics settings. Subsystem limits are config values under
  `[/Script/DNI.DNIOpticsSubsystem]` in `DefaultGame.ini`; `RayCount` is on the sun source, `Reflectivity` (0.85) on the mirror.
- Solves on the frame something asks (`RequestSolve`), otherwise 12 times a second so moved objects are noticed.
- Traces are complex (per triangle) on `DNI_LightBeam`, so light stops on the rock you see.
- Runaway guards: bounce limit, segment limit, minimum power, and a ray ignores the actor it just left. Optics cannot
  create energy: if one returns more than it got, the solver scales it down.
- `dni.Beam.Debug 1` draws every ray.

## The visible beam

Each straight run of beam becomes a 64x64 map across its section: where light starts, where it stops, how strong it is.
The outline is cut clean where the rays thin out to half the density at the rim. `SunSharpness`, `ReflectedSharpness` and `AimedSharpness`
set how tight that cut is: the sun shaft melts into the air, the beam being aimed has a hard edge. Strength is compressed before
drawing, so the middle of a patch keeps its rock detail.

Two beams leaving one optic are drawn separately when they point more than about 10 degrees apart or there is empty air between them.
The beam being aimed comes from `UDNIOpticsSubsystem::GetAimedEmitter()`. It gets a light and a shadow map first, then the strongest runs.

- **Surfaces** are lit by a shadow-casting spot light whose light function reads the map. That trims the cone to the
  real beam at every distance, so patch, shaft and solver agree when a post blocks half of it. Shadow maps add the
  fine detail, such as leaves. Lumen carries the bounce.
- **The shaft** is one box per run, ray-marched through the same map, with drifting dust.
- **Motes** hang in the cave on a fixed grid. The beam reveals the ones it crosses.
- **Landing points** get a small warm light without shadows and a soft halo.

Volumetric fog is only a light extra haze. Its grid is too coarse to draw the beam cleanly.

Known limits:
- The spot light starts from the middle of the mirror, while the real beam is parallel. An obstacle close to the mirror
  can cast a shadow slightly larger than the solver's. Nearer the plants the difference is small.
- Surfaces stay lit up to about 60 cm past where a ray stopped, fading, so a plant is lit all through and not just to
  its hitbox. With shadows off, that much light can show behind a thin object.
- The shaft does not appear in mirror reflections.

## The cavern

Distance reads as dark rock in front of dim light. `ADNILightingRig::Pools` places those lights: the first two sit over the farm
(`FarmFill`), the rest mark out the far side (`FarPools`). Haze is thicker low down (`FogDensity`, `FogFalloff`).
Two of the far lights are aimed at the Lookout view and the far bridge. Two faint directional lights (`ShapeLight`) show the form of the rock.
The sky seen through the crack has its own brightness (`SkyBrightness`) and the fog stops at 140 m so it cannot cover it.
`SkyIntensityLumen` is kept low to balance that: raise `SkyBrightness` and the whole cave brightens unless it comes down too.
The beam being aimed is drawn stronger (`AimedBoost` on the beam visuals).

`M_Cavern` needs no UVs. Layers of stone follow world height with a slow warp, so they line up across tiles.
Vertex colour: R baked occlusion, G earth, B wetness, A worn edges.

## CVars

All are scalability CVars, safe to change while running.

| CVar | Default | Low | What it does |
|---|---|---|---|
| `dni.Beam.Shaft` | 1 | **1** | Dusty shaft. Keep on: it is how the beam reads without fog. |
| `dni.Beam.ShaftSteps` | 20 | 8 | Samples per pixel, 6 to 32 |
| `dni.Beam.ShaftScale` | 1 | 1 | Shaft brightness. Already raised automatically when volumetric fog is off. |
| `dni.Beam.Motes` | 260 | 60 | Most motes at once, up to 1000 |
| `dni.Beam.Shadows` | 1 | 1 | Shadow maps on beam lights. At 0 blocking still works from the solve. |
| `dni.Beam.MaxLights` | 8 | 6 | Beam runs with their own light. A run without one leaves no patch. |
| `dni.Beam.ShadowLights` | 3 | 1 | How many of those cast shadow maps. Blocking still works from the solve. |
| `dni.Beam.PoolShadows` | 1 | 0 | Shadows from the far light pools marked for it |
| `dni.Beam.FogScale` | 1 | 0 | Beam haze in volumetric fog |
| `dni.Beam.FillScale` | 1 | 1 | Warm light at landing points. Already doubled automatically when Lumen is off. |
| `dni.Beam.GlowScale` | 1 | 1 | Halos |
| `dni.Beam.AmbientScale` | 1 | 1 | Cool cave fill |
| `dni.Beam.SkySpillShadows` | 1 | 0 | Shadows from the soft light at the opening |

Keep `r.LightFunctionQuality=1` at every level. At 0 the beam falls back to a plain cone that only fits its main
landing point.

## Adding things

No solver edits, and the visuals follow by themselves.

**A second mirror:** place another `ADNIMirror`. Light that reaches it bounces on.

**A splitter:** let half through and reflect half.

```cpp
void ADNISplitter::InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out)
{
	FDNILightRay Through = In;
	Through.Origin = Hit.ImpactPoint;
	Through.Power = In.Power * 0.5f;

	FDNILightRay Side = Through;
	Side.Direction = DNIOptics::Reflect(In.Direction, GetActorForwardVector());

	Out.Add(Through);
	Out.Add(Side);
}
```

Its actor needs a component that blocks `DNI_LightBeam`, and should call `RequestSolve()` when it moves.

**A solar panel:** use the light it is given.

```cpp
void ADNISolarPanel::BeginPlay()
{
	Super::BeginPlay();
	GetWorld()->GetSubsystem<UDNIOpticsSubsystem>()->RegisterReceiver(this);
}

void ADNISolarPanel::ReceiveLight(const FDNIReceivedLight& Light)
{
	Watts = Light.Intensity() * MaxWatts;
}
```

`ReceiveLight` runs once per solve, not once per frame, so store the value and use it in `Tick`.
An actor can implement both interfaces: it is then credited only with the light it did not send on.
