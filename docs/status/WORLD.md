# WORLD status (15 Dec 2026, evening)
## Done and verified (Blender re-import of the exported FBX, `Art/cave3/check.py`: all checks pass)
- DNILayout3.h published (anchors unchanged since v1) plus tunnel timber frame positions (`TunnelFrames`) for HOME.
- Sculpt pass 2 (Art/cave3/build.py), seen only in Blender renders (Screenshots/_agents/WORLD/blender_*.png):
  - hall walls and roof: strata, bays, buttresses, a vault leaning back with height, dome ceiling up to about 43 m, always pushed into the rock, never into the room;
  - rocky skirting inside the 100 cm margin beside the floor; carved flutes on the ramp's retaining face;
  - roof drops to about 13 m over the home zone (nook); lift shaft starts at that lower roof (z 1290);
  - arched rough-hewn tunnel (600 wide, 635 high) with the arch-shaped mouth in the hall;
  - ramp: 15 cm stone treads, low parapet with 12 rounded posts every 320 cm; worn ring and bleached stone at the Sunspot (floor vertex colours G and A).
- check.py proves: floor dead flat (19,588 samples, 0.0 cm error, 4,897 m2, farm floor 77 x 50 m), beam clear to r 142 over 137 m and lands on the Sunspot on buildable floor,
  mirror visible from start, flood-fill walk (26k cells, step 45, slope 45, head 190) reaches every key place with no ledges and stays in bounds, no holes in 30k random rays,
  lift shaft open to z 6400, 128 m of 30 degree slope.
- tools/level_world.py (no numpy: UE python has none; constants copied from the header): sun at the Perfect Mirror, PlayerStart, lift, board, DNIHome/DNIPerfectMirror/DNILiftHeadframe when they exist, spring/chute meshes.
## Not done / unverified
- Not yet seen in Unreal. A trial build (Hollow_Try) is queued behind others' compiles; the first attempt failed only because level_world imported numpy (fixed).
- LIVE not created (lead calls it). No backing slab yet. Strata/moss colours are greybox values for LOOK's material.
## Next
Unreal pictures, then more rock character (bay shapes, overhangs above 4 m), far-end darkening check, WallSpots refresh.

## 20:25 rock pass
Alcoves up to 3.3 m deep into the walls (z 3-26 m), softer fine noise. Exported and check.py passes (failures []). Backing slab not done. Previous known-good build.py kept as Art/cave3/build_vault_ok.py.

## 20:45 downhill entrance
Stairs/parapet removed; natural lumpy slope (SM_Hollow_Ramp now the rough slope + rock lip). Slope foot to daylight mouth 38 m; mirror (-3080,2150,2673.2); SurfaceZ 2200 outside ground; one optional timber frame. check.py: failures []. Not yet seen in Unreal. Rollback files: Art/cave3/*_pre_downhill.*
