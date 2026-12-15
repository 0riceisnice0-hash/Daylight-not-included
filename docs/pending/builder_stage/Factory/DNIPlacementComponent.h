// The ghost in the player's hands: where the held buildable would go, the drag line or L path, cost, colours, grid overlay.
// Lives on the player character. PLAYER's controller forwards keys to it and nothing more.
#pragma once

#include "Components/ActorComponent.h"
#include "Factory/DNIBuildSubsystem.h"
#include "DNIPlacementComponent.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;

/**
 * Follows the held hotbar item by itself, or what the build menu chose: hold a buildable and the ghost appears.
 * LMB down/up -> PressPlace/ReleasePlace (held between = drag), R -> Rotate, Z -> Undo, RMB tap -> Cancel,
 * wheel while UsesHeight() -> AdjustHeight. All are safe to call at any time.
 */
UCLASS(ClassGroup = DNI)
class DNI_API UDNIPlacementComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDNIPlacementComponent();

	/** True while a buildable is in hand, so left mouse and R belong to placement. */
	bool IsPlacing() const { return !Item.IsNone(); }
	FName GetItem() const { return Item; }
	bool IsGhostVisible() const { return Placement.bVisible; }
	bool IsGhostValid() const { return Placement.bVisible && Plan.CanBuildAny(); }
	bool IsDragging() const { return bDragging; }
	/** Why it cannot go there, or a remark. For the HUD, next to the crosshair. */
	FText GetNote() const { return Plan.Note.IsEmpty() ? Placement.Note : Plan.Note; }
	/** The piece under the cursor (first piece of the plan). */
	const FDNIPlacement& GetPlacement() const { return Placement; }
	/** Everything the press or drag would build now. */
	const FDNIBuildPlan& GetPlan() const { return Plan; }

	/** From the build menu: this stays in hand, whatever the hotbar holds, until StopBuilding. False if it cannot be had yet. */
	bool Choose(FName InItem);
	/** Back to whatever the hotbar holds. */
	void StopBuilding();
	/** None unless something was chosen in the build menu. */
	FName GetChosen() const { return Chosen; }

	/** LMB down. Drag items start a line; others are placed at once. True if something was placed or a drag began. */
	bool PressPlace();
	/** LMB up: builds the drag. */
	void ReleasePlace();
	/** RMB tap: drops a drag in progress, else puts the item away. True if it did something. */
	bool Cancel();
	void Rotate(int32 Steps = 1);
	/** Returns true if something came back. */
	bool Undo();
	/** Belts: the target level of the path, relative to where it starts. Ramps go in by themselves. */
	bool AdjustHeight(int32 Delta);
	int32 GetHeight() const { return HeightOffset; }
	bool UsesHeight() const;

	/** Set false while a menu or a mirror has the mouse. */
	void SetAllowed(bool bInAllowed) { bAllowed = bInAllowed; }

	/** Tests and scripted players: aim at this cell instead of the crosshair. Clear with bOn = false. */
	void SetAimOverride(bool bOn, const FIntVector& Cell = FIntVector::ZeroValue);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(EditAnywhere, Category = "DNI") float Reach = 900.f;

private:
	void SetItem(FName NewItem);
	APawn* GetPawn() const;
	/** The cell the crosshair points at for this item, and whether it is the far end of a belt being continued. */
	bool FindTarget(FIntVector& OutCell) const;
	/** Anchor for a footprint so that the cursor cell is near its middle. */
	FIntVector AnchorFor(UClass* Class, const FIntVector& Cell) const;
	void UpdatePlan();
	void ShowGhosts(float DeltaTime);
	void ClearGhosts();
	AActor* MakeGhost(UClass* Class);
	void ShowOverlay(bool bOn, const FVector& Centre);
	void PushReadout() const;

	FName Item;
	FName Chosen;
	FDNIPlacement Placement;
	FDNIBuildPlan Plan;
	int32 Rot = 0;
	int32 HeightOffset = 0;
	bool bAllowed = true;
	bool bDragging = false;
	FIntVector DragStart = FIntVector::ZeroValue;
	FIntVector Cursor = FIntVector::ZeroValue;
	bool bHasCursor = false;
	int32 FirstAxis = -1;
	bool bAimOverride = false;
	FIntVector AimOverride = FIntVector::ZeroValue;
	float Pulse = 0.f;
	bool bOverlayOn = false;

	struct FGhost
	{
		TObjectPtr<AActor> Actor;
		TObjectPtr<UMaterialInstanceDynamic> Paint;
		FVector ShownAt = FVector::ZeroVector;
		bool bInUse = false;
	};
	TArray<FGhost> Ghosts;
	UPROPERTY(Transient) TArray<TObjectPtr<UObject>> KeepAlive;
};
