// The small timber lift-house over the top of the lift shaft in the village, with a winch wheel that turns while the lift travels.
#pragma once

#include "GameFramework/Actor.h"
#include "DNILiftHouse.generated.h"

class UStaticMeshComponent;

UCLASS()
class DNI_API ADNILiftHouse : public AActor
{
	GENERATED_BODY()

public:
	ADNILiftHouse();
	virtual void Tick(float DeltaTime) override;

private:
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> House;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Wheel;
	float Angle = 0.f;
};
