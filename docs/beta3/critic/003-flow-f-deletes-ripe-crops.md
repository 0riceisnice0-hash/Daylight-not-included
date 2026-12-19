# 003 | FLOW | open | F next to E: one tap picks up a planted bed and throws the crop away. The user lost all three beds this way.

Build: Beta 2 (packaged). Evidence: the user's session log (same file as 001) plus code. Not a picture.

23:38:02.512 to 23:38:03.760, three times in 1.3 s, each in the SAME frame:
`Plant.Pick` at the plant (1250,16xx,34) + `PickUp.Wood` at the bed (1250,16xx,0). That pair is
`DNIBuildSubsystem::TakeBack` → `ADNICropBed::ClearContents` → `Plant->DigUp(nullptr)` (Crops/DNICropBed.cpp:286), i.e. F (IA_Alt, "Pick up what you built").
No real harvest happened in the whole session (the harvest path logs Plant.Pick at the fruit, never with a PickUp in the same frame),
the next save shrank from 2768 to 2074 bytes, and they never sold anything.

So after 2.5 minutes of standing in the light (first light 23:35:33), three taps of the key beside E wiped the beds, the plants and whatever
fruit was on them, gave back 3 seeds, no warning, no confirm. `GetContents` only returns the seed: ripe fruit is just deleted.

Whether they meant F as "pick" (a lot of games use F for that) or fat-fingered it, the game should never let you bin a ripe crop with one tap.
Fixed looks like: F on a bed with a plant does nothing dangerous (or needs a hold, with the hint saying what you'll lose), and ripe fruit goes to the bag first.
