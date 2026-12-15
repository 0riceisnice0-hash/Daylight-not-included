# Role 2 status (player, tools, crops, optics solver, sun, mirrors). End of day 15 Dec.

## In Source and verified
Beta 2a and the first-harvest fix compiled ("Result: Succeeded"). They went to the user as Beta 1.
Role 5's slow-learner run (editor, real keys and mouse, 00:18): three seeds, one 0.1 s click of water each, then hand-mirror light with the patch swinging 20 to 30 cm off for 10 s turns and 9 to 10 s breaks.
- One 0.1 s click took a spot from 0.00 to 1.00 moisture in 2 s. Three clicks took the can from 1.00 to 0.85.
- First ripe 41 s after planting (target 90). All three ripe at 118 s.
- 60 coins 138 s after planting, including the walk to the lift and the picking. 15 tomatoes sold for 90 coins.
- Sloppy aim gave about 70% of full speed: growth 0.72 after one 10 s turn.
- Nothing dried out: soil 0.68 to 0.70 after two minutes.
- Hand mirror caught 0.43 of the shaft.

The user played it and liked the sounds, the "Growing" icon, picking, regrowing and the mount.

## In Source but not verified
Role 5's measurement run 2 never happened. These are unchecked:
- a 0.5 s press;
- soil still wet after 5 minutes;
- the aim sweep at 0, 20, 30 and 40 cm off and 30 cm high;
- the "Needs water" / "Growing" note and the bouncing drop;
- markers seen from 25 m;
- the mounted mirror's neighbours, which may now be at full rate.
Also never seen in game: crouch-free movement feel at 450, the marker sharing between neighbours from far away, the cheer hop, the 8 sounds' volume and attenuation (A_Tool_Near), and the sidestep at 0.35.

## Key values and where they live
- Movement: `JogSpeed` 450, `StrideLength` 140 and MaxAcceleration 2600 / braking 2200, in `Player/DNICharacter.{h,cpp}`. Sidestep 0.35 in `DNIPlayerController.cpp`.
- Water: `CanSeconds` 20, `SoakPerSecond` 2.0 and `ShortestPour` 1.1 s (DNICharacter.h). `SecondsToDry` 360 and `DryBelow` 0.08 (DNICropPlant.h).
- Growth: `SecondsToRipen` 15, `SecondsToRegrow` 15, `MinIntensity` 0.012, `FullIntensity` 0.07, rate = (I/Full)^0.5 (DNICropPlant.{h,cpp}).
- Receptor size: at least 40 cm high, half width 24 to 26 (constants at the top of DNICropPlant.cpp).
- Markers: `MarkerScale` 0.004 (about 37 px at 1080p), `MarkerRange` 7000, `RipeMarkerFrom` 350, in the constants of DNICropPlant.cpp. Their materials show through geometry (`Art/tools/materials_tools.py`).
- Prices (DNIGame.cpp, integrator): mount 60, seed 3, tomato sells 5. Beta 3 prices set by the lead: planter 40, sprinkler 30, pump 60, pipe 3.

## Pending patches (all in docs/pending/plants; apply in this order, each needs a turn from role 5)
1. `build_edit.py`: B key, the chosen build item held in the hands, and putting it away with number keys, wheel, Escape or RMB, plus hints. It needs role 3's Choose/StopBuilding/GetChosen (compiled, in Source) and role 4's `ADNIHUD::ToggleBuildMenu` (still only in `docs/pending/ui_beta2.patch`). Apply only after role 4's patch is saved. Dry-run checked against today's Source.
2. `b3_edit.py`, `b3/`, `art3_edit.py` and `sounds_b3.py`: Beta 3 work.
   - `UDNIPlantRow`, a row of planting spots. Both the bed and the planter use it, and `WaterAt` is static.
   - `ADNIPlanter`, derived from ADNIBuildable: 1 x 2 cells, 3 spots, `Uproot()` on pick-up.
   - `ADNISprinkler`, implementing `IDNIWaterUser` from role 3's DNIWater.h: 1 l/s, 5 x 5 cells, starts below 0.8 and stops above 0.97 soil moisture.
   - Art: SM_Planter, SM_Sprinkler_Base with pipe sockets at z 7 (agreed with role 3), SM_Sprinkler_Head, and the S_Sprinkler_Loop sound.
   - Applies cleanly to a copy of today's Source; never compiled. Still needed: item defs in DNIGame (integrator), specs in role 3's FindSpec, and role 4's menu entries. Keep both items unreleased until pipes work.
3. Already applied, kept for reference: `b2a_edit.py`, `harvest_edit.py`, `art_edit.py`, `sounds_b2a.py`. `models/` holds the Python models (not Unreal): `pace.py` for pacing, `sloppy.py` and `sim2.py` for aim and ray geometry.

Promised to role 4 and not done: `GetHeldToolMesh()`, `GetHeldToolGrip()` and `GetAimDirection()` on ADNICharacter. Also bHiddenInSceneCapture on MirrorMesh, CanMesh and PalmMesh, set together with their UDNIFarmerBody, created beside Arms.

## FEEDBACK_BETA1.md plan
### 1. Beam accuracy (top priority)
Found by reading, not yet proven in game:
- The likely main cause: each plant's Receptor box blocks the LightBeam channel. It is bigger than the visible plant (my 2a change made it at least 48 x 48 x 40).
- Rays stop at the invisible box face. Role 1's light function and patch use each ray's end depth, so the plant mesh behind that face stays dark and a box-shaped shadow falls on the soil.
- The first plant in a row catches every ray, so plants "in a line" get nothing. This matches the user's words.

Plan, in my files only:
- Plants stop blocking light. Set Receptor's LightBeam response to Ignore.
- In `UDNIOpticsSubsystem::Trace`, after each segment, test it against registered "light volumes" (new `RegisterVolume(UObject* Receiver, const UBoxComponent* Box, float Absorb)`) with a slab test in box space. Sort the crossings by entry distance.
  - Each crossed plant is credited with Absorb (start at 0.6) of what is left, and the rest goes on.
  - The power reaching the hit surface, and any optic there, is what remains.
  - Rays stop on soil or floor as usual, so plants are lit as drawn, and shadows come from role 1's shadow-casting lights.
- Keep the incoming direction per volume, so `GetIncoming` still works for the plant's lean.
- Add `Arrived` (power at End) to FDNIBeamSegment, so role 1 can draw the patch with what really arrives.
- Retune after: FullIntensity about 0.05. Role 5's 0.103 on a blocking box becomes about 0.06.
- Solar panels and mirrors keep blocking.

Also:
- Drop the 0.06 s smoothing of `Incoming` in `UDNIHandMirrorComponent::Hold`, so the glass never briefly faces old light.
- Already checked by reading: MirrorMesh is attached to the HandMirror box with an identity transform (art glass is the plane x=0 facing +X). The mount's Glass box front face is 1 mm ahead of the panel glass. The mirror law is `Reflect(d, n) = d - 2(d.n)n`, with n = normalise(out - in) for aiming.
- Debug: role 1 is adding `dni.Beam.ShowRays 1` (rays, ray ends, drawn outline, and a log of how many ray ends fall outside the drawn beam). I add `dni.Beam.Debug 2`: receptor and volume boxes with credited intensity, mirror glass outlines and normals, and the aimed emitter.
  - Draw with `GetWorld()->GetLineBatcher(UWorld::ELineBatcherType::Foreground)` (5.6+ API; World.h:1011), so it also works outside editor builds.
- Proof (role 5's pictures): hand mirror and mount at 5 yaw x 3 pitch angles, a row of 3 plants lit along and across. For each, ShowRays + Debug 2 next to the normal view, with the "ray ends outside" log at 0 and the credited numbers on screen.

### 2. Beam preview
While aiming the hand mirror, adjusting a mount, or placing a mirror ghost:
- A crisp outline of the landing patch: the hull of that emitter's ray ends from the last solve.
- A ring at the foot of every plant it feeds: bright at full rate, dim below.
- For a ghost there is no solve. Trace one predicted path from the ghost pivot using the sun direction and the default aim (actor forward, dipped 0.1).
- Same foreground line batcher. Mine, in the controller or character.

### 3. Nudge a placed mirror
Hold E on a mount: mouse turns it, WASD slides it a few cm on its cell, release to let go. Agree with role 3 who owns placement and the grid.

### 4. Smooth growth
`UpdatePlantVisual` blends stage meshes with BlendHalf 0.03 around StageStart and scales with HeightAtGrowth. Make the crossfade wide (about 0.08) and ease scale over time, so a 15 s growth never steps.

### 5. Regrowing clear, dig up
- Show a "Regrowing" marker (flower) while fruit regrow.
- Hold E on a planted spot for 1 s to dig it up: `Uproot()` from b3 plus one seed back. Role 4 owns the words.

### 6. Water
- On picking, set the soil dry or low, so each harvest needs water.
- CanSeconds about 1.1 s x 6 = 6.6 s of pouring (each click pours at least 1.1 s).
- Then rerun `models/pace.py`, and have role 5 log earnings per minute.

### 7. Crouch
C or Left Ctrl. Use the character's Crouch with half height, eye height down to about 95, same jog speed or a little slower (the user asked for one speed, so ask the lead). Role 4 has Astra's Crouch clips.
