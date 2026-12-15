# Role 1: cave and lighting. State at end of day, 15 Dec about 01:00

Owner of Art/cave, Art/cave2, Art/export/cave, Art/export/cave_beta2, Art/textures, Source/DNI/Optics/DNIBeamVisuals.*,
DNILightingRig.*, DNIReflections.* (not in Source yet), tools/materials_light.py, docs/LIGHTING.md.
Plans that apply: docs/PLAN_BETA2.md, then docs/FEEDBACK_BETA1.md (wins where they differ).

## In Source now, uncompiled by me
1. **Stage 1, "sun, glare, beams"**, saved 23:53 with role 5's agreement. Role 5 rebuilt the DLL at 00:49, which very likely
   included it. I have not seen that build's log or any picture of the result.
   - A sun disc with rays seen up the shaft. The shaft is drawn from 15 m above the opening, so it plainly comes in from outside.
     There is warm sunlight on the opening's rim (RimSun).
   - Beams get a hot core, a soft halo, and light spilling on nearby rock. Reflected beams' patches get a faint caustic net.
   - Glare: a post-process material plus bloom, driven by `ADNIBeamVisuals::GetGlare`, and the `dni.SunGlare` setting
     (0 to 100, default 70; agreed with role 4, who makes the slider).
   - The river has moving ripples, and wet rock is more glossy, with runnels.
   - New assets come from tools/materials_light.py: M_DNI_Sun, M_DNI_Glare, MPC_DNI_Light, and a new M_DNI_Mirror.
     **Their Python setting names are unchecked** (BlendableLocation, SceneTextureId, the MPC factory).
     If the level build stops in that script, fix it there.
   - To put back the files from before stage 1: `sh Art/cave2/draft/undo_1.sh`.
2. **Beam accuracy and glare, after the Beta 1 feedback**, saved 00:52, **not compiled.**
   - DNIBeamVisuals.cpp: how fast the beam widens is now fitted from the rays' real directions; it is exactly 0 for parallel rays.
     Before, it came from the bundle radius they carry, which is only an estimate (the hand mirror caps it at 36 cm).
     The map positions are made consistent with that fit.
   - Rays are grouped into one drawn beam only within about 3.6 degrees (cos 0.998, was 0.985).
     Two beams a few degrees apart from one optic were being drawn as one averaged beam, facing the wrong way.
     **Watch the splitter:** its beams may now break into more legs, and there are at most 10.
   - New console variable `dni.Beam.ShowRays 1`. It draws every solver segment (green = sun, yellow = one mirror,
     orange = more) and crosses where rays end, plus a cyan outline of what is drawn. On each refresh it logs
     "N of M ray ends outside the drawn beam". The target is 0. Role 5 should photograph this from the hand mirror
     and the mount at several angles (FEEDBACK #1).
   - DNILightingRig.h/.cpp: glare clears within about 0.3 s of looking away (GlareFall 0.07 s). There is no darkening
     afterwards (GlareAfterDark 0). The "getting used to it" term recovers in 0.1 s.
   - To return to stage 1 exactly, copy `Art/cave2/draft/base/*` back. That folder holds stage 1 as saved, before these edits.

## Drafted, not in Source
- `Art/cave2/draft/2_mirrors`: DNIReflections.h/.cpp (new files). The nearest visible mirror shows a true picture.
  - It uses a USceneCaptureComponent2D from the mirrored eye, with an off-axis projection whose near plane is the glass,
    so nothing behind the mirror can show. There are two pictures, so one mirror fades out (0.18 s) while the next fades in.
  - Every other mirror uses Lumen. Where Lumen reflections are off (Low), they show a painted cave worked out against
    the real walls (MPC_DNI_Light.PaintedReflection).
  - `DNIReflections::WantsPlayerBody(World)` turns true 5 frames before a picture shows and stays true 0.5 s after.
    Role 4 uses it to show and animate the farmer body.
  - The body needs: parts with FirstPersonPrimitiveType WorldSpaceRepresentation, visible, not hidden in scene capture,
    animation always ticking, and no collision. Agreed with role 4: class UDNIFarmerBody, tag "FarmerBody", SetFade(float),
    not used yet. The first-person arms and tools need bHiddenInSceneCapture (role 4 and role 2).
  - Settings for role 5 to add with it, under ReflectionQuality Low, Medium, High, Epic. They are guesses until measured.
    - dni.Mirror.Size: 384, 512, 768, 1024
    - dni.Mirror.Every: 2, 1, 1, 1
    - dni.Mirror.Range: 900, 1200, 1400, 1800
  - The M_DNI_Mirror it needs is already in stage 1's materials_light.py.
  - Apply: `python Art/cave2/draft/apply.py 2_mirrors` (dry run), then add `--apply`.
- `Art/cave2/draft/3_with_new_cave`: light-pool positions for the new hall (DNILightingRig.cpp) and worn-path lines
  (materials_light.py). **apply.py will refuse it**, because those files changed after it was drafted.
  Merge the Pools block and the `Ends[10]` path list by hand when the new cave goes live.

## Decisions (lead)
- No ray tracing in Beta 2. It comes later as a separate trial, on a copy of the project. It goes in only if role 5 measures
  60 fps on High at 1920x1080 on the RTX 4060 Ti (8 GB) with room to spare.
- Mirrors: a true picture for the nearest mirror on screen at every quality; the others need a believable fallback.
- River, puddles and wet rock: ordinary Lumen plus art (wetness, glints, caustics).
- The farmer shows in mirrors. He shows in the river only if ray tracing is adopted later.

## The new cave (Beta 2), Art/cave2 -> Art/export/cave_beta2
- **Greybox exported and passing all 19 checks** in Art/cave2/check.py, report in Art/export/cave_beta2/check_report.json:
  - 97% of the floor rectangle x -1600..7200, y -1550..5000 is level within 5 cm and clear to 3 m.
  - The river is y -2050..-1550, water at z -20, bed at -44 to -53. It can be waded and refilled anywhere (shallow).
  - Lookout shelf at (-1950, 3500, 320), with a 15.7 degree ramp from (-1860, 1500).
  - Ceiling 2470 (5th percentile) to 3040. Four pillars near the edges, three floor-level alcoves.
  - The -X wall stays solid around y 900 for the village stairs.
  - The shaft is clear to r 110, and no holes or leaks over 77,000 rays.
  - The crack's rock comes down to meet it, so you see sky looking up.
  - placements.json: 16 props, all against the -X wall, plus the sold sign.
- Seen only in Blender previews of the first greybox (Art/previews/hall/grey1.png). The two fixes after it (stray gash by the
  crack, rock lowered to meet the crack) are checked but not pictured. **Not seen in Unreal.** Role 5 will walk it after Beta 2a.
- Anchors that change: Lookout, drip pool (gone, the river replaces it) and the bridge (gone). They live in Core/DNILayout2.h,
  the lead's file. DNIBuildSubsystem and DNIFootbridge (role 3), the playtest and tools/build_level.py (role 5) must change
  together with it.
- **Full sculpt never run.** Code is in Art/cave2/build.py and field.py:
  - Broken rock in patches with calm planes between, rock layers, water-worn flutes above the river, buttresses and bays.
  - No stalactites, stalagmites or loose rubble.
  - Run with `sh bl.sh build.py` from Art/cave2. It needs several GB of memory and about 15 minutes, at below-normal priority.
    Then run `sh bl.sh check.py` and `sh bl.sh place.py`, and render with `sh bl.sh render.py <views> --work`,
    then `sh sheet.sh name views...`.
- Not done yet: **a carved shaft up through the rock above the lift** (FEEDBACK: "the elevator goes into nothing").
  Add it in field.py as a vertical cut above LIFT (-500, -900) through the roof, plus a matching hole in the backing
  in build.py (as done for the crack). Then extend check.py.

## FEEDBACK_BETA1 items of mine
- #1 Beam accuracy, the visuals side: changes above. Not compiled. Not proven: role 5 must run `dni.Beam.ShowRays 1` with
  pictures, and the log must read "0 of N". I told role 2 what I changed. Role 2 owns ray origins, the mirror law, the held
  glass transform and the 0.06 s smoothing of the incoming direction in UDNIHandMirrorComponent::Hold (a possible lag).
- #5 Glare lingering: changed as above. Not compiled, not seen.
- Beta 2: the shaft above the lift, and stalactites and clutter gone (done in the greybox and the sculpt code).

## Role 2's answer, end of day (their plan is in docs/status/ROLE_2.md)
- The hand mirror mesh and its light box share one transform; the glass is the plane x=0 facing +X. Their 0.06 s smoothing of the
  incoming direction will go.
- **Their finding, likely the main cause of FEEDBACK #1:** each plant's light box, wider than the plant, stops rays. The patch ends at
  the box face, the plant behind it stays unlit, a box-shaped shadow falls on the soil, and the first plant in a row takes all the light.
  They plan to let light pass through plants, each keeping a share, and to add an "Arrived" power to FDNIBeamSegment.
  When that lands, light the patch from Arrived. Rays that pass through a plant then continue as new segments; check the beam drawing
  still joins them into one beam. Role 2 adds `dni.Beam.Debug 2` (light boxes, credit, mirror normals) beside my ShowRays.

## Next steps
1. Get the 00:52 edits compiled (through role 5) and fix any errors. Check that materials_light.py runs in the level build.
2. Role 5's pictures:
   - `dni.Beam.ShowRays 1` with the hand mirror and the mount, at several angles, and the log line.
   - Looking up from the light pool.
   - Facing the sun in the shaft, then 0.3 s after looking away.
   - The hand beam at 5, 10 and 20 m.
   - `dni.SunGlare 0`.
3. Carve the lift shaft into Art/cave2, run the full sculpt, then check, place and render.
   Hand it over in Art/export/cave_beta2 only when all checks pass.
4. Stage 2 (mirrors) once Beta 2a is out. Then stage 3 and the DNILayout2.h anchors when the new cave goes live.
5. Update docs/LIGHTING.md for: the sun disc, RimSun, glare, ShowRays, mirrors, and no stalactites.
