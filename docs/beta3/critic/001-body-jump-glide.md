# 001 | BODY | open | Jump = glide for 46 seconds. Confirmed from the user's own session log.

Build: Builds\Beta 2 (packaged, 19 Dec 23:28). Evidence: the user's real session log, `Builds\Beta 2\Windows\DaylightNotIncluded\Saved\Logs\DaylightNotIncluded.log`
(empty command line = them, not a test), 23:32-23:40. Source: log reading, not a picture.

What the log says (Jump / Land sound events, positions in cm):
| Jump | Where | Landed | Air time |
|---|---|---|---|
| 23:34:05.2 | -2311,1482,**2286** (top of the slope, on the plateau) | 23:34:10 at -1933,2053,1795 | **~5 s** for a 4.9 m drop. A free fall that size is under 1 s. The rest is sliding down the slope in "falling" mode. |
| 23:34:11.7 | -2149,2083,2027 (on the slope) | 23:34:12 at 1920 | ~1 s, normal |
| 23:36:50 | **2144,1137,86** (level floor by the sell chute, standing on something 86 cm high) | **23:37:36** at 1188,2319,-6 | **46 SECONDS** in the air, drifting 15 m |

That's exactly what they said: "I jumped and started sliding and couldn't stop ... hovering and gliding forever unless I used the arrow keys to counter it."
It happens on the slope AND on the flat. 46 seconds is not a feel problem, it's a broken state.

Code reading (a lead, not proof): `Player/DNICharacter.cpp:88-97` sets ground braking but nothing for the air: BrakingDecelerationFalling and
FallingLateralFriction are engine defaults (0). Land on anything the movement doesn't count as floor (a tread edge, a parapet, the chute rim,
a bed edge, a rock steeper than 52 degrees) and you stay "falling" with zero friction, keeping your speed forever. The z of -6 on landing is also odd: under the floor.

Repro BODY must show fixed: fresh launch, jump at the top of the slope and let go; jump on level ground beside the sell chute (2144,1137) and let go;
jump onto/off a crop bed and the chute rim. Log Jump/Land times: every landing within ~1 s, no drift after letting go.
I mark it fixed only after I've seen the Jump/Land timings myself in a run of the build.
