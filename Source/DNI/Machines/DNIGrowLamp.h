// 1 x 1 grow lamp, 25 W: a hooded lamp on a post that gives the beds in the 3 x 3 around it a soft light (tomatoes grow at about half their sunlit speed), straight
// down, through OPTICS' cell light (RegisterCellLight). Weaker than the sun, but it runs anywhere there is power: off-beam farming
// on stored solar power, and a gentle light for mushrooms. No power: the light goes out (and plants see it go).
#pragma once

#include "Machines/DNIMachine.h"
#include "DNIGrowLamp.generated.h"

class USpotLightComponent;

UCLASS()
class DNI_API ADNIGrowLamp : public ADNIMachine
{
	GENERATED_BODY()

public:
	static constexpr float LampWatts = 25.f;
	/** Light per cell, beam units (1 = the whole Perfect Mirror beam). 0.028 grows tomatoes at about half their sunlit speed
	 *  (CROPS' curve: rate = ((I - 0.012) / 0.058) ^ 0.5 = 0.53); mushrooms and strawberries near full speed; chili and sunflower not at all. */
	static constexpr float LightPerCell = 0.028f;
	static constexpr int32 RangeCells = 1;

	ADNIGrowLamp();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaTime) override;

	bool IsLit() const { return bLit; }
	/** INDEX_NONE until OPTICS' cell light exists. */
	int32 GetLightHandle() const { return LightHandle; }

protected:
	virtual FText DescribeState() const override;

private:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Hood;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Panel;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USpotLightComponent> Spot;

	int32 LightHandle = INDEX_NONE;
	bool bLit = false;
	float Shown = 0.f;
	int32 BedsLit = 0;
	float CountClock = 0.f;
};
