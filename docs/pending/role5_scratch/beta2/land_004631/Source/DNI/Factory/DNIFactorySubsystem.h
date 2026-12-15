// Runs the factory: which belts have power, and every item that rides on one. Machines register themselves.
#pragma once

#include "Core/DNIGame.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/ObjectKey.h"
#include "DNIFactorySubsystem.generated.h"

class ADNIBeltItems;
class ADNIConveyor;
class ADNIFoundation;
class ADNIHopper;
class ADNISolarPanel;
class UAudioComponent;

UINTERFACE(MinimalAPI)
class UDNIItemSink : public UInterface { GENERATED_BODY() };

/** The end of a belt: crate or lift. */
class IDNIItemSink
{
	GENERATED_BODY()
public:
	/** True if a belt leaving FromCell into ToCell ends here. Z is the belt's deck height. */
	virtual bool TakesFrom(const FIntPoint& FromCell, const FIntPoint& ToCell, double Z) const = 0;
	/** Room for one more right now? */
	virtual bool CanTake(FName Item) const = 0;
	/** The item is the sink's from here on. At is where it left the belt. */
	virtual void Take(FName Item, const FVector& At) = 0;
};

/**
 * Power rule, the same sentence the game shows: a lit panel runs the 12 nearest belts on the foundations it is joined to.
 * The strip round each joined foundation glows while power runs through it.
 */
UCLASS()
class UDNIFactorySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 BeltsPerPanel = 12;
	/** Belt speed at full power, cm/s. */
	static constexpr float FullSpeed = 45.f;
	/** Least distance between two items on a belt, cm. */
	static constexpr double Spacing = 21.0;

	/** Share of full speed for a panel receiving this much light (1 = whole shaft). 0 below 0.10, 1 from 0.30. */
	static float SpeedForLight(float Light);

	/** Something was built, moved, turned or removed: work out connections again before the next step. */
	void MarkDirty() { bDirty = true; }

	void Add(AActor* Machine);
	void Remove(AActor* Machine);

	ADNIConveyor* FindBelt(const FIntPoint& Cell) const;
	/** Items on belts anywhere, by kind. Used by the no-soft-lock rule. */
	int32 CountOnBelts(FName Item) const;
	/** How many belts Panel would run or runs now. */
	int32 CountBeltsFor(const FIntPoint& PanelCell, const ADNISolarPanel* Panel) const;

	ADNIBeltItems* GetItems();

	/** One step of the whole factory. Tick calls it; tests may too. */
	void Step(float DeltaTime);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	void Rebuild();
	void SharePower();
	void MoveItems(float DeltaTime);
	void UpdateSound(float DeltaTime);
	/** One joined foundation on the way out from a panel, and the one it was reached from. */
	struct FWay
	{
		ADNIFoundation* Deck = nullptr;
		int32 Back = INDEX_NONE;
	};
	/**
	 * Visits belts outwards from Start: fewest foundations first, then nearest to From. Stops when Visit returns false, so a panel
	 * in a huge factory only ever looks at its own neighbourhood. Way[Via] is the foundation the belt stands on.
	 */
	void BeltsOutwards(ADNIFoundation* Start, const FVector& From, TArray<FWay>& Way, TFunctionRef<bool(ADNIConveyor*, int32 /*Via*/)> Visit) const;
	/** True when some panel's output has changed enough to matter since power was last shared. */
	bool HasPowerChanged() const;

	TArray<TWeakObjectPtr<ADNIConveyor>> Belts;      // ends of lines first
	TArray<TWeakObjectPtr<ADNIFoundation>> Decks;
	TArray<TWeakObjectPtr<ADNISolarPanel>> Panels;
	TArray<TWeakObjectPtr<ADNIHopper>> Hoppers;
	TArray<TWeakObjectPtr<AActor>> Sinks;
	TMap<FIntPoint, TWeakObjectPtr<ADNIConveyor>> BeltAt;
	TMap<TObjectKey<ADNIFoundation>, TArray<TWeakObjectPtr<ADNIConveyor>, TInlineAllocator<4>>> BeltsOn;

	UPROPERTY(Transient) TObjectPtr<ADNIBeltItems> Items;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Hum;
	bool bDirty = true;
	float PowerClock = 0.f;
	float MilestoneRun = 0.f;
};
