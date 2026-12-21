# SIBLINGS status (agent a91cd108ae2e8ff0b, formerly ENVART)

Owns: Source/DNI/Siblings/*, the two characters, switch, radio, save/continue of both. Art handed to TERRAIN (LOG 23:45).

## Built (code; compile result in LOG)
- `UDNISiblings` (world subsystem, valley maps only: map name contains "Valley" or -DNIValley).
  - **Ingrid** = the pawn the game mode spawns. New game: placed 8 m behind the Beds marker, facing the ridge collector
    (pitch = elevation - 14, clamped 0..25) so the beds are low in frame and the ridge above. Look: lean, straw plaits, oatmeal/denim.
  - **Tor** = spawned at OnWorldBeginPlay on the ground under the Ridge marker, facing the Beds marker (pitch clamped -45..0).
    Empty bag (no second starter kit: no free seeds). Look: sturdy, beard, wool hat, red shirt, slate. Save id "PlayerTools.Tor".
  - **G = switch.** First switch ever (per farm, saved): ~4 s camera move up out of one place and down into the other, G skips.
    Later: possession + 0.25 s fade from black. Each keeps place, view (control rotation stored per sibling), bag and held slot.
    The one left behind: use released, build/blueprint stopped, momentum stopped, movement disabled once on the ground (MOVE_None)
    until played again. Nothing else runs for them. No time skip, no reward.
  - **T = radio.** Short exchanges in the HUD feed ("Can you move the sun left?" / "Your left or mine?" ...).
    Ingrid's call sets a light request at what she looks at (200 m trace; else the Beds marker):
    `UDNISiblings::GetRequest(FVector&)` + `OnLightRequested` delegate -> OPTICS draws the marker / landing readout. Never moves a mirror.
  - **Save** record "DNI.Siblings": who is played, first-switch-shown, request, both places + views + bags. Applied on OnGameStarted
    (after the core places "the player"). Mirror angle: the collector's own record (OPTICS). Folder: Saved/SaveGames/Valley (FARM's).
  - First-person arms/tools of each are OnlyOwnerSee, so the other sibling reads as a body (the existing farmer body, Astra's imported
    meshes, read-only use) without floating hands.
- ADNICharacter: SetHome / SkipStartPlacement / SetSaveId / SetLook / bGiveStartingKit; **valley skips the cave bounds**
  (LowestFeet -250 / FurthestX 4500 sent anyone standing in the yard, z -398 x 10200, back to the square every frame).
- Controller: G / T bound, listed in Controls. Co-op: NOT in this build (no button, no menu); both are plain possessable pawns.

## Evidence (SCRIPTED via tools/shots.sh + console commands, NOT played by a person)
- Run 1, /Game/Maps/Valley, 23:55, commits cf9ca79+5865bb4, pictures Saved/Shots_runs/1220_235434_proof_3381, report text in LOG:
  start in the yard as Ingrid (hand mirror, can, 3 seeds); T radio lines appear in the feed (s02) and set the light request;
  W moves Ingrid 6.7 m, slot 2 -> held WateringCan; G: 4 s camera move (s03 = the ridge terrace from above, mid-move); Tor PLAYED at the
  ridge, Ingrid idle with MOVE_None, same place and WateringCan; Tor moves, G back <1 s: Ingrid exactly where she was, same view and can;
  wallet unchanged by switching. SAVE/CONTINUE NOT PROVEN in run 1: -DNIPlay has no active slot, so nothing was saved.
- Problems seen and fixed in 4213b52: Tor started in the terrace cut looking at a bank of snow (s04) -> now beside the collector post,
  pitched at the valley floor. Proof list now starts a test farm (dni.Siblings.NewGame 4, Saved/SaveGames/Valley/Test).
- Run 2 (save/continue from Tor, then switch to Ingrid after continue): queued behind the user's game (tools/user_playing.sh stopped it).
  List: tools/siblings/proof.txt; results go to Saved/siblings_report.txt.

## 21 Dec 00:00-00:15 (stopped for the night on the user's order; worktree clean, everything landed)
- Landed 290850f: after Ingrid asks for light, the feed says "Light asked for and marked. Press G to be Tor at the mirror station and aim it."
- Landed 5f9b0d9: first-person hands ON by default (dni.Hands 1). Arms keep their owner's look through grip changes (they used to repaint
  with the customise-screen look). Ingrid's skin is now porcelain and her shirt beetroot (oatmeal sleeves looked like sacking).
  Look-dev cvars: dni.Hands.CanShift "x y z" and dni.Hands.Shoulder "x y z".
- Hands pictures (old code, dni.Hands 1): Saved/ShotServer/A/out/000211_5299_hands. Honest read:
  - can (h02/h03): a fist on top of the top handle. Plausible, but the forearm is huge in the corner and crosses the back of the handle,
    and the skin reads orange.
  - mirror (h01): no hand in view at all, only the mirror rim.
  NOT yet believable: needs a CanShift/Shoulder pass with pictures, then hardcode the values. If that fails, set dni.Hands 0 (the user's rule).
- tools/user_playing.sh and tools/run_game.ps1 treated the LIVE EDITOR (-DNILiveEditor) as "the user is playing", which held every
  test run. Both now exclude it.
- Save/continue run 2: NOT RUN. It started 00:03 and was stopped by "the user started playing" (Saved/Shots_runs/1221_000346_proof_5728,
  empty). Save/continue from each character is therefore STILL UNPROVEN.

## Next (in order)
1. Run `sh tools/shots.sh tools/siblings/proof.txt` (DNI_MAP=/Game/Maps/Valley) when the user isn't playing. It starts test farm 4 and saves
   as Tor, continues, then switches to Ingrid. Read Saved/siblings_report.txt (places, views, held items, active sibling, request, collector goal).
   Check pictures s04/s05 for Tor's new spot (should be beside the collector, looking down at the yard).
2. Hands pass: tune can/mirror grip and shoulder with the cvars and pictures, keep the forearm small, check the skin under sky light.
3. Ingrid's start: the beds were not in view in run 1 (no starter plot without a slot); recheck on a real new game.
