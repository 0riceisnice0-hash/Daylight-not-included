# FLOW status (Beta 3): the first minutes and the systems the player touches

Owner of: Story/ (except Farmer/Appearance), Crops/, Optics/DNIAimModeComponent, Optics/DNIOptics* tuning, Factory/DNIBuildSubsystem,
Factory/DNISellChute, Factory/DNIProduceLift, Player/DNIHUD, Content/Story/story.json, Testing/DNIPlaytestBeta2 (the scripted route).

## Shipped (branch flow; "merged" = GREEN on main)
- Tutorial cards follow what is already true: story.json goals can carry `alts` (first whose `when` holds replaces the prompt and key).
  New conditions: `canwater:N`, `handlight:N`, `holding:HandMirror|WateringCan|Seed|Produce`, `choosing:<item>`. t04 no longer says
  "fill the can" when it is full. (merged b4822e0)
- Hand-mirror green box ("handspot") moved to where the held glass is actually in the beam (UDNITutorial::GetHandSpot). The old box was
  the Mirror's cell, where the beam is ~60 cm up and misses the glass: the real reason the angle was "really hard to find". (merged)
- Pacing: tomato ripe in 25 s at full light (was 60 s), full light at 0.05 (was 0.07), regrow 20 s; plants bank up to 8 s of sun so a
  wobble does not stall them. econ_sim updated: first sale 2:24, mirror aimed 3:32 (sim, not a person). (merged)
- Light feedback (HUD canvas): a ring over each nearby planted crop that fills with its light (green FULL), "Sun on your mirror: N%",
  "N of M in full light", and a cheer + sound when all three are full. Aim panel: one number ("Beam strength where it lands"); Q snaps the
  placed Mirror onto the bed row. The hand mirror is NOT auto-centred on the row (critic 019: keep the skill). (merged)
- One model: lift = "Village Trade" (buy seeds/upgrades, see what the village will unlock; no placeables, no selling), chute = the one
  place to sell, Build (B) pays on placement. Tutorial t09 "Build a Mirror" (B), t10 place it. Start coins 45 so the first harvest pays
  for the Mirror. (merged)
- Main menu: the farmer in front of the hut, light wash, greyed "Multiplayer / Coming later", tagline cut. (merged; picture: see below)
- Planted beds refuse pick-up (F) (critic 003). Notice board parked (dni.Board.Show 1). Letters toast "Press J to read it". (merged)
- Scripted route: Village Trade visit, Mirror paid on placement; then FAST-FORWARD (console rep 24 + 400 coins, logged) -> splitter
  upstream of the Mirror -> generator lit by the splitter's turned beam (aim mode) -> harvester by the beds + pylon -> belt dragged to the
  chute -> waits for a belt sale. (merged; first run queued)
- Critic 024 (aim key bars over each other) and 025 (tomatoes on top like a hat: fruit points now cm on the grown plant) (PR).

## Seen (pictures, 00:42, Screenshots/_agents/FLOW/, scripted shot list, not a person)
- Village Trade: reads as intended (wants / sell / build cards, buy list, unlocks). Start 45 coins.
- Menu: farmer shown, Multiplayer greyed, no tagline. BUT the backdrop was a flat sky over black: this run used a Hollow_Try with no cave
  build (CRAFT/CAVE level build pending at 00:43). Retake after the level build before calling 004 fixed.
- Rings: work (one ring filling at 60%, then all three green FULL + "All three in full light!" card). Status lines under the crosshair
  were ~11 px: enlarged 2x (PR). The hand-mirror shots looked at the sky (shot-list 'stand' quirk), so the handspot box itself is not
  pictured yet; the b2 playtest checks it with real input.
- Tutorial card text after skips: t05 "Step into the green square..." and t06 "Keep the rings green..." show as written.

## Scripted route, run 1 (00:45, published main with #89/#96, scripted player with real input, NOT a person)
First bed lit 51 s; standing in light to ripen 31 s (CRITIC's baseline 83 s); first harvest 103 s (154); first sale 107 s (159).
Green box put the glass in the sun on try 1 (caught 0.40); middle bed 0.054 = 100% of full light. One hand aim: 2 of 3 full (recorded).
Past the tutorial: Mirror and splitter failed at the build menu (B pressed while it was already open shut it; tab not chosen). Generator,
harvester, pylon and both belt drags placed by keys/mouse; no power (no splitter), so no belt sale. Fixed in #101; run 2 queued.
Pictures: Screenshots/_agents/FLOW/playtest. Fixed from them: rings on one spot when beds are seen end-on, tutorial card 4 narrow lines
under toasts, cut-up world label over the plant (now HUD text), "no sun on your mirror" nagging on the first view, long F refusal.

## Run 2 (01:16, map /Game/Maps/Cavern by mistake: run_game.ps1 default; scripted player, real input, NOT a person)
Tutorial route through the Mirror now passes: beds, plant, water, hand mirror (31-37 s to ripen), pick, sell, Build-menu Mirror paid on
placement, aim mode lights all three beds (3 of 3 FULL). One hand aim at the middle bed: 80/100/100%.
Failed: step 9 "no standing room in front of the lift" (Cavern only? check on Hollow_Try), generator placement (cells "already there",
walk stuck) -> no power -> no belt sale. Fixed after: 8 generator cells, walk not fatal, belt-sale step aborts at once without power.

## Pictures SEEN (Screenshots/_agents/FLOW/)
- playtest/13_hand_mirror_lights_the_bed.png: rings side by side (FULL FULL 80%), "Sun on your mirror", tutorial card wraps, toast clear.
- playtest/22_aimed_at_the_bed.png: aim mode, one key bar (024 fixed), 3 of 3 in full light. Best picture of the night.
- flow_village_trade.png, flow_menu.png (farmer, greyed Multiplayer; backdrop black/sky because those shots ran on Cavern).
## Done but UNSEEN
HUD plant label (replaces the world text), "no sun" line only with crops in view, short F refusal, mirror-sun % normalised to 0.40,
customise key light 150 lm cooler, fruit hanging mid-plant (025), menu backdrop on Hollow_Try, the whole automation tail with power.
## Open
- 004 menu backdrop: needs a picture on Hollow_Try. 005 (spawn at the bottom) is LEAD's call. 015: board hidden in code; CAVE still places it.
- Automation tail (splitter-turned beam -> generator, pylon, harvester, belt, chute pays) has never reached "paid".
- tools/shots.sh race (next holder rm -rf Saved/Shots before the caller copies): logged to LEAD.

## Next (fresh agent)
1. Run on the shipped map: `bash <scratch>/flow_run_hollow.sh both` is gone with the scratchpad; equivalent: under one lock,
   `DNI_MAP=/Game/Maps/Hollow_Try DNI_LOCK_HELD=1 sh tools/shots.sh tools/shots_flow.txt` then copy Saved/Shots/flow_*.png, then
   `DNI_MAP=/Game/Maps/Hollow_Try DNI_PLAYTEST=b2 bash tools/playtest.sh` and copy Saved/Playtest/shots + report.json.
2. Fix whatever blocks steps 14-18 (generator cell, splitter aim onto the panel, pylon link) until "paid_by_the_belt" passes; report seconds.
3. Look at the menu on Hollow_Try; then mark 002/003/004/006/024/025 with CRITIC.
