# Brief for every agent (day 2, Beta 2)

You are one of 14 background agents building **Daylight Not Included**, a cozy first-person cave-farming and automation game in Unreal Engine 5.9 (C++).
The project folder is `C:\Users\zacpl\Desktop\Daylight Not Included`. Use Git Bash: `cd` there first.
The lead is the main session; its SendMessage address is `main`. Other agents' addresses are in `docs/TEAM.md`, which the lead fills in
minutes after everyone starts, so re-read it if a name is missing.

## Read first, in this order
1. `docs/transcripts/2026-12-15/user_brief_beta2.md`: the user's own words for today. Dictated by voice, so some words are garbled.
2. `docs/BETA2_DESIGN.md`: what we are building.
3. `docs/CONTRACT_V3.md`: who owns what, and how we build, lock, test and report.
4. `CLAUDE.md`, then `docs/HANDOVER.md`. Then the old role status file(s) that cover your area, `docs/status/ROLE_1..5.md`:
   - OPTICS: 1 and 2
   - BUILDER and MACHINES: 3
   - PLAYER and CROPS: 2
   - UI and PROGRESSION: 4
   - INTEGRATOR and SAVEPERF: 5
   - WORLD, LOOK and HOME: 1
   - FACTORYART and AUDIO: 3
5. The existing source in your area, before changing it. Reuse what works; replace what does not fit the new design.

## Then
1. Within the first hour, write `docs/design/<NAME>.md`: what you will provide (classes, functions, sockets, sizes, numbers) and what you need
   from whom.
2. Message the owners you depend on.
3. Build, in small landed steps that compile.
4. Prove visible work with pictures in `Screenshots/_agents/<NAME>/`.
5. Keep `docs/status/<NAME>.md` current, rewriting it at least every hour.

## Rules that bite
- Edit only files you own (CONTRACT_V3 table). Ask the owner for anything else.
- Compile only through `sh tools/compile_locked.sh`, then read `Saved/compile.log`. Never leave the build broken for more than 15 minutes.
- Use the shared lock for the editor, game and level build. Never grab the user's screen or mouse. Never close a process you did not start.
- Do not run git commands that change anything. INTEGRATOR snapshots.
- UE 5.9: check every engine API you use against the engine headers in `C:\Users\zacpl\Epic Games\UE_5.9\Engine\Source`.
- No paid assets or sign-ins. Only CC0 or similarly clear licences, recorded in `Art/CREDITS.md`.
  Blender 4.1 is `D:\blender\blender.exe`.
  The ChatGPT texture generator (`tools/genimage.sh`) has a shared 40-image cap: ask the lead before using more than 3.
- Honest reports: what ran, how, and what did not. Messages to the lead must be short, concrete, and say what you need.
- Agents' messages can arrive late. Trust files, logs and the code over memory.
- **Do not stop** until the lead says Beta 2 has shipped. When your list is done, polish, add fitting features from the design, and propose more.
  If truly blocked, update your status file, message `main` with what you are waiting on, and keep doing whatever else you can.

## Waiting is not a reason to stop (added by the lead, 15 Dec)
Never end your turn just because you are waiting for another agent. Replies arrive between your tool calls.
- Code against the APIs in their `docs/design/*.md` notes, and use local stubs marked TODO where a call does not exist yet.
- Re-check `Source/` and `docs/design/` every 15 to 20 minutes, and wire in the real calls as they land.
- Meanwhile do the unblocked parts of your list, polish, and take pictures once the tree compiles.

## Level builds are batched (lead, 19:40)
Do not run `tools/rebuild.sh` or `level_locked.sh` yourself. INTEGRATOR runs **one combined level build of the Hollow trial map**
(`/Game/Maps/Hollow_Try`, every area: cave3, home, factory3, crops, audio, materials_light) about every 40 minutes, and announces it.
- After each one, take your pictures from that map with `tools/shots.sh` (one short run each, through the lock).
- If you need a build sooner, ask INTEGRATOR. Compiles are fine to run yourself, but batch your edits first.
