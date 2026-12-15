// A 2 x 2 m steel deck on legs that reach down to whatever the cave floor is doing. Carries power to what stands on it.
#pragma once

#include "Factory/DNIBuildable.h"
#include "DNIFoundation.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class ADNIFoundation : public ADNIBuildable
{
	GENERATED_BODY()

public:
	ADNIFoundation();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** The actor's origin is the middle of the deck's top. */
	double GetDeckZ() const { return GetActorLocation().Z; }
	void SetPower(float Power);
	/** Feet to the floor again. Called on BeginPlay. */
	void FitLegs();

	/** Decks joined to this one, filled in by the factory subsystem. */
	TArray<TWeakObjectPtr<ADNIFoundation>> Joined;

private:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Deck;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Strip;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Legs;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Feet;
	float ShownPower = -1.f;
};
