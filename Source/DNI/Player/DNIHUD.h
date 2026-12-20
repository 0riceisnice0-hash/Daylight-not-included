#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "DNIHUD.generated.h"

class ADNIMenuStage;
class SDNIHudLayer;
class SDNISettingsMenu;
enum class EDNILook : uint8;
struct FDNIAppearance;
class SWidget;

/** What the held tool wants to show beside its name. Filled in by the player code every frame; cheap to copy. */
struct FDNIHeldState
{
	/** 0..1, or negative for no gauge. Water left in the can, for example. */
	float Gauge = -1.f;
	/** Short state under the item name, e.g. "Empty. Fill at the drip pool". */
	FText Note;
	bool bWarn = false;
};

/** One "key + words" pair. The HUD shows up to three side by side above the hotbar. */
struct FDNIHint
{
	FText Key;
	FText Text;
};

/** A bed, machine or optic that the aimed beam feeds. Pushed by OPTICS. */
struct FDNIAimFed
{
	FText Label;
	FVector World = FVector::ZeroVector;
};

/** Aim mode data, pushed every frame by OPTICS while an optic is being aimed. */
struct FDNIAimHud
{
	bool bActive = false;
	bool bPrecision = false;
	bool bHasTarget = false;
	FIntPoint TargetCell = FIntPoint::ZeroValue;
	/** 0..1 of the beam's power that reaches the target. */
	float ArrivesPct = 0.f;
	float DistanceM = 0.f;
	FText Title;
	TArray<FDNIAimFed> Fed;
	/** OPTICS: the farmer's target mark (drawn on screen: far too small to see from the ridge) and the landing readout. */
	bool bHasMark = false;
	FVector MarkWorld = FVector::ZeroVector;
	bool bOnTarget = false;
	FText Readout;
};

/** What placing the ghost would cost. Pushed by BUILDER or PLAYER while a ghost shows. */
struct FDNIGhostReadout
{
	bool bVisible = false;
	bool bValid = true;
	bool bAffordable = true;
	int32 Cost = 0;
	int32 Count = 1;
	FText Note;
};

enum class EDNIScreen : uint8 { None, MainMenu, Customise, Bag, Shop, Board, Note, BuildMenu, Pause, Controls, Upgrades, Journal };

/**
 * Everything drawn over the game, all Slate. Also the door to every screen: the controller and the lift call the
 * functions here and never build widgets themselves. A screen takes the keyboard and cursor while open and hands them
 * back when it closes; the world keeps running behind it.
 */
UCLASS()
class DNI_API ADNIHUD : public AHUD
{
	GENERATED_BODY()

public:
	static ADNIHUD* Get(const UObject* Context);

	virtual void DrawHUD() override;

	// Screens. All are safe to call at any time.
	void ToggleBag();
	/** Lift is the actor whose buy and sell functions the shop will call. */
	void OpenShop(AActor* Lift);
	void OpenBoard();
	/** B toggles it. */
	void OpenBuildMenu();
	bool IsBuildMenuOpen() const { return Screen == EDNIScreen::BuildMenu; }
	/** Esc with nothing else open. Resume, Controls, Settings, Save, Main menu. */
	void OpenPause();
	void OpenControls();
	/** The Lift shop's Upgrades tab. */
	void OpenUpgrades();
	/** J: farm in numbers, achievements, letters. */
	void OpenJournal();
	/** F12: hides the HUD for pictures. */
	void TogglePhotoMode();
	bool IsPhotoMode() const { return bPhotoMode; }
	void OpenNote(FName Note);
	/** Slot is where the new farm will be saved. */
	void OpenCustomise(int32 Slot);
	void OpenMainMenu();
	void CloseScreen();
	/** Opens each play screen in turn, checks it built and has a size, logs "UI smoke: <name> OK|FAIL", closes it. Returns the number of failures. */
	int32 SmokeScreens();
	bool IsScreenOpen() const { return Screen != EDNIScreen::None; }
	EDNIScreen GetScreen() const { return Screen; }
	/** True until the player has chosen New game or Continue. Ignore gameplay input while it is. */
	bool IsInMainMenu() const { return bInMainMenu; }

	/** Gentle one-line message at the side; repeats are merged. Icon is an item id or None. */
	void Notify(const FText& Text, FName Icon = NAME_None);
	/** A big centre-top moment: "Order done!" with a line under it. */
	void NotifyBig(const FText& Title, const FText& Sub, FName Icon = NAME_None);
	/** One line that is replaced in place rather than stacked, e.g. "Fete: 20 of 60". Empty clears it. */
	void NotifyProgress(const FText& Text);

	// Pushed by other areas each frame.
	void SetAimHud(const FDNIAimHud& InAim) { Aim = InAim; }
	const FDNIAimHud& GetAimHud() const { return Aim; }
	void SetGhostReadout(const FDNIGhostReadout& InGhost) { Ghost = InGhost; }
	const FDNIGhostReadout& GetGhostReadout() const { return Ghost; }
	/** The E prompt under the crosshair: a verb and the key to press. Both empty clears it. */
	void SetPrompt(const FText& Verb, const FText& Key) { PromptVerb = Verb; PromptKey = Key; }
	const FText& GetPromptVerb() const { return PromptVerb; }
	const FText& GetPromptKey() const { return PromptKey; }
	/** 0..1 ring while hold-E digs up a plant. Negative hides it. */
	void SetHoldProgress(float Fraction) { HoldProgress = Fraction; }
	float GetHoldProgress() const { return HoldProgress; }

	// Pushed by the player code.
	void SetHeldState(const FDNIHeldState& State) { Held = State; }
	void SetHints(TArray<FDNIHint> InHints) { Hints = MoveTemp(InHints); }
	/** Hides the dot while something else is the cursor, such as the mirror's light. */
	void SetCrosshair(bool bShow, bool bOnTarget) { bCrosshair = bShow; bCrosshairHot = bOnTarget; }

	const FDNIHeldState& GetHeldState() const { return Held; }
	const TArray<FDNIHint>& GetHints() const { return Hints; }
	bool ShowsPlayLayer() const;

	// Called by the main menu's buttons.
	void StartNewGame(int32 Slot);
	void ContinueGame();
	void LoadFarm(int32 Slot);
	/** The settings panel over the main menu. During play, UDNISettingsSubsystem::ToggleMenu does this. */
	void OpenSettings();
	void CloseSettingsPublic() { CloseSettings(); }
	bool IsSettingsOpen() const { return SettingsWidget.IsValid(); }
	void PreviewLook(const FDNIAppearance& Look, EDNILook Changed, bool bReact);
	void TurnPreview(float Degrees);

	/** Leaves the menu for the game. Safe to call again. */
	void BeginPlaying();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Show(EDNIScreen NewScreen, TSharedRef<SWidget> Widget);
	/**
	 * While the hand mirror is out or a mirror is being aimed: a ring over each nearby planted crop that fills with its light (green = full speed),
	 * "N of M in full light", how much sun the hand glass catches, and a cheer the moment every nearby bed is in full light (Beta 3, FLOW).
	 */
	void DrawLightMeters();
	/** The looked-at plant's state (light, water) as screen text: the world-space label was cut up by fog and bed edges. */
	void DrawPlantLabel();
	double LastAllLitCheer = -1000.0;
	double AllLitSince = -1.0;
	void HideScreen();
	/** Starts a new farm in that slot with whatever looks are set. */
	void BeginFarm(int32 Slot);
	void CloseSettings();
	ADNIMenuStage* GetStage();

	TSharedPtr<SDNIHudLayer> Layer;
	TSharedPtr<SWidget> ScreenWidget;
	EDNIScreen Screen = EDNIScreen::None;
	TSharedPtr<SDNISettingsMenu> SettingsWidget;
	bool bInMainMenu = false;
	bool bPlaying = false;
	FDelegateHandle StartedHandle;
	FDelegateHandle SavedHandle;
	FDelegateHandle NoteHandle;
	FDelegateHandle OrderHandle;

	UPROPERTY(Transient) TObjectPtr<ADNIMenuStage> Stage;

	FDNIHeldState Held;
	FDNIAimHud Aim;
	FDNIGhostReadout Ghost;
	FText PromptVerb;
	FText PromptKey;
	float HoldProgress = -1.f;
	bool bPhotoMode = false;
	TArray<FDNIHint> Hints;
	bool bCrosshair = true;
	bool bCrosshairHot = false;
};
