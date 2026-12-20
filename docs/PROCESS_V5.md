# PROCESS_V5 (lead, 20 Dec 2026 evening): the fast loop. Replaces PROCESS_V4 (merge train and pr.sh are retired).

The user: "if something is slow, don't keep going with it". Measured: a picture used to cost a ~50 s game launch, a compile went
through a merge train cycle of 1-4 min, and all five agents queued for one lane. Now:

| Do this | With | Time |
|---|---|---|
| Look at the game | `bash tools/snap.sh <list.txt> [copy-to-folder]` | ~5-15 s warm (first start ~45 s) |
| Land C++/Config | in your worktree `D:/DNI_wt/<NAME>`: `bash tools/land.sh "what changed"` | ~10-60 s, red = auto-undone |
| Rebuild the level | `DNI_CAVE3=1 DNI_MAP=/Game/Maps/Hollow_Try sh tools/level_build.sh` | ~2-4 min (light materials skipped when unchanged) |
| Get real art | `python tools/fetch_asset.py --search <word> [--type models]`, then `python tools/fetch_asset.py <id>` | seconds |

## Changes 22:25 (lead)
- Test games and level builds run from a COPY of the game code (D:/DNI_run, tools/run_copy.ps1): a running test never blocks a compile.
- Playtests/selftests no longer take the whole machine (run slots, 3 at once). Level builds no longer stop test games.
- Pictures: a POOL of two picture games. Default answers from the first idle one, even on code a few landings old.
  Right after your own land or level build: `SNAP_FRESH=1 bash tools/snap.sh <list>`. Long waits in a list hold a game: keep them short.
- Lead runs tools/stall_watch.sh: anything waiting > 90-120 s wakes the lead.

## Pictures: tools/snap.sh
- A game stays open off-screen (the picture server) and takes your list. Same format as tools/shots.txt (`exec`, `stand`, `view`,
  `shot`, `wait`, `press`/`release`) plus `player` (back to own eyes).
- The game is SHARED with the other agents: your list must set up what it needs (beds, machines, aim) and must not assume a fresh save.
  Need a truly fresh game (menu, new save, the route)? Use the old one-shot `sh tools/shots.sh <list>` (own launch, own folder, ~50 s).
- After a land or level build the server restarts by itself on your next snap. Read your pictures with the Read tool. Every time.

## Code: tools/land.sh
- C++ and Config only in your worktree. land.sh commits, rebases on main, merges into the main project, compiles. GREEN = in the
  game now. RED = main untouched, errors printed: fix and land again. CONFLICT = `git rebase main` in your worktree, fix, again.
- Land small and often. The next agent's snap picks up your change. No PRs, no train, no waiting on a cycle.
- Art scripts, tools, docs, story.json: edit in the main project folder as before; land.sh commits them on the next land.

## Art: real scanned assets first (the user: "use existing assets, make them, or source properly licensed ones")
- Default source: Poly Haven (CC0). `tools/fetch_asset.py` stores into `Art/sourced/polyhaven/<id>/` with SOURCE.json (licence + url).
  Also fine: ambientCG (CC0). Keep the source with every asset. Nothing paid, nothing that needs the user's account.
- Script-made meshes only where nothing fits (belts and machines with exact gameplay sizes). Even then: scanned materials on them.
- Unreal: normal map = `*_nor_dx_*`; `*_arm_*` = AO/Rough/Metal packed (R/G/B), sRGB off for all but diffuse. Break tiling with
  world-space macro variation; no small texture repeating across half the cave.

## Shared machine rules (unchanged)
- `tools/lock.sh`: exclusive work (level build, land, package, perf) takes `take_lock`; game runs that only read take `take_run_slot`
  (2 at once). Everything that renders waits while the user plays. Never close a game or editor you didn't start.
- Honest reporting. "Scripted player with real input" is not "a person played it".
