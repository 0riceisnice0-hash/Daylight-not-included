# OPTICS status (valley) — updated ~23:35

## Done and how I know
- Valley solver (landed): 6 km rays, open-air loss 0.01%/m, volume lookups on 4 m tiles and clipped to where volumes are, valley idle
  solve 4 Hz. External sun API SetSunDirection (ENVART's ADNIValleyLook calls it), fallback sun from Config.
  Known: dni.Optics.ValleyTest (sh tools/optics_selftest.sh, Saved/optics_valley_selftest.txt), 11/14 PASS at 23:23 on a stand-in valley.
- ADNIRidgeCollector (heliostat: aim the patch, motor slew, sun-shadow check, tracking drive 0.95, core 25 cm/70% + halo 1 m, not
  spatially loaded + streaming source, saved by name) + ADNICollectorControl (yard post) + remote aim mode (camera stays at your eye).
  Known: selftest 1 (0.77 arrives over 1.19 km), 3 (wall cuts it to 0), 5 (sun 2°: 0 / 2.6 m / 41 m for perfect / rusty / fixed), 6 (shadow).
  Remote aim itself: NOT yet exercised by input or seen in a picture.
- Hand mirror redirect of a ridge patch (2b PASS: 0.27 on a 1 m bed 5 m away, centre 16 cm off), splitter (7 PASS), heightfield (4a-c PASS,
  streaming SIMULATED by switching collision off: the Valley map itself has no World Partition, so it is avoided there, not exercised).
- ADNIRelayMirror (FARM lists it as "Relay"). dni.Hands 0 (default): first-person arms hidden. Valley start: map PlayerStart facing the
  collector (was teleporting to the cave start). Not seen in a picture yet.
- dni.Optics.Collector Spawn|Control|Aim|AimPlayer|Tracking|Info, dni.Optics.Bench.

## Not working / not done
- ON THE VALLEY MAP NO RIDGE LIGHT REACHES TOWN: RidgeCollector_1 sits ~7 m back on a flat terrace; its beam lands on the terrace
  (seen, 23:26). Needs TERRAIN to move it to the lip. Asked in LOG.
- Test 1c: ENVART's drawn beam reads "not in beam" on the collector beam's axis (IsInBeam). Asked ENVART (bounce/SplitByStart/threshold).
- Test 2: placed mirror relays ~0.47 of 0.77 (glass 1.15 m catches the core and part of the halo); check on the latest run.
- Collector reads as a ~3 px speck from the yard at 870 m.
- Co-op: nothing. Sun drift: real speed only on the fallback sun; ENVART's TimeScale is 0.

## Next
- When TERRAIN moves the collector: snap O1-O6 again (Saved/optics_valley_snap.txt), drive remote aim with real input in a shots list.
