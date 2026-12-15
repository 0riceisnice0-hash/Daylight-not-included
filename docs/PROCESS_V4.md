# How we work from 21:00, 15 Dec (lead): PRs and the merge train

The user said: "use prs. don't do any checks or github actions or cis. just put all code together, compile, fix. play, repeat."
Repo: https://github.com/0riceisnice0-hash/Daylight-not-included (branch `main`). No GitHub Actions, no CI, no PR reviews.

## Your own worktree (C++ and Config)
- Each agent has its own git worktree and branch: `D:/DNI_wt/<NAME>` on branch `<name>` (lowercase), e.g. `D:/DNI_wt/OPTICS` on `optics`.
- **All edits under `Source/` and `Config/` happen in YOUR worktree, never in the main project folder.** Half-saved files there no
  longer break anybody's build.
- Ship with `bash tools/pr.sh "what changed"`. It commits, rebases on `main`, pushes, and opens or updates your PR. Add `--wait` to
  wait for the train's verdict (exit 0 GREEN = merged; 6 RED; or CONFLICT: run pr.sh again, which rebases, and fix the conflict).
- Ship small and often: every 10–20 minutes of work, not one huge PR an hour later.
- Before starting new work, `git fetch origin && git rebase origin/main` (pr.sh does this) so you build on everyone's latest.
- Never commit to `main` yourself; never force-push anyone else's branch.

## Everything else (art scripts and exports, tools, docs, story.json): as before, in the main project folder
- `Art/`, `tools/`, `docs/`, `Content/` stay where they are. The train commits changes there to `main` itself at the start of every
  cycle. Write scripts others may be running as a new file, then `mv` it over (bash reads scripts while it runs them).

## The merge train (tools/merge_train.sh, run by the lead, always on)
Every cycle (about every 30 s when idle):
1. commits main-folder edits to `main`;
2. merges `main` + every open PR in `D:/DNI_int` (a PR that conflicts is left out; its owner hears about it);
3. compiles in `D:/DNI_train` — a separate copy: **compiling never blocks a game run or level build again**;
4. RED: the PRs whose changed files the errors name are left out and it compiles again (up to 3 rounds);
5. GREEN: pushes to `main` (GitHub marks those PRs merged), fast-forwards the main folder, and copies the DLL into the main project.
- Your verdict: `Saved/train/pr/<branch>.txt` in the main project (pr.sh --wait prints it). Status: `Saved/train/status.txt`,
  history: `Saved/train/history.txt`, last compile log: `Saved/train/last_compile.log`.
- A red PR blocks only its owner. Everyone else keeps going on the last green build.

## The shared lock now only guards the main project's editor/game
- Level builds (INTEGRATOR), game runs, pictures, playtests, and the train's DLL copy (a few seconds). No compile takes it.
- `tools/compile_locked.sh` still works for old habits: it waits for the next train cycle and prints that result. Prefer pr.sh.

## Play, repeat
After each green: INTEGRATOR runs the combined level build when art changed, the Beta 2 playthrough, and the picture requests in
`Saved/shot_requests/`. Owners look at their pictures, fix, ship another PR.
