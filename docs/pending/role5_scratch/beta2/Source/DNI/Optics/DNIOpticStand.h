// What the mounted mirror and the splitter share: a foot on the floor, being aimed by hand, being placed and picked up.
#pragma once

#include "Core/DNIGame.h"
#include "Core/DNITypes.h"
#include "GameFramework/Actor.h"
#include "Optics/DNIAimable.h"
#include "DNIOpticStand.generated.h"

class USoundBase;
class UStaticMeshComponent;

UCLASS(Abstract)
class ADNIOpticStand : public AActor, public IDNIOpticalSurface, public IDNIAimable, public IDNIInteractable, public IDNISaveable
{
	GENERATED_BODY()

public:
	ADNIOpticStand();

	/** Call once when a player has just built it, never for a load. The head swings up and settles, beam and all. */
	virtual void OnPlaced(APawn* Player);

	// IDNIInteractable
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;
	virtual FText GetAltHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void AltInteract(APawn* Player, UPrimitiveComponent* Part) override;

	// IDNIOpticalSurface, IDNIAimable and IDNISaveable::SaveState are left to the subclasses.
	virtual void InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out) override {}
	virtual FVector GetHeadLocation(int32 Head) const override { return GetActorLocation(); }
	virtual FVector GetBeamDirection(int32 Head) const override { return GetActorForwardVector(); }
	virtual void AimBeam(int32 Head, const FVector& Direction) override {}
	virtual void SaveState(FArchive& Ar) override {}

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category = "Stand") float PivotHeight = 150.f;
	UPROPERTY(EditAnywhere, Category = "Stand") float FootRadius = 35.f;

	UPROPERTY(EditAnywhere, Category = "Sound") TObjectPtr<USoundBase> PlacedSound;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Move everything above the foot to match the aim plus the current swing, and ask for a solve. */
	virtual void ApplyAim() {}
	void RequestSolve() const;

	/** Degrees the head is still swinging after being placed, and how far it still has to rise. Both end at exactly 0. */
	float GetSwing() const { return Swing; }
	float GetDrop() const { return Drop; }

	UPROPERTY(VisibleAnywhere, Category = "Stand") TObjectPtr<USceneComponent> FloorRoot;
	UPROPERTY(VisibleAnywhere, Category = "Stand") TObjectPtr<UStaticMeshComponent> Base;

private:
	float SettleTime = -1.f;
	float Swing = 0.f;
	float Drop = 0.f;
};
