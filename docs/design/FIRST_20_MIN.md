# The first 20 minutes: minute-by-minute target (PROGRESSION, 15 Dec)

The user's main goal. Times are the economy simulator's mean player (20 jittered players, `python tools/econ_sim.py --runs 20 -q`), not a
person. Every "[check]" is unconfirmed in game. A careful first-time player is probably 20 to 30 per cent slower; the targets leave room.

Rule used for gaps: something NEW (a step, an order, a letter, an unlock, a build) must happen at least every 90 s, and no more than three new
unlocks may arrive in one go.

| Time | Player does | Sees | Earns / fires |
|---|---|---|---|
| 0:00 | Stand at the foot of the slope, look up | Mirror and beam; prompt "Look up the slope" (t01) | 30 coins, 3 tomato seeds (`Start.Granted`) |
| 0:07 | Open B, place three crop beds in the green box | Guide box over cells (12,14..16) (t02) [check] | `BedPlaced` x3 |
| 0:30 | Plant three tomatoes | Seedlings (t03) | `Planted.Tomato` |
| 0:50 | Fill the can at the spring, water each bed | (t04) | `Watered` |
| 1:35 | Stand in the green box beside the Sunspot, hand mirror onto beds | Mirror-cell box (t05); beds glow [check] | `Lit` x3 |
| 2:30 | Wait, pick ripe tomatoes (t06, t07) | Fruit appears | `FirstHarvest` |
| 2:55 | Sell at the chute; first order from Dot arrives | Coins; letters "firstsale", "finch1" (t08) | `FirstSale`; order dot_window done, Rep 2 (carrot seeds, belts, crate unlock) |
| 3:10 | Buy the Mirror at the lift (70) (t09) | Lift shop | `Bought` / `Placed.MirrorMount` |
| 3:55 | Place Mirror in the green box at (14,21), where the beam crosses at waist height, aim with E (t10, t11) | Beam bends onto the beds | `FirstAim`; t12 "your farm grows on its own"; letter "aimed" |
| 5:00 | Plant carrots, grow a second crop | Goal g_crop | +3 rep |
| 6:00 | Fill order finch_sunday, buy beds, save for the Splitter | 2 more beds | Rep 3 at ~6:50: strawberries, power, planter unlock; letters rep3, pim2 |
| 7:05 | Place the Splitter, reach 6 beds | Two beams | g_splitter, g_beds |
| 8:20 | First upgrade: Bigger can | Upgrades screen | g_upgrade |
| 9:35 | Lay belts to the chute | Belts carry fruit | g_belt, `SoldByBelt` |
| 10:20 | Pylons, then Generator | Power | `FirstPower`, g_generator (~12:30); letter "It hums" (new) |
| 14:15 | Harvester picks by itself | Auto-harvest | `FirstAutoHarvest`, Rep 4 (chili, prism, diffuser, lens, battery); letters "auto", "A word about glass" (new), "festival_letter" |
| 16:50 | Scaffold and Diffuser | Soft light over a square | g_diffuser |
| 18:45 | First mirror-tier upgrade (Silvered) | Brighter beam | upgrade |
| 22:00 | Prism, Rep 5 | Four beams | g_prism |

## Gaps found in the sim and what I did
Gaps over 90 s with nothing new, from the sim timeline:
- 12:34 to 14:13 and 14:14 to 16:47 (153 s, the worst): the player is saving for the Diffuser. Fixed with the letter "A word about glass"
  (arrives 40 s after the first auto-harvest), the letter "It hums" (after first power), goal `g_earn300` ("Save up for a diffuser") and
  goal `g_100tom` ("Sell 100 tomatoes", both pay 2 rep).
- 9:35 to 12:34: pylons and generator saved for; letters and orders fill it (order dot_lunch at ~11:00, goal g_generator).
- Unlock bunches: Rep 2 releases seven items at ~2:55, just after the first sale. Acceptable: only crop beds, carrot seeds and belts are
  useful that early, so the rest are not noise. Rep 4 at ~14:15 releases five items; the player can afford one diffuser, so no flood.
- No stretch where unlocks arrive faster than coins: average cash on hand is about 126 and every coin is spoken for.

## Honest limits
- The sim is a model with guessed crop and light timings, not a playthrough. The first real playthrough decides the numbers.
- "Mirror aimed" is early in the sim (4:07 against 5:00) because the sim player has no fumbling time with the hand mirror.
- Mushroom, Potato, Glowberry and Sunflower timings in the sim are mine until CROPS gives theirs.

## Chapter 2 (20 to 60 min)
A stub of goals `c2_*` in `Content/Story/story.json` (gated on Rep 4 and Rep 5): 30 beds, chili and strawberry together, a lens on a far bed,
a battery, glowcaps at the far end, a sunflower, 25 village orders, a mirror motor. The festival letter, bunting, festival table and mailbox
goals sit alongside. Reputation 5 needs 90 points; the sim reaches it at about 22 minutes, so the hour is mostly spend, build and decorate.

Update 15 Dec 23:xx: the tutorial Mirror cell is (14,21), one cell up the beam from the Sunspot (15,21), because OPTICS found a mirror at (15,21) catches only about 0.3 of the beam while (14,21) catches about 95%. `UDNITutorial::GetSunspotCell()` now returns (14,21); the green box, `dni.Tutorial.PlacementCheck` and the playtest all follow it.
