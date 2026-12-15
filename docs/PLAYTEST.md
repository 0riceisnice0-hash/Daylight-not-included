# Playtesting

A scripted playthrough plays from the main menu to the mounted mirror, then saves, reloads and walks the farm. It uses the
same key and mouse handling a person uses. It answers "does it work". The checklist at the end answers "is it any good".

## Run it

```sh
sh tools/playtest.sh                                                          # the editor build
sh tools/playtest.sh Builds/_staging/Development/Windows/DaylightNotIncluded.exe   # a packaged game (Development only)
sh tools/beta.sh 1                                                            # package, play the package, release it only if it passes
```

The game runs without a window, at below normal priority, and ignores the real mouse and keyboard. Exit code 0 means all steps passed.
Results are in `Saved/Playtest/`: `report.json` and `shots/`. **Each run replaces the last one.** `"complete": false` means the game died partway.
`-DNIPlaytestTimeout=<seconds>` changes the limit for a whole run. Test runs save to `Saved/SaveGames/Test`, never to real farms.

## How it plays

- Keys and mouse movement go into the player controller. Menu buttons are clicked where they are drawn.
- It reads positions, growth, water and money to decide what to do next. It never sets them and never teleports the player.

## What each step proves

| Step | Passes when |
|---|---|
| 1 New game | The main menu shows, no farm is loaded before the choice, New game starts one |
| 2 Plant | Three seeds go in |
| 3 Light only | Light reaches a dry plant and it does not grow |
| 4 Water only | Wet plants in the dark do not grow |
| 5 Ripen | Hand mirror and water ripen all three |
| 6 Pick | Fifteen tomatoes are in the bag |
| 7 Sell | Money equals the price of every tomato, plus the first village order |
| 8 Buy | The mounted mirror costs its price and comes down in the lift |
| 9 Place | It stands in the shaft, is aimed by mouse, and lights a plant |
| 10 Move | F picks the mount up at no cost, it stands elsewhere, F again, then back in the shaft and aimed |
| 11 Unattended | Fruit ripens while the player is elsewhere |
| 12 Save | Esc pauses, Resume gives the controls back, "Save and go to main menu" and Continue work: every compared line, the growth and the player's place are the same |
| 13 Shop | Only released items are on sale or named |
| 14 Letters | Opening the board and switching letters never freezes the picture for half a second |
| 15 Walk | The can is filled at the pool, then a round of the farm and lookout without sticking, falling or the camera entering rock |
| End | The window is closed the way Alt+F4 does. A second start presses Continue: every compared line and the player's place are back. It then leaves by "Save and quit to desktop", and a third start compares again. The user's damaged save pair (Saved/UserSave_2352) must be read from its whole older copy |

Other runs of the same harness: `-DNIHarvest=1` (a slow learner's first harvest, timed), `-DNIHarvest=2` (watering clicks, sloppy aim,
what the screen says, soil after five minutes), `-DNILineTest` (role 3's belt line by key input, Art/factory/LINE_TEST.md).

Not covered: sound, how aiming feels, running, jumping, the bag, gamepads, other resolutions, hopper, belts, solar and splitter.

## Results

| Date | Build | Quality | Result | Notes |
|---|---|---|---|---|
| 14 Dec 2026, 22:25 | Editor, greybox | Epic | Failed, stopped in the last step | One of three plants ripened (test watered in circles); can level lost on reload (save bug, fixed) |
| 14 Dec 2026, 22:59 | Editor, first sculpted cave | Epic | Failed in steps 5, 6, 7 and 13 | 5 to 7 were limits in the test; 13 was one snag on the lookout ramp at (485, 1142). Everything else passed, save and reload included |
| 14 Dec 2026, 23:56 | First Beta 1 package (not released) | High | Steps 1 to 10 passed, then stopped on purpose | Proved the package starts and plays; F pick-up of the mount passed. It still lost the bag on window close, so it never went out |
| 15 Dec 2026, 00:18 | Editor, Beta 1 code, `-DNIHarvest=1` | High | Passed | One 0.1 s click soaks a spot; first ripe 41 s after planting, all three 118 s, 60 coins at 138 s, none dried |
| 15 Dec 2026, 00:21 | Editor, Beta 1 code | High | Passed, all 15 and the close and quit starts | Window close and quit to desktop both bring back all 17 lines; the user's damaged save reads from the good copy |
| 15 Dec 2026, 00:28 | **Builds/Beta 1** package | High | Passed, all 15 and the close and quit starts | Same as above, on the files that were released |

## Checklist for a person

Play a Shipping build with sound, on a normal monitor, without being told what to do. About ten minutes. Write down the first answer.

**First minute**
- [ ] Does the mouse work straight away, without clicking?
- [ ] What did you look at first? Did you know where to go?
- [ ] Did you work out the hand mirror without help? How long did it take?

**Does aiming feel precise?**
- [ ] Put the light on one plant and hold it there. Easy, fiddly or annoying?
- [ ] Does the light go the way your hand goes, every time?
- [ ] Did the view ever move when you did not want it to?
- [ ] Did you find the right mouse button for aiming slowly? Did you need it?
- [ ] Any lag, jumps or jitter?

**Is it clear which plants are lit?**
- [ ] Without moving, say which plants are growing now. Were you right?
- [ ] Could you tell when a plant stopped growing?
- [ ] Could you tell a thirsty plant from one that needs light?
- [ ] Did you know when a tomato was ready, and how to pick it?

**Is the dark readable?**
- [ ] Walk the whole cave with the light off the bed. Did you bump into anything you could not see?
- [ ] Is the dark moody, or just hard to see?
- [ ] Repeat on Low quality. Can you still follow the beam in the air?

**Does it look like a cave?**
- [ ] Describe the place in one sentence. Did you say "cave"?
- [ ] Does it look like someone's working farm?
- [ ] Anything floating, stretched, repeated or see-through?
- [ ] Look up at the opening. Does it feel like daylight from outside?

**Do you want the next room?**
- [ ] Was the first ripe tomato satisfying? Was the wait too long, too short or right?
- [ ] When did you first feel bored?
- [ ] Do you want to keep playing? What do you hope is in the next room?
