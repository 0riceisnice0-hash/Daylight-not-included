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
