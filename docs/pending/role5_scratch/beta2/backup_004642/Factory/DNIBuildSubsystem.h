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

	/** Takes one Item from the player and builds it. Null if refused. The only way things get built in play. */
	AActor* Place(const FDNIPlacement& Where, APawn* Player);

	/** Full value back, contents included; refused if it does not all fit. Mirrors and splitters call this from AltInteract. */
	bool PickUp(AActor* Actor, APawn* Player);
	/** For GetAltHint: "Pick up", or why not. */
	FText GetPickUpHint(const AActor* Actor, const APawn* Player) const;

	/** Takes back the newest thing placed this session. */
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
	bool FitsInventory(const AActor* Actor, const APawn* Player, TArray<FDNIStack>& Out, FText& Why) const;
	FDNIPlacement EvaluateFoundation(const FHitResult& Aim, const APawn* Player) const;
	bool FindGround(const FVector& At, double& OutZ, FVector& OutNormal) const;

	TMap<FIntPoint, TWeakObjectPtr<ADNIFoundation>> DeckAt;
	TArray<TWeakObjectPtr<AActor>> History;
};
