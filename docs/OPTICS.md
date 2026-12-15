# Light in Daylight Not Included: the rules and the numbers

Owner: OPTICS. Code: `Source/DNI/Optics`. Interface for other roles: `docs/design/OPTICS.md`.

## One solver, one truth
Every solve (`UDNIOpticsSubsystem::SolveNow`, at once after anything moves and at least 12 times a second) traces the source beam as
**320 parallel sample rays** and follows them through every optic. The result is one list of segments (`GetLastSegments`). From that one list:
- the drawn beam (shaft, core, halo, dust) and the landing patch (light function and its map) are built (`ADNIBeamVisuals`);
- every receiver is credited (crops, generators, cells), and the diffusers spread their glow;
- the aim HUD reads where the beam lands, how much arrives and what it feeds (`ReportBeam`).
Nothing else traces light. A beam therefore lands exactly where its rays end, and what is drawn there is what is credited there.

Each segment carries `Power` (as it leaves its start) and `Arrived` (what is left at its end, after distance loss and anything it crossed).
The patch is drawn from `Arrived`.

## Units
- **1.0 = the whole Perfect Mirror beam** as it leaves the mirror. Each ray starts with 1/320.
- Grid cells are 100 cm, levels 100 cm, origin at world zero (`DNIHollow::CellOf`).

## The source
- The Perfect Mirror, outside at the top of the slope tunnel, `DNIHollow::PerfectMirror` (-3080, 2150, 2673), 46 m from the Sunspot (WORLD, 20:30). The code reads the layout, so moves need no code change.
- Its beam runs straight down the tunnel axis (30 degrees down, towards +X) and lands as the **Sunspot**, `DNIHollow::SunspotCentre` (1550, 2150, 0):
  an oval 90 cm wide and 180 cm long. Radius **45 cm**, parallel rays (no spread), never moves.
- Profile: rays packed a little closer in the middle (`CoreExponent` 1.7), so the beam has a bright core and a soft rim; total power does not depend on it.

## Loss with distance
- **0.4% per metre** travelled *inside the cave* (`LossPerMetre` 0.004). The 84 m from the mirror to the tunnel mouth (`SlopePortal`) are free.
  The portal (WORLD moved it to (-1200, 2150, 1588) at 20:10) to the Sunspot is 31.8 m, so the Sunspot gets exp(-0.004 x 31.8) = **0.88** of the beam.
  > Note: if that feels too dim at the very first step, tune `LossPerMetre` or move the free length to the Sunspot; it is one number.
- The **beam clarity** upgrade multiplies the loss: 1.0, 0.6, 0.35 (PROGRESSION's `UDNIUpgrades::GetBeamClarity`).
- Loss is exponential and continuous: every segment, every bounce. A far patch is visibly dimmer and is credited less.

## Optics (all grid buildables, 1 x 1 cell)
| Optic | Keeps | What it does | Aimed by |
|---|---|---|---|
| Hand mirror (held) | 0.75 | Oval glass 56 x 72 cm, mirror law | your view |
| **Mirror** | tier: Tin 0.80, Silvered 0.88, Polished 0.94, Sunglass 0.98 | Flat glass 84 x 96 cm on a yoke, pivot 150 cm up. Law: out = d - 2(d.n)n | E: aim mode, any direction except straight through |
| **Beam Splitter** | 0.92 (0.46 + 0.46) | 92 cm glass cube with a half-silvered pane across its diagonal. Head 0 passes straight on from where it entered. Head 1 reflects off the pane where the ray meets it, so it turns exactly 90 degrees when light comes in square, and keeps the beam's shape | E: picks which way the turned half goes (the pane turns about the incoming beam) |
| **Prism** | 0.92 (4 x 0.23) | 92 cm crystal. Four beams leave a quarter turn apart around its upright axis, at one shared tilt; each keeps the incoming beam's shape | E: mouse turns the fan (yaw) and tilts all four (pitch, -70 to +35) |
| **Diffuser** | 0.85 | 80 cm frosted dome on a post. All light landing on it becomes **glow on a square of cells below** (see below) | not aimed |
| **Lens** | 0.92 | 92 cm lens. Same direction, half the width: **4x the light per cell** (x 0.92) | not aimed (turns itself square to the light) |

The solver never lets an optic create light: outputs are scaled down to what arrived if they claim more.
Up to 8 optics in a chain; rays below 0.00002 are dropped.

### Diffuser glow
- Square size by the level the diffuser stands on: **ground and level 1: 3 x 3; level 2: 5 x 5; level 3: 7 x 7; level 4+: 9 x 9**.
  (Odd sides keep the square centred on the diffuser; the design's 2 x 2 / 4 x 4 / 6 x 6 are "about" sizes.)
- The centre cell is skipped (the diffuser's post or the scaffold stands there).
- Shares follow a dome glowing down onto a flat floor: each cell gets h^2 / d^4 (h = dome height above the bed tops, d = distance to the cell
  centre), normalised so all shares add to 1. So the middle ring is brighter than the corners, and a higher diffuser spreads thinner.
- A cell whose line to the dome is blocked (a wall, a scaffold) gets nothing; its share is lost, not moved.
- Example: a full 0.8 beam into a level-2 diffuser: 0.68 of glow over 24 cells, about 0.028 each on average.

## Receivers
- **Volumes** (`RegisterVolume`): boxes rays cross. A plant's boxes are fitted to its visible mesh and absorb **0.65** of each crossing ray
  (credited to the plant); the rest goes on to the soil, dimmer: that is the plant's soft shadow, and it matches what is seen. Plants no longer stop
  rays with an over-sized box (the Beta 1 bug: one plant took all the light and threw a box-shaped shadow).
- A volume with Absorb 1 is opaque: the ray ends on its face (the generator's panel).
- **Cells** (`RegisterCells`): every ray that ends on a surface in that cell column, plus diffuser glow on that cell.
- Credit is summed per owner each solve: `GetCredit(Owner)` (beam units). Generators: x 100 W.

## Aim mode (E on a mirror, splitter or prism)
- The camera flies (0.45 s) to just behind and above the optic and looks along its output beam. It orbits the optic's head as you look.
- **The beam goes to the crosshair**: each frame the crosshair is traced into the world and the optic is turned so its beam leaves from where
  the light really meets the glass (the power-weighted centre of the output rays) towards that point.
- Hold RMB: 0.15x. Arrows: 0.1 degree. Q: snap to the centre of the cell under the crosshair. Wheel: zoom (FOV 75 to 22; turning slows with zoom).
- E, Esc or LMB confirm and fly back. Cancelling (`End(false)`) puts the old aim back.
- While aiming: the beam is live, the patch outline (hull of the ray ends) is drawn, and the HUD gets target cell, power arriving, distance and
  the fed targets (`FDNIAimHud`).
- Placing a new optic where light reaches it aims it at once: back towards the farm, landing about 7 m away on bed height.
  Splitter: the turned half goes left. Prism: a plus sign square to the grid.

## Debug views
- `dni.Beam.ShowRays 1`: every ray (green from the source, yellow after one optic, orange after more), a cross where each ends, the cyan outline
  of what is drawn, and a log line "N of M ray ends outside the drawn beam" (target 0).
- `dni.Beam.Debug 1`: every ray, brightness = power. `dni.Beam.Debug 2`: plus light volumes (white, red if opaque), lit cells (orange squares) with
  their power, every receiver's credit as a number, and each optic's glass, normal and output directions.
