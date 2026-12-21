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

## Summer valley and the two finished places (TERRAIN, 20 Dec, siblings brief)

All CC0 1.0 from Poly Haven, each with `Art/sourced/polyhaven/<id>/SOURCE.json`, fetched 2026-12-20 with `tools/fetch_asset.py`.
Snow is gone: `snow_*` and `asphalt_snow` are no longer used by any summer material (kept on disk, not deleted).

| Asset | Authors (Poly Haven) | Used for | Cap |
|---|---|---|---|
| leafy_grass | Charlotte Baglioni | summer meadow, near range (M_V_Landscape Grass layer) | 2K |
| aerial_grass_rock | Rob Tuytel | grass far range (now green, no snow dust) | 2K |
| asphalt_02 | Rob Tuytel | summer road (M_V_Road, landscape Road layer), river ripple normal (M_V_Water) | 2K |
| gravelly_sand | Dario Barresi | yard gravel (M_V_Yard, Gravel layer) | 1K |
| rusted_spade_01 | Blemonade | yard spade | 1K |
| watering_can_metal_01 | Charles Nderitu | yard watering can | 1K |
| wooden_crate_01 / wooden_crate_02 | James Ray Cock (02 also Jurita Burger) | crates at the sell point and on the ridge | 1K |
| rubber_boots | L (Poly Haven credit) | boots by the yard house door | 1K |
| wooden_bucket_01 | James Ray Cock | bucket at the trough | 1K |
| barrel_03 | Serhii Khromov | rain barrel (yard), barrel by the ridge shed | 1K |
| wooden_ladder | Miroslav Turura | step ladders (yard, ridge) | 1K |
| painted_wooden_bench | Kirill Sannikov | bench by the yard house | 1K |
| WoodenTable_01 | Ethan Place | sell table in front of the market hut | 1K |
| compost_bags | James Ray Cock | compost sacks by the beds | 1K |
| grass_path_2, sparse_grass | Poly Haven | fetched for comparison, not used | - |
| tree_small_02, shrub_01 | Poly Haven | fetched, NOT used yet (leaf cards need a foliage material) | - |

Made here, no outside source: `Art/valley/env/sites.py` (fence bay, water trough, operator platform, spotting scope on a tripod),
`Art/valley/env/river.py` (the Måna ribbon on the OSM line, see DATA_SOURCES.md for the ODbL credit).
No birch: Poly Haven has no CC0 birch model (searched 20 Dec); the forest is two Poly Haven firs. Credits line unchanged.
