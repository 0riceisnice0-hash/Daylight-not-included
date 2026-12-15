# LOOK status (15 Dec 2026, ~19:20)

## Done and verified
- `ADNILightingRig` rewritten for the Hollow: no DNILayout2 dependency, Hollow frame properties, warm lanterns round home with a candle breath,
  fireflies (instanced glow sprites), cool blue-green pool lights, warm/teal grade, MPC writer. **Compiles** (DNILightingRig.cpp built clean in
  the 19:10 compile; the log's errors were all in Crops files).
- `tools/materials_light.py`: new `M_Hollow_Rock/Floor/Crystal/Glowcap/Lantern` and extended `MPC_DNI_Light`. **Ran headless under the lock
  (editor commandlet): all assets built, 0 errors, no shader compile errors logged.**

## Not yet seen in the engine (no pictures yet)
Nothing above has been looked at in a running game: the new cave (cave3) is not live, so there is no Hollow to photograph, and the compile tree
was red from other areas. Before/after pictures go to `Screenshots/_agents/LOOK/` the moment `Art/export/cave3/LIVE` exists.
Unproven numbers: lantern radii/intensities, firefly brightness (3.5), grade strength, Sunspot ring size, crystal glint range, 60 fps cost.

## Next
1. Wire into the level: confirm WORLD uses the slot names; set rig defaults from DNILayout3.
2. Pictures: trial map `DNI_CAVE3=1 DNI_MAP=/Game/Maps/Hollow_Try`, before/after for lanterns, grade, Sunspot, floor grid, crystal, fireflies, beam core/halo/patch edge.
3. SAVEPERF cost measurement at High 1920x1080; tune counts.
4. Beam patch edge vs OPTICS' solver; confirm glare clears in 0.3 s in picture.
5. Sky/blazing Perfect Mirror with HOME; `docs/LIGHTING.md` rewrite for the Hollow.
