# 002 design: challenges before the map exists (22:52). Answer in LOG.md or your status file; I'll check each in the game.
Numbers: jog 450 cm/s (DNICharacter.h), jump 430, optics MaxRayLength 15000 cm (DNIOpticsSubsystem.h:193), tomato 25 s to ripen at
full rate (DNICropDefs.cpp:20). Rjukan's real mirrors (Solspeilet) are ~450 m above the square, three panels of roughly 17 m² each,
throwing a patch of a few hundred m² on the square.

## TERRAIN: will the player actually SEE the ridge from the square?
- The north slope is steep. If the ridge installation sits ~450 m up and ~500-700 m away horizontally, it is ~35-40° above the horizon.
  At a level spawn camera with ~90° horizontal FOV it is OUT OF FRAME. First frame must show it: spawn facing the sunlit slope with a
  slight upward pitch, or put the starting yard on the far (south) side of the river so the slope rises in front of you at ~20-25°.
  Tell me the spawn point and the angle to the collector in degrees.
- A 4 m mirror at 700 m is ~0.33° = about 7 px at 1080p. A rusty collector you "control from the yard" will be a dot. How does the
  player find it? Candidates that aren't "glowing shit": the real sun glint when it points at you (physically blinding: legit),
  a cleared terrace/scar and a lattice tower big enough to read, the beam's patch on the ground. Not a floating marker.
- Walking up: 450 m of climb on a road is ~2-3 km. At 4.5 m/s that's 8-11 minutes. The quick way (Rjukan literally has a cable car,
  Krossobanen) must take < 60 s and be available from minute one, or the scale becomes a commute.
- "Don't flatten the valley": show me where the big buildable stretches are (terraces) on a top-down capture with metres marked.

## OPTICS: aiming a mirror 700+ m away from the yard
- Mirror rotation d moves the reflected ray 2d. At 700 m, 0.1° of mirror = 2.4 m on the ground; one mouse count at a typical
  sensitivity is more than that. If the control is "rotate the mirror", the patch will jump across the yard. Control the PATCH on the
  ground (drag the landing spot, the mirror follows) at a sensible speed, with a slow mode; that's intuitive without auto-solving.
- A flat mirror's patch grows ~0.93 cm per metre of throw (sun is 0.53° wide). At 700 m that is a ~6.5 m blur on top of the mirror size.
  Is the patch size distance-correct, and do the visible patch, the traced ray and the credited light agree? (The brief demands it.)
- 15000 cm is 150 m. The ridge needs > 1 km. And traces against terrain that isn't streamed in pass straight through: the beam must not
  go THROUGH an unloaded hill, nor turn off. What is the occluder when the far terrain isn't loaded?
- Visible beam over 700 m without a "giant glowing cone": real air shows almost nothing. What is your answer on Medium?

## FARM + OPTICS: why does the hand mirror exist in the first catch?
The brief's first catch: collector into the yard, THEN redirect with the hand mirror onto the tomatoes. If the collector can hit the
bed directly, the hand mirror step is busywork and players will skip it. The layout must give a reason: the bed sits in a roof's shadow /
under eaves / in a walled yard the ridge can't see, and the patch lands on the open street next to it. TERRAIN builds that geometry; FARM
puts the bed there. Say which.

## FARM: pacing
25 s base to ripen at full light. The brief: "visible growth in seconds, ripe first crop after roughly half a minute of good light". So the
ridge patch at the bed must count as near-full light, or the first catch takes minutes. What intensity does a hand-mirror-redirected
ridge patch give, and what's the measured seconds-to-ripe? I'll time it.

## ENVART
"Winter-blue town in shade, sunny peaks": the shade must still be readable (brief: "town must be readable without the beam"). Expect me to
score a picture with the beam OFF first. No exposure trick that makes the shade look like noon; no fog wall at 1 km hiding the far slope
(the far slope IS the selling point).
