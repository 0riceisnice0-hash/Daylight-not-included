// The ghost in the player's hands. Lives on the player character; the controller forwards keys to it and nothing more.
#pragma once

#include "Components/ActorComponent.h"
#include "Factory/DNIBuildSubsystem.h"
#include "DNIPlacementComponent.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * Follows the held hotbar item by itself: hold a buildable and the ghost appears.
 * Controller: LMB pressed/released -> PressPlace/ReleasePlace, R -> Rotate, Z -> Undo. All are safe to call at any time.
 */
UCLASS(ClassGroup = DNI)
class UDNIPlacementComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDNIPlacementComponent();

	/** True while a buildable is in hand, so left mouse and R belong to placement. */
	bool IsPlacing() const { return !Item.IsNone(); }
	bool IsGhostVisible() const { return Placement.bVisible; }
	bool IsGhostValid() const { return Placement.bVisible && Placement.bValid; }
	/** Why it cannot go there, or a remark. For the HUD, next to the crosshair. */
	FText GetNote() const { return Placement.Note; }
	const FDNIPlacement& GetPlacement() const { return Placement; }

	/** From the build menu: this stays in hand, whatever the hotbar holds, until StopBuilding. False if it cannot be had yet. */
	bool Choose(FName InItem);
	/** Back to whatever the hotbar holds. */
	void StopBuilding();
	/** None unless something was chosen in the build menu. */
	FName GetChosen() const { return Chosen; }

	/** Places one; held down, it lays a row of belts or foundations. Returns true if something was placed at once. */
	bool PressPlace();
	void ReleasePlace();
	void Rotate(int32 Steps = 1);
	/** Returns true if something came back. */
	bool Undo();

	/** Set false while a menu or a mirror has the mouse. */
	void SetAllowed(bool bInAllowed) { bAllowed = bInAllowed; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(EditAnywhere, Category = "DNI") float Reach = 600.f;

private:
	void SetItem(FName NewItem);
	void BuildGhost();
	void ClearGhost();
	void UpdateGhost(float DeltaTime);
	void DragTowards(const FHitResult& Hit);
	APawn* GetPawn() const;

	FName Item;
	FName Chosen;
	FDNIPlacement Placement;
	float Yaw = 0.f;
	bool bAllowed = true;
	bool bDragging = false;
	TWeakObjectPtr<AActor> LastDragged;

	/** Eased ghost position, so it clicks into cells instead of teleporting. */
	FVector ShownAt = FVector::ZeroVector;
	FQuat ShownRotation = FQuat::Identity;
	float Pulse = 0.f;

	UPROPERTY(Transient) TObjectPtr<AActor> Ghost;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GhostMaterial;
};
