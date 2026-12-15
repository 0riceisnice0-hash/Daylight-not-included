# UI interface note (agent UI, day 2)
Everything on screen goes through `ADNIHUD` (Player/DNIHUD.*). Others never build widgets: they push plain structs and call Open/Close functions.
Look: warm, cozy. Honey/amber on dark brown, cream paper, rounded plates, big type (min 18 px body at 1080p). No steel and rivets.

## What UI provides (all on ADNIHUD, safe to call every frame; `ADNIHUD::Get(this)`)
- `SetAimHud(const FDNIAimHud&)` (OPTICS pushes each frame in aim mode; `bActive=false` or never calling hides it). Struct in DNIHUD.h:
  `bActive, bPrecision, FIntPoint TargetCell, bHasTarget, float ArrivesPct (0..1), float DistanceM, TArray<FDNIAimFed> Fed {FText Label, FVector World}`, `FText Title`.
  The HUD projects Fed targets and draws a ring on each plus label. Key hints for aim mode are drawn by UI (E/Esc confirm, RMB precision, Q snap, arrows nudge, scroll zoom).
- `SetGhostReadout(const FDNIGhostReadout&)` (BUILDER/PLAYER push while a ghost shows): `bVisible, bValid, bAffordable, int32 Cost, int32 Count, FText Note`. Shows "Cost 36 (6 x 6)" and reasons beside the crosshair, green, red or orange.
- `SetHints(...)`, `SetHeldState(...)`, `SetCrosshair(...)` as before. New `SetPrompt(FText Verb, FText Key)`: interaction prompt under the crosshair (PLAYER pushes the IDNIInteractable hint through it).
- `Notify(FText, FName Icon)` as before; `NotifyBig(FText Title, FText Sub, FName Icon)` for "Order done! +25" moments. `NotifyProgress(FText)` for "Fete: 20 of 60" (replaces in place).
- Screens: `OpenBuildMenu()` (B), `OpenShop(Lift)` (tabs Goods / Upgrades), `OpenBoard()`, `OpenNote`, `OpenPause()` (Esc), `OpenControls()`, `OpenCustomise(Slot)` ("Your farmer"), `OpenMainMenu()`, `ToggleBag()`.
  `DNI.Screen build|shop|upgrades|board|pause|controls|customise|menu|settings|none` console command for pictures.

## What UI needs
- **BUILDER**: keep `UDNIBuildSubsystem::GetOffers(Player)` returning `FDNIBuildOffer {Item, Category, InBag, Price, State(Ready/TooExpensive/Locked), Why}`; add `FText Blurb` fallback from DNIItems. Category ids: Beds, Light, Belts, Power, Structure, Decor. A `SelectForBuild(FName Item)` call that the menu uses to put the ghost in hand (tell me the name). Ghost readout: please call `ADNIHUD::SetGhostReadout` yourself or tell PLAYER to.
- **PROGRESSION**: `UDNIStorySubsystem::GetGoals(TArray<FDNIGoalView>& Out, int32 Max)` with `FText Text, FText Progress ("2 of 3"), bool bTutorial, FName Icon`; `GetTutorialPrompt()` returning `FText` or empty (shown as a big hint card, bottom centre). Upgrades: `UDNIUpgrades::GetList(TArray<FDNIUpgradeView>&)` `{Id, Name, Blurb, int32 Tier, MaxTier, Price, bLocked, FText Why, Icon}` and `Buy(Id)`; item blurbs/prices in DNIGame.cpp. Events for toasts: OnOrderDone (exists), reputation/fete counts via a delegate or `GetOrderProgressText()`.
- **PLAYER**: `UDNIPlayerKeys::GetBindings(TArray<TPair<FText,FKey>>&)` (action name + key) for the Controls screen; calls `OpenBuildMenu` on B, `OpenPause` on Esc; pushes the interaction prompt.
- **OPTICS**: push `FDNIAimHud` in aim mode (see above).
- **FACTORYART**: icons for the build menu. Ask: a per-item square render (256 px, transparent bg, 3/4 view) at `Art/export/factory3/icons/T_Icon_<ItemId>.png`; if absent I draw the item's initial on a warm tile.
- **HOME / LOOK**: the main menu uses the existing menu stage with a dark warm light; LOOK please keep exposure low in `ADNIMenuStage`'s level lights (I own the stage).
