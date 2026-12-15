# PLAYER status (Beta 2) - compile "Succeeded" at 19:3x on 15 Dec with everything below. Not yet run in game; no pictures.

## In Source and compiled
- docs/design/PLAYER.md key map.
- Crouch C/Ctrl (250 cm/s, eye 95), FOV from settings, held-item bob, footsteps Step.Stone (+ Player.Jump/Land), Water.Pour loop, Water.Fill.
- Can 6.6 s = ~6 waterings of 1.1 s.
- Keys 1-9; B -> OpenBuildMenu; Esc -> drop build item / OpenPause; RMB in build mode -> Cancel (stand-in until BUILDER lands); wheel -> AdjustHeight while UsesHeight().
- Hold E 1 s dig-up (CROPS CanDigUp/DigUp) with HUD ring; E prompt via SetPrompt.
- GetBindings(TArray<TPair<FText,FText>>&) static on the controller.
- Aim mode forwarding to UDNIAimModeComponent behind __has_include (look, nudge, snap, zoom, LMB/E/Esc confirm, movement frozen); legacy path used until the header lands.
- Respawn: HOME's UDNIHomeSubsystem::GetRespawn, else DNIHollow::PlayerStart (feet, yaw 180, pitch 22).
- Held fruit uses the crop's own mesh (DNICrops::GetFruitMesh), centred on its bounds.

## Not done
Farmer body for feet (UI says static idle, SetHeadHiddenFromOwner; to wire), can level on can mesh, held seed packet colour per crop, aim-mode path untested, in-game pictures.
