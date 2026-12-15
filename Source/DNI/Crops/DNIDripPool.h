// Where the watering can is filled. Only the interaction: the basin, water and drips are the cave's.
#pragma once

#include "Core/DNIGame.h"
#include "GameFramework/Actor.h"
#include "DNIDripPool.generated.h"

class UBoxComponent;

UCLASS()
class ADNIDripPool : public AActor, public IDNIInteractable
{
	GENERATED_BODY()

public:
	ADNIDripPool();

	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;

private:
	UPROPERTY(EditAnywhere, Category = "DNI") TObjectPtr<UBoxComponent> Water;
};
