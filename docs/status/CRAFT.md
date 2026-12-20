# CRAFT status (Beta 3)

Owner of: the hut, factory props, materials, water look, the lighting pass and the beam pass. Worktree D:/DNI_wt/CRAFT (branch craft).

## Done (Blender-checked; NOT yet seen in the engine unless it says so)
- Hut rebuilt for real: `Art/home/hut.py` (called by `Art/home/home.py` for SM_Home_Hut). Previews `Screenshots/_agents/CRAFT/blender/v4_*.png`.
- M_HutWood: `Art/home/ue_import.py` (vertex colour R damp, G wear, B stock, A end grain). Never compiled in UE yet.
- Spring: SM_Home_SpringBasin is a rock seep; M_DNI_Water / M_DNI_WaterFall in `tools/materials_light.py`.
- Perfect Mirror glass material: lit metallic mirror (was unlit white).
- Belts, supports, chute mouth, generator, harvester rebuilt and repainted (helper, `Art/factory3/f3_belts.py`, `f3_machines.py`, `f3_wave3.py`):
  `Screenshots/_agents/CRAFT/factory/`.
- C++ (worktree, not yet shipped at 00:08): hut practical lights cut ~5x and moved to where lanterns hang; rig fills cooler/weaker,
  bloom 0.12, fixed EV 1.4 (was 0.7); landing glow sprite off; golden BeamTube pole off; landing fills softer.

## Tools
- `tools/craft_shots.sh [list] [outfolder]` (waits for the user, takes the lock) with `tools/shots_craft.txt` from `tools/craft_shots_gen.py`:
  hut outside/door/inside, mirror sweep frames (dni.Machines.MotorDemo), bed in beam, harvester+belt, generator, on High (H_) and Medium (M_).
- `Art/home/preview_craft.py -- <prefix> [cams]` Blender previews.

## Next
Before pictures -> ship C++ -> level build -> after pictures, EV sweep, tune.
