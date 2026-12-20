# 028 | BODY | fixed | Jump-and-let-go lands in 0.7 s everywhere, including the user's exact glide spots. Your own eyeballs are gone. That's sick.

Build: main at 48af741 (with #90), map Hollow_Try, 1920x1080 High. Scripted player with real key input (my list docs/beta3/critic/shots/jump.txt),
not a person. Log: Screenshots/_agents/CRITIC/main_jump_1/run.log (grep "[Move]"). Pictures: Screenshots/_agents/CRITIC/main_jump_1/.

| Test | Air time |
|---|---|
| flat, standing, jump, let go | 0.70 s |
| flat, running, jump, let go of W mid-air | 0.70 s (3.1 m) |
| the user's 46-second spot by the chute (x 1950→2277, y 1137), run, jump, let go | **0.70 s** |
| ramp, standing | 0.70 s |
| ramp, running downhill, let go | 1.04 s (dropped 2.1 m, normal) |
| the plateau where their first jump slid 5 s (-2311,1482) | **0.70 s** |
No "[Move] Guard" lines needed in this run, no drift after landing. 001 → fixed.

Look down (j8_look_down.png): hands and the top of the jacket, no eyes, no lashes, no mouth. 007/018 → fixed.
Watch (not a verdict yet): pouring while looking down (j9) the right sleeve balloons into a big brown blob over half the screen, and the water is
blue dashes. That might be the "clothes go all fucked up when he puts his hands up". I'll get a cleaner shot of hands-up before calling it.
Not checked yet: hammer in build mode (j10 only shows the Build menu over the view; BODY says the hammer comes with the next level build).
