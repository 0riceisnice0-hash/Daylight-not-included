// Shared v2 gameplay contract: items, inventory, farm state, interaction, saving. Integrator-owned. See docs/CONTRACT_V2.md.
#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/Interface.h"
#include "DNIGame.generated.h"

class APawn;

UENUM(BlueprintType)
enum class EDNIItemKind : uint8 { Tool, Seed, Produce, Buildable, Upgrade };

struct FDNIItemDef
{
	FName Id;
	FText Name;
	FText Blurb;
	EDNIItemKind Kind = EDNIItemKind::Tool;
	int32 Price = 0;            // 0 = the lift does not sell it
	int32 SellPrice = 0;        // 0 = the lift does not buy it
	int32 MaxStack = 1;
	FName Requires;             // milestone that puts it in the shop; None = from the start
	const TCHAR* ActorClass = nullptr;   // Buildable: what gets placed
};

namespace DNIItems
{
	inline const FName HandMirror(TEXT("HandMirror"));
	inline const FName WateringCan(TEXT("WateringCan"));
	inline const FName TomatoSeed(TEXT("TomatoSeed"));
	inline const FName Tomato(TEXT("Tomato"));
	inline const FName MirrorMount(TEXT("MirrorMount"));
	inline const FName Splitter(TEXT("Splitter"));
	inline const FName Foundation(TEXT("Foundation"));
	inline const FName SolarPanel(TEXT("SolarPanel"));
	inline const FName Conveyor(TEXT("Conveyor"));
	inline const FName Hopper(TEXT("Hopper"));
	inline const FName Crate(TEXT("Crate"));
	inline const FName Footbridge(TEXT("Footbridge"));

	DNI_API TConstArrayView<FDNIItemDef> All();
	DNI_API const FDNIItemDef* Find(FName Id);

	/** False while an item has not been seen working in the game. It then has no price, so the shop never lists it. Goals and gifts should skip it too. */
	DNI_API bool IsReleased(FName Id);
}

/** Things that happen once and change what the game offers. Names are saved, so never rename one. */
namespace DNIMilestones
{
	inline const FName FirstHarvest(TEXT("FirstHarvest"));
	inline const FName FirstSale(TEXT("FirstSale"));
	inline const FName MountPlaced(TEXT("MountPlaced"));
	inline const FName FirstOrderDone(TEXT("FirstOrderDone"));
	inline const FName LinePowered(TEXT("LinePowered"));         // a belt moved under solar power
	inline const FName FirstAutoDelivery(TEXT("FirstAutoDelivery")); // a belt delivered a tomato to a crate or the lift
	inline const FName LedgeOpened(TEXT("LedgeOpened"));
}

USTRUCT(BlueprintType)
struct FDNIStack
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FName Item;
	UPROPERTY(BlueprintReadOnly) int32 Count = 0;

	bool IsEmpty() const { return Item.IsNone() || Count <= 0; }
};

DECLARE_MULTICAST_DELEGATE(FDNIOnChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FDNIOnMilestone, FName);

/** Slots 0..8 are the hotbar (keys 1..9), the rest the bag (3 rows of 9). One per player, on the character. */
UCLASS(ClassGroup = DNI, meta = (BlueprintSpawnableComponent))
class DNI_API UDNIInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static constexpr int32 HotbarSlots = 9;
	static constexpr int32 TotalSlots = 27;

	UDNIInventoryComponent();

	/** Returns how many fitted. */
	int32 Add(FName Item, int32 Count = 1);
	/** All or nothing. */
	bool Remove(FName Item, int32 Count = 1);
	int32 CountOf(FName Item) const;
	bool HasRoomFor(FName Item, int32 Count = 1) const;

	const FDNIStack& GetSlot(int32 Index) const { return Slots[Index]; }
	/** Merges matching stacks, otherwise swaps. */
	void MoveSlot(int32 From, int32 To);

	int32 GetSelected() const { return Selected; }
	void Select(int32 HotbarIndex);
	const FDNIStack& GetHeld() const { return Slots[Selected]; }

	void SaveState(FArchive& Ar);

	FDNIOnChanged OnChanged;

private:
	UPROPERTY() TArray<FDNIStack> Slots;
	int32 Selected = 0;
};

/** The farm's shared progress: money, milestones, counters. Shared by all players, never per player. */
UCLASS()
class DNI_API UDNIFarmState : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	int32 GetMoney() const { return Money; }
	void AddMoney(int32 Amount);
	bool Spend(int32 Amount);

	bool Has(FName Milestone) const { return Milestones.Contains(Milestone); }
	/** Fires OnMilestone the first time only. */
	void Reach(FName Milestone);

	/** Running totals, e.g. "Sold.Tomato". */
	int32 GetCounter(FName Counter) const { return Counters.FindRef(Counter); }
	void Count(FName Counter, int32 Amount = 1);

	bool IsForSale(const FDNIItemDef& Def) const { return Def.Price > 0 && (Def.Requires.IsNone() || Has(Def.Requires)); }

	void SaveState(FArchive& Ar);

	FDNIOnChanged OnChanged;
	FDNIOnMilestone OnMilestone;

private:
	int32 Money = 0;
	TSet<FName> Milestones;
	TMap<FName, int32> Counters;
};

UINTERFACE(MinimalAPI)
class UDNIInteractable : public UInterface { GENERATED_BODY() };

/** Anything the player can press E on. The player controller finds it by looking; the actor does the work. */
class IDNIInteractable
{
	GENERATED_BODY()
public:
	/** Short verb phrase for the hint, e.g. "Pick tomato". Empty = nothing to do right now. Part is the component looked at. */
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const = 0;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) = 0;
	/** Second action on F (pick a building back up, for instance). */
	virtual FText GetAltHint(const APawn* Player, const UPrimitiveComponent* Part) const { return FText::GetEmpty(); }
	virtual void AltInteract(APawn* Player, UPrimitiveComponent* Part) {}
};

UINTERFACE(MinimalAPI)
class UDNISaveable : public UInterface { GENERATED_BODY() };

/** Anything whose state outlives a session. */
class IDNISaveable
{
	GENERATED_BODY()
public:
	/** Level-placed actors return a fixed unique name. Player-built actors return None and are respawned from class and transform. */
	virtual FName GetSaveId() const { return NAME_None; }
	/** Reads or writes depending on Ar.IsLoading(). Start with your own version number. Called after every actor exists. */
	virtual void SaveState(FArchive& Ar) = 0;
};
