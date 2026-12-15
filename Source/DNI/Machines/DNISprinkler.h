// 1 x 1 sprinkler: waters the beds within 2 cells (the 5 x 5 around it) when any of them is getting dry.
// 5 W while spraying, 0.5 W waiting. The head spins and throws arcs of droplets drawn in code.
#pragma once

#include "Machines/DNIMachine.h"
#include "DNISprinkler.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class DNI_API ADNISprinkler : public ADNIMachine
{
	GENERATED_BODY()

public:
	static constexpr float SprayWatts = 5.f;
	static constexpr float IdleWatts = 0.5f;
	static constexpr int32 RangeCells = 2;
	/** Soil moisture per second given to every bed in range while spraying (soaked = 1). */
	static constexpr float WaterPerSecond = 0.12f;
	/** Starts when a bed in range is below this, stops when all are above StopAbove (or after MaxSpray seconds). */
	static constexpr float StartBelow = 0.5f;
	static constexpr float StopAbove = 0.92f;
	static constexpr float MinSpray = 3.f;
	static constexpr float MaxSpray = 10.f;

	ADNISprinkler();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaTime) override;

	bool IsSpraying() const { return bSpraying; }
	int32 GetBedsInRange() const { return BedsInRange; }
	/** Self-test: start a spray now. */
	void ForceSpray() { bForce = true; }

protected:
	virtual FText DescribeState() const override;

private:
	void Survey(float& OutDriest, float& OutWettest);
	void DrawSpray(float DeltaTime);

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Plate;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Post;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> Head;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> HeadMesh;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> NozzleA;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> NozzleB;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Drops;

	TArray<TWeakObjectPtr<AActor>> Beds;
	int32 BedsInRange = 0;
	float SurveyClock = 0.f;
	float SprayTime = 0.f;
	float Flow = 0.f;
	float Spin = 0.f;
	float DropClock = 0.f;
	bool bSpraying = false;
	bool bForce = false;
	bool bHissing = false;
	/** Driest bed last time it looked, for the hint. Negative when unknown. */
	float Driest = -1.f;
};
