# Role 4: character, UI and story. State at end of day, 15 Dec, about 01:00

Area: Source/DNI/Story/, Player/DNIHUD.*, Settings/SDNISettingsMenu.*, Art/character, Art/export/character, Content/Story, Content/Fonts.
Art/character_astra is read only. Compiles go through role 5 (sh tools/compile_locked.sh); only role 5 runs the editor, the level build and the game.
Nothing half-done is in Source.

## Farmer (Astra's Carved farmer)
- **Steps 1 and 2 are in Beta 1.** The parts come from Art/export/character/farmer: 34 FBX, 16 atlases packed by Art/character/farmer_carved.py, and a manifest.
  - They import to /Game/Character/Farmer through Art/character/ue_character.py: material M_Farmer, instances MI_F_<atlas>_<slot>.
  - The clips are in Content/Story/FarmerMotion.bin, made by Art/character/farmer_motion.py (CLIPS list at the top).
  - Code: Story/DNIFarmerMotion.* (reader), Story/DNIFarmerBody.* (UDNIFarmerBody, the reusable body), Story/DNIFarmer.* (menu actor: wave, fidgets, reactions), Story/DNIFarmerArms.* (first-person arms).
  - The import deletes old SM_F_* farmer meshes, and the code only loads farmer parts from /Game/Character/Farmer.
  - Art/character/farmer.py refuses to run: the user rejected those sculpts.
  - Console command DNI.Look <Option> <n> | Turn <deg> changes the dressing-room farmer, for pictures.
- **Beta 1.1 colour round 1 compiled and imported at 00:45. Nobody has seen it in a picture yet.**
  - Menu lights: key 450 lm, rim 380. Camera further back and higher. This was docs/pending/landed/farmer_menu_frame.patch.
  - Default skin "Sand" is now Astra's D78C60.
  - M_Farmer: occlusion 0.85, grime 0.6.
  - Role 5 queued pictures for after the user's game: dressing room farmer_01-16, can_level_carry, can_level_pour, play_pouring. They go to Saved/Shots_round_<time>.
  - Compare them with Art/character_astra/Rig/Review/Carved_Review.jpg. Iterate until he matches. The user found the dressing room "extremely bright".
- **Pour hand:** while pouring, the hand floats above the can handle (Saved/Shots_play/play_pouring.png). Not fixed.
  - The hand is locked to CanGrip, which sits at the handle top (the CanPivot origin, 35 cm above the can mesh origin), so carrying and pouring should match.
  - A Blender rebuild agrees: docs/pending/farmer_work/pour*.png, pour.py.
  - The two level pictures tell which it is. If the hand floats while carrying too, fix HoldPoint[Grip] in DNIFarmerArms.cpp. If only while pouring, trace what moves it in DNICharacter::UpdatePouring and the arms code.
- **Missing dither:** the import warns that /Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA was not found. M_Farmer is masked but has no opacity mask, so SetFade does nothing yet. Needed for step 3: find the 5.9 path or write the dither in a Custom node.
- **Jog:** not done. Astra's jog is made for 290 cm/s with a 174 cm stride; the game runs at 450. Drive the phase from distance travelled and find the best-looking compromise. Add Jog and the carry and tool clips to CLIPS in farmer_motion.py.
- **Step 3, the body in mirrors and in first person.**
  - UDNIFarmerBody goes on the pawn and is created by role 2 beside Arms, with parts tagged "FarmerBody".
  - Material Fade, 1 = solid. FirstPersonPrimitiveType = WorldSpaceRepresentation.
  - Hide it and stop it when DNIReflections::WantsPlayerBody(World) is false (role 1).
  - Role 2 adds GetHeldToolMesh, GetHeldToolGrip and GetAimDirection; the body holds copies of the tools at Socket_R.
  - New from FEEDBACK_BETA1: the player wants to see feet and body when looking down. Same body:
    - visible to the owner;
    - head, hair, hat and whiskers hidden for the owner only (SetOwnerNoSee, still seen in mirrors);
    - placed so the camera sits at the eyes;
    - arms hidden for the owner while the first-person arms show, so there are no double arms;
    - the jog and idle clips play from movement.
- Work files: docs/pending/farmer_step1 (the installed staging, orig copies, installer), docs/pending/farmer_work (Blender checks and scripts, contact sheets).

## UI patches waiting, in this order
1. docs/pending/ui_beta2.patch: build menu (SDNIBuildMenu), story goals "build" and splitter.
   - It applies cleanly, and every name matches role 3's compiled code.
   - Role 5 said: hold it until Beta 1.1 is released, then it goes in first.
2. docs/pending/ui_newcave.patch: bridge and ledge removals, river wording. Goes in with the new cave, after role 3's factory_newcave.
- Landed: ui_glare, ui_note, farmer_menu_frame (in docs/pending/landed).
- Working trees: docs/pending/ui_work.
- If a farmer change touches the same files (DNIHUD.cpp, SDNIScreens.*), dry-run first: patch --binary -p1 --dry-run.

## Beta 1.1 items from docs/FEEDBACK_BETA1.md (mine)
- **#4 customisation screen:** title "Your farmer" instead of "Who bought the cave?".
  - Redesign the panel (SDNICustomise in Story/SDNIScreens.cpp): cleaner, bigger, easier to read, with the farmer as the star. The user called it "horrendous".
  - Not started. Ideas: a narrow panel on the left with large type, one row per option showing the chosen name and arrows, and colour swatches only for colour rows.
  - Make it one change per picture round with role 5.
- **#9 order counter, with role 3:** "{0} of {1} sent" (SDNIHudLayer.cpp, SDNIShop.cpp, SDNIScreens.cpp) shows UDNIStorySubsystem::GetOrderProgress.
  - That is the count of Sold.<Item> minus OrderBase, clamped to the order. It counts only the current order, and each order starts again from what is left over.
  - The fete order is the 4th (60); the earlier ones were 10, 20 and 30. So "10 of 60" after about 70 sent in total is most likely right but unclear.
  - Not confirmed. The user's Beta 1 save is Builds/Beta 1/DaylightNotIncluded/Saved/SaveGames/Farm1.dni. Read only, never touch it: copy it first.
  - Next: read its Sold.Tomato and Orders.Done counters and OrderBase, or ask role 3 to add a log line.
  - Likely fix: wording such as "Fete order: 10 of 60". The board shows finished orders; a short "Order done!" toast when one completes. Role 3 checks the counter itself.
- **#7 texts for role 2:** "Regrowing" icon label and a "Dig up" prompt (hold E, returns its seed). Not written yet. Ask role 2 where the strings live and which keys.

## Village yard (Beta 3)
Words only, in docs/PLAN_BETA2.md: a stair tunnel up to a small village yard, with daylight, the crack seen from above, a stall and the top of the lift.
No sketch file exists. The art request for villagers is held by the lead.

## Next steps, in order
1. Look at role 5's round 1 pictures. Adjust lights and colours, one change per round, until the farmer matches Astra's sheet.
2. Fix the pour hand from the two level pictures.
3. Customisation panel redesign and the "Your farmer" title (Beta 1.1).
4. Order counter with role 3. Regrow and dig-up texts for role 2.
5. After 1.1 is released: land ui_beta2 when role 5 says so.
6. Beta 2: step 3, the body in mirrors and in first person, with the dither and the jog.
