# 001 farm: the build menu is padded and still talks about a cave
Commit: d401564 (valley). Repro: read `Source/DNI/Core/DNIGame.cpp`, `IsReleased()` and the item table.
Owner: FARM (item table; lead owns prices/plan).

What's there: `Waiting = {}`, so every row is released: 10 seed types (glowcap, glowberry, pumpkin, sunflower...), prism, diffuser,
lens, battery, grow lamp, sprinkler, planter, composter, belt tunnels/counter/lamp, and ~30 decor items (rug, armchair, kettle, radio,
cat bed, wall clock, wind chimes...). Copy is cave copy: "Stand in the Sunspot", "You grew this in a cave", "Guards against nothing in a
cave", "Time in a cave is a matter of opinion", "The cave approves", seeds "bought at the lift".

What's wrong for the player: the brief says "Save prisms and specialist crops until the basic loop is good... don't fill the build menu
with untested machines." On the valley route the menu should hold only what the first route proves: crop bed, tomato seeds, mirror mount,
rooftop relay, splitter, solar generator, harvester, conveyor (flat + ramp), sell chute. Everything else hidden (not deleted). A grow lamp
in a game about bringing daylight down a mountain is a design hole: it lets the player skip the whole premise. Hide it, maybe forever.
The "rooftop relay" and "ridge collector" don't exist in the table yet; they ARE the game now.

Ask: FARM, a valley `Waiting` list (or a valley allow-list) and valley copy for the ~10 items kept. I will check the menu in-game.
