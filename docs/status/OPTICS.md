# OPTICS status (15 Dec, ~19:40)

## Done and verified
- Nothing verified in game yet. Role 1's 00:52 beam edits compiled clean (INTEGRATOR, snapshot 3a40818).

## In Source, compile pending / unverified
- Solver rewrite (`DNIOpticsSubsystem`): `Arrived` per segment, loss per metre inside the cave (0.4%/m, clarity upgrade), light volumes
  (plants absorb 0.65, opaque volumes stop rays), cell areas, diffuser glow spread, lineage per segment (`Parent`, `Head`), `ReportBeam`
  (landing, arriving power, fed targets), `dni.Beam.Debug 1/2` on the foreground line batcher.
- Source on WORLD's `DNILayout3.h` through `Optics/DNIOpticsLayout.h` (one place). 320 rays, radius 45, free length to the SlopePortal.
- Upgrades read from PROGRESSION's `UDNIUpgrades` (`Optics/DNIOpticsTuning.*`).
- Optics on ADNIBuildable: Mirror (rework), Beam Splitter (new, cube with diagonal pane), Prism (4-way fan), Diffuser (glow square), Lens.
  Old two-headed `ADNISplitter` removed.
- Aim mode `UDNIAimModeComponent` (PLAYER's agreed API), pushes `ADNIHUD::SetAimHud`. Ghost preview `PreviewGhost` (simple predicted path).
- Docs: `docs/design/OPTICS.md`, `docs/OPTICS.md`.

## Next
1. Green compile. 2. Beam visuals: patch from Arrived, sun disc / shaft start at the Perfect Mirror. 3. In-engine pictures with ShowRays and
Debug 2 (source, mirror at several angles, splitter, prism, diffuser, plant shadows). 4. Footprints when BUILDER's base re-lands.

## Waiting on
- BUILDER: buildable base with Footprint / OnPlaced / SaveContents (re-landing). PreviewGhost call from the ghost.
- CROPS / MACHINES: switch to RegisterVolume / RegisterCells.
- PLAYER: create `UDNIAimModeComponent` on the character and route keys.
- LOOK: materials M_DNI_Glass, M_DNI_Frost (param Glow), M_DNI_DiffuseGlow (params Strength, Cells, Colour).
