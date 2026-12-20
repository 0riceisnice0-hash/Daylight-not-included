# Valley environment art: sources and licences (ENVART, 20 Dec 2026)

Every texture and model below is **CC0 1.0** (public domain): commercial use allowed, no attribution required. We keep the source
anyway: each folder under `Art/sourced/` has a `SOURCE.json` (url, licence, authors, fetch date). Fetched with `tools/fetch_asset.py`.
No paid assets, nothing behind the user's account, no image generation used so far. Buildings are fictional (Art/valley/env/houses.py,
procedural Blender), modelled on generic Norwegian painted board-and-batten houses, not on any real Rjukan building.

| Asset | Source | Used for | In-game size cap |
|---|---|---|---|
| distressed_painted_planks | Poly Haven | painted cladding (M_V_Paint, M_V_Trim): board pattern + tone, colour replaced | 2K |
| black_painted_planks | Poly Haven | (spare dark stain) | 1K |
| weathered_plank_siding | Poly Haven | doors, sheds, steps (M_V_Wood) | 1K |
| box_profile_metal_sheet | Poly Haven | black roof (M_V_Roof), belt rubber roughness (M_V_Rubber) | 1K |
| snow_02, snow_03, snow_field_aerial | Poly Haven | snow on roofs and ground, trodden yard, far slopes | 2K / 1K / 2K |
| asphalt_snow | Poly Haven | ploughed road (M_V_Road) | 2K |
| aerial_rocks_02 | Poly Haven | rock on steep ground, near and far (M_V_Ground) | 2K |
| granite_wall, brick_4, brushed_concrete | Poly Haven | plinths, chimneys, collector footing | 1K |
| rusty_painted_metal | Poly Haven | the rusty ridge collector's steel | 1K |
| Metal038 | ambientCG | galvanised steel (gutters, bolts, conduit) | 1K |
| fir_tree_01 (trees b and c) | Poly Haven (Rob Tuytel, Rico Cilliers) | spruce forest (ADNIValleyForest), Nanite | 1K |

VRAM: 2K only on surfaces that fill the screen; everything else 1K (the user's card is 8 GB at 1080p High).
Credits line (optional for CC0, nice to have): "Textures and tree models: Poly Haven (CC0), ambientCG (CC0)."
