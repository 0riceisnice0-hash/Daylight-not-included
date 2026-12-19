#pragma once

#include "Core/DNIGame.h"
#include "CoreMinimal.h"
#include "Story/DNIAppearance.h"
#include "Story/DNIStoryData.h"
#include "Subsystems/WorldSubsystem.h"
#include "DNIStorySubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FDNIOnNote, const FDNIStoryNote&);
DECLARE_MULTICAST_DELEGATE_OneParam(FDNIOnOrder, const FDNIStoryOrder&);
/** Level reached (2..5), its title, and the names of what it opens in the shop. */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FDNIOnReputationLevel, int32, const FText&, const FText&);
/** Points gained and the new total. Fires on every gain, for a "+6 reputation" toast. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FDNIOnReputationGain, int32, int32);

/** The player finished a rush order in time: the bonus paid. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FDNIOnRushBonus, const FDNIStoryOrder&, int32);
DECLARE_MULTICAST_DELEGATE_OneParam(FDNIOnAchievement, const FDNIStoryAchievement&);
/** The lift sent free seeds because the farm had run dry. Text is the kind note. */
DECLARE_MULTICAST_DELEGATE_OneParam(FDNIOnCharity, const FText&);

/** One line of the goals panel. */
struct FDNIGoalView
{
	FText Text;
	FText Progress;      // "2 of 3", or empty
	bool bTutorial = false;
	FName Icon;
};

/** Notes, village orders, goals, the tutorial's order, reputation and the farmer's looks. Watches UDNIFarmState; nothing else needs to push story along. */
UCLASS()
class DNI_API UDNIStorySubsystem : public UTickableWorldSubsystem, public IDNISaveable
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxOpenOrders = 3;
	/** The village board's rotating orders: DailySlots at a time, a new set every DayLength seconds of play (there is no day and night). */
	static constexpr int32 DailySlots = 3;
	static constexpr float DayLength = 480.f;

	static UDNIStorySubsystem* Get(const UObject* Context);

	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override { return Type == EWorldType::Game || Type == EWorldType::PIE; }

	/** The story stands still behind the main menu. The HUD turns it on when play begins. */
	void SetRunning(bool bInRunning) { bRunning = bInRunning; }

	// Notes, newest last.
	const TArray<FName>& GetNotes() const { return Arrived; }
	bool IsRead(FName Note) const { return Read.Contains(Note); }
	void MarkRead(FName Note);
	int32 NumUnread() const;

	// Orders: up to MaxOpenOrders are open at once. Sales (by hand or by belt) fill them in the order they were pinned up.
	void GetOpenOrders(TArray<const FDNIStoryOrder*>& Out) const;
	/** Just the rotating daily orders on the board right now (a subset of GetOpenOrders). */
	void GetDailyOrders(TArray<const FDNIStoryOrder*>& Out) const;
	bool IsDailyOrder(const FDNIStoryOrder& Order) const { return Order.bDaily; }
	/** Day number (0 at the start) and the seconds until the daily orders change. */
	int32 GetDay() const { return FMath::FloorToInt(PlayTime / DayLength); }
	float GetSecondsToNextDay() const { return DayLength - FMath::Fmod(PlayTime, DayLength); }
	int32 GetOrderProgress(const FDNIStoryOrder& Order) const;
	/** One line of a multi-crop order ("a salad box"): how many of that crop have been sent. */
	int32 GetLineProgress(const FDNIStoryOrder& Order, int32 LineIndex) const;
	/** Rush orders: seconds left for the bonus; below zero when the order is not a rush; 0 once the bonus is gone. */
	float GetRushSecondsLeft(const FDNIStoryOrder& Order) const;
	/** "Fete: 20 of 60" */
	FText GetOrderProgressText(const FDNIStoryOrder& Order) const;
	int32 NumOrdersDone() const { return OrdersDoneIds.Num(); }
	// Old single-order API (the first open order), kept for the board and the shop.
	const FDNIStoryOrder* GetOrder() const;
	const FDNIStoryOrder* GetNextOrder() const;
	int32 GetOrderProgress() const;

	// Goals. While a tutorial step is current, only that step is listed.
	void GetGoals(TArray<FDNIGoalView>& Out, int32 Max = 3) const;
	/** The big hint card text of the current tutorial step, or empty. */
	FText GetTutorialPrompt() const;
	/** Key cap for the tutorial prompt ("B", "LMB"), or empty. */
	FText GetTutorialKey() const;
	/** Stable id of the current tutorial step (t01_look ... t12_auto) or None once finished. For playtests. */
	FName GetTutorialStepId() const;
	bool IsTutorialActive() const;
	/** Testing aid (dni.Story Skip): moves on one tutorial step. */
	void DebugSkipStep();
	/** dni.Story.TutorialSelfTest: drives every tutorial step by firing the counters it waits on; returns the number of failures. */
	int32 RunTutorialSelfTest();
	/** The green box to show in the world (UDNITutorial reads it). */
	FName GetGuideId() const;
	/** First goal listed; null when there is none. */
	const FDNIStoryGoal* GetGoal() const { return Goal; }
	/** "4 of 15" when the first goal counts something, otherwise empty. */
	FText GetGoalProgress() const;

	// Reputation
	int32 GetReputation() const;
	int32 GetReputationLevel() const;                 // 1..5
	FText GetReputationTitle(int32 Level = 0) const;  // 0 = current
	/** Points needed for the next level, or 0 at the top. */
	int32 GetNextLevelAt() const;
	/** 0..1 through the current level. */
	float GetReputationFraction() const;
	/** Names of the items a level opens, "Harvester, Sprinkler, ...". */
	FText GetUnlocksText(int32 Level) const;
	void AddReputation(int32 Points);

	bool Passes(const FDNIStoryTest& Test) const;

	const FDNIAppearance& GetAppearance() const { return Appearance; }
	void SetAppearance(const FDNIAppearance& NewLook);

	virtual FName GetSaveId() const override { return TEXT("Story"); }
	virtual void SaveState(FArchive& Ar) override;

	FDNIOnNote OnNoteArrived;
	FDNIOnOrder OnOrderDone;
	FDNIOnReputationLevel OnReputationLevel;
	FDNIOnReputationGain OnReputationGain;
	FDNIOnRushBonus OnRushBonus;
	FDNIOnAchievement OnAchievement;
	/** True once this achievement has been earned (and paid). For the journal's Achievements tab. */
	bool IsAchieved(FName Id) const { return AchievementsPaid.Contains(Id); }
	FDNIOnCharity OnCharity;
	FDNIOnChanged OnChanged;
	FDNIOnChanged OnAppearance;

private:
	void Refresh();
	void FinishOrder(const FDNIStoryOrder& Order);
	void SpreadSales();
	void CheckReputation();
	void GrantStart();
	void PayGoal(const FDNIStoryGoal& Goal);
	void CheckAchievements();
	void CheckStuck(float DeltaTime);
	bool LineFull(const FDNIStoryOrder& Order, int32 LineIndex) const;
	UDNIFarmState* Farm() const;
	int32 TestValue(const FDNIStoryTest& Test) const;
	const FDNIStoryGoal* CurrentTutorialGoal() const;
	/** The first of the current tutorial step's alts whose condition holds now, or null. */
	const FDNIStoryGoal::FAlt* CurrentAlt() const;
	bool OrderOpen(const FDNIStoryOrder& Order) const;

	TArray<FName> Arrived;
	TSet<FName> Read;
	TMap<FName, float> Waiting;     // note -> seconds left
	TSet<FName> OrdersDoneIds;
	TSet<FName> GoalsPaid;          // goals whose reputation has been paid
	TMap<FName, int32> OrderFill;   // "order:Item" -> how many sent since it was pinned up
	TMap<FName, float> OrderOpened; // rush orders: play time when pinned up
	TSet<FName> AchievementsPaid;
	float PlayTime = 0.f;           // seconds the story has run
	float StuckTimer = 0.f;
	float CharityCooldown = 0.f;
	TMap<FName, int32> LastSold;    // item -> Sold.<item> already shared out
	int32 TutorialStep = 0;         // index into the tutorial goals; never goes back
	float StepSeconds = 0.f;
	int32 LastDay = 0;
	float Poll = 0.f;
	const FDNIStoryGoal* Goal = nullptr;
	TArray<const FDNIStoryGoal*> Listed;
	FDNIAppearance Appearance;
	FDelegateHandle FarmHandle;
	bool bRunning = false;
	bool bDirty = true;
	bool bRefreshing = false;
};
