# SAVEPERF status (15 Dec, evening)
## Done, compiled (no errors in my files), NOT yet run
- Save format v3: header, cell/level/rotation per built record, deterministic order, ref helpers, `OnAfterRead`, Beta 1 detection (`bOldFarm`), Beta 1 file backup, `Rest()`.
- `dni.Save.RoundTrip`, `dni.Save.Coverage`, `dni.Save.Stress` (`Save/DNISaveTest.*`).
- Settings: volumes, aim precision, FOV, `OnChanged`.
## Blocked / waiting
- Tree currently fails to compile in Player/DNIHUD.cpp and Story/SDNIHudLayer.cpp (UI). Cannot run anything until green.
- Beta 2 buildable classes (BUILDER, CROPS, MACHINES) to point the stress farm at.
## Next
- Run round trip with stress farm; PSO cache; cold/warm load times; profile stress farm; scalability presets; PERFORMANCE.md.

## Update (phase 2)
- Compile still red (Player/DNIHUD.cpp, Story/SDNIHudLayer.cpp, UI's). Nothing run.
- Stress generator now looks for DNICropBed, DNIHarvester, DNIDiffuser, DNIPrism, DNIBeamSplitter (names from design notes); missing ones skipped. Not recompiled after this edit.
- Ready scripts: tools/saveperf_roundtrip.sh (stress + coverage + round trip), tools/saveperf_pso.sh (-logPSO run), tools/saveperf_stressperf.sh (High perf; note the stress farm sits at (100000,100000,-5000), outside the perf views, so it measures nothing until the perf camera is pointed at it: TODO).
- UI told the slider and old-farm API. Untested scripts: -ExecCmds quoting unverified.

## Update (round trip)
- RUN: `dni.Save.RoundTrip` on the 1420-building stress farm: PASS, 0 differences; write 17.6 ms, read 4847 ms (see docs/PERFORMANCE.md).
- Still not done: stress-farm frame rates (camera must look at the farm), PSO cache, cold/warm load, presets check, old-farm UI check.
