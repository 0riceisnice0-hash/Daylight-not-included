# User's playtest of Beta 1 (15 Dec, about 00:50). Adds to PLAN_BETA2.md and wins where they differ.

Liked: the sound effects, the "Growing" icon, picking tomatoes ("very satisfying"), regrowing once understood, faster second harvest,
the mounted mirror ("pretty cool"), light being blocked by plants (keep that).

## Beta 1.1 (quick, current cave)
| # | They said | We do | Owner |
|---|---|---|---|
| 1 | Beam "isn't really accurate, not even facing the correct way"; "in a line, should hit all the plants but clearly not"; "beam physics needs to be stupidly in-depth and good" | TOP PRIORITY. Prove that the drawn beam, the landing patch and the light the solver credits are the same thing, from the hand mirror and the mount, at many angles. Mirror law exact. Fix any mismatch. A debug view (console) that draws solver rays over the visuals | 2 solver, 1 visuals, 5 proves with pictures |
| 2 | "Very hard to see where you're pointing" the mounted mirror | While placing, aiming or adjusting a mirror: a crisp preview of where the beam will go and land, and which plants it feeds | 2 |
| 3 | Should be able to nudge a placed mirror without picking it up | Hold E on a placed mirror: move it a little and turn it, then let go | 2, 3 |
| 4 | Opening screen "extremely bright"; "Who bought the cave?" is weird; menu "horrendous" | Dressing room dimmer (in progress). Title "Your farmer". Redesign the customisation panel so it is clean, big and readable | 4 |
| 5 | Glare: fine to go blind, but "I don't like how it remains" | Dazzle only while looking into the light; it clears within about 0.3 s of looking away. No lingering white | 1 |
| 6 | Growth stages just enlarge and pop | Smooth growth between stages: blend shapes or scale over time, no visible pops | 2 |
| 7 | Plants still there after harvest, confusing; how to get rid of grown plants? | Regrowing plants show it clearly ("Regrowing" icon, flowers coming back). Add a way to dig up a plant (hold E, returns its seed) | 2, 4 text |
| 8 | Never needed to refill the can; money comes with no effort | Each harvest needs fresh water (soil dries when picked). Can holds less (about 6 waterings). Watch earnings per minute | 2 |
| 9 | "Order 10 of 60 sent" when more was sent | Find out whether the order counter is wrong or just unclear, and fix it | 3, 4 |
| 10 | No crouch | C or Ctrl to crouch (Astra has Crouch clips) | 2 |
| 11 | Takes a while to load | Measure; build shader pipelines in advance (also the High stutter) | 5 |

## Beta 2 and later
- Build menu must include the crop bed (placeable, movable), so the farm can be laid out properly. (Role 3 and 2: planter.)
- The lift "goes into nothing": carve a proper shaft up through the rock above it. (Role 1)
- First person: they want to see their feet and body when looking down. Use the farmer body, hidden head. (Role 4, with the mirror body)
- Nothing to do after the mount: money piles up with nothing to buy. Every coin needs a use, and goals must lead somewhere: Beta 2's factory items,
  orders that matter, story beats from the village. (Lead, role 4)
- A bed to sleep in: Astra made the animations for it. What sleeping does is the user's call (asked).
- Stalactites and clutter go with the new cave (already planned).
