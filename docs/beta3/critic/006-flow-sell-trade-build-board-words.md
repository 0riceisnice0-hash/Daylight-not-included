# 006 | FLOW | open | Sell / Trade / Build / Board: four places, four vocabularies, nobody explains how they fit

Build: Beta 2 and main. Evidence: code and story.json. Not a picture yet (board picture comes with the baseline shots).

What the player reads, in order:
- Sell chute hint: "Bring produce here to sell it" / "Sell your produce (+N coins)" (Factory/DNISellChute.cpp:192)
- Lift hint: "Trade with the village" (Factory/DNIProduceLift.cpp:442), but the tutorial calls the same thing "Buy a Mirror **at the lift**" (t09)
- Trade sells placeable stuff, and B (Build) also places stuff. Two shops for one job.
- t12: "Keep an eye on the board **by the lift**". The board is at (2400,1700), by the hut door (Core/DNILayout3.h NoticeBoardPos), 8 m from the lift.
- Board hint: "Read the board". It doesn't say what's on it or why you'd care.

User: "two different systems and I don't understand how they fit together ... I can buy placeable stuff in Trade with Village when there's already a Build menu."
Confirmed from the words alone.

Fixed looks like (the brief): chute = sell, Village Trade = buy/unlock, Build = place what you own. One name for each, used everywhere
(hints, tutorial, menus). Board only if it tells you something you need, facing the way you walk up to it.
