// Runs every belt: who feeds whom, every item that rides, the supports under raised belts. No power: belts always run, at one speed.
#pragma once

#include "Core/DNIGame.h"
#include "Subsystems/WorldSubsystem.h"
#include "DNIFactorySubsystem.generated.h"

class ADNIBeltItems;
class ADNIBeltPiece;
class ADNIConveyor;
class UInstancedStaticMeshComponent;

/** One support pillar under a raised belt: it stands on Base (the floor below) and holds the belt up at Top. */
struct FDNISupport
{
	FVector Base = FVector::ZeroVector;
	double Top = 0.0;
	double Yaw = 0.0;
};

UCLASS()
class DNI_API UDNIFactorySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Kept for older callers: cm/s, the one speed. */
	static constexpr float FullSpeed = 150.f;
	static constexpr double Spacing = 25.0;

	/** Something was built, moved, turned or removed: work out connections again before the next step. */
	void MarkDirty() { bDirty = true; }
	void Add(AActor* Machine);
	void Remove(AActor* Machine);

	/** The belt piece (belt, ramp, merger, splitter, crate, chute) that has this cell and level. */
	ADNIBeltPiece* FindPiece(const FIntVector& Cell) const;
	ADNIConveyor* FindBelt(const FIntVector& Cell) const;
	/** Level 0. Kept for older callers. */
	ADNIConveyor* FindBelt(const FIntPoint& Cell) const;
	/** Items on belts anywhere, by kind. Used by the no-soft-lock rule. */
	int32 CountOnBelts(FName Item) const;
	int32 NumItems() const;
	int32 NumPieces() const { return Pieces.Num(); }
	int32 NumSupports() const { return SupportCount; }
	/** Every support pillar, world cm. For tests and pictures. */
	const TArray<FDNISupport>& GetSupports() const { return Supports; }

	// ---------------------------------------------------------------- MACHINES: the harvester drops items on belts
	/** Is there a belt piece (or crate, or the chute) in Cell that would take one more item right now? */
	bool CanAcceptItem(const FIntVector& Cell, const FIntPoint& FromCell) const;
	/** Puts the item on it, flying in from DropAt. False if there was no room (nothing changes then). */
	bool InsertItem(const FIntVector& Cell, FName Item, const FIntPoint& FromCell, const FVector& DropAt);

	ADNIBeltItems* GetItems();

	/** One step of the whole factory. Tick calls it; tests may too. */
	void Step(float DeltaTime);
	/** Puts every item's instance where it is now. Tick calls it after Step. */
	void DrawItems(float DeltaTime);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Milliseconds the last Step and draw took. */
	double GetLastStepMs() const { return LastStepMs; }
	double GetLastDrawMs() const { return LastDrawMs; }

private:
	void Rebuild();
	void MoveItems(float DeltaTime);
	void DrawSupports();

	TArray<TWeakObjectPtr<ADNIBeltPiece>> Pieces;      // ends of lines first
	TArray<FDNISupport> Supports;
	UPROPERTY(Transient) TObjectPtr<ADNIBeltItems> Items;
	bool bDirty = true;
	int32 SupportCount = 0;
	double LastStepMs = 0.0;
	float TierCheck = 0.f;
	int32 LastBeltTier = 0;
	double LastDrawMs = 0.0;
};
