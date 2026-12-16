# WORLD interface note: the Hollow (15 Dec 2026)

Numbers live in `Source/DNI/Core/DNILayout3.h` (namespace `DNIHollow`) and `Art/cave3/layout.py` (same numbers; `check.py` compares them). Units cm, X fwd, Y right, Z up.

## What exists (greybox v1, passes all of Art/cave3/check.py)
- Meshes in `Art/export/cave3` (kind room, placed at the origin, complex collision): `SM_Hollow_Floor` (slot `M_Hollow_Floor`, dead flat z=0), `SM_Hollow_Hall`,
  `SM_Hollow_Slope` (ramp + 30 degree tunnel, one floor plane), `SM_Hollow_Plaza` (walled court at the top, where HOME puts the Perfect Mirror), `SM_Hollow_Shaft` (lift shaft up to z 6400). Rock slot `M_Hollow_Rock`.
- Vertex colour like M_Cavern: R AO, G earth, B wet/moss, A worn edge (greybox values only).
- `tools/level_world.py` place(ctx): sun source at the mirror aimed at the Sunspot, PlayerStart, lift, board, spring basin stand-in, grey hut stand-in (until `SM_Home_Hut*` exists).

## Frame
- Hall floor x -6600..3300, y -3400..2450, z 0; roof 3400. The farm floor A is 77 x 50 m (x -6500..1200, y -3300..1700); strip B (x 1200..2300) holds the Sunspot; strip C runs along the +X wall.
- Ramp: surface z = (1203.6 - x) * tan30, y 1850..2450 (+Y wall behind it), foot x 1203.6, top x -1200 (z 1388) where the arched tunnel mouth opens (clear 550 square to the floor). Low parapet (60 cm) on its open -Y edge.
- Tunnel runs straight at 30 degrees to the plaza floor (z 6400) at x -9881: 128 m of slope. Perfect Mirror centre (-10300, 2150, 6842); beam axis = mirror -> Sunspot (1550, 2150, 0), 200 cm above the ramp, 45 radius, kept clear to 142.
- PlayerStart (1700, 1950, 0), yaw 180, pitch 22: the mirror is in plain view (checked).
- HomeZone x 2300..3300, y 900..2400 (no build). Hut (2950,1950) 6 x 8 m door -X; lift (3000,1200), shaft x 2800..3200 y 1000..1400; sell chute mouth (2300,1250) facing -X, last belt cell (22,12) moving +X; spring (2450,2380) at the +Y wall; board (2400,1700).
- `WallSpots[]` in the header: 15 wall patches for HOME's dressing (position on the wall face, yaw = direction the wall faces).
- Far end darker: `FarEndCentre`, `FarEndRadius` (for LOOK).

## Next (passes)
2. Sculpt: layered mossy strata, displaced outward only, never into the room (floor, beam, home zone, ramp stay exact). 3. Backing slab. 4. Props/spots. Greybox geometry stays the contract for collision.

## Change 15 Dec 20:30 (cosy pass)
- Portal moved to x -1200 (SlopePortal (-1200,2150,1588), RampTop (-1200,2150,1388)); beam axis, Sunspot, start, home, floors unchanged. Tunnel is arched, 600 wide, 635 high. Timber frames: `DNIHollow::TunnelFrames`.
- Hall roof is a vault: 4.5 m at the wall foot, rising to about 14 m (varies 11..17) over the farm, higher over the ramp. Home nook is about 6 m at the hut's back wall. Floor margin rocky skirting inside the 100 cm margin.
- Ramp stairs are SM_Hollow_Ramp (flat shaded, 22 cm treads) so they do not shimmer; the tunnel floor beyond is SM_Hollow_Slope.

## Midnight note
See docs/status/WORLD.md for the current state. Header changes since the cosy pass: PerfectMirror (-3080,2150,2673.2), TunnelMouthX -2607, SurfaceZ 2200 (outside ground), ShaftTopZ 2200, LiftYard rect, buildable rects 72x46, PlayerStart yaw 177.6 pitch 27, one optional TunnelFrame at x -1400.
