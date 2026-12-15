// The shaft of sunlight entering the cave: emits a disc of parallel sample rays.
#pragma once

#include "Core/DNILayout2.h"
#include "Core/DNITypes.h"
#include "GameFramework/Actor.h"
#include "DNISunSource.generated.h"

UCLASS()
class ADNISunSource : public AActor
{
	GENERATED_BODY()

public:
	ADNISunSource();

	/** Append this frame's sample rays. Same order and positions every time. */
	void EmitRays(TArray<FDNILightRay>& Out) const;

	/** Direction the light travels. */
	FVector GetLightDirection() const;

	UFUNCTION(BlueprintCallable, Category = "Sun") void SetEnabled(bool bInEnabled);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun") bool bEnabled = true;

	/** Shine from the actor towards AimPoint. Off = use the actor's forward vector. */
	UPROPERTY(EditAnywhere, Category = "Sun") bool bUseAimPoint = true;
	UPROPERTY(EditAnywhere, Category = "Sun", meta = (EditCondition = "bUseAimPoint")) FVector AimPoint = DNICavern::LightPool;

	UPROPERTY(EditAnywhere, Category = "Sun", meta = (ClampMin = 1)) float BeamRadius = DNICavern::ShaftRadius;

	/** Gameplay data, not a graphics setting: the same at every quality level. */
	UPROPERTY(EditAnywhere, Category = "Sun", meta = (ClampMin = 16, ClampMax = 512)) int32 RayCount = 256;

	/** Share of the light within radius r is (r / BeamRadius) ^ this. 2 = even; lower = brighter core, softer rim. */
	UPROPERTY(EditAnywhere, Category = "Sun", meta = (ClampMin = 1, ClampMax = 2)) float CoreExponent = 1.2f;

	/** Total power over all rays. */
	UPROPERTY(EditAnywhere, Category = "Sun") FLinearColor Power = FLinearColor::White;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};
