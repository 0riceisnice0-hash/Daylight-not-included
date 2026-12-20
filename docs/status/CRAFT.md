# CRAFT status (Beta 3)

Owner of: the hut, factory props, materials, water look, the lighting pass and the beam pass. Worktree D:/DNI_wt/CRAFT (branch craft).

## Done (Blender-checked; NOT yet seen in the engine unless it says so)
- Hut rebuilt for real: `Art/home/hut.py` (called by `Art/home/home.py` for SM_Home_Hut). Previews `Screenshots/_agents/CRAFT/blender/v4_*.png`.
- M_HutWood: `Art/home/ue_import.py` (vertex colour R damp, G wear, B stock, A end grain). Never compiled in UE yet.
- Spring: SM_Home_SpringBasin is a rock seep; M_DNI_Water / M_DNI_WaterFall in `tools/materials_light.py`.
- Perfect Mirror glass material: lit metallic mirror (was unlit white).
- Belts, supports, chute mouth, generator, harvester rebuilt and repainted (helper, `Art/factory3/f3_belts.py`, `f3_machines.py`, `f3_wave3.py`):
  `Screenshots/_agents/CRAFT/factory/`.
- C++ (PR #92, shipped 00:2x): hut practical lights cut ~5x and moved to where lanterns hang; rig fills cooler/weaker,
  bloom 0.12, fixed EV 1.4 (was 0.7); landing glow sprite off; golden BeamTube pole off; landing fills softer.

## STYLE GATE (user, binding; docs/BETA3_PLAN.md)
- My slice: tomato bed with real tomatoes + flat -> ramp -> flat working belt, in game. Proof into `Screenshots/07 - Beta 3/style_gate/`.
- Ready: new tomato (plants.py tomato_body/calyx; Blender check `Screenshots/_agents/CRAFT/blender/tomato_v1.png`), ramp line preview
  `Screenshots/_agents/FACTORYART/view_BeltRamp.png` (preview offsets were the "black gap"), dni.Craft.Gate (PR #92), tools/shots_craft_gate.txt.
- Waiting: #92 green, a Hollow_Try level build (INTEGRATOR), then the in-game run, then CRITIC. Nothing else rolls out before CRITIC.
- Helper stopped. Other machines (planter, sprinkler, battery, mirror mount) still carry orange/teal: NOT repainted until the gate passes.
- In-game shots must use DNI_MAP=/Game/Maps/Hollow_Try (craft_shots.sh does). `before_WRONGMAP_cavern/` = old map, ignore.

## Tools
- `tools/craft_shots.sh [list] [outfolder]` (waits for the user, takes the lock) with `tools/shots_craft.txt` from `tools/craft_shots_gen.py`:
  hut outside/door/inside, mirror sweep frames (dni.Machines.MotorDemo), bed in beam, harvester+belt, generator, on High (H_) and Medium (M_).
- `Art/home/preview_craft.py -- <prefix> [cams]` Blender previews.

## Next
Before pictures -> ship C++ -> level build -> after pictures, EV sweep, tune.
