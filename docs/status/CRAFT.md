# CRAFT status (Beta 3), stopped for the night at about 01:30

Owner of: the hut, factory props, materials, water look, the lighting pass and the beam pass. Worktree D:/DNI_wt/CRAFT (branch craft): clean, everything shipped.

## Shipped (merged by the train)
- PR #92 (green 00:16):
  - Hut practical lights cut and moved to where the lanterns hang.
  - Lighting-rig fills cooler and weaker; bloom 0.12.
  - Landing glow sprite off by default (dni.Beam.LandingGlow); the golden BeamTube "pole" off by default (dni.Look.BeamTube).
  - New console command dni.Craft.Gate [x y] | clear (Source/DNI/Factory/DNICraftGate.cpp).
- PR #98 (green 00:43), CRITIC 027:
  - Beam landing light (SurfaceIntensity) 18 -> 42.
  - Fixed EV 1.15 (was 0.7 in Beta 2, 1.4 in #92).
  - Cool shade pools 1.45 / 1.3; ShapeLight 0.65.
  - The gate line feeds 8 tomatoes.

## Done and SEEN
- In game, old art with the #92 light: `Screenshots/_agents/CRAFT/before_oldart_newlight/` (High H_, Medium M_).
  - The cave is dark with warm pools.
  - The hut is still the old striped stall, orange inside.
  - CRITIC 027: hut no longer lemon (sick). The lit bed showed no visible light and the cave was near-black; #98 is the answer, but it has NOT been seen yet.
- In game: the gate belt works, but with the OLD yellow belt art (taken before the level build). Pictures: `Screenshots/_agents/CRAFT/gate1/`.
  - gate_H_belt_fp shows tomatoes going flat -> ramp -> raised belts.
  - `clip_oldart.mp4` (48 frames): the line was backed up with tomatoes, with no jumps or clipping seen. This is not a valid gate clip.
  - Bed shots: the bed's green target outline covers the plant. The tomatoes are hidden in the leaves.
- Blender only:
  - New hut: `Screenshots/_agents/CRAFT/blender/v4_*.png`.
  - New tomato with calyx: `blender/tomato_v1.png`.
  - Spring seep: `blender/v2_spring.png`.
  - Ramp line, now placed the way the game places it: `Screenshots/_agents/FACTORYART/view_BeltRamp.png`. The "black gap" was the preview offsets; f3_items.py is fixed.
  - Helper's repaint (galvanised grey belts, navy machines): `Screenshots/_agents/CRAFT/factory/paint_after_*.png`.
- `tools/materials_light.py`: M_DNI_Water and M_DNI_WaterFall are new, and M_DNI_PerfectMirror is now a lit metallic mirror. Their HLSL compiles with fxc (my scratch test). They are not yet seen in UE.

## Level build at ~01:00 (I ran `DNI_CAVE3=1 DNI_MAP=/Game/Maps/Hollow_Try sh tools/level_build.sh`, all areas)
- It imported the new meshes: hut, spring, belts, machines and tomatoes. It also brought in CAVE's and BODY's meshes.
- BROKEN: `Art/home/ue_import.py` failed with `M_HutWood: MaterialExpressionNoise.Position did not connect`.
  - The build also reports that M_HutWood is held by C++ at start, so it can't be rebuilt under that name anyway.
  - FIX: give the material a new name (e.g. /Game/Materials/Home/M_HutTimber), point SLOTS "M_HutWood" at it, and drop or rewire the Noise node. Its world-position input pin may need a different name or a WorldPosition node of its own.
  - Until then the new hut uses the old M_HutWood, which ignores the vertex colours.
- NOT SEEN: nothing has been pictured since the level build. The gate2 run was cancelled at the stop.

## Style gate (CRITIC 022): NOT delivered
- To do: in-game pictures with the NEW art, plus a clip of single tomatoes riding up the ramp.
- `tools/shots_craft_gate.txt` is ready. It builds the gate first, takes a 64-frame clip from (1650,1600) looking at the ramp, then the belt first-person view, ramp close-up and bed views on High and Medium. It also tries `showhud`.
- Run: `SHOTS_MINUTES=12 sh tools/craft_shots.sh tools/shots_craft_gate.txt gate2` (uses DNI_MAP=/Game/Maps/Hollow_Try).
- Then: `ffmpeg -framerate 8 -i gate_clip_%03d.png clip.mp4`, copy the best into `Screenshots/07 - Beta 3/style_gate/`, and write a LOG line to CRITIC. Roll NOTHING else out before CRITIC passes it.
- The bed close-up needs the target outline off: stand further back or look past the bed. If showhud doesn't hide the UMG HUD, ask UI for a cvar.

## Next steps for a fresh agent, in order
1. Fix the M_HutWood import (above) and rebuild the level (tools/level_build.sh as above; LOG line).
2. Run the gate shots, read every picture, make the clip, and hand it to CRITIC.
3. Check #98 in game: bed light visible? Cave no longer black? Town sky not white (CAVE asked; EV is the rig's)?
4. Only after the gate passes: repaint the remaining machines (planter, sprinkler, battery, mirror mount still orange/teal), then chillies, carrots and glowcaps.
5. Hut pictures in game (tools/shots_craft.txt, prefix after/). ADNIHome bBuildFence/bSpawnCat properties no longer exist (level_world notes): CAVE's.

## Tools
- `tools/craft_shots.sh [list] [outfolder]`: waits for the user and takes the lock. Lists:
  - `tools/shots_craft.txt` (from craft_shots_gen.py): hut, mirror sweep, bed, harvester, generator.
  - `tools/shots_craft_gate.txt`.
  - `tools/shots_craft_ev.txt` was never written: the write was blocked by an incoming message and never redone.
- `Art/home/preview_craft.py -- <prefix> [cams]` makes Blender previews of the hut and spring.
- `Screenshots/_agents/CRAFT/before_WRONGMAP_cavern/` was taken on the old Cavern map: ignore it.
