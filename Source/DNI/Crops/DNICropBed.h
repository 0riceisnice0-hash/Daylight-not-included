// The raised bed: v1's timber and soil, with six planting spots along Y. Saves every spot itself.
#pragma once

#include "Core/DNIGame.h"
#include "GameFramework/Actor.h"
#include "DNICropBed.generated.h"

class ADNICropPlant;
class UStaticMeshComponent;

UCLASS()
class ADNICropBed : public AActor, public IDNISaveable
{
	GENERATED_BODY()

public:
	static constexpr int32 SpotCount = 6;

	ADNICropBed();

	int32 GetSpotCount() const { return SpotCount; }
	/** Null before play begins. */
	ADNICropPlant* GetPlant(int32 Spot) const;

	/** Water landing at a point soaks in around it. Amount is what one spot would get right underneath. */
	void AddWaterAt(const FVector& Where, float Amount);

	virtual FName GetSaveId() const override { return TEXT("CropBed"); }
	virtual void SaveState(FArchive& Ar) override;

	UPROPERTY(EditAnywhere, Category = "DNI") float Spacing = 55.f;
	UPROPERTY(EditAnywhere, Category = "DNI") float SoilHeight = 45.f;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Bed;
	UPROPERTY(Transient) TArray<TObjectPtr<ADNICropPlant>> Plants;
};
