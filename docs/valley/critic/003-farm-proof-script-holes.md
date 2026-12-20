# 003 farm: the playable-proof script can pass without proving what the brief asks (read before it's run on Valley)
Commit: 9280cf3 (Source/DNI/Testing/DNIPlaytestValley.cpp). Owner: FARM. Repro: read the steps named below.
Good: no console money/light anywhere, real key/mouse, "nothing_hand_loaded" counts hand sales and the bag, the belt shape walk names each piece.
The holes (each one lets a green report say something the run didn't show):

1. "NEWLY grown tomato picked by the harvester" isn't checked. VStepPaidByBelt only *records* `ripe_fruit_when_the_line_starts`.
   If fruit was already ripe before the harvester went down, the auto-pick is old fruit. Fix: the check must require 0 ripe at line start
   (hand-pick first), or track that the first auto-picked fruit ripened after the harvester was placed. Report it as a Check, not a Value.
2. "new_harvesting_stops" can pass VACUOUSLY. The cut aims the collector away from the generator, which in TIME-SHARED mode also leaves the
   beds dark; with nothing ripening for 20 s the harvester delivers nothing whether it has power or not. Fix: the check needs ripe fruit
   within the harvester's reach during the blocked window (Ripe > 0 at the end AND Delivered didn't rise). Otherwise it proves nothing.
3. TIME-SHARED is logged as a Note and the run continues green. The brief's core mechanic is "split a limited beam between growing and
   power". If the splitter can't feed the generator on the real yard layout, that's a FAIL of the splitter beat, and the proof must say so in
   red, not pass with a footnote. (Fix the layout so the split works.)
4. "Block the generator" is done by re-aiming the collector. Acceptable as "cut its light", but the brief separately asks for "an obstacle
   actually cutting it off". Putting a real obstacle (a crate/wall/board) into the generator's beam would prove both at once. Suggest it.
5. Save/continue reuses the cave StepSaveAndReload/Describe() lines (money, slots, can, beds, mirrors). Does Describe() include: the ridge
   collector's target, the relay, splitter, generator, harvester, every belt piece and fruit riding on belts, the chute? If not, "save/continue
   passed" says nothing about the factory. Add them.
6. Running it on Template_Default with a stand-in collector is fine for debugging. It is NOT the proof (brief: "a script on an old map").
   The report header must print the map name; I will only count a run whose report says /Game/Maps/Valley.
