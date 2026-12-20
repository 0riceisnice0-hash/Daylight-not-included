// OPTICS (siblings brief): the farmer's target mark. A plain surveyor's stake with a strip of cloth, pushed into the ground where the
// light should land. Spawned and moved by UDNIOpticsSubsystem::SetTargetMark; the ridge aim view draws it on screen (it is far too
// small to see from the ridge without that) with a landing readout. No collision: light, feet and the build grid all ignore it.
#pragma once

#include "GameFramework/Actor.h"
#include "DNITargetMark.generated.h"

class UStaticMeshComponent;

UCLASS(NotPlaceable)
class DNI_API ADNITargetMark : public AActor
{
	GENERATED_BODY()

public:
	ADNITargetMark();

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Mark") TObjectPtr<UStaticMeshComponent> Stake;
	UPROPERTY(VisibleAnywhere, Category = "Mark") TObjectPtr<UStaticMeshComponent> Cloth;
};
