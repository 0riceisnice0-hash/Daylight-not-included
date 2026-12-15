# Machines and power: rules and numbers (Beta 2)

Owner: MACHINES. Code: `Source/DNI/Machines/`. Interface for other agents: `docs/design/MACHINES.md`.
Belts need **no** power (the user's choice). Only machines do.

## Power in one paragraph
A **solar generator** turns the light that lands on its panel into watts: **a whole beam = 100 W**. Machines next to a generator plug
straight into it. Further away, **pylons** carry the power: a pylon links to every pylon within **8 cells**, and any machine, generator or
battery within 8 cells of a pylon plugs into the nearest one. Everything linked is one **network**; its supply and demand are shared.
If the network makes less than its machines want, they all slow down by the same share; below a quarter they stop and show the
**unplugged icon**. A **battery** keeps spare power and gives it back when the light goes.

## Numbers
| Thing | Footprint | Power | Notes |
|---|---|---|---|
| Solar generator | 2 x 2 | makes light x 100 W (x 1.2 per Generator Efficiency upgrade) | Panel 180 x 180 cm on a gimbal 95 cm up; turns to the light (max 65 deg from flat). Built-in socket reaches 3 cells |
| Power pylon | 1 x 1, 3 levels tall | none | Reach 8 cells (800 cm, socket to socket, in 3D). Cable socket at 260 cm |
| Battery | 1 x 1 | stores 6000 J, at most 40 W in or out | 6000 J = 10 min of a busy harvester. Built-in socket reaches 3 cells |
| Harvester | 1 x 1 | 10 W while moving, 1 W waiting | Picks the 8 neighbours (not the cell it faces). Cycle about 2.4 s at full power (/ (1 + 0.25 n) with Harvester Speed level n) |
| Grow lamp | 1 x 1, 2 levels tall | 25 W | 0.028 beam of light on each of the 9 cells around and under it, straight down: tomatoes grow at about half their sunlit speed, mushrooms and strawberries near full, chili and sunflower not at all. Off without power |
| Composter | 1 x 1 | none | Belt end: 4 produce -> 1 fertiliser sack in 20 s (holds 16 produce, 10 sacks). Sacks go out of its front onto a belt, or E takes them |
| Mirror motor | 1 x 1 | 4 W turning, 0.5 W holding | Beside or under a mirror (head within 160 cm). Turns its beam 12 deg/s onto the chosen generator or bed (within 30 m), stops within 0.3 deg, holds when the mirror is dark |
| Sprinkler | 1 x 1 | 5 W spraying, 0.5 W waiting | Waters every bed within 2 cells (5 x 5): starts when one is below 50% moisture, stops when all are above 92% or after 10 s (at least 3 s). Gives 0.12 moisture per second |

- Network update: ten times a second. Links are worked out again only when something is built, removed or moved.
- Share: delivered = min(demand, supply + battery output). Every machine gets delivered / demand. A machine runs at that speed, and stops below 0.25.
- Batteries charge from surplus, each at most 40 W, and drain in a shortfall, each at most 40 W.
- Generator output is smoothed over 0.25 s, so a beam that flickers past makes the needle dip, not drop.
- Light comes only from OPTICS' solver (the panel is an opaque light volume, plus the 2 x 2 cells for diffuser glow).

## What the player sees
- **Generator:** the cells glow deep blue with output, a soft light shines off the panel, the dial needle shows watts (full scale 150 W) and
  quivers, the lamp is red (dark), blinking amber (under 10 W) or green. It hums louder with more output.
- **Cables** hang between sockets with a 4% sag: plain copper when dead, warm and faintly glowing when live.
- **Pylon:** the glass bead on top glows green when live, amber when linked but dark, red alone. A small zap plays when something joins.
- **Battery:** a bar behind the window rises with the charge (red, amber, green), breathes while charging, blinks while giving.
- **Harvester:** green lamp working, amber waiting, slow amber blink with no belt ahead, fast amber blink when the belt is full and it holds fruit,
  red with no power. The arm turns, reaches, closes its claw, lifts, swings over in an arc, lowers to belt height and lets go.
  With several fruit (CROPS' Harvest picks everything ripe on a plant) it drops them one by one as the belt makes room.
- **Sprinkler:** the head spins and throws three arcs of droplets that land across the 5 x 5.
- **Mirror motor:** its gear spins and the lamp blinks amber while it turns the mirror; steady green once the beam is on target; steady amber
  when the mirror is dark or cannot turn that far. E picks the next target (generators first, then beds), the last press switches it off.
- **Grow lamp:** the panel under the hood glows pink-violet and lights the beds below; it flickers as it warms up, fades when power goes.
- **Composter:** the compost heap rises with what goes in and breathes while it rots; sacks stack on its lid by the front hatch.
- **Planter + fertiliser:** load sacks with E; each bed it plants gets one.
- **Upgrades:** at tier 2 the harvester and generator show their T2 bodies.
- **Unplugged icon:** an amber plug that pops up, bobs and blinks above a machine without enough power.
- **E** on a machine switches it off and on. Its hint says what it is doing and the network's watts ("Network: 64 W made, 11 W used").
- **F** picks it up (full refund, held fruit goes back to the bag).

## Saving
Each machine saves its own state: on/off, the generator's smoothed light, the battery's charge, the harvester's held fruit. Links and networks
are not saved; they follow from where things stand.

## Console
- `dni.Machines.SelfTest [x y]`: builds a rig, checks the rules above by stepping time by hand, writes `Saved/machines_selftest.txt`.
- `dni.Machines.Demo [x y] [fake]`: the showcase (generator, battery, pylons, harvester with a belt ahead and beds round it, sprinkler).
- `dni.Machines.Clear`: removes either.
- `dni.Machines.Bench [n]`: times links and balance for n nodes, writes `Saved/machines_bench.txt`.
- `dni.Machines.Debug 1|2`: draws networks, links, per-network watts (2 adds reach circles).
