// Lens (concentrator): squeezes a beam to half its width, so four times the light per cell, for a small loss. Keeps the beam's direction.
#pragma once

#include "Optics/DNIOpticStand.h"
#include "DNILens.generated.h"

class USphereComponent;

UCLASS()
class DNI_API ADNILens : public ADNIOpticStand
{
	GENERATED_BODY()

public:
	ADNILens();

	virtual void InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out) override;
	virtual bool CanAim() const override { return false; }
	virtual FVector GetHeadLocation(int32 InHead) const override;
	virtual FVector GetBeamDirection(int32 InHead) const override { return GetIncomingDirection(); }
	virtual void DrawOpticDebug(ULineBatchComponent* Lines) const override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category = "Lens", meta = (ClampMin = 0, ClampMax = 1)) float Throughput = 0.92f;
	/** Outgoing beam width over incoming. */
	UPROPERTY(EditAnywhere, Category = "Lens", meta = (ClampMin = 0.2, ClampMax = 1)) float Squeeze = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Lens") float Radius = 46.f;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void ApplyAim() override;

private:
	virtual void ApplyMeshes() override;

	UPROPERTY(VisibleAnywhere, Category = "Lens") TObjectPtr<USceneComponent> Head;
	UPROPERTY(VisibleAnywhere, Category = "Lens") TObjectPtr<UStaticMeshComponent> Glass;
	UPROPERTY(VisibleAnywhere, Category = "Lens") TObjectPtr<USphereComponent> Sensor;
	/** The lens turns itself square to whatever light it is given, slowly. */
	FVector Facing = FVector::ForwardVector;
};
