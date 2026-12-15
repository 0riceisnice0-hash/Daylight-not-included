// The Perfect Mirror outside in daylight, with its stand, a blazing sun glint, and the outside portal (grass, sky, a glimpse of town roofs).
// Place one at the CENTRE OF THE GLASS (DNIHollow::PerfectMirror). Visual only: the beam itself is OPTICS' sun source.
#pragma once

#include "GameFramework/Actor.h"
#include "DNIPerfectMirror.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

UCLASS()
class DNI_API ADNIPerfectMirror : public AActor
{
	GENERATED_BODY()

public:
	ADNIPerfectMirror();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Direction the sunlight travels before the mirror (unit). Any plausible sun: the panel tilts to send it down OutDirection. */
	UPROPERTY(EditAnywhere, Category = "DNI") FVector SunTravel = FVector(-0.30f, 0.15f, -0.94f);
	/** Direction the reflected beam travels (unit): down the tunnel. */
	UPROPERTY(EditAnywhere, Category = "DNI") FVector OutDirection = FVector(0.8660254f, 0.f, -0.5f);   // set from DNIHollow::SunDirection in the constructor
	/** World Z of the plateau the stand stands on. The stand is stretched to reach the glass. */
	UPROPERTY(EditAnywhere, Category = "DNI") float GroundZ = 6400.f;
	UPROPERTY(EditAnywhere, Category = "DNI") bool bPortal = true;
	/** Rotates the fixed tilt to a new sun (for a later day cycle). */
	void SetSun(const FVector& NewSunTravel);

private:
	void Layout();

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Stand;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Panel;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Glint;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ground;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mound;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Town;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Sky;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GlintMat;
};
