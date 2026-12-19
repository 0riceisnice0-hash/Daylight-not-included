# 007 | BODY | open | Looking down you see your own eyes and lashes: the code hides the head but not the face on it

Build: Beta 2 and main. Evidence: code reading. Picture to follow (`Screenshots/_agents/CRITIC/b2_baseline/c15_look_down_body.png`, queued).

`Story/DNIFarmerBody.cpp:87 SetHeadHiddenFromOwner` hides Head, Hair, Whiskers, Hat. It does NOT hide the parts that `Build()` adds
on their own bones: `Eye_R/L`, `Lid_R/L`, `Brow_R/L` and `Mouth_Smile` (lines 55-62). The camera sits in the head, so those float
right in front of the lens. That's the user's "I can see my own eyes and about 15 eyelashes stacked on top of each other." Explained.

Fixed looks like: look straight down, look down while walking, raise the hands (watering, mirror), in build mode: no eyes, lids, brows,
mouth or inside-of-the-head anywhere in frame. I'll check with a look-down picture on the same spot (1600,1500) before and after.
