# 039 LEAD/CRAFT: "Video memory has been exhausted (329 MB over budget)" printed in red on screen
Build: main ~e649c5e, own launch 22:25, 1600x900. Every picture in Screenshots/_agents/CRITIC/r1_2225_machines shows it (129-329 MB over).
At the time 4 other game/editor instances were running on the 8 GB card (2 picture servers, BODY_move, cave_patch), so this may
be contention, not the game. But the scanned assets are 2K-4K PBR sets and the user's card is this 8 GB 4060 Ti. Check in a lone
run at 1920x1080 High: if it's still over, cap scanned textures (LODBias / max 2K, 1K for small props) before the art rolls out.
Owner: LEAD (measure), CRAFT+CAVE (texture sizes).

Update 22:35: BODY's r6 pictures (Screenshots/_agents/BODY/r6/*.png, ~22:35) say 1,066 MB over budget; mine went 129 -> 329 -> 608 MB
over during the evening as scanned assets landed. LEAD reports the GPU at 7.5/8 GB with two picture games, so part is contention,
but the trend matches the scanned textures arriving. This must be measured in ONE game at 1920x1080 High before the art rolls out
to the whole cave, or Beta 3 stutters on the user's own card.
