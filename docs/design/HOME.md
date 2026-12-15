# HOME interface note (Beta 2). Owner: HOME. Files: `Art/home/**`, `Art/export/home/**`, `Source/DNI/Home/**`.

## What to place (level_world.py / WORLD, one line each; positions from `Core/DNILayout3.h`)
| Class | Where | Notes |
|---|---|---|
| `ADNIHome` | `DNIHollow::HutPos` (+ (40,0,0) so the back wall hugs the +X wall), yaw 0 | The door faces -X. Builds hut, bed, stove, shelves, rug, workbench, mailbox, two lantern posts, hanging lanterns, fence round `HomeZone` (gaps for the chute belt, the door and the south path), lights, the cat, the moths and the wall dressing. One actor, one place_class call |
| `ADNIPerfectMirror` | `DNIHollow::PerfectMirror` (centre of the glass), yaw 0 | Stand, brass panel (tilts to send the sun down `SunDirection`), blazing glint (M_DNI_Sun billboard), plateau grass, mound, town roofs, sky dome. `GroundZ` = `SurfaceZ` |
| `ADNILiftHeadframe` | `DNIHollow::LiftPos` | Timber headframe, rope to the surface, stone collar where the shaft meets the roof, pulleys that turn with `ADNIProduceLift::GetPhase()` |
| `ADNITunnelDressing` | spawned by ADNIHome | Timber arch frames at `DNIHollow::TunnelFrames` (`SM_Home_TunnelFrame`, a lantern at each crown, light on every second one) and `SM_Home_ParapetLamp` standing on the ramp parapet posts every 640 cm from the ramp foot (found by trace at y 1871; tell me if the parapet line moves) |
| `ADNIWallDresser` | spawned by ADNIHome | Moss, roots, glowcaps, crystal veins and 2 wall lanterns, found by tracing into walls from `DNIHollow::WallSpots`. Never on the floor |
Meshes only (no actor needed): `SM_Home_SpringBasin` at `SpringPos` (yaw 90: its carved wall slab is local +X; place it at `SpringPos.y - 25`), `SM_Home_ChuteBin` at the centre of the last belt cell before the mouth (its origin is that cell centre, with FACTORYART's `SM_Belt_ChuteMouth` in the same cell), `SM_Home_OrderBoard` (the board PROGRESSION's ADNINoticeBoard may use, faces -X).

## Things other roles can call
- `UDNIHomeSubsystem::Get(World)->GetRespawn(Loc, Yaw)` (false until the first Rest). PLAYER: use it for falls (kill_z -3000).
- `->OnRested` (FDNIOnRested) fires after the fade; `GetRestCount()`, `GetPetCount()`. Counter `Home.Rested` and milestone `Rested` are raised on the first rest.
- Bed E: hint "Rest (saves the farm)": fade 0.7 s, respawn set beside the bed, `UDNISaveSubsystem::SaveNow()`, HUD Notify, fade in.
- Sounds used (AUDIO): `Bed.Rest`, `Cat.Purr` (loop emitter while petted), `Cat.Meow`.

## Mesh sheet (`Art/export/home`, built by `Art/home/home.py`, textures by `Art/home/textures.py`, previews `Art/home/preview.py`)
Facing: furniture faces -X. Dressing grows along local +Z from the wall (align +Z with the surface normal; roots hang with +Z pointing down).
Hut (plus woodpile, washing line, doormat and fern pot placed by ADNIHome: SM_Home_Woodpile/WashingLine/Doormat/FernPot), TunnelFrame, ParapetLamp, Bed, Stove, Shelves, Rug, Workbench, OrderBoard, Mailbox, Lantern, LanternPost, WallLantern, LiftFrame, Pulley, Rope, LiftCage, ShaftTop,
ChuteBin (starts at the belt cell +X edge, behind FACTORYART SM_Belt_ChuteMouth), SpringBasin, PerfectMirror_Panel/Stand, MirrorGlint, Outside_Ground/Sky/Town, Cat_Body/Head/Eyes/Tail, Moth, Moss_A-C, Roots_A-B,
Glowcap_A-C, Crystal_A-C, FenceSeg, FenceCurb. Materials: shared M_Wood/M_MetalPainted/M_Metal/M_Rock/M_Grass/M_Village/M_Leaf/M_Dirt,
own M_Brass, M_Canvas, M_Moss, M_Water, M_CatFur, M_HomeSky (textures in `Art/export/home/textures`), LOOK's M_Hollow_Crystal, M_Hollow_Glowcap,
M_Hollow_Lantern (lantern glass), M_DNI_Sun (glint), and M_Glass_Mirror (the level build swaps it for M_DNI_Mirror).
**M_HomeSky should be an unlit emissive gradient** (LOOK/INTEGRATOR `given` map); until then the sky is a plain lit gradient.

## Lights (hut-local, cm; ADNIHome carries them while `bOwnLights`)
Ridge lantern (0,0,300); front lanterns (-90,+-150,262); post lanterns (-430,+-250,160); stove glow (188,221,42). World = HutPos + local.
LOOK can turn `bOwnLights` off and take over these positions.

## Needs
- WORLD: place the classes above; tell me if HutPos moves. Hut needs 520 (X) x 640 (Y) + door awning to x-395 and a mailbox at y +395.
- BUILDER: if you want my lift or chute art, load `SM_Home_LiftCage`, `SM_Home_ChuteBin` (origin at the belt cell centre; bin runs x +56..+176, slot at z 4..34 faces -X).
- INTEGRATOR: nothing extra (area `home` is read automatically).
