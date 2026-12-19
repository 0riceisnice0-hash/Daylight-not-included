# 002 | FLOW | open | "Fill the can at the spring" when the can is already 100%

Build: Beta 2 and main (Content/Story/story.json t04_water). Evidence: the data, plus the lead's 23:30 scripted run on Beta 2
(`Saved/Playtest/report.json` in the build: check `can_is_full` = 1.00 at the start). Code/data reading.

t04_water prompt: "Fill the can at the spring by the hut (E), then pour on each bed." You start with a full can. So the very first
water instruction sends you on a pointless walk to the spring. User: "The tutorial tells me to fill the watering can when it's already at 100%."
Confirmed.

Fixed looks like: with a full can the prompt says pour (hold left mouse on each bed); the spring only comes up when the can actually runs low.
