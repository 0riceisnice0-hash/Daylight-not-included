// Save slots: new game, continue, load, autosave. Role 5. Anything with IDNISaveable is saved without being registered here.
#pragma once

#include "Containers/Ticker.h"
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DNISaveSubsystem.generated.h"

class APawn;
class FViewport;

/** What a menu shows about one slot. Read from the file's header, without loading the farm. */
USTRUCT(BlueprintType)
struct FDNISaveSlotInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) int32 Slot = 0;
	UPROPERTY(BlueprintReadOnly) bool bUsed = false;
	/** Something is there but it cannot be read, or a newer version of the game wrote it. It can only be deleted. */
	UPROPERTY(BlueprintReadOnly) bool bUnreadable = false;
	/** A Beta 1 farm (the old cave). bUnreadable is set too, so Continue skips it. The menu shows GetOldFarmMessage() and offers "New farm" on this slot. */
	UPROPERTY(BlueprintReadOnly) bool bOldFarm = false;
	UPROPERTY(BlueprintReadOnly) FDateTime SavedAt;      // local time
	UPROPERTY(BlueprintReadOnly) float PlaySeconds = 0.f;
	UPROPERTY(BlueprintReadOnly) int32 Money = 0;
};

DECLARE_MULTICAST_DELEGATE(FDNIOnGameStarted);
DECLARE_MULTICAST_DELEGATE_TwoParams(FDNIOnGameSaved, bool /*bWorked*/, bool /*bAutosave*/);

/**
 * The game is either "at the menu" (no slot, nothing is ever written) or "playing" slot N.
 * From the menu, NewGame, LoadGame and Continue use the level already open behind it. While playing they reopen it with
 * ?Play in the URL, so every farm starts from a clean world. OnGameStarted fires once the saved state is in place. Saved automatically every two minutes, shortly after a milestone, and whenever the
 * level goes away: quitting, closing the window, returning to the menu.
 *
 * What is saved: UDNIFarmState; the player's inventory, position and view; and every IDNISaveable that is an actor in
 * the level, a component of one, or a world or game instance subsystem. Subsystems and components must return a fixed
 * GetSaveId. Actors returning None are destroyed and respawned from class and transform, then given their SaveState.
 */
UCLASS()
class DNI_API UDNISaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 SlotCount = 5;      // slots are 0..SlotCount-1

	static UDNISaveSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// For menus
	TArray<FDNISaveSlotInfo> GetSlots() const;
	FDNISaveSlotInfo GetSlotInfo(int32 Slot) const;
	/** The slot Continue would load, or INDEX_NONE. */
	int32 GetLatestSlot() const;
	bool CanContinue() const { return GetLatestSlot() != INDEX_NONE; }
	/** The kind words to show next to a slot with bOldFarm: it is not lost, it just cannot come to the new cave. */
	static FText GetOldFarmMessage();
	/** The slot's old file is kept as Farm<N>.beta1.dni before the first save of a new farm replaces it. */
	/** An unused slot, or INDEX_NONE if the player has to choose one to overwrite. */
	int32 GetFreeSlot() const;

	/** Starts an empty farm in this slot. The old save survives until the first save of the new farm. False = bad slot. */
	bool NewGame(int32 Slot);
	/** False if the slot is empty or unreadable; nothing happens then. */
	bool LoadGame(int32 Slot);
	bool Continue() { return LoadGame(GetLatestSlot()); }
	/** Saves, then reopens the level with no slot active. */
	void ReturnToMenu();
	bool DeleteSlot(int32 Slot);

	// While playing
	/** True once a farm is loaded and in play. False at the main menu and while the level is loading. */
	bool IsPlaying() const { return ActiveSlot != INDEX_NONE && bStateReady; }
	/** True between NewGame/LoadGame and OnGameStarted: show neither menu nor HUD. */
	bool IsStarting() const { return ActiveSlot != INDEX_NONE && !bStateReady; }
	int32 GetActiveSlot() const { return ActiveSlot; }
	/** Where the slots are: Saved/SaveGames/Valley (tests: .../Valley/Test). Never the cave's Saved/SaveGames. */
	const FString& GetFolder() const { return Folder; }
	float GetPlaySeconds() const { return static_cast<float>(PlaySeconds); }
	bool SaveNow();
	/** The hut bed's Rest: saves now (not merged), and reports it with a notice if the hook is bound. */
	bool Rest();
	/** For moments worth keeping. Merged with others close by, so call it freely. */
	void RequestAutosave(const TCHAR* Why);

	FDNIOnGameStarted OnGameStarted;
	FDNIOnGameSaved OnGameSaved;

private:
	enum class ERead : uint8 { Missing, Ok, Unreadable };

	bool Tick(float DeltaTime);
	void OnTearDown(UWorld* World);
	/** The window is being closed. The player still exists now, and no longer does when the level is torn down. */
	void OnWindowClosing(FViewport* Viewport);
	void OnMilestone(FName Milestone);
	void OpenLevelFor(int32 Slot, bool bLoad);
	void FinishStarting(UWorld& World, APawn& Pawn);
	bool Write(bool bAutosave);

	bool IsValidSlot(int32 Slot) const { return Slot >= 0 && Slot < SlotCount; }
	FString SlotFile(int32 Slot) const;
	/** Best readable copy of a slot, whole ones before any without a bag or player: the save, else one a crash left half swapped in, else the one before it. */
	ERead ReadSlot(int32 Slot, FDNISaveSlotInfo& OutInfo, TArray<uint8>* OutState) const;

	FTSTicker::FDelegateHandle TickHandle;
	FDelegateHandle TearDownHandle;
	FDelegateHandle ClosingHandle;
	/** The body outlives its controller when the window closes. */
	TWeakObjectPtr<APawn> LastPawn;

	int32 ActiveSlot = INDEX_NONE;
	bool bLoadPending = false;      // the slot has a farm to put back
	bool bStateReady = false;
	bool bDiscardOnTearDown = false;
	double PlaySeconds = 0.0;
	double SinceSave = 0.0;
	double AutosaveIn = -1.0;
	TWeakObjectPtr<UWorld> OldWorld;   // the one being left; the new one must differ
	FString Folder;
	FString LevelName;   // Configured game default map unless -DNIMap= overrides it.
};
