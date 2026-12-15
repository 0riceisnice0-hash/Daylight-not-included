// Moths round the lanterns. Fireflies are LOOK's; these are the lantern moths only. Instanced, drawn only when the player is near.
#pragma once

#include "GameFramework/Actor.h"
#include "DNIHomeCritters.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class DNI_API ADNIHomeCritters : public AActor
{
	GENERATED_BODY()

public:
	ADNIHomeCritters();
	/** World positions of the lanterns the moths circle (about three moths each). */
	void SetCentres(const TArray<FVector>& InCentres);
	virtual void Tick(float DeltaTime) override;

private:
	struct FMoth { int32 Centre; float Radius, Speed, Phase, Height, Bob, Flap; };
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Mesh;
	TArray<FVector> Centres;
	TArray<FMoth> Moths;
	float Clock = 0.f;
};
