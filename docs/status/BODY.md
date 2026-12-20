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
