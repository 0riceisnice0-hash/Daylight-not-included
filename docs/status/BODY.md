# BODY status (Beta 3): character, camera, movement, tool animations. Updated 00:30, 20 Dec.

Files: Player/ (not DNIHUD), Story/DNIFarmer*, Story/DNIAppearance, Optics/DNIHandMirrorComponent. Worktree D:/DNI_wt/BODY (branch body).

## Jump-glide (user: "hovering and gliding forever"; CRITIC 001)
- ROOT CAUSE, reproduced headless on the Beta 2 code (b4822e0), log in scratch, numbers below: the capsule ends up ~8 cm INSIDE the
  floor (centre z 77.7 on a z 0 floor = feet at -6, the exact "Land ... -6" in the user's own log). In that state every landing check
  starts penetrating and is refused, so the movement stays MOVE_Falling with Vz 0 and, with no air friction, keeps its horizontal
  speed forever: 450 cm/s for 5+ s with no keys held, 22 m travelled, until something else stops it.
- Fix (merged #90, #93; #94 pending): BrakingDecelerationFalling 1200 (let go in the air = stop in ~0.4 s), flat-base floor checks,
  and GuardAgainstGlide: falling but not going down for 0.25 s -> lift the capsule onto the surface it has sunk into (walking), or
  walk if the floor is fine, or step off an unwalkable perch. Logs `[Move] Jump/Land ... after N s in the air`, `[Move] Guard: ...`.
  `dni.MoveLog N` logs pos/vel/mode every N/10 s. `DNI.LoadFarm <slot>` loads a farm in a test (-DNITestSaves).
- Not yet known: what puts the capsule into the floor in the first place (a teleport back to the start did it in the repro; the user's
  case was a plain jump on the floor by the chute). The guard handles it either way. Proof run of the fixed build: pending (lock queue).
- One jog speed: 450 cm/s (crouch 250). Nothing else changes speed.

## First person
- Whole face (eyes, lids/lashes, brows, mouth, head, hair, hat, whiskers) hidden from the player's own camera (#90). Body always
  there for its shadow (bCastHiddenShadow), drawn for you only when looking down. Picture proof: pending.
- Build mode (B menu open or placing) puts a hammer in the right hand; strike on place (#93). Stand-in made of engine shapes with
  M_Wood/M_Metal until a real SM_Tool_Hammer exists (style gate: weathered timber, dark steel). Picture proof: pending.

## Not done yet
- Clothes breaking when the arms go up (menu farmer Stretch/Wave): need pictures (DNI.Farmer.Play Stretch 1.2 freezes a pose).
- Avatar overexposure / glossy "AI" look: need pictures; menu lighting is FLOW/CRAFT, materials are runtime MIDs (Tint, Grime).
- Held can, mirror, seeds: pictures pending.

## 00:52 update
- Merged #100 (f8b51c2):
  - LimitArmRaise in DNIFarmerBody: the upper arm stops at 78° from hanging, so the rigid sleeve stays inside the shirt shoulder.
  - First-person arms and held tools are only-owner-see.
  - The resting hand mirror is shifted into view.
  - When looking down, the body slides back as much as 14 cm extra so the boots show.
  - Avatar Tint is ×0.82 (skin ×0.9), with Grime at 0.85 (skin 0.6).
- Held tools restyled for the style gate in Art/tools/tools.py: the watering can is galvanised; the mirror has a steel rim and a timber back. The SM_Tool_Hammer is new. Exported, waiting on CAVE's level build. Preview: Screenshots/_agents/BODY/tools_blender_preview.png.
- Round-2 pictures (r2) are queued behind the lock.

## 01:25 update
- r2 pictures (main f2c3b4a, after CAVE's level build), all looked at: Screenshots/_agents/BODY/r2/.
  - The hammer is in hand in build mode (b09, b10). The can is galvanised (b05, b06). The mirror has a steel rim and a timber back (b01, b03).
  - Looking down shows the chest, belt and hands. No eyes. The boots still can't be seen straight down.
- CRITIC 028 marked 001, 007 and 018 fixed from their own run. 030 praised the hammer and can.
- #103 (c898bfa) fixes CRITIC 028 j9 (looking down while pouring):
  - The first-person upper arm is hidden past -38° pitch.
  - The body's forearm and hand are hidden from the owner while a first-person arm stands in (no third hand).
  - Not yet seen in a picture; r3 is queued.
- The movement re-run on the final code is queued. The first attempt ran on the wrong map (Cavern, not Hollow_Try): the pawn fell forever there because that map has no floor at the start. That result is void, and the run is being redone with DNI_MAP=Hollow_Try.
- Open: avatar glare on the customise screen comes mostly from the menu Key light (FLOW's file); a cooler, lower Key was requested in the LOG.

## 01:35 STOPPED FOR THE NIGHT (handover for a fresh BODY agent)
Worktree D:/DNI_wt/BODY is clean, with nothing uncommitted. All BODY PRs are merged GREEN: #90, #93, #95, #97, #100, #103. BODY holds no lock and has no queued tickets.

**Done and SEEN (pictures looked at):**
- **Jump/glide fixed.** Proven headless with scripted key input on 08f3073: Screenshots/_agents/BODY/movement/ (after_08f3073_summary.txt). CRITIC confirmed it from their own run on 48af741 (critic/028: every jump lands in 0.70 s, including the user's chute and plateau spots).
- **No eyes or lashes when looking down:** r2/b01_fp_lookdown_empty.png. CRITIC 007/018 fixed.
- **Build-mode claw hammer in hand** (ash and dark steel): r2/b09_fp_build_hammer.png, r2/b10_fp_lookdown_build.png.
- **Galvanised watering can:** r2/b05_fp_can.png, b06_fp_can_pour.png.
- **Steel and timber hand mirror:** r2/b03_fp_mirror.png.
- **Tools preview:** Screenshots/_agents/BODY/tools_blender_preview.png.
- **Arms-up poses:** the sleeves stay in the shirt in r2/b12_tp_stretch.png and b17–b19 (customise).

**Done but UNSEEN:**
- #103 (c898bfa): looking down while holding a tool hides the first-person upper arm past −38° and the body's own forearm and hand (fixes CRITIC 028 j9: sleeve balloon and third hand). There is no picture yet.
- Movement re-run on the final code (b0d870e and later, with flat-base reverted) was never completed. One attempt ran on the wrong map (Cavern) and is void; the Hollow_Try re-run was cancelled at the stop. CRITIC's 48af741 run does include #97, though.

**Open / still wrong:**
1. Looking straight down shows the chest, belt and hands, but never the boots.
2. Avatar glare on the customise screen. His albedo is ×0.82 and grime was raised in #100, but most of the glare is FLOW's menu Key spot (300 lm, warm). In the LOG I asked FLOW for about 180 lm and a cooler tint; no answer yet.
3. Root cause of the capsule landing 6.3 cm inside StaticMeshActor_7 after a teleport is not known. The guard covers it.
4. CRITIC 030 (fences, paving) belongs to CAVE, not me.

**Next steps for tomorrow:**
- Run the picture list C:/Users/zacpl/AppData/Local/Temp/claude/s/134392072051/scratchpad/BODY/body_shots3.txt (look-down pour/mirror/hammer) with body_pics.sh … r3. Check that j9 is fixed.
- Run move_run.sh (now with DNI_MAP=Hollow_Try) on current main and parse it with parse_after.py.
- Follow up with FLOW on the menu Key light, then re-shoot b16–b19.
- If the scratchpad has been wiped, the scripts are easy to rebuild: look at Testing/DNIShotRunner.cpp commands and tools/run_game.ps1.

## 20 Dec evening (PROCESS_V5), fresh BODY
Landed GREEN: 99650ea (surface footsteps, hammer strike), 1a0e1d4 (viewmodel shoulder, true-scale arms, hammer in view, skin palette),
2c351d7 (skin softer, mustard duller, mirror spot), 6cd872f (resting mirror smaller), e649c5e (glide guard on real height change + wedge escape).
SEEN (pictures read): Screenshots/_agents/BODY/r3 (baseline on main), r4, r5.
- CRITIC 028 j9 was NOT fixed by #103 (r3/b06, c02: giant sleeve while pouring). Root cause: FP shoulder by the ear could not reach a can
  58 cm out and got dragged into the lens. Fixed with a viewmodel shoulder below the screen edge: r4/b06 and r4/c02 show forearm + hand only.
- Hammer held up in view with the hand on it: r4/b09. Customise: r5/b16 (skin natural, mustard duller). Menu shows the farmer: r3/m01.
- Footsteps: Step.Wood/Soil/Grass/Stone by floor names (sounds existed, only Stone was ever played). NOT heard/verified in game.
Movement (headless -nullrhi, scripted key input, Hollow_Try, Saved/body_move_v5.log): every jump on level, ramp, chute, plateau lands in
0.67-0.70 s (longer only when falling off a ledge) and stops within ~1 s of letting go. FOUND: at the slope parapet stand spot the capsule
was pinned "falling" 7 s with growing -Z velocity and the guard never fired (it trusted velocity). Fix e649c5e; re-run v6 pending.
Still wrong / open: resting hand mirror shows its dark timber back (optics decide its angle); customise/menu wall is a checkerboard
placeholder texture (CRAFT/FLOW); the can reads near-black in the cave light.
- Movement v6 (Saved/body_move_v6.log, after e649c5e): level/ramp/chute/bed/mirror spots: every jump lands in 0.66-0.71 s and stops when let go.
  Parapet spot (500,1910,406, a stand teleport into the wall): now "Guard: wedged 1.0 s ... back to the terrace" instead of 7+ s stuck.
  The terrace rescue is a last resort with a fade; whether a player can walk into that pinch is unknown.
- Landing eye dip (3-7 cm by fall speed) landed last; NOT seen or felt yet (pictures cannot show it).
- r6: menu now on real wood (CRAFT's hut), farmer reads well (Screenshots/07 - Beta 3/v5/body_menu.png). Mirror still a timber disc (body_mirror_still_wrong.png).
- Pictures show "Video memory has been exhausted" red debug text when two games run at once (two run slots on 8 GB).
