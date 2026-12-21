# OPTICS status (valley, siblings brief) - updated 00:35, 21 Dec

Everything below is COMPILED (landed green c053dc7 + f7edcf9). "Seen" only where it says so. Nothing has been played by a person.

## Blocker (milestone 1): CLEARED ON /Game/Maps/Valley (scripted headless check, real map, real collision)
- `sh tools/optics_clearance.sh` -> Saved/optics_clearance.txt. RidgeCollector (6.0,-695.5) m on TERRAIN's 10 m mast, glass centre Z 447.03 m,
  beds (100,30,-3.76) m, 859 m away, beam drops 31.6 deg.
- Incoming: 20/20 glass points in direct sun (bearing 176, 12.9 deg). Outgoing: 20/20 glass points see the bed. Lowest clearance under the
  beam: 3.5 m (centre), 3.2 m (lowest glass edge). The old 3.8 m post went 2.6 m INTO the slope at that spot (the original bug).
- Beams still hit terrain: no collision was changed; the check traces the LightBeam channel against the real landscape/houses.
- Not yet: a tomato actually grown by that light on Valley (FARM's dni.Valley.GrowthTest; its last run failed at its own bed setup).

## Sun path (OPTICS is the authority)
- Arc SE 135 -> SW 225, peak 13 deg at 180, new game at 176 (12.9 deg). Saved game clock; 0.008 deg/min; switching never moves it.
- Fixed mirror => patch walks ~12 cm/min at the yard: 3+ min on a 1 m bed, off after ~8-10 min. Starter Tracking 0; SetTracking for the purchase.
- ADNIValleyLook (TERRAIN) reads it for light, sky, material collection. dni.Sun, dni.Sun.Rate.
- Collector glass is in sun for bearings ~160-200.

## Target mark + readout
- ADNITargetMark (stake + cloth). Follows SIBLINGS' radio request (UDNISiblings::GetRequest); also SetTargetMark/MarkFromView, dni.Optics.Mark.
- Ridge aim view: ring on the ground, on-screen diamond "Mark", readout "Patch is X m from the mark: move it A m right, B m further",
  green ON TARGET within 50 cm. Never moves a mirror. NOT seen in game yet.

## Patch = credit
- Patch is one even 40 cm disc (no halo): drawn spot == credited area (~one 1 m bed cell on the ground). No glare coin.
- The Valley test is FARM's dni.Valley.GrowthTest (on/off/on, drawn vs credited). Not passed yet (its setup).

## Open / handed over
- dni.Hands default 0 (DNICharacter.cpp): SIBLINGS owns hands now.
- TEST MAP selftest (dni.Optics.ValleyTest) not re-run since the 40 cm disc: 2b (hand mirror catch > 0.25) will likely need a lower bar.
- 1c drawn-beam IsInBeam on the collector beam: visuals owner (TERRAIN).
