# Handover at the end of day 2 (15 Dec 2026, midnight)

Written by the lead for the next session; this chat is deleted. Read `CLAUDE.md` first, then this file, then `docs/PROCESS_V4.md`
(how we work now), `docs/TEAM.md`, and each area's `docs/status/<NAME>.md` + `docs/design/<NAME>.md`. Day 1's handover is
`docs/HANDOVER_DAY1.md` (history only). The user's day-2 brief, word for word: `docs/transcripts/2026-12-15/user_brief_beta2.md`.

## What the user asked for on day 2 (in their words, condensed)
- Make it a full game with a **great first 20 minutes**. Go "absolutely ham" with features: **more is better, they will trim later**
  (they explicitly disagreed with agents who wanted fewer features).
- Team: 4 Opus, 10 Sonnet, unlimited Haiku; the lead only orchestrates. Don't stop until **Beta 2** is built into `Builds\Beta 2`;
  they give feedback after that. Agents' verification pictures go in a screenshots folder (`Screenshots/_agents/<NAME>/`).
- Vision: one big cave entered **down a plain downhill slope (not stairs, not long)** from a cozy town; **cave must look like a cave,
  not flat**. A Perfect Mirror shines a 30° beam. Home zone (hut, bed, lift, sell area) with the farm behind it. Grid aligned, no
  diagonals. Unpowered conveyors, one speed, can go up, bridges, supports every 3 cells. Harvester, generator. Tutorial: green box for
  the bed, water, light it, then the mirror. Aim mode: E, mouse, right-click precision. Optics: splitter, 4-way prism, diffuser,
  distance falloff, mirror upgrades. Cozy art; you hold tools; no planting animations.
- Process: "the biggest issue is the process... fix the bottleneck". Then: "use PRs. don't do any checks or GitHub actions or CIs.
  just put all code together, compile, fix. play, repeat." Repo below. Their GitHub email is private: never send it anywhere.
- At midnight: stop everything safely, update all docs, write this handover, **turn the PC off** (electricity is expensive).

## Where things are (midnight 15→16 Dec)
- **Beta 2 has NOT been packaged or released yet.** `Builds\Beta 1` is still the last build the user has. Next session's main job:
  finish the remaining blockers below, then package `Builds\Beta 2` (tools/package.bat, tools/beta.sh) with a README that says
  honestly what was tested and how, then hand it to the user for feedback.
- Code: GitHub `https://github.com/0riceisnice0-hash/Daylight-not-included`, branch `main` (gh is logged in as the user's account).
  The main project folder is a clone of it and is fast-forwarded by the merge train. ~80 PRs merged on day 2.
- Per-agent git worktrees: `D:/DNI_wt/<NAME>` (branches lowercase). Integration clones: `D:/DNI_int` (merge), `D:/DNI_train` (compile).

## The process that works (keep it): PROCESS_V4
- Agents edit C++/Config only in their worktree and ship with `bash tools/pr.sh "msg" --wait` (exit 0 green/merged, 6 red, 8 timeout).
- **The merge train** `tools/merge_train.sh` (start once, in the background: `nohup bash tools/merge_train.sh >> Saved/train/train.log 2>&1 &`)
  loops ~every 50 s: commits main-folder edits (Art, tools, docs, Content, story.json) → merges main + all open PRs in D:/DNI_int →
  compiles in D:/DNI_train → RED: drops the PRs whose files the errors name, retries (4 rounds) → GREEN: pushes main, fast-forwards
  the main folder, writes `Saved/train/pr/<branch>.txt`, stages the DLL in `Saved/train/staged/`.
- **The publisher** `tools/train_publish.sh` (started by the train, single instance) copies the staged DLL into `Binaries/Win64`
  under the shared lock at priority 1 and logs "PUBLISHED <sha>" in `Saved/train/history.txt`; `Saved/train/published_head.txt`.
- Shared lock `Saved/.ue_lock` + FIFO queue `Saved/.ue_queue` now guards only game runs, level builds, pictures and DLL copies.
- INTEGRATOR runs "cycles": full level build when art changed, the scripted Beta 2 playthrough (`DNIPlaytestBeta2.cpp`, real key and
  mouse input, NOT a person), then every agent's picture request in `Saved/shot_requests/<NAME>.txt` → `Screenshots/_agents/<NAME>/`.
- Game launches must carry `-DNIPlaytest`, `-DNIShots` or `-DNIPerf`; a bare run is treated as "the user is playing" (tests wait).
- Rules learned: never rewrite a bash script in place while it may run (write new file, then mv). Stop only processes you started, by id.
  The train makes "GREEN in: out:" commits for main-folder-only changes; that is normal.

## Team (day 2) — all agents stop with this chat; start fresh ones next session
Areas and owners (status and design docs under `docs/status/` and `docs/design/`):
OPTICS (solver, optics, aim mode) · BUILDER (grid, belts, placement, blueprints) · MACHINES (power, generator, harvester, sprinkler,
planter, mirror motor, grow lamp, composter) · INTEGRATOR (level build, playthrough, pictures, packaging) · WORLD (cave layout, Art/cave3)
· LOOK (lighting, beam visuals, materials_light.py) · PLAYER (input, tools, movement, held items) · CROPS (crops, beds, growth)
· UI (screens, HUD, journal) · PROGRESSION (tutorial, economy, orders, story.json) · FACTORYART (all buildable meshes, Art/factory3)
· HOME (hut, Perfect Mirror, lift house, cat, mine corner) · AUDIO (sounds, music) · SAVEPERF (saves, performance).
Day-2 addresses in `docs/TEAM.md` are dead after this chat. Honest agent feedback from mid-day: `docs/feedback_from_agents/2026-12-15.md`.

## What is in the game now (merged, green; "seen" = in a picture or the scripted playthrough)
- New cave "Hollow": downhill rocky tunnel entrance, 72×46 m buildable flat floor, 2–6 m rubble margin with stalagmites, rocks,
  moss/damp vertex colours, 53 props (boulders, stalagmite clusters, glowing mushroom/crystal clusters, 2 puddles); lift yard at the
  town surface (ShaftTopZ 2200). Seen partly; the margin props and bank trim need the next level build.
- Home: hut (lit warm, looks great in pictures), Perfect Mirror, lift house, cat, mine corner, sell chute.
- Optics: one solver for drawn beams, landing patches and credited light; Mirror (tiers Tin/Silvered/Polished/Sunglass), Splitter,
  Prism (4 beams), Diffuser, Lens, aim mode (E, mouse, RMB precision, Q snap), stands with auto head height, cell-light API for lamps.
- Building: grid placement, ghost colours, price tag, drag beds, belts (tiers, up/down, bridges, supports), sorter, merger, splitter,
  crate (fill shows), scaffold+ladder, platforms, fences with corners, town decor, belt counter sign, belt tunnels, chute auto-sell,
  blueprint copy (X) / paste (V) / rotate (R) / undo (Z). Factory self-test 68/68 headless.
- Machines: power network, solar generator, pylon, battery, harvester, sprinkler, planter (+fertiliser), mirror motor, grow lamp,
  composter. Machines self-test 25/25 headless.
- Crops: tomato, mushroom, glowberry, potato, sunflower (+ others in data), lazy plant components for fast loading, fertiliser.
- Progression: tutorial t01..t09+ with green boxes, 36 achievements, villagers and letters, chapter 2 orders, daily rotating orders
  (27, 3 at a time, 8 min "day"), Harvest Festival at Rep3, two "beyond the cave" teaser letters, `dni.Tutorial.PlacementCheck`.
- UI: warm menus, journal (J), photo mode (F12, free cam), notice board with "Today's board" countdown, tutorial card top centre.
- Audio: adaptive music, FirstLight chime, machine loops (not yet listened to by anyone).
- Saves: round trip of a 1794-building farm with planted beds PASS (0 differences), load 1.59 s (was 4.85 s), write 17 ms.

## Scripted playthrough (INTEGRATOR cycles, real input, no person) — cycle 11 (build 3c79f0b, ~23:55): WHOLE TUTORIAL RUNS
New game → start pose → 3 beds in the green box (27 s) → plant → water + spring refill → first lit 56 s → pick 9 (160 s) → sell 9
(165 s) → buy Mirror at the lift (paid, delivered, collected) → place it at the tutorial cell (14,21), 0.88 of the beam on the glass →
E aim mode, aimed Mirror lights the middle bed (0.13), FirstAim fired, tutorial reached t12_auto (last step) at ~196 s.
Close/continue/quit all PASS. A person will be slower than 3.3 min. Remaining: step 6 hand mirror gives the middle bed only 0.05
(check wants >0.06; all ripen in 83 s) — tune hand-mirror strength/spread (OPTICS/PLAYER). INTEGRATOR's "grows unattended" check was
fixed (PR). Next: extend the route with belts to the chute and the generator + harvester from the B menu.
In a rendered session (console demo) the power chain worked for the first time: generator 88.4 W from 88% of a beam, harvester picked 8.

## Open problems at midnight (owner → what)
1. **Beam doesn't read as a visible shaft** (LOOK, top visual priority): only pools of light + a faint line in pictures. LOOK's fallback:
   emissive additive beam mesh with a soft volume, bright core, dust motes; floor material using WORLD's vertex colours.
   Also: floating green orbs are too big/blurry (make small warm specks); grey stand-in boxes above the lift (HOME).
2. FIXED and seen: the Perfect Mirror's panel no longer blocks the sun beam (#77; 100% of rays reach floor/glass). Tutorial Mirror
   cell moved to (14,21) (#85) because at the Sunspot the beam is half in the floor.
3. FIXED: machines never ticked in a real game (ADNIBuildable turned Tick off). BUILDER added `bKeepsTicking`/`bGhostTicks` (#81, #82),
   MACHINES uses them (#80, #83). Generator works in a rendered demo. Grow lamp proven by timed test; decided it should grow at ~half
   sun speed (MACHINES to lower `ADNIGrowLamp::LightPerCell` to ~0.035–0.04 if not done).
4. **Hand mirror light on the middle tutorial bed** still 0.05 (tomato full light 0.07). Tune further.
5. **Performance on a huge stress farm**: 22.6 fps (game thread 43 ms, render thread 28 ms, GPU 12 ms). SAVEPERF is measuring per-system
   costs (docs/PERFORMANCE.md) and a realistic first-20-minutes farm. Owners must move to timers/batched instancing where it costs.
6. **Sunspot view**: WORLD trimmed the ramp-side rock bank near the Sunspot; check WORLD's w08–w10 pictures (hollow_sunspot).
7. Unseen in game yet: grow lamp growth, composter, new meshes (wave 8/9, rock props), T2 machine meshes, BUILDER's Yard scene,
   UI screens without the settings panel, farmer jog/crouch clips, held-crop material fix (#50), audio by ear.

## Next session, first moves
1. Read this file + PROCESS_V4 + status docs. Ask the user if they want anything changed before Beta 2.
2. Start the merge train (above) and fresh agents per area with their status/design docs and PROCESS_V4 (new addresses → docs/TEAM.md).
3. INTEGRATOR: full level build + playthrough + all picture requests on the newest main. Fix the open problems above.
4. When the playthrough passes through placing and aiming the Mirror and the beam reads as a beam: package `Builds\Beta 2`, write its
   README (what was tested, how, what was not), and give it to the user.

## Safety notes
- Windows scheduled task `DNI_Shutdown_Backstop` (made day 2) shuts the PC down at 01:15 on 16 Dec if it is still on; it is one-shot.
  Delete it if it is still listed: `schtasks /Delete /TN DNI_Shutdown_Backstop /F`.
- Keep `Builds\Old demo v1 (exactly as first played).bat`, `Archive/v1`, `Art/character_astra` untouched.
