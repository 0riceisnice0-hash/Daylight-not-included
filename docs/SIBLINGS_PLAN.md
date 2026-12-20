# Two people, one patch of sun: plan (lead, 20 Dec 23:50)

Brief (verbatim): `docs/transcripts/2026-12-20/user_brief_siblings.md`. It supersedes the snowy look, the single character and the
two-look comparison of `user_brief_valley.md`. Everything else in VALLEY_PLAN (branch `valley`, own saves, no hosted CI, local
workflow, never close the user's game, never touch cave builds / Archive/v1 / Art/character_astra / the user's saves) still holds.

## State at 23:45 (checked by the lead)
- Branch `valley`, head 89affbc. **The lead compiled it at 23:44: Result: Succeeded** (Saved/lead_verify_compile.log).
  The interrupted land's compile had in fact finished (land_compile.log "Succeeded"); its land_history line is missing because the shell died.
- Leftover processes from the stopped agents (FARM playtest 26989, CRITIC shots 31602/31615, the land compile 32021) had all exited by
  23:42; no UE/compile process was running. Their locks (.ue_lock, .land_lock, run slots 1-3) all had dead owners: the lead removed them.
- Map /Game/Maps/Valley built 23:35 (179 MB), painted landscape. No packaged valley build. Raw terrain files in git history: NOT rewritten.

## Team (same five agents, resumed; roles re-cut to the brief)
| Agent | Role | Owns |
|---|---|---|
| TERRAIN (af42a0acd4a03389d) | terrain + art | map build, layout, weights, far ring, cable car, AND (from ENVART) Art/valley/env/*, Source/DNI/Valley/DNIValleyLook/House/Forest, M_V_* materials. Yard + mirror station dressing, river, spotting scope mesh |
| ENVART agent (a91cd108ae2e8ff0b), now **SIBLINGS** | characters, switching, radio, saves | new Source/DNI/Siblings/*, the two characters, switch camera, radio lines, first-person hands, save/continue of both (takes Save/ valley parts from FARM) |
| OPTICS (a35fe0d82d4a7ef80) | optics | solver, collector, control, target marker + landing readout, sun path (the authority), patch = credit |
| FARM (a750a62f7becf110c) | farm + progression | beds, growth rules, yard sell point, economy, factory pieces, the scripted first-run route on Valley |
| CRITIC (a783b66e932e2dde2) | independent critic | blunt notes in docs/valley/critic, scorecard; never fixes, never signs off |
| Lead | integrate, decide, ACCEPTANCE | docs/valley/ACCEPTANCE.md, final runs, launcher, package |

## Fixed decisions (lead)
- **Map for every acceptance test: /Game/Maps/Valley.** A result on Template_Default or any other map is labelled "TEST MAP" and never counts.
- **Fictional summer valley.** Green grass and rock, no snow anywhere (terrain paint rules, roofs, tree materials). Green conifers and
  birches planted ON the ground. A river (the real line from OSM). Daylight, not night: the town is in deep *shade*, lit by sky.
- **Sun path (fictional):** low arc, south-east to south-west, peak elevation about 12-14 deg. TERRAIN found the square stays shaded even
  at 20 deg and the ridge terrace is lit down to ~7 deg, so terrain does the shading. OPTICS owns the sun direction (GetSunDirection is
  the one authority); the look actor reads it, not the other way round.
- **Sun drift:** the sun moves slowly in play. Tutorial window: once aimed, the patch stays on the bed for at least ~3 minutes of play
  (long enough to switch back, watch growth and pick). After that the patch walks off over minutes, the cue to switch up and re-aim.
  Tracking is a later purchase. Switching never moves time.
- **First run order:** new game in the yard (farmer) -> water the bed -> mark the target -> radio the ridge -> switch -> aim with the target
  marker and landing readout -> switch back -> stand in the light on the bed -> tomato grows and is picked -> sold at the yard's sell point.
  No hand mirror needed in this run. The bed must be in direct line of sight of the collector.
- **Characters (working names, easy to change):** Ingrid runs the plot below; her brother Tor got the old mirror station running.
  Small, funny radio lines ("Can you move the sun left?" "Your left or mine?"). Asking never moves the mirror.
- **Switch:** one action. The first switch shows the distance (a short camera move between them, about 4 s, skippable); later switches
  are fast (well under 1 s). Each keeps position, view and held item. The one not controlled stands still and does nothing.
  One shared farm, wallet and world. Switching itself never fast-forwards or rewards.
- **Co-op: not in this build.** No button, no menu entry. Keep both roles as ordinary possessable characters so it can come later.
- **Hands:** the user wants to see their hands and the crops in the shaded yard. Show the first-person hands (believable grip, clean).
- **Pictures are allowed** (the brief asks for clips and stills). Still no blind sleeping: use background runs and do other work.

## Milestones, in order
1. **Blocker (OPTICS + TERRAIN + FARM).** On Valley: collector at the terrace lip with a clear outgoing ray to the yard; checked with real
   incoming and outgoing rays, mount height, line of sight on the real terrain (beams still hit terrain). A planted bed in the yard, in
   sight of the collector. Sell point inside the yard. A test on Valley shows: patch on bed -> those plants get credit; patch moved off ->
   credit stops; back on -> credit returns; the patch's drawn spot matches which plants get credit; wet+unlit = no growth;
   lit+dry = no growth; lit+wet = grows.
2. **Switching (SIBLINGS).** Two characters, switch, radio, target marker hand-off, save and continue from each (both positions + mirror angle).
3. **Summer look (TERRAIN).** No snow, green slopes, trees in the ground, river, finished yard and mirror station, spotting scope, no glare disc.
4. **First run scripted on Valley (FARM route + SIBLINGS switch), then CRITIC, then the lead's acceptance run.** Uncut clip from the
   yard (switch up, aim, switch back, same patch lands), player-height stills at both places. Then `Builds\Valley Preview`.
5. **Automation on Valley:** a newly grown tomato harvested, conveyed (flat -> ramp -> flat), sold, no debug money, no hand-loading.

## Launchers
- `Builds\Play Valley (team build).bat`: new, opens /Game/Maps/Valley from the run copy. The cave launcher is untouched.
- `Builds\Valley Preview\`: packaged, only after milestone 4 passes.
