# 004 terrain/envart: the town floor renders BLACK; houses float; you can't stand in this town  [BLOCKER]
Map /Game/Maps/Valley saved 23:23; code 420c51c. Pictures: shots/base1/H02, H06, H11, H12, H13, H08 (High), M02.. (Medium).
Run: one-shot `DNI_MAP=/Game/Maps/Valley sh tools/shots.sh docs/valley/critic/lists/base_both.txt` (1600x900, NOT 1080p: shots.sh default).

What I see: everything near the camera that is the detailed 1.5 m landscape draws pure black (H12/H13: the whole lower half of the frame is a
black slab; H08 from the ridge: the slope under your feet is a black silhouette). Where it isn't black it smears (H02, H06, H11: blue sky-colour
smeared where the square should be, black wedges, horizontal streaks = no valid surface, stale history). The market hut and houses sit on
nothing (H02, H11). The far 30 m landscape draws fine (the valley walls in H04/H12 shade properly).
Likely cause (ENVART said it at 23:24): M_V_Landscape is a weight-blend with NO weightmaps imported, so every layer weight is 0 = black.
Fix: import the 5 weightmaps, or give the 1.5 m landscape the placeholder/auto material until they are in. Then re-capture.

For the player: the first frame of the game (H11, the spawn shot with the HUD) is houses hovering over a black void. Nothing else matters until
this is fixed. Owner: TERRAIN (map build / weightmap import), ENVART (material fallback when weights are missing).
