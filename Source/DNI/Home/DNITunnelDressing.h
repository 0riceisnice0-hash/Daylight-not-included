// Timber frames in the slope tunnel (DNIHollow::TunnelFrames) and lanterns on the ramp's parapet posts. Spawned by ADNIHome.
#pragma once

#include "GameFramework/Actor.h"
#include "DNITunnelDressing.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class DNI_API ADNITunnelDressing : public AActor
{
	GENERATED_BODY()

public:
	ADNITunnelDressing();
	virtual void BeginPlay() override;

	/** Distance along the ramp between lanterns (the layout has parapet posts every 320 cm). */
	UPROPERTY(EditAnywhere, Category = "DNI") float LampEvery = 640.f;
	UPROPERTY(EditAnywhere, Category = "DNI") int32 LampCount = 7;

private:
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Frames;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Lamps;
};
