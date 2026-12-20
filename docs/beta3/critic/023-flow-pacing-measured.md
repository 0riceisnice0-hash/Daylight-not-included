# 023 | FLOW | open | Measured: even a perfect robot stands 83 s in the light, first sale at 2:39

Build: Beta 2 packaged. Scripted player with real key/mouse input (DNI_PLAYTEST=b2 tools/playtest.sh), not a person. Report: Screenshots/_agents/CRITIC/b2_route/report.json.
- seconds_to_ripen_by_hand: **82.9 s**, standing still, aim never wobbling. Hand mirror catches 0.40 of the beam; the middle plant gets 0.06 (full light 0.07): that check failed.
- t_first_bed_lit 50.9 s, first harvest 154 s, first sale 158.7 s, mounted mirror aimed 188 s. Game seconds of a bot that never hesitates.
A person who has to find the angle, and loses it (they did), is way past that: "felt like five minutes" is believable.
FLOW's change (ripe in ~25 s of full light, stored sun so wobbles don't stall) is the right call. I'll re-run the same route and compare these numbers.
