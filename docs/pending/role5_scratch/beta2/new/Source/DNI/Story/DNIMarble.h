#pragma once

#include "Core/DNIGame.h"
#include "GameFramework/Actor.h"
#include "DNIMarble.generated.h"

/** The green marble Pim dropped down the crack. Lies at the edge of the light until somebody picks it up; counts Found.Marble. */
UCLASS()
class DNI_API ADNIMarble : public AActor, public IDNIInteractable
{
	GENERATED_BODY()

public:
	ADNIMarble();

	virtual void BeginPlay() override;

	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<class USphereComponent> Reach;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<class UStaticMeshComponent> Ball;
};
