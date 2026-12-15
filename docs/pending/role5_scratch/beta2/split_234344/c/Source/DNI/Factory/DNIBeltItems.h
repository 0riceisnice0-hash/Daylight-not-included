// Draws every tomato that rides a belt or hops off one. Holds no game state: the belts own the items.
#pragma once

#include "GameFramework/Actor.h"
#include "DNIBeltItems.generated.h"

class UInstancedStaticMeshComponent;

UCLASS(NotPlaceable, Transient)
class ADNIBeltItems : public AActor
{
	GENERATED_BODY()

public:
	ADNIBeltItems();
	virtual void BeginPlay() override;

	/** A short tumble through the air, purely for the eye. */
	void Hop(const FVector& From, const FVector& To, float Seconds = 0.4f, float Delay = 0.f);

	/** OnBelts: one transform per item riding right now. */
	void Draw(TArray<FTransform>&& OnBelts, float DeltaTime);

private:
	struct FHop { FVector From, To; float Time, Seconds; };
	TArray<FHop> Hops;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Fruit;
};
