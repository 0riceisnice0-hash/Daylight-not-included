// Keeps the soil around it wet while a pipe brings water: every planting spot in the 5 x 5 cells with the sprinkler in the middle.
#pragma once

#include "Factory/DNIBuildable.h"
#include "Factory/DNIWater.h"
#include "DNISprinkler.generated.h"

class UAudioComponent;
class UInstancedStaticMeshComponent;

UCLASS()
class ADNISprinkler : public ADNIBuildable, public IDNIWaterUser
{
	GENERATED_BODY()

public:
	ADNISprinkler();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// IDNIWaterUser. The factory subsystem knows it through ADNIBuildable::BeginPlay.
	virtual FIntPoint GetWaterCell() const override;
	virtual float GetWaterWanted() const override { return bThirsty ? LitresPerSecond : 0.f; }
	virtual void ReceiveWater(float InLitresPerSecond) override;

	bool IsSpraying() const { return Pressure > 0.05f; }

	UPROPERTY(EditAnywhere, Category = "DNI") float LitresPerSecond = 1.f;
	/** Half the side of the watered square. */
	UPROPERTY(EditAnywhere, Category = "DNI") float Reach = 250.f;
	/** What every spot in reach soaks up per second at full flow; 1 = a whole soaking. */
	UPROPERTY(EditAnywhere, Category = "DNI") float SoakPerSecond = 0.2f;
	/** Starts when a spot falls below the first, stops when all are above the second. */
	UPROPERTY(EditAnywhere, Category = "DNI") float StartBelow = 0.8f;
	UPROPERTY(EditAnywhere, Category = "DNI") float StopAbove = 0.97f;

private:
	bool Reaches(const FVector& Spot) const;
	void Draw();

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Drops;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UAudioComponent> Hiss;

	bool bThirsty = false;
	float Flow = 0.f;          // share of full flow arriving
	float SinceWater = 0.f;
	float Pressure = 0.f;      // Flow, eased
	float Turn = 0.f;          // degrees
	float Clock = 0.f;
};
