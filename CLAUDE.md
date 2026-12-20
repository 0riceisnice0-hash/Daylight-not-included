# Daylight Not Included: start here

> **20 Dec 2026: THE GAME PIVOTED TO A REAL NORWEGIAN VALLEY (Rjukan terrain, ridge mirrors beaming daylight into a shaded town).**
> The cave is RETIRED: do not polish it. Read `docs/VALLEY_PLAN.md` and the user's brief `docs/transcripts/2026-12-20/user_brief_valley.md`
> first. Work happens on branch `valley`, map `/Game/Maps/Valley`, own save folder. The cave text below is history.

A stylised first-person cave-farming and factory game for Steam, in Unreal Engine 5.9 (C++). You farm tomatoes under a village using
sunlight from one crack, bounced with mirrors, then automate with solar-powered belts. The user is the game's owner and director.

**A new session must first read `docs/HANDOVER.md`** (end of day 2), then `docs/PROCESS_V5.md` (fast loop: snap.sh, land.sh, fetch_asset.py; the merge train is retired), then `docs/status/<NAME>.md` for each area.
Day 1 background: `docs/HANDOVER_DAY1.md`, `docs/FEEDBACK_BETA1.md`, `docs/PLAN_BETA2.md`.
`docs/transcripts/2026-12-14/conversation_readable.md` has everything the user said on day 1 in their own words.

## How the user likes to work
- Wants to play early and often: hand over beta builds while work continues in the background. More feedback beats waiting for polish.
- Builds go in `Builds\Beta N\` (standalone, with README.txt). Keep `Builds\Old demo v1 (exactly as first played).bat` and `Archive/v1` untouched.
- Milestone pictures go in `Screenshots\NN - name\` so they can watch progress.
- Plain, honest reporting: say what was tested and how, what was not, and never claim something ran or was played if it did not.
  "Scripted player with real key and mouse input" is not "a person played it".
- They dictate messages by voice, so words can be garbled ("Project Smith" = produce lift, "stag lights" = stalactites, "Ash" = Astra).
  Ask when unsure.
- Don't make test windows grab their screen or mouse. Never close their running game. Rendering tests wait while they play (`tools/user_playing.sh`).
- Uses ChatGPT image generation through the Codex CLI for textures (`tools/genimage.sh`, `docs/IMAGEGEN.md`); 40-image cap.
- Uses an outside artist, Astra, for the farmer. `Art/character_astra` is Astra's: read it, never edit it.
- Use they/them for the user. Their email and personal details stay private; never send them to outside services.

## The team (day 1 set-up)
One lead (the main session: integrates, decides, owns `Source/DNI/Core`, prices and the plan) and five background subagents with fixed
ownership. Their full brief and rules are in `docs/CONTRACT_V2.md`. On a new day the old agents are gone: start fresh agents with the same
roles, give each its `docs/status/ROLE_N.md` and the contract, and new addresses. Only role 5 runs the editor, builds levels and packages.
| Role | Area |
|---|---|
| 1 | Cave, rock, lighting, beam visuals, sun and glare, reflections (`Art/cave*`, `Optics/DNIBeamVisuals`, `Optics/DNILightingRig`, `tools/materials_light.py`) |
| 2 | Player, tools, crops, light solver, mirrors (`Player/` except HUD, `Crops/`, `Optics/` solver) |
| 3 | Building, factory, lift, build menu logic (`Factory/`, `Art/factory`) |
| 4 | Farmer, UI, menus, HUD, story (`Story/`, `Player/DNIHUD`, settings menu, `Art/character`, `Content/Story/story.json`) |
| 5 | Integration, saves, tests, performance, packaging (`Save/`, `Testing/`, `Settings/`, `Config/`, `tools/`) |

## Toolchain and commands
- Engine `C:\Users\zacpl\Epic Games\UE_5.9`. MSVC in `D:\VSBuildTools`. Blender 4.1 `D:\blender\blender.exe`. Python 3.12, ffmpeg, node.
- PC: Ryzen 7 2700X, RTX 4060 Ti 8 GB, 32 GB RAM, 4K desktop (the user plays at 1920x1080 / High). Memory gets tight when the game,
  a compile and Blender run together.
- One shared lock (`Saved/.ue_lock`) for compile, level build, tests and packaging: `tools/lock.sh`. Compile: `sh tools/compile_locked.sh`.
  Level build: `tools/build_level.py` via `tools/rebuild.sh`. Tests: `tools/playtest.sh`, `tools/selftest.sh`, `tools/shots.sh`, `tools/bench.sh`.
  Package and release: `tools/package.bat`, `tools/beta.sh`. Ask role 5's status file for details.
- While the user's game runs from an editor copy, Live Coding blocks editor compiles. Packaged builds avoid that.
- Git (from 15 Dec 21:00): GitHub `0riceisnice0-hash/Daylight-not-included`, branch `main`, PRs only, no CI/Actions/reviews.
  Agents work in worktrees `D:/DNI_wt/<NAME>` and ship with `tools/pr.sh`; the lead runs the merge train `tools/merge_train.sh`
  (compiles in D:/DNI_train, publishes the DLL via `tools/train_publish.sh`). Full rules: **docs/PROCESS_V4.md** (this replaces the
  old compile_locked flow). Day 2 team (14 areas): docs/TEAM.md, docs/status/<NAME>.md, docs/design/<NAME>.md.
