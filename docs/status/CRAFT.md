# CRAFT status (Beta 3, PROCESS_V5 evening 20 Dec)

Owner of: hut, factory props, all materials, water look, lighting pass, beam pass. Worktree D:/DNI_wt/CRAFT (branch craft).
Night-1 status kept in Saved/craft/CRAFT_status_night1.md.

## Pipeline (new tonight)
- Scanned CC0 sources in Art/sourced (SOURCE.json each; JPG/FBX are git-ignored, re-fetch with tools/fetch_asset.py):
  Poly Haven rough_wood (timber), green_metal_rust (the ONE muted paint), models hanging_industrial_lamp, metal_toolbox,
  metal_jerrycan, wooden_crate_01, wooden_stool_02, Barrel_01; ambientCG Metal038 (spangled galvanised steel).
- Art/home/craft_mats.py builds every CRAFT material + imports the models (SM_PH_<id>); SLOTS re-point mesh slots:
  M_HutWood->M_HutTimber, M_Fac_Steel->M_Craft_Galv, M_Fac_Paint->M_Craft_Paint, M_Wood->M_Craft_Wood, M_Metal->M_Craft_Iron,
  M_MetalPainted->M_Craft_PaintPlain, M_Fac_Solar->M_Craft_Solar; plus M_Mac_Cable (power cables pick it up by name).
- FAST PATH: `bash tools/craft_mats.sh` (~2 min, no level build): rebuilds those materials and re-slots meshes. Level builds run the
  same code through Art/home/ue_import.py.
- Paint/steel use factory3's baked vertex colour (R grime, G edge wear): paint chips through to galvanised steel at edges.
- Hut uses hut.py's vertex colour (R damp, G wear, B stock, A end grain). VertexColor alpha must use the node's "A" pin.

## Seen in game (snap.sh, scripted camera, not a person)
- Hut: real timber now (Screenshots/_agents/CRAFT/v5_b/H_hut_outside.png): warm, not overexposed; the checkerboard (CRITIC 032)
  was M_HutWood failing; fixed. Porch + ridge lamps are the scanned hanging industrial lamp.
- Belt line in the Sunspot (dni.Craft.Gate 13 21): tomato on a scuffed belt in the daylight stripe (v5_b/H_belt_close.png).
  Hardware read near-black in the dark cave: lighting pass 1 landed (b6bd8f3): cool fill over the farm corner, Sunspot bounce
  1.7, dni.Beam.AmbientScale 1.8.

## Open / next
1. LEAD priority: hall almost black beyond ~5 m (CAVE v05). Before/after from v05 (Art/cave3/snap/cave_v5.txt camera) on High+Medium.
2. Style gate: clip via one-shot tools/shots.sh in the background (NOT snap.sh), first-person + close-up, into Screenshots/07 - Beta 3/style_gate/.
3. CRITIC 037: cable (M_Mac_Cable) + solar (M_Craft_Solar) made, not yet seen.
4. CRITIC 039 VRAM: scanned sets are 2K; cap to 1K if the lead's measurement says so (texture LOD / max size in craft_mats.textures()).
5. Clutter trim around the hut (crates, mailboxes); scanned props (toolbox, jerrycan, stool) not placed yet.
