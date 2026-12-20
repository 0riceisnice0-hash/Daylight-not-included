# Handover: end of Beta 3 night 1 (20 Dec 2026, ~01:45)

Written by the lead; this chat ends. Read in this order: `CLAUDE.md`, this file, `docs/BETA3_PLAN.md` (team, ownership, STYLE GATE),
the user's words `docs/transcripts/2026-12-19/user_feedback_beta2.md` + `user_feedback_style_gate.md`, `docs/PROCESS_V4.md`,
then `docs/status/{CAVE,CRAFT,BODY,FLOW}.md` (each has exact next steps) and `docs/beta3/critic/INDEX.md` + `SCORECARD.md`.
Day 2's handover is `docs/HANDOVER_DAY2.md` (history).

## What happened
- Beta 2 crashed on every start (SetStaticMesh on a mesh not yet PostLoaded while a placed actor loads). Fixed with
  `DNIArt::SetMesh` everywhere (Player/DNIArt.cpp), repackaged `Builds\Beta 2\Windows` (old copy: `Builds\_staging\Beta2_old_crashes_on_start`).
- The user played it and gave a brutal brief → Beta 3 with 5 Opus agents: CAVE, CRAFT, BODY, FLOW and CRITIC (independent blunt
  playtester in the user's voice, which the user asked for). Then the user saw the contact sheets and set the STYLE GATE: stop making
  assets in the toy style; one slice (wall/floor junction, tomato bed, working flat→ramp→flat belt) in game under real light, a
  first-person shot, close-up and clip; CRITIC passes it before anything rolls out. New hardware palette: dark rubber, galvanised steel,
  weathered timber, one muted paint; yellow only at pinch points.
- All agents stopped cleanly; worktrees clean; no open PRs; main = d99a7c5 + this night's docs. Merge train stopped by the lead.
- NO new packaged build tonight. `Builds\Beta 2` is still the last build the user has.

## Done and seen (in game, scripted input, not a person)
- Jump/glide fixed (capsule landed inside the floor and every landing was refused; air braking + floor guard). CRITIC confirmed: lands in 0.70 s.
- First person: no eyes/lashes looking down; claw hammer in build mode; galvanised can, timber-backed hand mirror.
- Pacing: 31 s in light to ripen (was 83), first sale 1:52 on Hollow_Try (was 2:39). Light rings, "3 of 3 in full light", one aim key bar.
- Hut no longer lemon-overexposed (new light); generator visibly lights up. Sell (chute) / Village Trade (buy) / Build (B, pay on place) split.
- Best picture: `Screenshots/07 - Beta 3/night1_best_mirror_on_three_beds.png`.

## Built into the level but NOT seen in game yet (first job tomorrow: pictures)
CAVE's higher dome/walls, cut-down parapet, town without walls (plaza/yard/bank/hills), the style-gate rock slice and puddle; cat,
fences and prefab margin props parked; Perfect Mirror at 0.45 scale, sky cloud dome hidden; CRAFT's new hut mesh (Blender render
`Screenshots/_agents/CRAFT/blender/v4_outside.png` looks like a real hut), rock-seep spring, repainted belts/machines, new tomato with calyx.

## Broken / open (owner)
1. STYLE GATE not delivered (CAVE+CRAFT). CRITIC 022 criteria. Nothing rolls out before PASS.
2. Hut material M_HutWood failed to import (Noise.Position not connected; name held by the engine): rename to M_HutTimber, fix, rebuild (CRAFT).
3. The machine chain has NEVER paid out (FLOW): generator placement, standing room at the lift, split beam onto the generator. FLOW's fixes are merged but unrun on Hollow_Try.
4. CRITIC still sees in game: empty "car park" cave with fences (pre-rebuild pictures), crazy-paving floor by the hut, cave near-black brown instead of blue-grey, tomatoes on top of the plant (fix merged, unseen), board/full-can/F-pickup fixes unseen.
5. Spawn at the bottom of the slope means nobody sees the reveal (CRITIC 005). LEAD DECISION: spawn new games at the TOP of the entrance slope, facing down into the cave. CAVE+FLOW implement.
6. Customise-screen avatar still looks hot (FLOW softened the menu light; re-shoot, BODY).

## Tooling traps found tonight (fix these early)
- `tools/run_game.ps1` defaults to the OLD Cavern map: always pass `DNI_MAP=/Game/Maps/Hollow_Try` (FLOW's and some CRITIC runs were void). Make Hollow_Try the default.
- `tools/shots.sh` race: the next lock holder `rm -rf Saved/Shots` before the caller copies its pictures. Workaround: hold the lock across run+copy (`DNI_LOCK_HELD=1`). Fix properly.
- `tools/rebuild.sh` skips unless INTEGRATOR: use `DNI_CAVE3=1 DNI_MAP=/Game/Maps/Hollow_Try sh tools/level_build.sh` (CAVE and CRAFT may run it; log it).
- `tools/compile.bat` compiles nothing (prints the train's last result). Packaging: `tools\package.bat Development` builds the game exe itself.
- Any UnrealEditor (the user's, or our -game test runs) holds Live Coding: the train now passes `-NoHotReloadFromIDE` (safe: builds the D:/DNI_train copy) and waits instead of going red if blocked.

## Fixed 20 Dec evening (lead, measured)
- Picture runs no longer take the exclusive lock: `take_run_slot` in tools/lock.sh lets 2 go at once (DNI_RUN_SLOTS); level builds,
  the DLL copy and packaging still go alone and wait for running pictures. Measured: two runs 83 s together vs 106 s one after another.
- Each picture run writes to its own folder (`-DNIShotsOut=`; shots.sh prints `Saved/Shots_runs/...` as its last line). The
  shots.sh race is gone. shots_round.sh and craft_shots.sh use it too.
- run_game.ps1 defaults to Hollow_Try. Level build skips materials_light.py (~90 s) when it and its textures are unchanged
  (DNI_FORCE_LIGHT=1 to force).
- Still slow by design: every look needs a fresh game launch (~50 s, mostly start-up) and every art change a full level rebuild
  (~3-5 min). The real fix is a running editor that takes changes live, and placing real assets instead of script-made ones.

## Next session, first moves
1. Start the merge train: `nohup bash tools/merge_train.sh >> Saved/train/train.log 2>&1 &`. Fix the run_game.ps1 default map and the shots.sh race.
2. Fresh agents with the same five roles (BETA3_PLAN.md), each given its status file. CRITIC first re-shoots its route on the current level.
3. Deliver the style gate → CRITIC verdict → show the user the slice pictures + clip BEFORE rolling the style out (they asked to see it).
4. Then: get the machine chain to pay out by the belt, the spawn at the top, package `Builds\Beta 3`, walk the user's route in the packaged build, honest README.
