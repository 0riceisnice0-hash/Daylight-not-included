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

## 16 Dec 00:00 midnight stop: state for a fresh agent
Worktree D:/DNI_wt/HOME, branch home. Ship with `bash tools/pr.sh "msg" --wait` (never edit Source/ in the main folder). Art/home stays in the main folder.
MERGED and compile-green (all unseen in engine): cat companion (feed tomato, follows, naps where you stop, FedCount saved v2); cat naps in the Sunspot (Whim spot); ADNIMineCorner (rails, cart, shoring, groves, crystals, pool; far -X margin; factory3 SM_Biome_*); hut dressing from factory3 wave 4/5 (SeedRack, WallClock, ToolBoard, Armchair, Kettle, Radio, HerbBundle, WindowBox, WindChimes, VillageMailbox; hut-local guesses, radio z 98); ADNILiftHouse + SM_Home_LiftHouse (timber 2.9 m, curb outside the 400 hole, winch wheel turns with lift; spawns at LiftPos.xy, ShaftTopZ=2200); shaft Collar hidden (it was the big grey flat block above the orange lift frame, PR #53); Mound/Town stand-ins and Ground hidden (WORLD builds plaza/village).
LAST PR PUSHED, verdict may be pending: Perfect Mirror glass slot (M_Glass_Mirror) swapped at runtime to /Game/Materials/Light/M_DNI_PerfectMirror (LOOK's unlit blazing face; exists only after the next level build).
STILL OPEN: (1) LOOK's S2_hall_side.png (22:42) showed TWO grey boxes above the lift frame: the lower flat one was my collar (fixed); the taller upper smooth box is probably WORLD's shaft-carve stand-in, not mine: re-check in the next pictures; if a grey box remains on the lift-house check its materials. (2) Scripted player found no free floor at LiftPos+(-300,0): not my geometry as far as I can tell (chute bin x 2356-2476 y 1150-1250, crates y 1400-1570). (3) All pictures pending: Saved/shot_requests/HOME.txt (hut_dressed, hut_rear, mine_corner, mine_pool + older set). Check radio height, armchair/kettle vs stove, chimes (porch, not beam mouth), mine corner overlap with buildable (pool 100 cm), wall dressing, glow level, mirror blaze. (4) Old-mine lanterns and notes along the slope (WORLD idea): not started. (5) docs/design/HOME.md needs the new parts (mine corner, lift-house, cat companion). (6) Quiet cue: no purr/meow audio beyond AUDIO's existing names.
