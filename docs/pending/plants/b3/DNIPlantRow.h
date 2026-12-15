// A row of planting spots along an actor's local Y. The crop bed and the planter each have one.
#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "DNIPlantRow.generated.h"

class ADNICropPlant;

UCLASS()
class UDNIPlantRow : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Once, when play begins. */
	void Spawn(int32 Count, float InSpacing, float SoilHeight);

	int32 Num() const { return Plants.Num(); }
	ADNICropPlant* Get(int32 Spot) const;
	float GetSpacing() const { return Spacing; }

	void SaveSpots(FArchive& Ar);

	/** Water landing at a point soaks in around it, whoever the soil belongs to. Amount is what one spot gets right underneath. */
	static void WaterAt(const UWorld* World, const FVector& Where, float Amount);

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY(Transient) TArray<TObjectPtr<ADNICropPlant>> Plants;
	float Spacing = 55.f;
};
