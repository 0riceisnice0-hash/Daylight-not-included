# PLAYER status (Beta 2) - updated 22:20, 15 Dec

Everything below is merged to main through PRs (#10, #19, #23, #34). Only scripted pictures and the train's compile have run; no person has played it.

## In main
- Key map in docs/design/PLAYER.md. Newer keys: J journal, F12 photo mode (free cam: WASD, E up, Q down, Shift fast), X copy area, V paste (stand-ins until BUILDER's BeginCopy/BeginPaste exist; C stays crouch).
- Crouch C/Ctrl (250 cm/s, eye 95), FOV from settings, held-item bob, footsteps, jump/land sounds, pour loop, fill sound.
- Can: 6.6 s = about 6 waterings; water level shown inside the can mesh.
- Hotbar 1-9 and wheel; B build menu; Esc steps back (aim, build item, pause); RMB cancels placement; wheel adjusts height.
- Hold E 1 s dig-up with HUD ring; fertiliser and seed-in-hand LMB routing to beds.
- Click-to-place fixed (placement now forces the Buildable tool).
- New game starts at the foot of the slope looking up it (verified by INTEGRATOR).
- Bed respawn via HOME, rest via SAVEPERF.
- Farmer body (UI's UDNIFarmerBody) shown when looking down or crouched; clip chosen from speed and crouch.
- Held tomato uses the crop's own mesh; seed packets are tinted per crop.
- Aim mode forwarding to OPTICS' component (look, nudge, snap, zoom, confirm; movement frozen).

## Pictures
Confirmed: crouch, pour stream, tomato packet, held tomato, boots visible when looking down.
Not yet confirmed: aim mode (round-3 request waiting in Saved/shot_requests/PLAYER.txt), idle hand mirror size, can water level, other crops' packet tints, Jog/Crouch clips, photo mode.

## Open
- Wire BUILDER's real copy/paste when it lands (stand-ins pick it up automatically).
- HUD goal-hint box overlaps the pouring hand (UI).

## Midnight stop (16 Dec) - state for a fresh agent
All work is merged to main; the PLAYER worktree (D:/DNI_wt/PLAYER, branch player) has nothing uncommitted. Merged since the list above: #43 real BeginCopy/BeginPaste, #46 E picks a ripe crop before hold-E dig (CanDigUp is true for any planted crop), #50 held fruit gets a clean ripe skin (rainbow fix), #58 aim mode ends on build/slot choice, #70 Crouch_Down/Crouch_Up one-shots, #75 hand mirror aims at the soil of the crop or bed under the crosshair. docs/design/PLAYER.md lists J, F12, X, V.
Compiled only; none of these were seen in game except the E pick (INTEGRATOR step 7 passed) and the start pose.

Next steps:
1. Check INTEGRATOR's pictures/playthrough: held tomato colour (shot 15), middle bed lit by the mirror, aim mode (E enter, RMB precision, Q snap; round-3 request in Saved/shot_requests/PLAYER.txt), X/V copy-paste, photo mode (F12), Jog/Crouch clips and foot sliding (Jog is made for 290 cm/s, ours is 450; UI offered to drive the phase from distance).
2. If the aim panel stays on after aim mode ends, OPTICS is not clearing FDNIAimHud::bActive (UI draws it from that).
3. Unverified guess: the soil height for the mirror aim is bed position + 34 cm (ADNICropBed::SoilTop).
4. Ideas not done: per-surface footsteps, third-person view (none exists).
Process: all Source/Config edits in the worktree, ship with bash tools/pr.sh "..." --wait; never start the game without a -DNI flag.
