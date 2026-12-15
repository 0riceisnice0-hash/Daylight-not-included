// An old mine corner in the dark far end of the Hollow: rails along the -X wall strip (the 100 cm margin that is not buildable), a cart,
// collapsed shoring, glowcap groves, crystals, and a small pool in the south-west corner. Uses FACTORYART's SM_Biome_* meshes. Off the beam.
#pragma once

#include "GameFramework/Actor.h"
#include "DNIMineCorner.generated.h"

UCLASS()
class DNI_API ADNIMineCorner : public AActor
{
	GENERATED_BODY()

public:
	ADNIMineCorner();
	virtual void BeginPlay() override;

private:
	class UStaticMeshComponent* Put(const TCHAR* Mesh, const FVector& Where, float Yaw, float Scale = 1.f);
	void Light(const FVector& Where, const FLinearColor& Colour, float Candela, float Radius);
	float FloorAt(const FVector& P) const;
};
