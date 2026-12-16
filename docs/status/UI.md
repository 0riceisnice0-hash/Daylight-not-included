# UI status (agent UI, Beta 2) - updated ~19:50
Interface note: docs/design/UI.md. Nothing below has been seen in a picture yet; screenshots go to Screenshots/_agents/UI/.

## In Source, written this session, compile pending (the tree is red from BUILDER's DNIHopper/DNICrate `Body` member clash, not from UI)
- Warm restyle: DNIUIStyle palette (dark brown, honey, cream, moss), rounded plates instead of steel textures, Barlow Bold replaces the stencil font. Old names (SteelDark etc.) kept so all old screens recolour.
- ADNIHUD: SetAimHud, SetGhostReadout, SetPrompt, SetHoldProgress, NotifyBig, NotifyProgress, OpenBuildMenu (B toggle), OpenPause, OpenControls, console `DNI.Screen build|pause|controls|...`.
- HUD layer: goals panel "TO DO" (up to 3 rows; row data from GetGoal until PROGRESSION's GetGoals lands), centre prompt with key cap, hold-E bar, ghost cost readout (green/orange/red), aim-mode panel (title, target cell, Arrives %, distance, fed count, key hints) plus canvas reticle and rings on fed targets, big toast, progress pill, bigger hotbar.
- Screens: SDNIBuildMenu (category tabs, tiles, "what it does" card with price and lock), SDNIPause, SDNIControls (table copied from docs/design/PLAYER.md), main menu (title "Daylight Not Included", dark-warm wash), customise "Your farmer" (arrows plus names, swatches for colour rows), old Beta 1 farms shown with SAVEPERF's kind message.
## Next
Compile and fix; pictures of every screen; shop Upgrades tab (needs PROGRESSION's UDNIUpgrades); tutorial card (needs GetTutorialPrompt); order board restyle; settings menu new sliders (SAVEPERF names in docs/design/SAVEPERF.md); menu stage light levels; farmer body in first person.
## Waiting on
PROGRESSION: GetGoals / GetTutorialPrompt / UDNIUpgrades. BUILDER: FDNIBuildOffer Name/Blurb/Icon, then call SetGhostReadout. OPTICS: SetAimHud. PLAYER: SetPrompt, OpenBuildMenu/OpenPause calls, GetBindings.

## Added after 19:15
- Goals panel and tutorial card now read PROGRESSION's GetGoals / GetTutorialPrompt / GetTutorialKey.
- SDNIUpgrades screen (UDNIUpgrades::GetList/Buy), reached from the Lift's "Upgrades" button; `DNI.Screen upgrades`.
- Toasts: "Order done!" and reputation level as big toasts; UI sounds (UI.Open/Close/Notify) via AUDIO.
- Icons: loads /Game/UI/T_Icon_<id>, else FACTORYART's PNG from Art/export/factory3/icons (INTEGRATOR imports them at next level build).
- INTEGRATOR reported my last files compiled without errors in their latest log (not seen by me directly).
## Not done / unverified
No in-engine pictures yet (tree was red from others' files all hour; no screenshots in Screenshots/_agents/UI). Order board screen still shows one order (PROGRESSION has GetOpenOrders, up to 3). Settings menu new sliders (SAVEPERF) not added. Aim panel, ghost readout, prompt wait for OPTICS/BUILDER/PLAYER to push. Build menu still reads DNIItems for name/blurb (switch to FDNIBuildOffer Name/Blurb/Icon when BUILDER lands). Menu stage light levels and the farmer first-person body untouched. Controls table is hard-coded from PLAYER.md.

## Added ~20:30 (coordinator's list), in Source, compile not confirmed by me
- Answered PLAYER on the farmer body; added UDNIFarmerBody::SetHeadHiddenFromOwner. No jog/crouch clips yet.
- Notice board lists all open orders (GetOpenOrders), per-crop lines, "Fete: 20 of 60" text, reward "+N coins, +N reputation", rush countdown.
- Settings: master/music/sfx/ambience volume, aim precision, field of view rows (SAVEPERF API). Fixed the `Always` capture error INTEGRATOR reported.
- UI.Click/UI.Hover on text buttons and menu entries; UI.Buy/UI.Error on upgrades and build menu.
- Achievement toast (OnAchievement) and "Saved" toast on every save including autosave.
- Pictures still pending (need green_build.sh).

## STATE AT MIDNIGHT STOP (16 Dec, for a fresh agent)
All my C++ is merged into main (last PR #71, green). Nothing uncommitted in D:/DNI_wt/UI.
Built and merged, but never seen after the 21:09 picture batch: journal (Stats / Achievements via IsAchieved / Letters; J), photo mode (F12 hides HUD; PLAYER added free-cam), `DNI.Screen smoke|journal|photo|build|upgrades|pause|controls|...`, notice board with Today's board and countdown, tutorial card moved to top centre, warm settings panel, warm shop and board colours, menu stage lights dimmed and warmed, Jog/Crouch clips (baked in Content/Story/FarmerMotion.bin; DNIFarmerBody scales jog phase by speed; PLAYER calls SetIdle).
Pictures seen (21:09): HUD, build menu, shop, upgrades, board, pause all read warm and clean. NOT yet seen after fixes: main menu, customise ("Your farmer"), journal, settings, controls, bag, aim panel, ghost readout, prompt.
Next steps: 1) INTEGRATOR runs Saved/shot_requests/UI.txt; look at every picture critically and fix. 2) Check goal panel vs tutorial card overlap top-left at narrow widths. 3) Build menu: use FDNIBuildOffer Name/Blurb/Icon if BUILDER added them. 4) Confirm SetAimHud (OPTICS), SetGhostReadout (BUILDER), SetPrompt (PLAYER) actually feed the HUD in a picture. 5) Menu stage light tuning. 6) Crouch_Jog authored speed (190) is a guess. 7) Controls screen table is hard-coded from docs/design/PLAYER.md; switch to PLAYER's GetBindings.
