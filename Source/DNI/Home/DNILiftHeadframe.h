// Set dressing for the produce lift: a timber headframe round the cage, the rope up the shaft, a stone collar where the shaft meets the roof,
// and pulleys that turn while the lift runs. The lift's own logic and cage are BUILDER's (ADNIProduceLift); this only dresses it.
// Place at DNIHollow::LiftPos.
#pragma once

#include "GameFramework/Actor.h"
#include "DNILiftHeadframe.generated.h"

class UStaticMeshComponent;

UCLASS()
class DNI_API ADNILiftHeadframe : public AActor
{
	GENERATED_BODY()

public:
	ADNILiftHeadframe();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** The shaft's top (the surface level). The rope runs to it. */
	UPROPERTY(EditAnywhere, Category = "DNI") float RopeTopZ = 6400.f;
	/** How wide the carved shaft is; the collar is stretched to fit. */
	UPROPERTY(EditAnywhere, Category = "DNI") float ShaftWidth = 400.f;
	/** Turns the pulleys. +1 up, -1 down, 0 still. Driven from the lift's phase unless set by hand. */
	UPROPERTY(EditAnywhere, Category = "DNI") float Spin = 0.f;

private:
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> PulleyLow;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> PulleyHigh;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Rope;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Collar;
	float Angle = 0.f;
};
