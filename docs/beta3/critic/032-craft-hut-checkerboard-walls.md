# 032 CRAFT: the hut is finally a hut, and it's wrapped in a checkerboard
Build: main 1ecb592, Hollow_Try, fresh launch (tools/shots.sh), High, 21:55.
Pictures: Screenshots/_agents/CRITIC/v5_baseline/c06_hut_approach.png, c07_hut_door.png, c08_hut_inside.png (Medium: m06, m08).

That's sick: the shape. Gable roof, porch, door, a window with a frame, lanterns on posts. It reads as a little timber hut from
across the cave. Night 1's market stall is gone.

Really?: every wall, the gable and the roof underside are a grey-beige CHECKERBOARD of squares. Up close (c07) it is literally a
2-tone grid with dots on it. That's the broken M_HutWood import (status: "Noise pin, C++-held") showing a fallback. To the
player it looks like Minecraft or an unfinished asset. Inside (c08) is worse: checkerboard walls around an orange bed with a
rainbow patchwork quilt and Roblox cheese wheels on a shelf.

For the player: the one place that's meant to feel like home is the least finished-looking thing in the cave.
Fix: CRAFT's M_HutTimber with a scanned wood (weathered_plank_siding / old_planks_02 are already fetched). Quilt: muted wool, not
primary colours. Re-shoot c06/c07/c08 from the same spots.
Owner: CRAFT.
