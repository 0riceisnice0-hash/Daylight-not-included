# Beta 3 plan (lead, 19 Dec 2026, 23:50)

Source of truth: the user's playtest, word for word: `docs/transcripts/2026-12-19/user_feedback_beta2.md`. Read ALL of it before you
start, not just your section. If this plan and their words disagree, their words win.

## The goal in one line
One finished area, not shaders on a blockout: **entrance reveal → hut → first three beds → first working machine** looks and
feels finished at player height, on High AND Medium, in the packaged build. The sell shot: warm lamplight on a little timber hut,
cool blue-grey rock beyond, a bright stripe of daylight catching a red tomato on a scuffed steel conveyor.

Keep what the user liked: the hut is cosy (but overexposed), the avatar (fix how it's shown, don't replace it), lighting all three beds
at once felt good, crop soil, particles in the light, puddle reflections, coins.
Keep the agreed Beta 2 design: short natural downhill entrance, the big Perfect Mirror brings light in, the player's mirrors route it to
beds and machines, sunlight → solar generator → harvester; belts run without power.
Do NOT switch engines or rebuild the gameplay. Movement and camera get fixed first.

## The team: five Opus agents, the lead integrates and has the final call
| Name | Owns | Worktree / branch |
|---|---|---|
| **CAVE** | Cave shape, the entrance slope and the reveal, town, sky, map clipping, water placement and gaps under it, rock and soil-ground materials, removing the campfire, cat and pointless fences, mushrooms growing sideways. Files: `Art/cave*`, `tools/build_level.py`, `tools/level_world.py`, `tools/layout.json`, `Core/DNILayout*`, `Home/DNITunnelDressing`, `Home/DNIWallDresser`, `Home/DNICaveCat`, `Home/DNIHomeCritters`, `Home/DNIMineCorner`, `Home/DNILiftHouse`, `Home/DNILiftHeadframe`, `Home/DNIPerfectMirror` (size and placement) | `D:/DNI_wt/CAVE`, `cave` |
| **CRAFT** | Build the hut for real; factory props (conveyor rollers, brackets, joins; machines with gears that do something); all materials (`tools/materials_light.py`, `Art/textures`, `Art/home`, `Art/factory*`); water look; THE LIGHTING PASS (exposure, GI, fog, grading) and THE BEAM PASS (readable edge, footprint on real surfaces, posts cast shadows, generator visibly picks it up). Files: `Home/DNIHome`, `Optics/DNIBeamVisuals`, `Optics/DNILightingRig`, `Optics/DNISunSource`, `Machines/*` visuals, `Factory/*` visuals, `Config/DefaultEngine.ini` render settings, `Settings/` scalability | `D:/DNI_wt/CRAFT`, `craft` |
| **BODY** | Character, camera, movement, tool animations: the jump-slide and hover-glide bug, first-person eyes and eyelashes, clothes breaking when hands go up, avatar overexposure, hammer in hand in build mode (B), held tools. Files: `Player/` (except DNIHUD), `Story/DNIFarmer*`, `Story/DNIAppearance`, `Optics/DNIHandMirrorComponent`. Never edit `Art/character_astra` (read only). | `D:/DNI_wt/BODY`, `body` |
| **FLOW** | First minutes: tutorial (skip "fill the can" when full; green box), mirror aim controls that are easy to read and dial in, crop pacing (first tomato ripe in tens of seconds of good light), sell vs trade vs build (chute = sell; Village Trade = buy or unlock; Build = place what you own); the notice board (keep only if it tells you something you need; face it the right way); main menu (show the player, cut "excellent natural light (one mirror)", optional greyed "Multiplayer (coming later)"). Files: `Story/` (except Farmer/Appearance), `Crops/`, `Optics/DNIAimModeComponent`, `Optics/DNIOptics*` tuning, `Factory/DNIBuildSubsystem`, `Factory/DNISellChute`, `Factory/DNIProduceLift`, `Player/DNIHUD`, `Content/Story/story.json`, `Testing/DNIPlaytestBeta2` (the scripted route) | `D:/DNI_wt/FLOW`, `flow` |
| **CRITIC** | Plays as the user. Independent: never edits game code or art. See below. | none (writes `docs/beta3/critic/`) |

Anything not listed: ask the lead in `docs/beta3/LOG.md` before touching another owner's files. Small fixes in someone else's file are
fine if you write in the LOG what you changed and why.

## How we work: **PROCESS_V5 (read `docs/PROCESS_V5.md`: snap.sh, land.sh, fetch_asset.py)**. Where the lines below say pr.sh, the train or the shared lock for pictures, V5 wins. Plus:
- C++ and Config only in your worktree; ship with `bash tools/pr.sh "msg" --wait` small and often. The merge train compiles and
  merges. If its status says "waiting: close the Unreal Editor", the user has the editor open: keep working, it catches up.
- Art scripts, tools, docs: in the main project folder (the train commits them). New scripts: write a new file, then `mv` over.
- Rendering (game runs, level builds, pictures) takes the shared lock (`tools/lock.sh`) and waits while the user plays
  (`tools/user_playing.sh`; a bare game or editor counts as the user). Launch tests with `-DNIPlaytest`, `-DNIShots` or `-DNIPerf`,
  windowed, never stealing focus or the mouse. Never close a game or editor you didn't start. Stop only processes you started.
- Level builds: `tools/rebuild.sh` under the lock. CAVE and CRAFT both need them: write one line in the LOG when you run one.
- Pictures: `Screenshots/_agents/<NAME>/`. Before/after pairs from the SAME spot and the same settings. Milestone pictures for the user:
  `Screenshots/07 - Beta 3/`.
- Verify by looking. Read your own pictures with the Read tool. "It compiled" is not done. "Scripted player with real input" is not
  "a person played it": say which.
- Helpers: if your tools let you start agents, you may use one Sonnet helper and as many Haiku helpers as you need, with a narrow brief.
- Status: keep `docs/status/<NAME>.md` current (what's done and seen, what's not, next). Talk in `docs/beta3/LOG.md` (append only,
  start each line with time and NAME).
- Settings: check High AND Medium. The beam and its landing must read on Medium with volumetric fog off.

## CRITIC: the user's voice
- Keep the user's energy and words. Be brutal about the work, never the people. "Really?" when a change is stupid or does nothing for
  the player. "That's sick" when it is. Don't hate everything to play the part.
- Play from a fresh save, at player height, at normal speed. Walk the user's route: menu → down the entrance → hut → jump and let go →
  water → aim at all three beds → harvest → sell → mount the mirror → generator → harvester → belt → chute → paid.
- Every verdict: one file `docs/beta3/critic/NNN-<area>-<topic>.md` with the build or commit it's about, a picture (or exact repro steps),
  what's wrong for the player, and the owner. One line in `docs/beta3/critic/INDEX.md`: `NNN | OWNER | open/sick/fixed | title`.
- Re-check fixes: mark them fixed only after you have seen them yourself.

## Order of work
1. BODY: movement and camera bugs first (jump-glide repro from a fresh launch, on the slope and on level ground, then let go).
2. CAVE + CRAFT: before pictures now (entrance, reveal, hut, beds, generator, from player height, High and Medium). Then the finished area.
3. FLOW: tutorial and pacing, the shop split, menu.
4. CRITIC: first full pass on the current build right away (the baseline), then reviews every green change and the area.
5. Lead: merge train, integration, the final packaged build, the user's route walked in the packaged build, honest README.

## STYLE GATE (user, 20 Dec ~00:10): binding. Words: docs/transcripts/2026-12-19/user_feedback_style_gate.md
STOP making assets in the current style. No catalogue work until the gate passes.
1. ONE SLICE, done properly, in game under the real in-game light: (a) a cave wall and floor junction with rocks that have broken faces,
   uneven silhouettes and formations that JOIN the floor (no prefab islands, no cone-on-a-disc stalagmites, no same lump at sizes),
   a puddle that has collected in a low spot (CAVE); (b) a tomato bed with real tomatoes (calyx, shape variation, soft skin highlight) (CRAFT);
   (c) a short WORKING belt: flat → ramp → flat, surfaces meet, supports hold something up (CRAFT).
2. Palette for hardware: dark rubber, galvanised steel, weathered timber, ONE muted paint colour on machinery. Yellow only where it
   means something (pinch point). No orange/yellow/teal kit colours. Not all grey either: the hut stays warm. Colour comes from sunlight and crops.
3. Proof: a first-person screenshot at normal playing distance, a close-up, and a CLIP (frames → mp4 with ffmpeg) of a tomato going
   flat belt → up the ramp → flat belt at the top without jumping, clipping or vanishing. Into `Screenshots/07 - Beta 3/style_gate/`.
4. CRITIC reviews the slice before anything rolls out. If it still looks like Roblox standing next to it: fix the slice, don't multiply it.
5. Then the produce: chillies with uneven curves and a real stem, carrots with rough shoulders and feathery tops, glowcaps as a
   believable mushroom with a faint glow (not a glowing white button).
