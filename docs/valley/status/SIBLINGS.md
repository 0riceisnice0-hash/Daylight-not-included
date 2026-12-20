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

## Not done / next
- Proof run on /Game/Maps/Valley (switch, radio, save from each, continue) - pending compile.
- Hands: judge in the yard picture; if the grip is not believable, hide (user's rule).
