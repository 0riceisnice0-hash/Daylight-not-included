# Valley acceptance record (lead only). A row counts only if Map = /Game/Maps/Valley. Anything else is TEST MAP and never counts.
# Who: "scripted" = runner pressing real keys; "self-test" = console test with set-up; "person" = a human played it.

| Time | Commit | DLL built | Map file (time, size) | What was checked | How (command) | Who | Result | Evidence |
|---|---|---|---|---|---|---|---|---|
| 20 Dec 23:44 | 89affbc | 23:39 (UnrealEditor-DNI.dll) | Valley.umap 23:35, 179 MB | head compiles | Build.bat DaylightNotIncludedEditor Win64 Development (Saved/lead_verify_compile.log) | lead | PASS: Result: Succeeded | log |
| 20 Dec 23:45 | 89affbc | | Valley.umap 23:35 | first loop on Valley | not run yet | | NOT RUN: collector beam hits its own terrace; no bed seen in yard pictures | Saved/Shots_runs/critic_r2/H06, H15 |
| 21 Dec ~00:35 | f7edcf9 (OPTICS) | per land | Valley.umap 23:48 | collector clears its terrace: incoming sun on 20/20 glass points, clear line to the Beds 859 m away, lowest clearance 3.2 m | sh tools/optics_clearance.sh (dni.Optics.Clearance), Saved/optics_clearance.txt | self-test (headless trace, no person, no picture) | PASS (geometry only; no tomato grown yet) | Saved/optics_clearance.txt |
| 21 Dec ~00:00 | e213d82 (FARM) | per land | Valley.umap 23:48 | growth rules with REAL ridge light: lit+wet grows, wet+unlit no, lit+dry no, credit follows patch on/off/back, ripe 19 s | sh tools/valley_growthtest.sh, Saved/valley_growthtest.txt | scripted console test; beds planted + soil set BY THE TEST (game placed 0 starter beds) | PASS for growth rules; FAIL: no starter beds placed by the game | Saved/valley_growthtest.txt |
| 21 Dec 00:10 | c2a3232 | 00:10 | Valley.umap 00:08, 186 MB | head compiles | Build.bat (Saved/lead_verify_compile.log) | lead | PASS | log |
