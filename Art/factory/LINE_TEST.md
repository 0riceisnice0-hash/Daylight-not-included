# Belt line test by key input (role 3 for role 5)

Nothing here has been run in the game. Times come from a Python copy of the belt code, light values from a ray calculation with the sun's
256 rays. Both assume bare terrace and no rock in the way. Positions are world cm, yaw in degrees. Deck height Z is whatever the first deck gets.

## Before starting
- Test farm. Mounted mirror at the shaft, feet (363, -358), as in "place and aim the mounted mirror".
- Put in the bag: 3 Foundation, 7 Conveyor, 1 Hopper, 1 Crate, 1 SolarPanel, 20 Tomato. All but the tomatoes are unreleased, so the shop cannot supply them.
  Items must be on the hotbar to be held. Note every count.
- Stand at (-100, -620), facing -Y. All places below are within the 600 cm build reach from there. Tap left mouse, do not hold: holding lays a row.
- Before each press: `IsGhostValid()`, and the ghost's location and yaw from `GetPlacement()` equal the row below. Press R until the yaw fits
  (90 a press, solar panel 45). If the ghost is blocked, record `GetNote()`.

## 1. Build, in this order (back row first, so nothing hides the next target)
| # | Item | Centre | Yaw | Faces |
|---|---|---|---|---|
| 1-3 | Foundation | (-300, -900), (-100, -900), (100, -900) | any | all three at the same Z |
| 4 | Hopper | (150, -950) | 180 | -X |
| 5 | Conveyor | (50, -950) | 180 | -X |
| 6 | Conveyor | (-50, -950) | 90 | +Y, becomes a corner |
| 7 | SolarPanel | (-150, -950) | 45 | the mirror |
| 8 | Conveyor | (-50, -850) | 180 | -X, becomes a corner |
| 9 | Conveyor | (-150, -850) | 180 | -X |
| 10 | Conveyor | (-250, -850) | 180 | -X |
| 11 | Crate | (-350, -850) | any | |

Expect: 11 things standing, each count in the bag down by what was placed, 2 Conveyor left.
Blocked ghosts to check: Conveyor aimed at bare ground (-100, -700) says "Needs a foundation under it"; Conveyor aimed at (50, -950) is refused.

## 2. Undo and pick-up
- Place a Conveyor at (150, -850), press Z: it is gone, Conveyor count back to 2, the other 11 still stand.
- Place it again, look at it from within 260 cm, press F: same result. Money never changes.
- Look at a deck with something on it, press F: "Clear the foundation first", nothing removed.

## 3. No light, no movement
- Aim the mirror away from the panel. Look at the hopper, press E with 10 tomatoes in the bag: hopper 10, bag 0.
- Wait 5 s: hopper still 10, no belt has items, every `GetSpeed()` is 0, `BeltsRun` is 0.

## 4. Light on, ride to the crate
- Take hold of the mirror (E), aim at the panel's face, 116 cm above the deck at (-150, -950). Let go (E).
- Panel `GetLight()`: about 0.75, at least 0.6. Anything from 0.30 up is full speed. `BeltsRun` 5. All belts reach 45 cm/s about 1 s after the light.
- First tomato in the crate 10.7 s after the light arrives, tenth at 20.3 s (allow 1.5 s each way).
- At every sample: hopper + on belts + crate = 10, and on any one belt neighbouring `Left` values are at least 21 apart.
- Milestones LinePowered and FirstAutoDelivery are reached.
- Pictures: side view of a belt with tomatoes from 1 m, the corner from above, the lit panel.

## 5. Block the light, then give it back
- Take the 10 tomatoes out of the crate (E), tip them in again with the light on. 8 s later turn the beam at least 30 degrees away.
- All belts stand still about 1.1 s later (accept up to 1.6 s). About 9 tomatoes on belts, about 1 in the hopper, sum 10.
- Record every `Left`. After 5 more seconds every value is identical. Picture: unlit panel, red lamp, stopped tomatoes.
- Aim back: full speed again after about 0.9 s, all 10 in the crate about 11 s after the light returned. Nothing jumps.

## 6. Save and reload with items on the belts
- Repeat the start of 5 and stop the line with the light away. Save, leave to the menu, Continue.
- Same classes, positions and yaws; same bag; hopper, crate and each belt hold the same counts; every `Left` is equal (stored exactly).
- Aim back at the panel: all 10 arrive.
- Second round with the light left on: positions have moved on, so compare only the sum, 10, and that all 10 arrive.
  With the Beta 2 patch in, the belts come back at speed. Without it they dip for a moment first.

## 7. Crate out, lift in
- Empty the crate (E), pick it up (F), place a Conveyor at (-350, -850), yaw 180. Its end meets the lift's side.
- Tip 10 in with the light on. `BeltsRun` 6. First sale 12.9 s after start-up from rest (12.4 s if the belts already run), tenth 9.6 s later.
- Money rises 5 a tomato, 50 in all. If this is the sale that completes the first village order, 15 more.
- Counters Sold.Tomato and SoldByBelt.Tomato both rise by 10. Afterwards no tomato on belts, in the hopper or in the bag from these 10.

## 8. Loaded pick-up and full refund
- Stop the line with tomatoes on it. F on a loaded belt: the belt and exactly its tomatoes are in the bag.
- Put it back with the same yaw, light on: the line carries on.
- Pick everything up, decks last: all counts as before step 1, plus or minus only the tomatoes sold.

## Optional: full crate (slow)
Crate instead of the last belt, 90 tomatoes in all, topping up the hopper (40 at most). It ends at crate 50, belts 22, hopper 18, and stands still.

## Send back
The first failing check with its numbers, plus the log. If a ghost is blocked on open ground, the note and the place are enough.
