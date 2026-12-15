# Daylight Not Included v2: shared contract

One game, one level (`/Game/Maps/Cavern`), one code module. v1 is frozen in `Archive/v1`: read it, never change it.
Read with: `Core/DNIGame.h` (items, inventory, farm state, interfaces), `Core/DNILayout2.h` (anchors), `Core/DNITypes.h` (light).
v1 rules in `docs/CONTRACT.md` about axes, light rules and honest reporting still hold. Where the two differ, this file wins.
Engine UE 5.9 `C:\Users\zacpl\Epic Games\UE_5.9`; MSVC in `D:\VSBuildTools`; Blender 4.1 `D:\blender\blender.exe`.

## What the user wants, in priority order
1. A complete loop that feels like a game they would buy: hand mirror + water + light -> harvest -> sell at the lift -> mounted mirror
   -> solar-powered belt line. Good solo, never needs someone to stand and hold a mirror once the mount is bought.
2. A cave that is *massive*, enclosed and beautiful, with the farm in one corner of it.
3. Stylised, tactile, cute, colourful: sculpted rock, layered stone colour, moisture, dusty light, rich reds, painted steel, rubber belts, scuffs.
   Never cottagecore, never a neon laser. Keep the v1 crop soil and the v1 particles in the light: the user loves both.
4. Story learned by playing. No cutscene.
Things the user did not like in v1: the mirror and beam look a bit fuzzy. Make the reflected beam and its landing patch much clearer while aiming.
Also seen in v1: the sky through the opening burns out to white, and the landing patch clips to a flat disc with no rock detail.

## Space (cm, X forward, Y right, Z up)
Cavern interior roughly x -1500..8500, y -4500..4500, with a main ceiling 2200..3000 high and deep side chambers beyond.
| Anchor (DNICavern) | Where | Notes |
|---|---|---|
| PlayerStart | (-900, 250, 0) | Facing +X. The shaft of light is in view at once |
| Farm terrace | x -1300..1800, y -1400..1400, z 0 | The small corner the player owns. Gently uneven, buildable |
| Crack | (1400, -1300, 2600) | One narrow irregular slit; a sliver of blue, a hint of village. Shaft radius 60 |
| LightPool | (300, -300, 0) | Shaft meets the floor about 63 deg down. Keep the cylinder Crack->LightPool (radius 110) clear |
| Bed | (1000, -250, 0) | v1 bed and soil, six planting spots, spacing 55 along Y |
| Lift | (-500, -900, 0) | Opens towards +Y. Listing or deed and village order board beside it |
| DripPool | (-250, 1050, 0) | Refill water |
| Lookout | (1500, 1150, 320) | Ledge reached by a walkable ramp; the view across the cavern |
| Bridge | (1950, 300, 0) to (2650, 300, 60) | A gap over a drop; buying Footbridge opens the first expansion ledge, at least 1200 x 1200 of buildable floor |
Beyond: several more levels and ledges (z -600..900) big enough to picture building on, dark but readable. The player cannot get out of the
world or stuck; a fall returns them to the terrace.

Geometry budget: cavern about 1.5 M triangles in all, built in tiles with coarser rock far away. Nanite is on for rock and large static meshes,
off for anything that deforms, has masked or translucent materials, or is small. Role 5 sets it at import; every Nanite mesh still needs sane
fallback geometry, because the light solver traces it.
FBX files use axis_forward='Y', axis_up='Z'. `placements.json` scale is a per-axis list. Rock and dirt use world-aligned (triplanar) mapping;
role 1 owns that material, role 5's importer calls role 1's script for it.

## Light budget
Sun shaft total power = 1. Outgoing power never exceeds incoming.
| Optic | Catches | Keeps |
|---|---|---|
| Hand mirror | about half the shaft | 0.75 |
| Mounted mirror | the whole shaft | 0.88 |
| Splitter | what reaches it | 0.94, halved between two separately aimable outputs |
A concentrated beam feeds about two plants at full speed. Half light grows more slowly, never zero unless it misses.
A small solar panel runs up to 12 belts above 0.30 power, slows below that, stops below 0.10. One mount plus one splitter must be able to keep
two or three plants growing *and* a short line running, unattended.

## Economy and pacing
Prices and unlocks live in `DNIGame.cpp`. Start: hand mirror, watering can (full), 3 seeds, no money.
3 plants x 5 tomatoes = 15 x 5 = 75, enough for the 60 mount after the first sale. First ripe plant within about 45 s of steady light and water,
with visible change every few seconds. Plants regrow fruit after picking, about 30 s, so the farm never soft-locks. If the player has no seeds,
no fruit coming and no money, the lift sends three free seeds.
Money spent is never lost: buildings and mounts are picked back up into the inventory at full value.

## Rules
- Growth needs light AND water. Either missing pauses it; progress is never lost. Each plant shows lit/unlit and wet/dry in the world itself
  (soil colour, droop, sparkle, a small marker when near), no menu needed.
- Plants lean towards the light they receive.
- Light stops at rock and equipment. One solver, one truth, as in v1. New optics and receivers need no solver edits.
- Belts: real items on real belts, visible, saved, blocked when the end is full. No power, no movement; power back, they carry on.
- Anything the player does goes through one function on an actor or component that could later become a server RPC. Shared progress lives in
  `UDNIFarmState`, personal things in `UDNIInventoryComponent`. Do not implement networking.
- Everything the player can change implements `IDNISaveable`. Everything pressed with E implements `IDNIInteractable`.
- No button, shop entry or menu item that does nothing.

## Controls
WASD, mouse, Space jump, Shift run. 1-8 or wheel: hotbar. Tab: bag. E: interact. F: pick a building back up.
Left mouse: use the held tool (water, plant, place). Hold right mouse: aim hand mirror (fine control), or adjust. R: rotate placement. Z: undo last placement.
Esc: let go / close / pause menu.

## Who owns what
| Role | Owns |
|---|---|
| Lead (main session) | Core/, this file, prices, final call |
| 1 Cave and lighting | Art/cave, Art/export/cave, Art/textures, Optics/DNIBeamVisuals.*, Optics/DNILightingRig.*, tools/materials_light.py, docs/LIGHTING.md |
| 2 Player, tools and crops | Player/ (not the HUD), Crops/, Optics/ solver and DNISunSource, hand mirror, DNIMirror (now the mounted mirror), DNISplitter, Art/tools |
| 3 Building and factory | Factory/: placement, foundations, solar, conveyors, hopper, crate, produce lift mechanics and shop logic, footbridge; Art/factory |
| 4 Character, UI and story | Story/, Player/DNIHUD.*, Settings/SDNISettingsMenu.*: main menu, customisation, hotbar, bag, shop screen, farmer mesh, first-person hands, listing, orders, village voice; Art/character |
| 5 Integration, performance, playtest | Save/, Testing/, Settings/ (rest), Config/, uproject, Build.cs, tools/build_level.py, tools/*.bat, docs/PERFORMANCE.md, docs/PLAYTEST.md, packaging |
Need something from another area? Message its owner. Do not edit their files.

## Working together
- Compile with `sh tools/compile_locked.sh`. It takes a lock, so wait for it; do not call UnrealBuildTool another way. If the build breaks in
  someone else's file, tell them and carry on. Never leave the tree broken: land headers with working stubs first, then fill them in.
- Only role 5 runs the editor, builds the level or runs the game, through the same lock. Others ask role 5 for screenshots.
- Check 5.9 API use against engine headers. Never claim something ran unless it did.
- Art: one `manifest.json` (plus `placements.json` where needed) per area in `Art/export/<area>/`, v1 schema, slots `M_*`, textures `T_*`.
  Record every downloaded asset, its source and licence in `Art/CREDITS.md`. Only CC0 or similarly clear licences. No sign-ins, nothing paid.
- Greybox first: role 5 needs a walkable level with every anchor and stub actor early, so the loop is playable before it is pretty.

## SendMessage addresses
Lead: `main`. Role 1: `ae19ca7bad149326a`. Role 2: `a9a2967042d085f0d`. Role 3: `a200d6fdf35e6836e`. Role 4: `aefd747fea86f0f3f`. Role 5: `a5059a310b7a53b0b`.

## Screenshots for the user
The user wants to follow progress in `Screenshots/`. At each milestone role 5 adds a folder, `NN - Short plain name` (next number; 03 is the first
view of the greybox cavern), with 3 to 8 PNGs named in plain words, e.g. `2 View from the lookout.png`.
- Real in-engine shots only, straight from the game, never edited. Concept or Blender images go in `02 - Concepts` and say so in the name.
- Repeat the same views each time so progress is easy to compare: spawn, lookout over the cavern, light pool, crop bed, produce lift. Add whatever is new.
- Show it as it is, rough parts included. Never overwrite or delete an earlier folder.
- Milestones: greybox walkable, Beta 1, first sale and mount, first powered belt, sculpted cave, farmer in game, and every later beta.
