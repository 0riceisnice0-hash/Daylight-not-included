# Economy and pacing (PROGRESSION). BETA2_DESIGN section 7

**Single source of truth:** prices and unlocks are the item table in `Source/DNI/Core/DNIGame.cpp`; upgrade tiers are in `Source/DNI/Story/DNIUpgrades.cpp`
(lines ending `// tier`); orders and reputation rewards are in `Content/Story/story.json`; level thresholds are `DNIReputation::Thresholds` in
`Story/DNIStoryData.h`. `tools/econ_sim.py` reads all four, so this file only explains them. Run `python tools/econ_sim.py` (timeline),
`--runs 30 -q` (mean of 30 jittered players), `--check` (data sanity, exit 1 on a problem).

## Principles
- **Money is earned.** The player starts with 30 coins, enough for three beds (24). Every coin has a next use; the sim player holds about 130 coins on average and never more than ~450 before minute 25.
- **Reputation paces what exists, coins pace what you can afford.** A thing is bought when it is both unlocked (reputation, `FirstSale`, `FirstAim`) and affordable.
- Money spent on buildables is never lost (pick-up refunds in full), so the sim counts spend, not loss.
- Orders pay a bonus over market (about 1.3 to 1.8 times) plus reputation, so filling them is the best use of produce but selling at the chute is always fine.
- Goals also pay a little reputation once (2 to 5) so there is progress even when produce is slow.

## Reputation levels
| Level | Title | Points | Opens (shop and build menu) | Upgrades |
|---|---|---|---|---|
| 1 | Newcomer | 0 | tomato seeds, crop bed, Mirror (after first sale), Beam splitter (after first aim) | |
| 2 | Known Face | 8 | carrot seeds, belts, belt merger and splitter, crate, scaffold, sign, fence, path tile | Silvered mirrors, Bigger can, Lantern set |
| 3 | Trusted | 24 | strawberry seeds, power pylon, solar generator, harvester, sprinkler, platform, stairs, lantern, flower pot | Clearer air, Large can, Oiled joints, Better panels, Compost heap, Rug and curtains |
| 4 | Regular | 50 | chili seeds, prism, diffuser, lens, battery, bench, rug | Polished mirrors, Enormous can, Sharper snips, Blue-black cells, Hearth glow |
| 5 | Pillar of the Hollow | 90 | pumpkin seeds, glowcap spores | Sunglass mirrors, Crystal clear, Springy wrists, Mirror-backed cells |

## Prices (coins)
Seeds: tomato 2, carrot 1, strawberry 6, chili 14, pumpkin 30, glowcap 22; fertiliser 6 (after the Compost heap upgrade).
Sell price per fruit: tomato 6, carrot 5, strawberry 4, chili 12, pumpkin 160, glowcap 20.
Buildables: crop bed 8, Mirror 70, Beam splitter 80, Prism 200, Diffuser 150, Lens 120, conveyor 2 per cell (a ramp is 2 cells), merger 18, belt splitter 18, crate 20,
pylon 12, solar generator 110, harvester 90, sprinkler 55, battery 90, scaffold 6, platform 30, stairs 12, sign 8, fence 3, path tile 2, lantern 15, flower pot 10, bench 35, rug 25.
Upgrades: Mirror tiers 150 / 420 / 1100 (0.88 / 0.94 / 0.98, base 0.80); Beam clarity 180 / 500 (loss per metre x0.6 / x0.35); Can 60 / 150 / 350 (6 / 9 / 14 / 20 waterings);
Harvester speed 140 / 320 / 650 (x1.25 / 1.5 / 1.75); Generator efficiency 160 / 400 / 800 (x1.2 / 1.4 / 1.6); Compost heap 90; Warm home 60 / 120 / 200 (cosmetic).

## Crops (timings from CROPS; value per bed-minute at full light, picked promptly)
| Crop | Fruit x per harvest | Cycle | Coins per bed-minute | Why you grow it |
|---|---|---|---|---|
| Tomato | 3 x 6 | 60 s first, 30 s regrow | 28 | the dependable start |
| Carrot | 1 x 5 | 35 s, single harvest | 6 | cheap seeds, orders (Finch, Pim); 25% seed back |
| Strawberry | 5 x 4 | 50 s, 20 s regrow | 43 | needs only 35% of the light: best where light is thin (diffuser edges) |
| Chili | 3 x 12 | 70 s, 35 s regrow | 50 | needs strong light (1.3x): the reward for a good prism or lens |
| Pumpkin | 1 x 160 | 180 s, single | 42 | long wait, big orders, great for a lazy automated farm |
| Glowcap | 2 x 20 | 80 s, 40 s regrow | 50 | grows in the dark far end, no light needed at all |

## Sim model (so you know what it proves)
The player is a thoughtful, slightly slow human with jittered action times (picking 3 s per bed, selling trip 22 s, lift trip 30 s, watering trips, placing 6 s, aiming 30 s).
- **Light:** one full beam feeds 12 beds at full speed. A beam output serves 5 beds; a diffuser serves 16 (4 x 4 at two levels). Splitters keep 0.93, prisms 0.92, a generator drinks 0.15 of the beam. Mirror tier and beam clarity scale the power, so upgrades matter once beds outnumber light. The hand mirror lights the three tutorial beds while you stand in the Sunspot.
- **Orders:** read from `story.json`, 3 open at once, filled from sales in the order pinned up, gifts and rep paid as in the game.
- **Automation:** a harvester needs a generator and 12 belt cells; it serves 8 beds. Sprinklers replace the watering trips.
- **Not modelled:** exact beam geometry (CROPS and OPTICS own that), fertiliser, decor spending, the cat. The pacing proof for the real game is INTEGRATOR's scripted playthrough.

## Pacing result (mean of 30 players, seed 1; 15 Dec evening)
| Moment | Target | Sim |
|---|---|---|
| First bed lit | 1:30 | 1:36 |
| First harvest sold | 3:00 | 2:59 |
| Mirror bought, placed and aimed | 5:00 | 4:07 |
| Splitter placed, 6+ beds | 8:00 | 7:20 |
| Belts built to the chute | 11:00 | 9:50 |
| First fully automatic loop (generator + harvester + belt) | 14:00 | 15:20 |
| Diffuser on a scaffold (or prism) | 17:00 | 17:30 |
| First mirror upgrade | 20:00 | 18:56 |
Tolerances are in `TARGETS` at the top of the sim. The loop is the slowest moment; if in-game play is slower than the sim, drop the generator to 100 and harvester to 80 first.
Reputation reached in the sim: level 2 at 3:15 (first order), level 3 around 7:40, level 4 around 13:00, level 5 around 22:00.

## Tuning knobs, in order of use
1. Sell prices (one line each in the item table).
2. Generator and harvester price (they gate the automatic loop).
3. Order `money` and `rep` in `story.json`; level thresholds in `DNIStoryData.h`.
4. Upgrade prices in `DNIUpgrades.cpp`.
Re-run the sim after any change; keep `PACING OK`.

## Additions, 15 Dec late
- Crops: Mushroom (seed 3, sells 4, Rep2, low light), Potato (4 / 9, Rep3), Glowberry (16 / 11, Rep4, needs 0.5 light, glows), Sunflower (25 / 120, Rep5, needs 1.6 light). Bed-minute values in `econ_sim.py` output: 13.6, 14.1, 46.0, 48.3.
- Upgrade ladder BeltTier: 130 (L3), 300 (L4), 600 (L5): belts 1.25x, 1.5x, 2x.
- Decor and wave 2 to 5 items are 2 to 50 coins, Rep2 to Rep4; MirrorMotor 150 at Rep4.
- `python tools/econ_sim.py --src D:/DNI_wt/PROGRESSION` reads Source from a worktree. Pacing table unchanged: all eight moments OK (mean of 20).
