# Daylight Not Included: Beta 2 design (lead, 15 Dec 2026, evening)

The user's own words are in `docs/transcripts/2026-12-15/user_brief_beta2.md`. Read them. **They win over this file**, and this file wins over
every older plan (CONTRACT_V2, PLAN_BETA2, FEEDBACK_BETA1), where they differ.
The goal is **a full, finished game**, not a demo. The yardstick for Beta 2 is that **the first 20 minutes of real play feel really good**.
"Go absolutely ham": the user expects many good features they never named. Cozy, tactile, satisfying, readable, with nothing that does nothing.

Still true from before: the farmer (Astra's), the sounds the user liked, picking being satisfying, plants blocking light (keep it, with the
shadow matching what is seen), one jog speed 450, money spent is never lost (pick-up refunds), C++ in UE 5.9, honest reporting.
Top complaint from Beta 1 still stands: **the beam must land exactly where it looks**, and beam physics should be "stupidly in-depth and good".

---------------------------------------------------------------------------------------------------------------------------------------------
## 1. The world: one big cozy cave ("the Hollow")
Units are cm, with X forward, Y right and Z up. Main floor at z = 0. The World role publishes the exact numbers in `Source/DNI/Core/DNILayout3.h`.
The numbers below are the lead's frame; the World role may move things a little if the rules still hold.

- **The Slope.** You arrive by a long straight 30 degree slope tunnel from the town above. The town is never visited in Beta 2.
  At the top of the tunnel, outside in daylight, stands **the Perfect Mirror**: a big brass-framed mirror with 100% reflection. It sends one steady
  stream of sunlight **straight down the tunnel's axis at 30 degrees**. There is no day and night yet; the beam never moves.
  The tunnel is long enough that no other daylight reaches the cave. From the bottom you look up the tunnel and see the mirror blazing at the top,
  with a slice of sky.
- The slope tunnel comes into the hall high in the -X end of the +Y wall. It continues as a **broad stone ramp (stairs feel) down along the +Y wall**,
  descending in +X. Its foot is near the +X end of the hall. Suggested: ramp foot around x 1200, y 1800..2400, ramp top about x -3000, z 2400.
  The ramp is walkable and has a low parapet. No building on the ramp.
- **The beam** runs parallel to the ramp, about 2 m above it. It lands on the floor just past the ramp's foot as an oval patch: **the Sunspot**,
  about (1550, 2100, 0). It is inside the buildable floor (mirrors must go there). The Sunspot is permanently marked: sun-bleached stone with a worn ring.
- **Home** is against the +X wall, straight ahead as you come off the ramp. That is the user's "you hit a wall, and that's your home".
  - It is a cozy **hut within the cave**: timber and canvas, warm lantern light, bed, stove, shelves, rug, a little workbench, mailbox and order board.
  - **The home zone cannot be built on.** Its outline is a visible low fence, curb or rug edge, plus a red tint in the build ghost.
  - It is a few metres wide; it is not a big room. It exists for multiplayer later (beds), the shop, and a feeling of home.
- **The Lift and the Sell Chute** sit right beside the hut, still in the no-build home zone:
  - **The Lift**: a rope-and-pulley lift up a carved shaft to the town, which explains how produce leaves. You buy things here, and stock arrives here.
  - **The Sell Chute**: a hopper mouth on the zone's edge. Items put in by hand **or by conveyor** are sold. Belts can run up to it from the buildable side.
- **The farm floor** is everything behind you when you face home: one huge flat buildable floor, at least 70 m x 45 m, running away in -X.
  Rules for it:
  - No chasms, platforms, steps, stalactites, stalagmites or clutter on the floor.
  - Pillars are rare and only at the edges.
  - **Water spring:** one stone basin fed by a trickle from the wall, in or at the edge of the home zone. Refill the can there, free and endless.
  - Walls are cozy: mossy layered stone, roots, glowing mushroom clusters and crystal veins that sparkle when light hits them, a few warm lanterns
    on the walls near home. Never a neon laser look, never pitch black: dim, readable, warm. The far end of the hall stays darker.
- **Player start:** at the foot of the ramp, standing by the Sunspot, facing **up the slope**, so the first thing seen is the Perfect Mirror's glint
  at the top. No intro cinematic (the user said "scrap all that"). The first goal appears at once.

## 2. The grid
- Everything the player builds sits on one world grid: **cells of 100 x 100 cm, height levels of 100 cm**.
  The ground is level 0. Rotations are only 0, 90, 180 or 270 degrees. **Nothing goes diagonal.**
- Building happens on the farm floor (buildable mask from DNILayout3) and on top of things that offer a deck: scaffolds and platforms.
- Each buildable declares its footprint in cells and levels. One occupancy map (Builder role) answers whether something fits. It knows all
  belts, beds, machines, optics and supports.
- **Drag to build:** hold left mouse and drag to lay a straight line of beds or belts, or an L-shaped path of belts (path follows the mouse,
  axis-aligned). The ghost shows each cell green (ok), red (blocked) or orange (cannot afford), with the total cost.
  R rotates, Z undoes, F picks up. A pick-up is instant and refunds fully.
- A clear grid overlay shows while building: faint cell lines near the cursor, the no-build home zone tinted red.

## 3. Crops
- **Crop beds** are grid buildables, **1 x 1 cell, one plant each**. Laying them side by side merges them visually into long raised wooden beds,
  with the corner and edge pieces chosen by neighbours.
- **Seeds are planted into beds** (left click with a seed packet). Hold E on a plant to dig it up and get the seed back.
- **Growth needs light AND water:**
  - Light: the intensity on that cell from beams or diffusers. Below the minimum it does not grow. Above "full" there is no extra benefit,
    which encourages splitting.
  - Water: soil moisture. Picking dries the soil.
  - Growth must look smooth (no popping). A plant reacts within 1 s of getting light. Plants lean towards their light.
  - Each plant shows needs-water, needs-light, growing and ripe, readable from far away, and the light it gets ("72%" while looking at it).
- **Crops (Beta 2: at least five, each with a reason to exist):**

  | Crop | Notes |
  |---|---|
  | Tomato | Starter. Regrows |
  | Carrot | Cheap and fast, single harvest, 1 seed back sometimes |
  | Strawberry | Low light is fine, regrows, small and many |
  | Chili | Needs strong light (near full), valuable |
  | Pumpkin | Slow, very valuable. 1 x 1 bed with a big fruit, still one cell |
  | Glowcap mushroom | **Grows in darkness and wilts in strong light**. Gives a use for the dark far end; it is the opposite puzzle |

  The Crops and Progression roles set the numbers through the economy sim. Unlocks come through town reputation (§7).
- Fertiliser / compost (optional item): +25% growth for N harvests on that bed.

## 4. Light and optics: "stupidly in-depth and good"
- **One solver, one truth.** What is drawn, where the patch lands, and what plants and generators are credited must be the same thing. They are
  proven with debug views (`dni.Beam.ShowRays 1`, `dni.Beam.Debug 2`) and pictures.
- The **source** is the beam from the Perfect Mirror down the slope: power 1.0, radius about 45 cm, parallel rays.
- **Attenuation:** beams lose power with distance travelled inside the cave (start at 0.4% per metre; tune it), and at every optic.
  Upgrades improve both. The patch and credited power show the loss: a far patch is dimmer.
- **Optics, all placeable on the grid, standing on the ground or on scaffolds/platforms:**
  - **Hand mirror** (start tool): held, reflects about half the beam, about 0.75 kept. For the tutorial and for fun.
  - **Mirror** (the first purchase): flat, keeps 0.80 at base. Aimed freely in 3D with **aim mode** (§5).
  - **Beam Splitter**: a half-silvered pane. Half passes straight through and half turns 90 degrees (the user named this one).
    The pass-through half continues on its way; you aim the splitter to pick which way the turned half goes.
  - **Prism (Quad Splitter)**: one beam in, **four beams out**, in four directions 90 degrees apart around the incoming axis.
    That is the user's "one beam split into four". Each output gets about 0.23. Turning the prism in aim mode turns the fan.
  - **Diffuser**: a frosted dome on a post. A beam hitting it becomes a soft glow lighting a square of cells under it. The higher it stands, the wider
    and dimmer the area: on the ground it lights about 2 x 2, at 2 levels up about 4 x 4, at 3 levels about 6 x 6, with the power shared across
    the cells. It is drawn as a soft cone of glowing dust with a crisp square outline on the ground. This is the key to big farms.
  - **Lens (Concentrator)**: focuses a spread or weak beam: narrower, so more power per cell, with a small loss.
    Later, the "power the beam up" upgrades (Beta 3: sun crystal amplifier).
  - **Solar Generator**: absorbs light and makes power (§6).
  - Plants block light as seen (a soft shadow matching the plant), as the user likes.
- **Mirror tiers (upgrades):** Tin 0.80, then Silvered 0.88, Polished 0.94, Sunglass 0.98. Upgrades apply to all mirrors (shop, §7).
  Better reflection means more light, which means faster growth. That is the user's example of an upgrade.
- Rocks stop light. Crystal veins in the walls glint when lit (art only).
- **Beam look:** a hot crisp core, soft halo and dust motes drifting in it (the user loves the dust). Landing patches are crisp, with a sharp edge
  that matches the solver. The glare from looking into a beam clears within 0.3 s.

## 5. Aim mode (the user says the placeable mirror "actually sucks" today)
- Look at a placed optic and press **E**. The camera smoothly flies to the optic and looks **along its output beam**, from just behind it.
  **The mouse now aims the beam directly**: where the screen centre points is where the beam goes. The reflected beam updates live, along with
  the patch and the list of plants it feeds.
- **Hold right mouse for precision** (about 0.15 times sensitivity, with a finer crosshair). Arrow keys nudge 0.1 degree. Scroll zooms the view.
- The HUD shows the target cell, the power arriving (for example "Arrives 71%"), the distance, and a ring on every bed or machine being fed.
- **Snap helpers:** tap Q to snap to the centre of the cell under the crosshair. That makes "aim exactly at this diffuser or that bed" easy.
- E, Esc or left click confirms and flies back. The player's body waits where it stood.
- For a splitter the turned half is aimed, and the pass-through half follows. For a prism the fan turns.
- **Placing a new optic in the Sunspot** auto-aims it to something sensible: back towards the farm, low. The player only fine-tunes.

## 6. Logistics and power
### Conveyors: a fully working system
- **No power needed.** One speed for the whole game (Builder picks it, about 1.5 cells/s). Items are real, visible, saved, and queue when blocked.
- Straight, turns (auto-shaped from the drag path), **ramps up and down**, **bridges** and **supports**:
  - A ramp climbs **1 level over 2 cells** (the user's "two conveyor gap").
  - Raised belts can cross over other belts and beds.
  - Raised belts get **automatic support pillars every 3 cells**, down to whatever is below, made at no cost. Supports occupy their cells, but a
    support never blocks a ground belt in the same cell: it straddles the belt.
  - Belts cannot go below level 0.
- **Belt pieces:**
  - Merger and splitter for items (alternating).
  - Storage crate (holds 50 and passes items on when a belt leaves it).
  - **Sell Chute input** at the home zone edge: belts feed it and coins arrive with a satisfying sound and a coin pop.
  - Optional for Beta 2: a filter splitter, which sorts by crop.
- Items on belts are the actual crop meshes, scaled.

### Power (only for machines)
- **Solar Generator** (2 x 2 cells, placed anywhere): a panel that drinks light from any beam or diffuser that hits it.
  Output = light power x 100 W (a full beam gives 100 W). It has a little dial and a glow showing output.
- **Power Pylon** (1 x 1): links things within about 8 cells. Cables sag between them and glow faintly when live.
  Machines within range of the network connect automatically.
- **Battery** (1 x 1): stores power and evens it out (stretch goal for Beta 2).
- **Machines:**

  | Machine | Use |
  |---|---|
  | **Harvester (the "grabber")** | A small arm on a post, 1 x 1. It reaches the beds in the 3 x 3 around it (8 neighbours) and picks ripe fruit with a visible animated reach and grab. It puts each fruit **on the belt in the cell it faces, at belt height**. About 10 W while working, 1 W idle |
  | **Sprinkler** | Waters beds within 2 cells (5 x 5). About 5 W while spraying, with visible spray particles |
  | **Planter** (stretch goal) | Replants carrot-type single-harvest crops from a seed hopper |

- Without power a machine stops and shows an unplugged icon. When power returns it carries on.
- The automation moment the user described: **light lights the beds; the harvester picks; the belt carries the fruit to the sell chute, and the
  lift takes it to town; the generator, fed by a split-off beam, powers the harvester.** The first 20 minutes should arrive at exactly this.

### Structures
- **Scaffold** (1 x 1, one level tall, stackable): its top is a deck to stand on and build on. Ladder and stairs pieces are included. Used to raise
  diffusers, mirrors and belts.
- **Platform** (2 x 2 deck) and **Stairs** (1 x 2).
- Cozy decor buildables, which are cheap: lanterns (warm light that does NOT grow plants; say so in the tooltip), signs you can label,
  flower pots, a bench, a rug, fences, path tiles. The farm should be a place people make pretty.

## 7. Progression, economy, shop
- **Money:** coins from selling, by hand at the chute or by belt.
- **The Lift shop** (E at the lift, or B in the build menu for buildables, paid on placement):
  - Seeds, beds, optics, belts, machines, structures, decor.
  - **Upgrades** (permanent):
    - mirror tiers;
    - beam clarity (less attenuation);
    - a bigger watering can;
    - harvester speed;
    - generator efficiency;
    - fertiliser unlock;
    - a lantern "warm home" set (cosmetic).
- **Town orders** (board and mailbox in the hut): "Mrs Finch wants 12 tomatoes" and similar. They pay bonus coins plus **reputation**.
  Reputation levels unlock crops, items and upgrades in a paced order. There are always 2 or 3 orders open, with a clear "Order done! +25"
  moment and good reporting ("Fete: 20 of 60").
- **Goals panel:** the next 1 to 3 goals are always shown (for example "Light the beds with your hand mirror"), so the player is never stuck or
  lost. After the tutorial it becomes the order and goal tracker.
- **The tutorial** (first ~6 minutes), with the user's beats:
  1. You are at the foot of the slope and see the Mirror at the top: "Sunlight comes down from the Perfect Mirror above."
  2. "Place a crop bed." **A green box highlights exactly where**: 3 cells chosen so the hand mirror from the Sunspot reaches them easily, and
     not directly in the Sunspot. The ghost snaps to the box, and other spots are allowed but shown as "not recommended" in the tutorial.
  3. Plant the 3 seeds.
  4. Fill the can at the spring and water the beds.
  5. Light them with the hand mirror: stand in the Sunspot and reflect. The beds glow green once lit.
  6. The first ripe tomato: pick it.
  7. Sell at the chute.
  8. Buy the Mirror at the lift.
  9. Place it in the Sunspot.
  10. Aim it with E at the beds, using right click for precision.
  11. "Your farm now grows on its own."
  Then goals continue into splitters, more beds, belts to the chute, the generator and the harvester, the diffuser on a scaffold, the prism,
  and upgrades.
- **Target pacing for 20 minutes of good play:**

  | Time | Moment |
  |---|---|
  | 0:00 | Start |
  | ~1:30 | First bed lit |
  | ~3:00 | First harvest and sale |
  | ~5:00 | Mirror placed and aimed |
  | ~8:00 | Splitter, 6+ beds |
  | ~11:00 | Belts to the chute |
  | ~14:00 | Generator and harvester, first fully automatic loop |
  | ~17:00 | Diffuser on a scaffold, or prism |
  | ~20:00 | First mirror upgrade, a new crop, and more on the horizon |

  An economy sim (Progression role) proves this before it is tuned in game.
- Money must feel earned (the Beta 1 complaint was that it was too easy). Every coin has a use, and there is always something to save up for.
- The bed in the hut: E on it to **rest**, which saves and sets the respawn. No day cycle in Beta 2 (multiplayer beds come later).

## 8. Look and feel: cozy
- Warm cozy palette: honey lantern light near home, cool blue-green cave shadows, golden beam, mossy greens and the rich reds of the crops.
  Rock is softly sculpted and layered, not noisy.
- Tools are held in first person. No planting or ploughing animations (the user said none are needed).
  The things to hold are the can, the hand mirror, seed packets, the build hammer and the picked fruit.
- **Juice everywhere:**
  - sounds for every action;
  - little bounce on placement;
  - dust puffs when a building lands;
  - coin pops;
  - plants perking up when lit;
  - a satisfying grab animation on the harvester;
  - belt items wobbling.
- **Life in the cave:** fireflies near home; moths that drift into beams; drips; a sleepy **cave cat** that naps in the warmest lit spot and can be
  petted with E (a stretch goal, but the user would love it).
- **Ambient music:** a gentle cozy loop that ducks and rises with activity. Cave ambience, plus a soft hum when standing in beams.
- **UI:** clean, big, readable, warm. A build menu with categories, icons, prices and "what it does" text, a hotbar, a minimal and nice HUD,
  notifications, the goals panel, and the aim-mode HUD.
- **First-person body:** see your feet when looking down (deferred if risky; the farmer is in mirrors only if cheap).

## 9. Out of scope for Beta 2 (do not build)
Multiplayer, a day/night cycle, visiting the town, pipes and pumps (sprinklers need no pipes in Beta 2), ray tracing, controller support.
