# Beta 2 and 3: the user's feedback after playing Early Beta (14 Dec, 23:27)

Wins over CONTRACT_V2.md wherever they differ. Ownership, locks, honest reporting and addresses there still hold.
They love where it is going. Keep: ground, puddle reflections, coins, the produce lift ("this is a good idea"), crop soil, dust in the light.

## What they said, and what we do
| They said | We do | Owner |
|---|---|---|
| Only one movement speed, a jog | One speed everywhere, 450 cm/s. Remove Shift and every slower state, also while aiming | 2 |
| Growing takes too long, "forced to sit here", slow to notice it starting | Seed to ripe 15 s in full light, regrow 15 s. A clear reaction within 1 s of light (perk up, leaves open, small sound), visible growth every second | 2 |
| Icons vanish when far away; "don't know if they need water while I'm near the sun" | Water/sun/ripe markers readable from the light pool and beyond (at least 25 m, constant size on screen, not hidden while aiming) | 2 |
| Needs way more, way nicer reflections: "a game all about reflections" | Mirrors show a true reflection of the cave. Wet rock, river, puddles, metal and glass reflect light and each other. Bounce glints and caustics where beams land. High and Epic may use ray tracing on the RTX 4060 Ti; Low keeps a cheap version | 1, 5 measures |
| Beams should look cooler | Layered shaft: hot core, soft falloff, drifting dust, light spilling on nearby rock. Not a solid beige pole | 1 |
| The beam comes from nothing; "I should see the sun beaming down at me" | From the pool, look up and see a real opening, sky, and a blazing sun disc in it with rays | 1 |
| Standing in the beam should dazzle "like a metal ruler in science class" | Eye in the sun shaft or any reflected beam, looking towards its source: quick strong bloom and white-out, then eyes readjust over about 1.5 s. The way out must stay findable. Smooth, never flashing. Settings slider "Sun glare", 0 to 100 | 1 effect, 4 slider |
| Notice board "almost crashed" | Text layout freeze; fix is in source, prove it | 5 |
| There should be a build menu | B opens it: categories, pictures, price, what each thing does. Choose, get the ghost, place. Uses bag stock first, otherwise pays coins. Picking up returns the item, as now. The first mounted mirror is still bought at the lift | 3 logic, 4 screen |
| Too scattered, too many chasms, little platforms; wants a mega factory, not stages | One huge open floor, see below. No bridge to buy, no expansion gate | 1, 3, 5 |
| How will water be automated? A little puddle and scattered boxes is annoying to build around | An underground river along one wall, later pump, pipes and sprinklers on the same grid. No loose crates or barrels on buildable floor | 1 river, 3 pump and pipes, 2 sprinkler |
| Does not like the stalactites (confirmed by the user) | Remove every stalactite and stalagmite. Glow-worms: fewer and subtle | 1 |
| Needs a way to leave; "how did I get down here?", a town nearby | A stair tunnel up to a small village yard: daylight, the crack seen from above, a stall, the top of the lift | Beta 3: 1, 4 |
| Textures need some work | Walls: fewer noisy slabs, richer colour and wetness. The ground is good | 1 |

## The new cave (cm)
- **Main floor:** one continuous hall, x -1600..7200, y -2100..5000. At least 85% of it flat within 5 cm and free to build on. No drops, gaps or steps in it.
- A few big pillars only, towards the edges, at least 2000 apart. Ceiling 2200..3000. Alcoves open off it at floor level with mouths at least 1200 wide.
- **Unchanged anchors:** PlayerStart, Crack, LightPool, Bed, Lift.
- **River:** replaces the drip pool. Along the -Y wall, y -2050..-1550, the length of the hall, banks reachable everywhere, water about 20 below the floor. Shallow: nobody gets stuck. Refill anywhere on it.
- **Lookout:** may stay as a shelf on the +Y or -X wall, reached by a ramp and not standing on the main floor.
- **Village stairs:** leave solid rock where a tunnel can open in the -X wall around y 900. No fake door before it works.
- Start corner tidy and close together: lift, board and bed within a short jog. Props only against walls.
- One crack stays the bottleneck: the big floor is what long light paths are for. A wider crack can be a later upgrade.
- Old saves must load without loss: anything standing where rock or river now is goes back into the bag.

## Order
1. **Beta 1** is now only the packaging proof. One packaged playthrough, fix only what breaks it, no more art rounds. Then C++ saves open for all.
2. **Beta 2a, small and soon:** one speed, growth, markers, letters fix, glare and visible sun if ready. In the current cave is fine.
3. **Beta 2:** new cave and river, reflections, build menu, and the solar belt line once role 5 has seen it work.
4. **Beta 3:** pump, pipes, sprinklers, placeable crop beds, village stairs and yard.
The farmer comes in when the user says Astra's rig is ready. Nobody touches `Art/character_astra`.
