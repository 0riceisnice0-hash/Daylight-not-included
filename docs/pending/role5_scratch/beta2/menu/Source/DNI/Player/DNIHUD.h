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

enum class EDNIScreen : uint8 { None, MainMenu, Customise, Bag, Shop, Board, Note, Build };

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
	void ToggleBuildMenu();
	/** Lift is the actor whose buy and sell functions the shop will call. */
	void OpenShop(AActor* Lift);
	void OpenBoard();
	void OpenNote(FName Note);
	/** Slot is where the new farm will be saved. */
	void OpenCustomise(int32 Slot);
	void OpenMainMenu();
	void CloseScreen();
	bool IsScreenOpen() const { return Screen != EDNIScreen::None; }
	EDNIScreen GetScreen() const { return Screen; }
	/** True until the player has chosen New game or Continue. Ignore gameplay input while it is. */
	bool IsInMainMenu() const { return bInMainMenu; }

	/** Gentle one-line message at the side; repeats are merged. Icon is an item id or None. */
	void Notify(const FText& Text, FName Icon = NAME_None);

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
	TArray<FDNIHint> Hints;
	bool bCrosshair = true;
	bool bCrosshairHot = false;
};
