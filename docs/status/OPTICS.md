# OPTICS status (updated 20:50, 2026-12-15)

## Build
- Optics compiles green: Saved/compile_optics.log 19:45, Result: Succeeded.
- Fixed tonight:
  - C4458 `Head` parameter shadowing in the Lens, Prism and BeamSplitter headers.
  - Moved onto BUILDER's new base: Footprint is 1x1x2 (Diffuser 1x1x1), parts hang off LandingPivot, OnPlaced override calls Super, and SaveContents writes the aim.
  - The editor crash `!IsRooted` (the level build could not rebuild M_DNI_Mirror): optic meshes and materials now load only for actors in a game world (`ADNIOpticStand::CanDress`), never for class defaults.
  - `ADNIMirror::GetFacing` renamed to `GetGlassFacing`.
- Audio is wired to AUDIO's names: Mirror.Grab, Mirror.Set, Mirror.Creak loop (aim mode), Beam.Hum loop (player inside a beam), Place.Glass.

## Done in code, NOT yet verified in game
- One solver: segments carry Power, Arrived, Parent and Head. Light volumes, cell areas, credits and ReportBeam are in.
- Perfect Mirror source from DNILayout3. Loss is exp(-0.004 x m x clarity); mirror tier comes from UDNIUpgrades.
- Optics: Mirror, BeamSplitter, Prism (four outs), Diffuser (cell glow), Lens (squeeze).
- Aim mode component (API agreed with PLAYER), ghost preview, debug views (dni.Beam.Debug 1/2), console commands (dni.Optics.*).

## No in-game test run yet
- No proof pictures yet. Next: shots of the source and every optic with Debug 2, plus Report numbers.
- PLAYER has not added the aim component yet; dni.Optics.Aim creates a temporary one.
- CROPS and MACHINES have not been confirmed to have switched to volumes and cells.
- LOOK's materials (M_DNI_Glass, Frost, DiffuseGlow, Ring) have not been confirmed.

## 20:50
- Since 19:52:
  - Stands now raise or lower their head to the light (45 to 195 cm), and the ghost preview matches.
  - Added the `dni.Optics.Spawn Scaffold` command.
  - The save-load hook is in: no solve while DNISaveFormat::IsLoading, then one solve on OnAfterRead.
  - Picked up WORLD's moves (mirror now 46 m away, portal moved down). The Sunspot gets 0.88 of the beam.
- The 20:25 red was a compile that read the old header just before the edit (INTEGRATOR confirmed). The files on disk are consistent.
- Under PROCESS_V4 I now work in D:/DNI_wt/OPTICS. All work so far went into main with the 20:43 snapshot.
- The train is red at 20:47 for a reason outside Optics: D:/DNI_train/Source is empty. I told the lead.
- The picture request (26 shots) is waiting in Saved/shot_requests/OPTICS.txt. Still nothing has been seen in game.

## 21:40: first in-game numbers (run_2109, Hollow_Try downhill, seed DLL)
- **Source:** 0.884 of the beam arrives at the Sunspot (predicted 0.88).
- **Mirror at cell (13,21):** it caught only 0.35, because the fitted head sat 17 cm above the beam and the 84 x 96 cm glass was too small at 40 degrees incidence. Fix shipped in PR 2: the fit centres on the beam, and the glass is now 115 cm.
- **Unknown blocker:** reflected beams aimed south (towards the tutorial beds at (11,14..16)) stop about 1 m away, at y ~2040, z 70 to 100. dni.Optics.Report now names the actor the rays end on, so the next run will show what it is.
- **ShowRays:** 68 of 473 ray ends were outside the drawn beam, all at that blocker (a partly blocked reflected beam). I'll look into it once the blocker is known.
- **Splitter:** 0.23 + 0.23 (92%). Prism: 4 x 0.113. Lens: 0.443 (92% of the caught light).
- **Generator demo:** the opaque panel takes the source down to 0.72 arriving at the floor.
- **Pictures:** all view pictures in run1 are one frozen frame, because the game had been left paused by another owner's request. INTEGRATOR now closes screens before each owner. The run2 request is queued.
- **PRs:** #7 (mirror frame per upgrade tier, FACTORYART mirror stack) went GREEN and was merged at 21:33. PR 2 (fit, glass size, Report hits) is on the train.

## 22:15: run3, the first real pictures (Screenshots/_agents/OPTICS/run3, DLL 44141bf)
- **Unpause fixed the frozen pictures.** All views now render. dni.Optics.Unpause (PR #21) is merged, and the batch now unpauses before every owner.
- **Big find:** the source rays end on DNIPerfectMirror_1.Panel 0.391, meaning HOME's mirror panel blocked 39% of the source beam at its start. Fix: source rays now pass through small actors near the source. This is PR 4, on the train.
- **Mirror to tutorial beds:** the beam lands at (1157,1572), inside the guide box, with 0.42 arriving. ShowRays: 0 of 509 ray ends are outside the drawn beam.
- **Aim mode works on screen (24_aim_turned):** title "Mirror - reflects 80%", patch outline, reticle, and the readout "Target 9,21 / Arrives 43% / 4.2 m / Feeds 0".
- **Diffuser on the scaffold:** catches 0.43. It shares the beam with the scaffold frame (0.15).
- **Generator panel:** stops 0.35 (opaque volume).
- **Problem:** beams are too dim to read in the dark Hollow. I've asked LOOK to raise the shaft and landing material presence.

## 22:18
- PR #29 is GREEN and merged (22:11 and 22:17). It contains:
  - source rays now pass through the Perfect Mirror's housing (recovers 39% of the beam);
  - brighter beams: spot 18, landing fill 4, halo 0.45, reflected beams sharpness 0.9, and weak beams' brightness now follows the square root of their power.
- The run4 picture request is filed to check brightness and the full-beam numbers.

## 22:40: run4 reviewed (Screenshots/_agents/OPTICS/run4, batch run_2219)
- **Stale DLL:** the batch started at 22:19 on the published DLL 01527fb (22:10), before PR #29 and PR #41. That is why the Perfect Mirror panel still takes 0.391. run4 tells us nothing about the housing fix or the brighter beams.
- **Same as run3:** mirror to beds lands at (1157,1572) with 0.42 arriving, and ShowRays is still 0 of 509 ray ends outside the drawn beam. Splitter 0.25 + 0.25, prism 4 x 0.12, lens 0.49, and the diffuser on the scaffold catches 0.43.
- **MACHINES' generator question:** the solver does credit the panel volume. In my section the generator's volume stopped 0.203 and its base 0.144. Their 0-light case at 22:22 is most likely their volume not following the actor after a move, since it is only updated on rotation. I sent them details and a suggested fix, plus `dni.Optics.Report` / `dni.Beam.Debug 2` for their next request.
- **run5 filed:** the same 26-shot set goes to Screenshots/_agents/OPTICS/run5, to run on DLL 7c086f6 or later. Expected: the source gives about 0.93 at the Sunspot with no Panel entry, and the beams are brighter.

## 22:47: run5 reviewed, and the housing fix redone (PR #54, GREEN, merged 22:45 as 7ebf0ce)
- **run5 (run_2237, DLL 7c086f6, includes PR #29):** the Perfect Mirror panel still blocked 0.391 of the source beam.
  - **Cause:** PR #29 chose what to skip by actor bounds. HOME's DNIPerfectMirror actor also carries the plateau, mound and sky meshes, so its bounds are huge and it never passed the "small prop" filter.
  - **Fix (PR #54):** skip individual small parts near the source (component bounds under 450), using AddIgnoredComponent. The list is found again every 2 s, and LogDNI says "DNISunSource ...: rays pass through ...".
- **run5 brightness:** the Sunspot landing (03) and the mirror's reflected beam and patch (07) are clearly visible now.
- **run6 filed:** a short check of 3 pictures plus 2 Reports, to Screenshots/_agents/OPTICS/run6. Expected: no DNIPerfectMirror entry in "source rays end on", about 0.93 at the ray ends, and the mirror to the beds gets about 0.69 arriving, up from 0.42.

## 22:52: aim panel can't stick (PR #59, GREEN, merged as cf79755)
- **The hole:** End() returned early when the mirror being aimed had already been destroyed, leaving FDNIAimHud.bActive true and the aim camera still in place. BUILDER saw the panel stay up while a build item was held.
- **Fix:** every way out of aim mode now ends in ClearHud(), which pushes an inactive panel:
  - End(), the normal exit;
  - the tick that finds the mirror gone, which clears the panel on that frame;
  - EndPlay.
- The camera also returns to the player if the mirror disappears mid-aim.
- This works alongside PLAYER's PR #58, which ends aim mode when a hotbar or build item is chosen.

## 22:57: run6 was on a stale build again
- run_2251 started at 22:51 on 97e5a41 (published 22:44), one train before PR #54. The Panel 0.391 there says nothing about the fix.
- The published build 6ba1e1e (22:56) contains #54 and #59. **run7 is filed** (the same 3 shots, to OPTICS/run7).

## 23:15: hand mirror on the tutorial beds; the Perfect Mirror panel, third attempt
- **Hand mirror (PR #73, GREEN, 1fe924d):**
  - The cycle 7 playtest's middle bed got 0.04. The bed row (12,14..16) points at the Sunspot, so the reflected patch skims down the row at about 11 degrees and is about 2.5 m long, centred on the crosshair's light-trace hit.
  - The playtest aimed at the plant +20 cm. Plants ignore LightBeam, so the patch centre fell on bed 14 and bed 15 only got the patch's edge.
  - Fix: the hand mirror now reflects 80% (was 75%, now the same as a Tin mirror) and is gently convex (R 50 m). The centre ray still lands on the crosshair, and the grazing patch now stretches to about 3.4 m.
  - Expect about 0.08 per bed, against tomato's FullLight of 0.07.
  - Asked PLAYER to aim at the cell's soil centre when the crosshair is over a crop, and INTEGRATOR to aim the playtest at the soil.
- **Panel blocking the source, again:** run7 (run_2306, on 6ba1e1e, which includes #54) still shows Panel 0.391.
  - Cause: SM_Home_PerfectMirror_Panel is 800 x 560 (extent about 490), over my 450 limit. Overlap queries may also miss complex-only meshes.
  - New PR: the limit is now 1200. The solver adopts any such part that stops a source ray within BeamRadius+100 of the source, then traces again, logging "rays pass through ... (hit N cm from the source)" at Display.
- PR #77 is GREEN and merged (29a432c, 23:14). run8 filed to check it (3 shots, OPTICS/run8).
- 23:25: run8 (run_2320) also ran on a stale build (b86bf7e, 23:10, before #77). The d1b8244 build (23:23) has #77. run9 filed.

## 23:45: #77 verified in game (run9, run_2335, d1b8244)
- **Source beam:** the log says "DNISunSource_1: rays pass through DNIPerfectMirror_1.Panel". Source rays now end 1.000 on the floor (0.88 arrives at the Sunspot, as predicted), no longer 0.609 floor + 0.391 Panel.
- **Mirror at (13,21) aimed at the beds:** catches the whole beam, leaves 0.71 (was 0.43), lands at (1154,1562) and arrives 0.69 (was 0.42).
- **Tutorial blocker:** the Mirror placed on the Sunspot (15,21) got 0.00. That is where the beam meets the floor, so at most half the beam is above ground there.
  - FitHeightToLight found nothing from 69 cm up, so the head stayed at its default height, above the beam.
  - Fix shipping: drop to the lowest head when the light is below range (about 0.3 caught).
  - Real fix, proposed to the lead: move the tutorial's mirror cell to (14,21) (SunspotX in Story/DNITutorial.cpp, owned by UI/Story). The beam axis there is at 58 cm, which should give about 95% catch.
- PR #84 (low-head fallback) is GREEN and merged (ff0d2d6, 23:38). The lead approved the (14,21) tutorial cell change and routed it to PROGRESSION.

## 00:00 MIDNIGHT STOP: state for tomorrow's fresh agent
- **Worktree D:/DNI_wt/OPTICS (branch optics):** clean, with everything merged into main. Last OPTICS PR: #84 (ff0d2d6).
- **Verified in game (run9, run_2335):**
  - The source beam passes through the Perfect Mirror's panel (#77), with 0.88 at the Sunspot.
  - The mirror at (13,21) aimed at the beds leaves 0.71 and arrives 0.69.
  - ShowRays was 0 of 509 ray ends outside the drawn beam in run3/run4 (on the older numbers).
- **Not verified in game:**
  - #59: the aim panel is cleared on every exit from aim mode.
  - #73: the hand mirror is now 80% and convex; the middle bed got 0.05 in cycle 9.
  - #84: the low-head fallback.
- **Open items:**
  1. Tutorial mirror cell moving to (14,21): PROGRESSION has it (Story/DNITutorial.cpp SunspotX 15 -> 14). Then re-run INTEGRATOR's B2 playtest step 10; expect "beam_hits_the_glass" > 0.5.
  2. Hand mirror on the beds: PLAYER should aim at a crop's cell soil centre when the crosshair is on a crop, and the playtest should aim at B2CellFloor at soil height. Expect about 0.08 per bed. If more is wanted, a bigger hand glass (art) or a design change.
  3. Picture checks run on the last *published* build. Always confirm the run's start time is after the PUBLISHED line containing your PR (Saved/train/history.txt) before reading the numbers. Three batches today were stale.
  4. MACHINES generator: PRs #48 and #66 should give power in the beam now that #77 is in. Check their `06 beam power fixed` pictures.
- **Request files:**
  - The last request copies are Screenshots/_agents/OPTICS/request_run3.txt (the full 26-shot proof set) and request_run6..9.txt (the 3-shot source check).
  - Pictures are in Screenshots/_agents/OPTICS/run3..run9.
