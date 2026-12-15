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
