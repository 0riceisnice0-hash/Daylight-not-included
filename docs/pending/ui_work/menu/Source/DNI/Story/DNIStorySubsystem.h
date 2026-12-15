#pragma once

#include "Core/DNIGame.h"
#include "CoreMinimal.h"
#include "Story/DNIAppearance.h"
#include "Story/DNIStoryData.h"
#include "Subsystems/WorldSubsystem.h"
#include "DNIStorySubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FDNIOnNote, const FDNIStoryNote&);
DECLARE_MULTICAST_DELEGATE_OneParam(FDNIOnOrder, const FDNIStoryOrder&);

/** Notes, village orders, the current goal and the farmer's looks. Watches UDNIFarmState; nothing else needs to push story along. */
UCLASS()
class DNI_API UDNIStorySubsystem : public UTickableWorldSubsystem, public IDNISaveable
{
	GENERATED_BODY()

public:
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

	// Orders. Progress is whatever has been sold since the order was pinned up, by hand or by belt.
	const FDNIStoryOrder* GetOrder() const;
	const FDNIStoryOrder* GetNextOrder() const;
	int32 GetOrderProgress() const;
	int32 NumOrdersDone() const { return OrdersDone; }

	/** First goal that is not done; null when the list is finished. */
	const FDNIStoryGoal* GetGoal() const { return Goal; }
	/** "4 / 15" when the goal counts something, otherwise empty. */
	FText GetGoalProgress() const;

	bool Passes(const FDNIStoryTest& Test) const;

	const FDNIAppearance& GetAppearance() const { return Appearance; }
	void SetAppearance(const FDNIAppearance& NewLook);

	virtual FName GetSaveId() const override { return TEXT("Story"); }
	virtual void SaveState(FArchive& Ar) override;

	FDNIOnNote OnNoteArrived;
	FDNIOnOrder OnOrderDone;
	FDNIOnChanged OnChanged;
	FDNIOnChanged OnAppearance;

private:
	void Refresh();
	void FinishOrder();
	/** Puts Pim's marble on the floor once he has asked about it, until it is found. */
	void DropMarble();
	const FDNIStoryOrder* GetNextOrderRaw() const;
	UDNIFarmState* Farm() const;
	int32 TestValue(const FDNIStoryTest& Test) const;

	TArray<FName> Arrived;
	TSet<FName> Read;
	TMap<FName, float> Waiting;     // note -> seconds left
	int32 OrdersDone = 0;
	int32 OrderBase = 0;            // sold counter when the current order went up
	const FDNIStoryGoal* Goal = nullptr;
	FDNIAppearance Appearance;
	FDelegateHandle FarmHandle;
	TWeakObjectPtr<class ADNIMarble> Marble;
	bool bRunning = false;
	bool bDirty = true;
};
