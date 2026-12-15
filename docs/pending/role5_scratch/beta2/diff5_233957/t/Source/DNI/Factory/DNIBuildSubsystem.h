// The one place that decides where things may stand, puts them there, takes them back and remembers the order for undo.
#pragma once

#include "Core/DNIGame.h"
#include "Subsystems/WorldSubsystem.h"
#include "DNIBuildSubsystem.generated.h"

class ADNIFoundation;
class APawn;

enum class EDNIStand : uint8 { Ground, Deck, Either };

struct FDNIBuildSpec
{
	FName Item;
	EDNIStand Stand = EDNIStand::Deck;
	/** Room it takes, half sizes in cm. Z is the full height. */
	FVector Size = FVector(50.0, 50.0, 60.0);
	float Snap = 100.f;          // grid step on a foundation
	float SnapOffset = 50.f;     // where in the step the centre goes
	float YawStep = 90.f;
	/** Drag with the mouse button held to lay a row. */
	bool bDrag = false;
};

struct FDNIPlacement
{
	FName Item;
	FTransform Transform;
	/** False when there is nothing sensible to show at all, e.g. looking at the sky. */
	bool bVisible = false;
	bool bValid = false;
	/** Why not, or a gentle remark when valid. May be empty. */
	FText Note;
};

enum class EDNIOffer : uint8 { Ready, TooExpensive, Locked };

/** One line of the build menu. Name and blurb are in DNIItems. */
struct FDNIBuildOffer
{
	FName Item;
	/** "Light", "Floor", "Belts", "Power". */
	FName Category;
	/** Above 0: placing uses these up first and costs nothing. */
	int32 InBag = 0;
	int32 Price = 0;
	EDNIOffer State = EDNIOffer::Ready;
	/** Why not, when it is not Ready. */
	FText Why;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FDNIOnBuilt, FName /*Item*/, AActor*);

UCLASS()
class UDNIBuildSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** World grid: cells of this size, lines on multiples of it, axes along the world's. */
	static constexpr double Cell = 100.0;
	static constexpr double DeckSize = 200.0;

	static const FDNIBuildSpec* FindSpec(FName Item);
	/** Which item an actor was placed from; None if it is not a buildable. Works for mirrors and splitters too. */
	static FName ItemFor(const AActor* Actor);
	static FIntPoint CellOf(const FVector& At);

	/** Where Item would go if the player aims at Aim. Yaw in degrees. */
	FDNIPlacement Evaluate(FName Item, const FHitResult& Aim, float Yaw, const APawn* Player) const;

	/** The build menu, in display order, grouped by category. Unreleased items are left out. */
	TArray<FDNIBuildOffer> GetOffers(const APawn* Player) const;
	/** What placing one Item would take right now. */
	FDNIBuildOffer GetOffer(FName Item, const APawn* Player) const;

	/** Takes one Item from the bag, or its price if there is none, and builds it. Null if refused. The only way things get built in play. */
	AActor* Place(const FDNIPlacement& Where, APawn* Player);

	/** Full value back, contents included; refused if it does not all fit. Mirrors and splitters call this from AltInteract. */
	bool PickUp(AActor* Actor, APawn* Player);
	/** For GetAltHint: "Pick up", or why not. */
	FText GetPickUpHint(const AActor* Actor, const APawn* Player) const;

	/** After loading: whatever rock, floor or river no longer lets stand goes to the bag with its contents, the rest of it to the lift. */
	void SettleAfterLoad(APawn* Player);

	/** Undoes the newest placement of this session exactly: the item comes back, or the coins if it was paid for in coins. */
	bool UndoLast(APawn* Player);
	bool CanUndo() const;

	/** Called by ADNIFoundation. */
	void AddDeck(ADNIFoundation* Deck);
	void RemoveDeck(ADNIFoundation* Deck);
	/** Deck under a cell of the world grid. */
	ADNIFoundation* FindDeck(const FIntPoint& InCell) const;

	FDNIOnBuilt OnBuilt;
	FDNIOnBuilt OnPickedUp;

private:
	/** Rock, machines, people and places to keep clear. Feet is the height the thing stands at. */
	bool IsFree(const FDNIBuildSpec& Spec, const FVector& Feet, double YawDeg, const APawn* Player, FText& Why) const;
	/** Everything the player would get for Actor, and whether it fits. Without bWithItem only the contents: the item itself is refunded. */
	bool FitsInventory(const AActor* Actor, const APawn* Player, bool bWithItem, TArray<FDNIStack>& Out, FText& Why) const;
	bool TakeBack(AActor* Actor, APawn* Player, bool bWithItem);
	bool StillStands(AActor* Actor) const;
	FDNIPlacement EvaluateFoundation(const FHitResult& Aim, const APawn* Player) const;
	bool FindGround(const FVector& At, double& OutZ, FVector& OutNormal) const;

	TMap<FIntPoint, TWeakObjectPtr<ADNIFoundation>> DeckAt;

	struct FStep
	{
		TWeakObjectPtr<AActor> Actor;
		/** Coins this placement took; 0 when it came out of the bag. */
		int32 Paid = 0;
	};
	TArray<FStep> History;
};
