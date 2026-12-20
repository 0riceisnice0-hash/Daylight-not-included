# Valley progression (FARM, 20 Dec 2026)

This is a sketch. The first section is built and in the item table. Everything after it is a plan, and its machines stay out of
the build menu until each one has been played on the valley map. "Released" means it appears in the B menu. The allow-list is
`DNIItems::IsReleased` in `Source/DNI/Core/DNIGame.cpp`.

## Built now: the first loop (the playable proof)

| Beat | What the player does | What makes it happen | Price / unlock |
|---|---|---|---|
| Start | Arrive in a shaded yard: 3 starter beds, a trough, a market chute on a 1 m loading dock, and a control post for the ridge collector. Looking up, the collector sits in the sun on the ridge, ~440 m above. | `UDNIValleyFarm` (TERRAIN's markers), `valley_story.json` | Start kit: can, hand mirror, 3 seeds. **0 coins.** |
| Plant, water | Seeds into the beds, can from the trough. | cards v01, v02 | – |
| Light | E on the control post: the camera stays put and the crosshair aims the collector, 700 m away. Its motor walks the patch into the yard. | OPTICS `ADNICollectorControl` and remote aim; card v03 | – |
| Hand mirror | The beds sit in a house's shadow, which the ridge cannot see past. Stand in the patch and throw it onto the beds with the hand mirror. Visible growth within seconds. | Tomato: linear from 0.03 to full speed at 0.45 of a beam. Hand-mirrored light (0.3–0.5) ripens the crop in ~25–40 s. | – |
| Pick, sell | Hold-to-pick tomatoes (3 per plant, regrows in 20 s); E at the chute. | card v06 = `FirstSale` | Tomato sells for 6 |
| Mount | B → Light → Mirror, paid when placed. Aim the collector at the mount and the mount at the beds: free hands, steady light (~0.64). | card v07 = `MountPlaced` | **30**, after `FirstSale` |
| Power | A splitter in the mount's beam turns half of it onto a 2 × 2 solar generator. Half a beam visibly slows the beds (~70% speed): splitting has a cost. | goal g_split, g_generator = `FirstPower` | Splitter 40, generator 60, pylon 10, after `MountPlaced` |
| Harvester | Placed beside the middle bed; picks its 8 neighbours (all 3 beds) and outputs on the cell it faces. Needs power; stops below 25%. | g_harvester = `FirstAutoHarvest` | 50 |
| Belt | Flat out of the harvester, a ramp up, flat across the dock into the chute. **Belts are unpowered.** | g_belt = `SoldByBelt.Tomato` ≥ 1 | 1 per cell |
| The point | Block the generator's light: the harvester stops, and fruit already on the belt still rides into the chute and gets paid. | – | – |

**Economy check (no debug money):** 3 beds × 3 fruit × 6 = 54 coins a harvest. The mount needs 1 harvest. The factory half is
about 160 coins (generator 60 + harvester 50 + splitter 40 + ~14 belt cells), which is 3 more harvests under the mount: roughly
2–3 minutes of picking. A person spends around 10 minutes from start to the first belt sale. That is the target; the scripted route
measures it (`seconds_earning_for_the_machines`, `t_first_belt_sale`).

**Retired from the valley route** (still in the archive and the cave): the cave tutorial (t01..), the ceiling crack, forced green
boxes, the produce lift and lift shop, reputation gates, random decor. `valley_story.json` replaces `story.json` on valley runs; the
lift-only items have no price there.

## Next (priced or planned, NOT released until played)

1. **Rooftop relay** (OPTICS `ADNIRelayMirror`): priced at 40 after `MountPlaced`; in the table, not in the menu. It needs a
   roof build plot (TERRAIN: an `ADNIBuildPlot` on a flat roof, `GroundLevel` 0) and one played route that bends the beam round a
   house onto a second yard. Then release it.
2. **Second yard / greenhouse plot** (TERRAIN's Greenhouses plot south of the river): the first place a relay chain is needed.
   It costs land rent rather than an unlock, so growth is paid for by tomatoes.
3. **Longer belts to the town market** (CRITIC 23:48): a 60 m line across the square to a bigger buyer who pays more per crate.
   This is the "it reaches the town" moment, and it comes after the yard line, not first.
4. **More collectors on the ridge**: build plots on the ridge terrace (Ridge, MirrorBenchW/E). Ride the cable car up, build a
   second heliostat, aim it from up there, and see the yard below.
5. **Bigger crops** (later; no specialist crops yet): something that needs ~2 beams, so the player needs several collectors on one
   field.
6. **Town daylight contracts**: light a street, the school yard or the square for coins or reputation. This is the "daylight across
   the whole valley" end game.

Prisms, specialist crops, the lift, depots and the cave's shop items stay unpriced in the valley until a beat needs them.
