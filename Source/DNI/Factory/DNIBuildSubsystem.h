// Decides what may be built where (through the grid), builds it, takes it back at full value and remembers the order for undo.
// Also the build menu's data. See docs/design/BUILDER.md.
#pragma once

#include "Core/DNIGame.h"
#include "Factory/DNIGrid.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/SubclassOf.h"
#include "DNIBuildSubsystem.generated.h"

class ADNIBuildable;
class APawn;

/** One piece that would be built. */
struct FDNIPlacement
{
	FName Item;
	TSubclassOf<AActor> Class;
	/** Origin = bottom centre of the footprint; yaw is a multiple of 90. */
	FTransform Transform;
	FIntVector Anchor = FIntVector::ZeroValue;
	int32 Rot = 0;
	/** How many of Item it uses up (a ramp is two belts). */
	int32 Units = 1;
	/** Coins it would take: 0 when it comes out of the bag. */
	int32 Cost = 0;
	bool bFromBag = false;
	/** False when there is nothing sensible to show at all, e.g. looking at the sky. */
	bool bVisible = false;
	/** Room for it and something to stand on. */
	bool bValid = false;
	/** There is money (or stock) for it, counting the pieces before it in the same drag. */
	bool bAffordable = true;
	/** Why not, or a gentle remark when valid. May be empty. */
	FText Note;
};

/** Everything one press or drag would build. */
struct FDNIBuildPlan
{
	TArray<FDNIPlacement> Pieces;
	/** Coins for the pieces that are valid and affordable. */
	int32 Cost = 0;
	/** Coins for every valid piece, affordable or not. */
	int32 CostAll = 0;
	int32 NumValid = 0;
	int32 NumAffordable = 0;
	FText Note;
	bool CanBuildAny() const { return NumAffordable > 0; }
};

/** One piece of a copied area, relative to the area's pivot (a cell corner near its middle, on its lowest level). */
struct FDNIBlueprintPiece
{
	FName Item;
	TSubclassOf<AActor> Class;
	/** Bottom centre of the footprint from the pivot, in cm. */
	FVector Offset = FVector::ZeroVector;
	int32 Rot = 0;
};

/** What C copied: belts, machines and anything else from the build menu that lay wholly inside the area. */
struct FDNIBlueprint
{
	TArray<FDNIBlueprintPiece> Pieces;
	/** Cells, as copied (before any turn). */
	FIntPoint Size = FIntPoint::ZeroValue;
	bool IsEmpty() const { return Pieces.IsEmpty(); }
};

enum class EDNIOffer : uint8 { Ready, TooExpensive, Locked };

/** One line of the build menu. */
struct FDNIBuildOffer
{
	FName Item;
	/** Beds, Light, Belts, Power, Structure, Decor. */
	FName Category;
	FText Name;
	FText Blurb;
	/** Texture name: T_Icon_<Item>. */
	FName Icon;
	/** Above 0: placing uses these up first and costs nothing. */
	int32 InBag = 0;
	int32 Price = 0;
	EDNIOffer State = EDNIOffer::Ready;
	/** Why not, when it is not Ready. */
	FText Why;
};

/** How an item behaves in the hand. */
struct FDNIBuildRule
{
	FName Item;
	FName Category;
	/** AUDIO's material word: Place.<Sound>, PickUp.<Sound>. */
	FName Sound;
	/** Hold and drag lays a straight line. */
	bool bDrag = false;
	/** Belts: L paths, height, ramps. */
	bool bBeltPath = false;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FDNIOnBuilt, FName /*Item*/, AActor*);

UCLASS()
class DNI_API UDNIBuildSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Kept for older callers: the grid's cell size. */
	static constexpr double Cell = DNIGrid::Cell;

	static UDNIBuildSubsystem* Get(const UObject* WorldContext);

	/** Null for anything that is not in the build menu. */
	static const FDNIBuildRule* FindRule(FName Item);
	/** The class an item builds, from DNIItems. */
	static UClass* ClassFor(FName Item);
	/** The footprint the class declares (its default object). 1 x 1 x 1 for actors that are not ADNIBuildable. */
	static FDNIFootprint FootprintOf(UClass* Class);
	/** Which item an actor was placed from; None if it is not a buildable. Ramps answer Conveyor. */
	static FName ItemFor(const AActor* Actor);
	/** Kept for older callers. */
	static FIntPoint CellOf(const FVector& At) { return DNIGrid::Flat(DNIGrid::ToGrid(At)); }

	// ---------------------------------------------------------------- what would be built
	/** One Item with its anchor (own-frame back-left bottom cell) at Anchor. */
	FDNIPlacement Evaluate(FName Item, UClass* Class, const FIntVector& Anchor, int32 Rot, const APawn* Player) const;
	/** A straight line from Start towards End along the longer axis, every piece turned Rot. */
	FDNIBuildPlan PlanLine(FName Item, const FIntVector& Start, const FIntVector& End, int32 Rot, const APawn* Player) const;
	/**
	 * A belt path from Start (its level is where it starts) to End's cell: straight, or an L whose first leg runs along FirstAxis
	 * (0 = X, 1 = Y). It ends at TargetLevel: ramps go at the start when climbing and at the end when coming down.
	 * A path of one cell faces Rot.
	 */
	FDNIBuildPlan PlanBelt(const FIntVector& Start, const FIntPoint& End, int32 TargetLevel, int32 FirstAxis, int32 Rot, const APawn* Player) const;
	/** Works out affordability across the plan (bag stock, then coins) and fills the totals. */
	void Price(FDNIBuildPlan& Plan, const APawn* Player) const;

	/** Blueprints, biggest area copied in one go: cells per side. */
	static constexpr int32 MaxBlueprintSide = 32;
	static constexpr int32 MaxBlueprintPieces = 400;
	/**
	 * Copies the buildables lying wholly inside the cells from A to B (both included, every level). OutActors (optional) gets
	 * them, for highlighting the selection.
	 */
	FDNIBlueprint CopyArea(const FIntPoint& A, const FIntPoint& B, TArray<AActor*>* OutActors = nullptr) const;
	/** The blueprint with its pivot at the corner of At (At.Z its lowest level), turned Turn quarter turns, priced as one plan. */
	FDNIBuildPlan PlanBlueprint(const FDNIBlueprint& Blueprint, const FIntVector& At, int32 Turn, const APawn* Player) const;

	/** Builds every valid, affordable piece of the plan, in order, as one undo step. Returns what was built. */
	TArray<AActor*> Build(const FDNIBuildPlan& Plan, APawn* Player);
	/** One piece. Kept for older callers and tests. */
	AActor* Place(const FDNIPlacement& Where, APawn* Player);

	// ---------------------------------------------------------------- the build menu
	/** In display order, grouped by category. Unreleased items are left out. */
	TArray<FDNIBuildOffer> GetOffers(const APawn* Player) const;
	FDNIBuildOffer GetOffer(FName Item, const APawn* Player) const;

	// ---------------------------------------------------------------- taking back
	/** Full value back (coins paid, or the item if it came from the bag), contents included; refused if the contents do not fit. */
	bool PickUp(AActor* Actor, APawn* Player);
	/** "Pick up", or why not. */
	FText GetPickUpHint(const AActor* Actor, const APawn* Player) const;
	/** Undoes the newest build step of this session (a whole drag at once), refunding exactly what was paid. */
	bool UndoLast(APawn* Player);
	bool CanUndo() const;

	FDNIOnBuilt OnBuilt;
	FDNIOnBuilt OnPickedUp;

private:
	/** Contents that would go to the bag, and whether they fit. */
	bool FitsInventory(const AActor* Actor, const APawn* Player, bool bWithItem, TArray<FDNIStack>& Out, FText& Why) const;
	bool TakeBack(AActor* Actor, APawn* Player);
	bool IsSomeoneThere(const TArray<FIntVector>& Cells, FText& Why) const;
	bool IsRockThere(const TArray<FIntVector>& Cells) const;

	struct FStep
	{
		TArray<TWeakObjectPtr<AActor>> Actors;
	};
	TArray<FStep> History;
};
