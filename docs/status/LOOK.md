# LOOK status (15 Dec 2026, ~20:05)

## Done and verified
- Rig (`Optics/DNILightingRig.*`) for the Hollow, defaults from `DNILayout3.h`. Compiled clean earlier; the 20:00 tune edits are compiling (see below).
- `tools/materials_light.py`: M_Hollow_Rock/Floor/Crystal/Glowcap/Lantern, M_HomeSky, M_GuideBox, extended MPC_DNI_Light.
  Headless run 19:57: clean, no FAILED. Crash guard (held materials are skipped) works in the real level build (INTEGRATOR, 19:54, no crash).
- Seen in the engine by the lead and INTEGRATOR (WORLD's hollow_try 1955): the beam with dust and the warm hut glow read well.

## Tuned after the lead's review (not yet seen)
Floor now natural earth: no tile seams, broad colour drift, worn paths, damp patches, edge moss; grid only on GridOn. Wall bump halved and texture scale
900 cm with broad colour drift. Home fill and wall lanterns weaker, bloom 0.22, max exposure 1.0. Warm bounce pools over the farm, less blue pool colour,
stronger shape light. `glow_surface` NameError fixed.
Pictures requested: `Saved/shot_requests/LOOK.txt` -> `Screenshots/_agents/LOOK/after_tune`. Before pictures: `before_w04_overview.png`, `before_w07_home.png` there.

## 20:50 update
- New process (docs/PROCESS_V4.md): C++ edits go in `D:/DNI_wt/LOOK` (branch `look`), shipped by `bash tools/pr.sh "..." --wait`. My exposure edits (fixed EV 2.2, `dni.Look.EV`,
  sky spill 0.5, rim sun 3, bloom 0.22, warm bounce pools) were committed to main at 20:44 and ride the first green train DLL. Not seen yet.
- My headless materials run was stopped at 11 of ~20 materials (shader-compile queue); materials_light.py now runs in INTEGRATOR's combined build.
  Floor/glass/frost/diffuse glow/ring/guide box have never been compile-checked.
- Picture requests: `Saved/shot_requests/LOOK.txt` (plain 4 views) and the parked EV sweep `Saved/shot_requests_parked/LOOK_ev_sweep.txt`.

## 21:30 update
- Floor reworked: four-scale non-repeating macro noise, darker warm earth, damp near walls, tiny grain. Beam shaft softened (saturates ~0.58, thins with distance). Fog 0.02, pool scatter 0.15 (PR "calmer haze" waiting on the train). Not seen yet.
- Open: glare on the wall by the slope (guess: rim sun, sky spill or OPTICS beam lights); next PR lowers bloom and rim sun.

## 22:10 update
- EV sweep (ev_sweep, DLL 44141bf): EV 0.4 best (warm, readable), 1.0 dim, 1.6 murky. PR #24 (EV 1.2 + fills) merged 22:03; follow-up PR sets default EV 0.7. Re-sweep requested (ev_sweep2).

## 23:00 update
- Beam: BeamTube fallback (rig draws a golden additive shaft along the sun segments) is in PR on branch look; M_DNI_BeamTube in materials_light.py. Fireflies now 7 cm warm specks (PR). Floor: noise stretched (was one flat colour), pebbles added (materials_light.py). Needs level build + green DLL; pictures requested (tube folder).

## Known / open
- Held by C++ at level-build start so not rebuilt: M_DNI_Mirror, M_Hollow_Crystal/Glowcap/Lantern, M_HomeSky, MPC. Their content stays as last built.
- Ramp pixel blocks (w01): probably shading resolution or greybox vertex colour; larger texture scale may help; WORLD is told.
- Unmeasured: cost at 60 fps High (SAVEPERF).

## Next
Read the after_tune pictures and iterate; beam core/halo/patch edge with OPTICS; sky and Perfect Mirror blaze with HOME; crystals and fireflies pictures; `docs/LIGHTING.md` rewrite.

## MIDNIGHT STOP (state for a fresh agent)
Stopped at the lead's order. Nothing was running. Unverified in engine (needs next level build plus pictures):
- tools/materials_light.py: sparser two-layer floor pebbles; new unlit M_DNI_PerfectMirror (/Game/Materials/Light, Strength 5). HOME's PR sets it on the glass slot (verdict was pending).
- Saved/shot_requests/LOOK.txt is queued (out Screenshots/_agents/LOOK/shaft2): floor, hall shaft, Sunspot, home, tube off.
Next steps: check the pictures; floor is still dark and uniform (more contrast, brightness, moss near walls); fix wall glare near the slope (lower bloom/rim sun, via PR from D:/DNI_wt/LOOK); re-sweep default exposure (0.7 is a guess, 0.4 looked best); check the BeamTube does not double with OPTICS' shaft; SAVEPERF cost at High 1920x1080; rewrite docs/LIGHTING.md; check my PR verdicts in Saved/train/pr/look.txt (trust the timestamp).
