# HOME status (Beta 2). Updated 15 Dec 2026, evening

## Done and verified
- `Art/home/textures.py` (9 generated textures), `Art/home/home.py` (41 meshes, all exported to `Art/export/home` with manifest). Ran in Blender 4.1, all exported.
- Blender previews (not in-engine) in `Screenshots/_agents/HOME/blender *.png`: hut, cat, mirror, lift/chute/spring, wall dressing. Hut, mirror and lift read well.
## In Source, compile state in the log (see below), never run in game
- `Source/DNI/Home`: UDNIHomeSubsystem (rest, respawn, save), ADNIHome, ADNICaveCat, ADNIHomeCritters (moths), ADNIWallDresser, ADNIPerfectMirror, ADNILiftHeadframe. Interface note: `docs/design/HOME.md`.
## Next
- Get a green compile, ask INTEGRATOR/WORLD to place the actors, level build, in-engine pictures, tune the cat poses and the hut lighting there.
## Known gaps
- Cat sleeping/stretch poses are guessed numbers until seen in engine. Sky needs an emissive material. Spring and chute have models but no actor (BUILDER/CROPS own the logic).

## 19:50 update
- Compile with all seven Home classes: Result Succeeded (19:33). Added since: SM_Home_ChuteBin (replaces ChuteMouth), TunnelFrame, ParapetLamp, Woodpile, WashingLine, Doormat, FernPot meshes; ADNITunnelDressing; cozy parts in ADNIHome. Cat redone (ginger tabby). A compile with these is running.
- Waiting for INTEGRATOR's Hollow_Try build to take in-engine pictures into Screenshots/_agents/HOME/.

## 15 Dec 21:20 update
- Merged (PR #4, green on the train): cat companion (feed a tomato, it follows and naps where you stop; FedCount saved, save v2); ADNIMineCorner (rails, cart, shoring, glowcap groves, crystals, pool in the far -X margin; uses factory3 SM_Biome_*); hut dressing from factory3 (SeedRack, WallClock, ToolBoard, Armchair, Kettle, Radio, HerbBundle, WindowBox, WindChimes, VillageMailbox). Mirror portal: own ground hidden, Mound/Town behind WORLD's plaza.
- Compiles clean; NOT yet seen in engine. Pictures requested (Saved/shot_requests/HOME.txt: home_hut_dressed, home_hut_rear, home_mine_corner, home_mine_pool). Guesses to verify: radio z 98, armchair/kettle vs stove, chimes on porch rather than beam mouth.
- Next: cat nap spot in the beam, old-mine lanterns and notes along the slope.
