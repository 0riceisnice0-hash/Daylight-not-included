# Water and scale: design for Beta 3 (role 3)

A proposal. None of it is built unless it says so. Numbers are starting guesses until measured or played.

## What the player does
Put a pump on the river bank, stand a panel on the same floor, aim a beam at it, drag a pipe across the hall, put sprinklers among the beds.
The soil stays wet without a can. Same grid, same keys, same build menu (category "Water") as belts.

## Pump
- One cell on a foundation beside the river edge (y -1550), so the cell centred on y -1450. It turns to the water by itself; its hose hangs in.
  Anywhere else the ghost says "Needs the river beside it".
- Powered like belts, by the panels of the floor it stands on. It takes the share of 6 belts, so one panel runs 2 pumps, or 1 pump and 6 belts.
- Gives 6 litres per second at full light, less in weak light, none in the dark: enough for 6 sprinklers.
- Looks: a red drum with a rocking arm that beats with the flow, hose, gauge like the panel's. It must read as running or dead from across the hall.

## Pipes
- One cell each, no direction. A pipe joins every pipe, pump and sprinkler on its four sides by itself: end, straight, corner, tee or cross.
- They lie low and may share a cell with a belt: they pass under it, along or across. Not under hopper, crate, panel or pump.
  This makes crossings free, with no bridge piece. Low enough to walk over.
  Belt rails end 12 cm above the deck, so a pipe is centred at z 7 with radius 4.3, collars 4.8 at most. The motor under the straight belt
  (z 4.5 to 17.5, across the middle) is in the way and has to move to one side: x 8..30, y 7..27.
- They stand on foundations or bare floor. Neighbours join if their heights differ by 25 cm or less, so a run can go from floor to deck.
- Looks: painted pipe with collars and a sight glass on every fourth piece, where water visibly arrives and runs.

## Network rule (one sentence, no pressure sums)
Everything joined shares what its pumps give: each sprinkler gets what it wants, or an equal share of it if there is not enough.
- Groups are worked out only when something is built or removed. Each tenth of a second costs one sum per group, not per pipe.
- Water takes time to arrive the first time, 300 cm/s along the pipe, so the player sees it run. When the pump stops, flow stops at once and pipes stay full.
- No storage in pipes, so nothing can be lost or copied by building, saving or undoing. Saved: only how far a group is filled.

## Link to the sprinkler (agreed with role 2)
`IDNIWaterUser` in Factory/DNIWater.h: GetWaterCell(), GetWaterWanted() in litres per second, ReceiveWater(flow) ten times a second, zero included.
Its four sockets are centred at z 7 and end 14 cm from the middle of the cell. Spec: Either, (30, 30, 98), Snap 100, YawStep 90.
A sprinkler is one cell, wants 1 litre per second while soil in its 5 x 5 cells is below 80%, otherwise 0.
Planter: 1 x 2 cells, derives from ADNIBuildable. Snap offsets come from the footprint and turn with the yaw.

## Laying long runs
Now: hold left mouse and belts or floor follow the crosshair cell by cell (written, not yet seen working).
Proposed, the same for belts, floor and pipes:
- Press sets the start. While held, the whole run is shown as one ghost to the cell pointed at: a line with at most one corner for belts and pipes
  (R flips which way it turns first), a filled rectangle for floor. Release builds it; right mouse cancels.
- The ghost shows piece count and price. Pieces that cannot stand are red; release builds the good ones up to the first bad one.
- Reach grows from 6 m to 20 m while dragging. One drag is at most 60 pieces, and one Z takes all of it back, coins and items as paid.

## How big it can get
Written in the waiting patch, not compiled or measured:
- A panel looks outwards ring by ring and stops at 12 belts. Before, every panel sorted every belt ten times a second.
- Power is shared out again only when some panel's light changed or something was built.
- Line order takes one pass over all belts instead of one walk to the end per belt.
- The tread moves in the material from the game clock. A belt at steady speed sets nothing per frame; rollers turn only within 18 m.
- `dni.Factory.Bench 1000` times it: building, connections per change, movement and the whole factory tick per frame.

Targets on the test machine, to be confirmed by the benchmark and role 5's performance run: 1000 belts and 2000 tomatoes within 2 ms of game thread
a frame, 5 ms for one placement in a factory that size, 60 fps at High while looking over all of it.

If drawing is the limit: draw frames, rubber, rollers and lamps as shared instances with speed, tread and lamp as per-instance data, and leave each
belt one plain collision box. Pipes get this from the start. If moving items is the limit, lines far from the player keep exact counts and positions
but draw tomatoes without wobble.

## Decided by the lead, provisional until played
Pump 60, pipe 3, sprinkler 30, planter 40. A pump uses as much power as 6 belts.

## Open questions
- The river's exact bank edge and the flatness of the floor beside it: role 1.
