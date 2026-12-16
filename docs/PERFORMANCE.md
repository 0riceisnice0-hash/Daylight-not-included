# Performance and graphics settings

Nothing below has been measured yet. Budgets are targets. The results table is filled only from real `-DNIPerf` runs.

## Presets
Levels live in `Config/DefaultScalability.ini` as differences from the engine's `BaseScalability.ini`. One setting cannot
live there: the engine rejects `r.AntiAliasingMethod` in that file, so `UDNIGameUserSettings` sets it.

| | Low | Medium | High (intended look) | Epic |
|---|---|---|---|---|
| Aimed at | older or integrated-class GPU | mid-range card from a few years ago | RTX 4060 Ti class | headroom, screenshots |
| Bounce light | none; warm fill lights stand in | Lumen, cheapest gather | Lumen screen probes | Lumen, denser probes |
| Reflections | captures only | screen space | Lumen, half resolution | Lumen, full resolution |
| Beam shadows | on, ordinary shadow maps, 1024 | on, virtual shadow maps | on, virtual, softer edges | on, virtual, softest |
| Volumetric fog | off | off | on, 8 px cells, 64 slices | on, 8 px cells, 128 slices |
| Beam shaft mesh | on, 8 steps | on, 14 steps | on, 20 steps | on, 32 steps |
| Dust motes | 60 | 140 | 260 | 400 |
| Beam lights | 2 (sun to mirror, mirror to bed) | 3 | 4 | 4 |
| Upscaler | TAA | TSR | TSR | TSR |
| Internal height aimed for | 720 | 1080 | 1440 | 1800 |

- Picking a preset also sets the resolution scale to reach that internal height, between 50% and 100%. At 4K this gives
  Low 50% (the floor, so 1080 lines), Medium 50%, High 67%, Epic 83%. The player can change it afterwards.
- The shaft mesh, the hit patch and the beam light's shadows are on at every level. Optics brightens the shaft when fog is
  off and the fill when Lumen is off. Beam aim, received light and growth come from the solver and do not read any of this.
- Stock Low had to be corrected: it disables all dynamic shadows and light functions, and halves light draw distance.
- Motion blur, lens flares and colour fringe are off at every level.

**A value in `DefaultEngine.ini` `[/Script/Engine.RendererSettings]` or `[SystemSettings]` beats every preset.** Do not put
`r.VolumetricFog`, `r.Shadow.Virtual.Enable`, `r.AntiAliasingMethod`, `r.VSync` or anything from `DefaultScalability.ini` there.

## First run
The engine's benchmark runs once, then the choice is saved. Thresholds are the engine's: High needs GPU index 115 and CPU 42,
Medium needs GPU 42 and CPU 18, anything less is Low. An unusable result means Medium. Epic is never picked automatically.
To run it again, delete `GameUserSettings.ini` under `Saved/Config` (for a packaged game, under its own `Saved` folder).

## Budgets

| Preset | Target | Frame | GPU | Game thread | Render thread |
|---|---|---|---|---|---|
| Low | 30 fps on integrated-class, 60 on an older card | 33.3 / 16.6 ms | 28 / 14 ms | 8 ms | 10 ms |
| Medium | 60 fps | 16.6 ms | 14 ms | 6 ms | 8 ms |
| High | 60 fps on the test machine at 4K output | 16.6 ms | 14 ms | 6 ms | 8 ms |
| Epic | 30 fps or better on the test machine at 4K output | 33.3 ms | 30 ms | 6 ms | 8 ms |

1% low should stay above two thirds of the target rate.

## Measuring
```
DaylightNotIncluded.exe -DNIPerf
DaylightNotIncluded.exe -DNIPerf -DNIPerfSeconds=15 -ResX=1920 -ResY=1080 -windowed
```
Use a packaged Development build (`tools/package.bat Development`). In Shipping the engine compiles out its GPU timers (`HAS_GPU_STATS`), so `gpu_ms` may
be `null` there; frame times still count. Close other GPU programs and leave the game window focused.

For each preset it visits five views to warm up, waits up to 60 s for pipeline compilation, then records each view (6 s by
default, after 1 s to settle). Vsync and the frame limit are off during the run. It writes `Saved/Perf/Perf_<time>.json`, puts the
player's settings back and quits. It uses its own camera and never moves the player, mirror or crops.

Read the file like this:
- `low_1pct_fps`: average of the slowest 1% of frames, as a rate.
- `game_thread_ms`, `render_thread_ms`: working time without waits. `gpu_ms` is null, not zero, if there is no timer.
- `pipelines_still_compiling` or `window_lost_focus` true: run it again.
- `cvars`: values read back during the run. If Low shows `r.VolumetricFog` 1, something outranks the presets.

Limits: the mirror stays where the level puts it, so a fully lit, fully grown bed is not covered. The views were placed from the
layout numbers and need one look in the finished level, in case a prop blocks a camera.

## Results
Test machine: Ryzen 7 2700X, RTX 4060 Ti 8 GB, 32 GB RAM, 3840x2160 desktop. It is the only machine available. Anything said
about weaker hardware is an estimate until someone measures it there; running Low on this machine does not stand in for that.

| Date | Machine | Build | Preset | Output | Internal | Avg fps | 1% low | GPU ms | Game ms | Render ms | File |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 15 Dec 2026 | test machine | Beta 1 package, Development | Low | 3840x2160 | 1920x1080 (50%, TAA) | 88 | 48 | 5.3 | 3.4 | 11.4 | Saved/Perf/Perf_2026.12.15-00.36.25.json |
| 15 Dec 2026 | test machine | Beta 1 package, Development | Medium | 3840x2160 | 1920x1080 (50%, TSR) | 111 | 63 | 6.7 | 3.3 | 9.0 | same |
| 15 Dec 2026 | test machine | Beta 1 package, Development | **High (picked on first run, 67%)** | 3840x2160 | 2573x1447 (TSR) | 66 | 10 | 13.8 | 3.4 | 15.1 | same |
| 15 Dec 2026 | test machine | Beta 1 package, Development | Epic | 3840x2160 | 3187x1793 (83%, TSR) | 33 | 3 | 28.7 | 3.6 | 30.0 | same |

Off-screen (no window), fresh settings, 6 s a view, the mounted mirror lit and aimed at the bed. Low ran first, so its start view may
include warm-up (its render thread is slower than Medium's). Per view on High: start 66, shaft 67, bed with the lit mount 60, lookout 67,
lookout_side 72, back at the farm 66.

**Open: the High and Epic 1% lows come from one view.** In `lookout_side` the slowest frames reach 145 ms (High) and 447 ms (Epic) and the
RHI thread jumps (8.3 and 21.7 ms against about 2.8 elsewhere); the five other views have 1% lows of 34 to 44 on High. The measuring
already visits every view once and waits for pipeline precaching before it measures, so it is probably not first-sight shader
compiling. The next step is a traced run of High twice (`-DNIPerfPresets=2,2`, which also logs every frame over 50 ms as `[Perf] hitch`).

## Packaging
Shipping, IoStore, compressed, only the `Cave` map: `tools/package.bat` already asks for these.

`package.bat` passes its own configuration, so `BuildConfiguration` and `ForDistribution` only matter when packaging from the editor.

Suggested additions to `DefaultGame.ini` `[/Script/UnrealEd.ProjectPackagingSettings]`:
```
BuildConfiguration=PPBC_Shipping
ForDistribution=True
IncludeDebugFiles=False
bSkipEditorContent=True
```
IoStore, Oodle compression, shared shader code, English only, and no crash reporter are already engine defaults in 5.9.
Check the packaged game after `bSkipEditorContent`: the beam uses `/Engine/BasicShapes`, which is engine content, not editor content.

First-run hitches: PSO precaching is on by default in 5.9 and holds back objects until their pipelines are ready, so keep it
on. Precaching cannot foresee every pipeline. If a first run on a cleared driver cache still hitches, record a bundled
pipeline cache. Do not switch that on in advance: it needs recorded files to be of use.

## Save round trip on the stress farm (SAVEPERF, 15 Dec 2026, editor game off-screen, Development)
`sh tools/saveperf_roundtrip.sh` (`dni.Save.Stress 1`, `dni.Save.RoundTrip`): 1420 built things (1050 belts with 2100 items, 300 beds, 40 harvesters, 8 mirrors, 8 beam splitters, 7 diffusers, 7 prisms) + 6 named, 286,545 bytes.
- Write 17.6 ms. **Read 4847 ms** (destroys and respawns 1420 actors, then loads state). Result: **PASS, 0 differences**, 0 built things off a quarter turn.
- Hot spot to look at: the 4.8 s load is spawn cost of 1420 actors (component creation, BeginPlay registration); a real farm load will hide it behind the loading screen, but BUILDER should check BeginPlay/grid registration per actor.
- Not saved (by design or for the owner to confirm): DNICropPlant x301 (bed saves its plants), SunSource, LightingRig, DripPool, NoticeBoard, Farmer.
- Not measured yet: frame rate on the stress farm, PSO cache, cold/warm start.

### Save round trip, build of 21:22 (batching partly landed)
1764 buildings (1090 belts with items, 581 beds, 40 harvesters, 20 pylons, 4 generators, 30 optics): PASS, 0 differences; write 13 ms, read 2277 ms (earlier 1420-building farm: 4847 ms).
Per class spawn cost: CropBed x580 1643 ms (2.8 ms each), Conveyor x1090 153 ms, Harvester x40 42 ms, BeamSplitter x8 64 ms, Diffuser x7 40 ms, Prism x7 36 ms, Pylon x20 12 ms, Mirror x8 7 ms; state loading about 3 ms in all; OnAfterRead 10 ms. Target under 1 s: beds are the hot spot (CROPS told).
After CROPS' art cache (PR #20, DLL 22:08): same 1764-building farm reads in 1641 ms (CropBed x580 1057 ms = 1.8 ms each, Conveyor x1090 158 ms, Harvester x40 33 ms, optics ~120 ms, OnAfterRead 9 ms). PASS, 0 differences. Next: lazy plant components.

### Round trip with planted beds, build of 23:05 (CROPS lazy plant components, PR #31)
1794 buildings (1120 belts, 581 beds with tomatoes on 2 of 3, 40 harvesters, 20 pylons, 4 generators, 30 optics): PASS, 0 differences; write 16.8 ms, read 1590 ms.

### Stress farm frame rate, High, 1920x1080 internal 100%, Hollow floor (23:11, `sh tools/saveperf_stressperf.sh`, -DNIStress)
Farm: 1120 belts (2160 items), 580 beds, 40 harvesters, 30 optics, 24 other. Saved/Perf/Perf_2026.12.15-23.11.25.json.
| View | Avg fps | 1% low | Game ms | Render ms | GPU ms |
|---|---|---|---|---|---|
| overview | 21.5 | 3.9 | 44.8 | 29.1 | 12.3 |
| belts | 23.7 | 8.7 | 41.3 | 27.2 | 11.7 |
| harvesters | 22.7 | 5.7 | 43.1 | 27.0 | 12.4 |
| all | 22.6 | 5.2 | 43.0 | 27.8 | 12.1 |
**Fails the 60 fps goal by a wide margin. The GPU is fine (12 ms); the game thread (43 ms) and render thread (28 ms) are the problem**, so it is per-object CPU cost, not shading. Next: ablation views to name the owner.

### Hand-over (SAVEPERF, stopped 16 Dec 00:00)
- Load of the stress farm: 4.85 s -> 2.28 -> 1.64 -> 1.59 s (1794 buildings). Beds were the cost (plant components); target under 1 s not yet met. Re-measure with `sh tools/saveperf_roundtrip.sh` (per-class lines "Save: load took" are in the game log).
- Frame rate on the full stress farm (High, 1920x1080): 22.6 fps, game thread 43 ms, render 28 ms, GPU 12 ms. CPU bound. Owners not yet told per-class numbers: ablation views exist (PR #78, merged 23:15) but have NOT been run.
- To run: `sh tools/saveperf_stressperf.sh full|realistic|empty` (realistic = 10 beds, 3 mirrors, 20 belts, 1 harvester; empty = bare Hollow). Results in Saved/Perf/*.json (fields stress_mode, stress_farm; view names ablate_*, hollow_*). Full mode ablation order: beds+plants, belts, harvesters, optics (cumulative); the drop in game_thread_ms/render_thread_ms per step is each owner's cost. Then ask: tick only when needed, timers instead of Tick, instanced meshes.
- Not done: PSO cache ini lines (r.PSOPrecaching is already 1 by default in 5.9; no -logPSO run made), cold/warm start times, preset check on the new cave, UI check of old-farm message and sliders.
