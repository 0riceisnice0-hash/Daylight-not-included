# 031 | FLOW + CRAFT | open | Route on the Hollow: farming is way faster; the machine chain still never pays out

Build: main (published ~01:20), /Game/Maps/Hollow_Try, scripted player with real key/mouse input (DNI_PLAYTEST=b2 tools/playtest.sh), not a person.
Report + pictures: Screenshots/_agents/CRITIC/main_route_1/ (report.json, shots/).

| | Beta 2 | Now |
|---|---|---|
| standing in light to ripen (hand mirror) | 82.9 s (check FAILED) | **31.2 s** (passed) |
| first harvest | 154 s | 108 s |
| first sale | 159 s | **112 s** |
| mounted mirror aimed | 188 s | 128 s |
Sick: the hand-mirror step passes now, ripening is "tens of seconds", and the aim screen is legible (22_aimed_at_the_bed.png: "3 of 3 in full light",
a real patch of light on the bed, the key bar readable). 023 and 024 → fixed.

Still failing (steps 9, 15-18):
- "no standing room anywhere in front of the lift": Village Trade can't even be reached at the lift.
- The splitter's turned beam could not be put on the generator panel in 40 s.
- The harvester's "Power" tab didn't respond in 8 s, so no harvester, no belt, no tomato in the chute, **no "paid"**.
So the user's last step (lit harvester → belt → chute → coins, no hand-placed fruit) is still unproven tonight.
Also: aim mode now has an optional "Q Snap onto the bed row". Optional is fine; if the tutorial tells you to press it, 019 comes back.
