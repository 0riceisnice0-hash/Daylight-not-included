// The source of all light: the Perfect Mirror's steady beam down the slope tunnel. Emits a disc of parallel sample rays.
#pragma once

#include "Optics/DNIOpticsLayout.h"
#include "Core/DNITypes.h"
#include "GameFramework/Actor.h"
#include "DNISunSource.generated.h"

class UPrimitiveComponent;

UCLASS()
class DNI_API ADNISunSource : public AActor
{
	GENERATED_BODY()

public:
	ADNISunSource();

	/** Append this frame's sample rays. Same order and positions every time. */
	virtual void EmitRays(TArray<FDNILightRay>& Out) const;

	/** Direction the light travels. */
	virtual FVector GetLightDirection() const;

	/** Valley sources (the ridge collector): kilometre rays, open-air loss, heightfield occlusion. */
	virtual bool IsLongRange() const { return false; }

	UFUNCTION(BlueprintCallable, Category = "Sun") void SetEnabled(bool bInEnabled);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun") bool bEnabled = true;

	/** Shine from the actor towards AimPoint. Off = use the actor's forward vector. */
	UPROPERTY(EditAnywhere, Category = "Sun") bool bUseAimPoint = true;
	UPROPERTY(EditAnywhere, Category = "Sun", meta = (EditCondition = "bUseAimPoint")) FVector AimPoint = DNIOpticsLayout::SourceAim();

	UPROPERTY(EditAnywhere, Category = "Sun", meta = (ClampMin = 1)) float BeamRadius = DNIOpticsLayout::SourceRadius();

	/** Gameplay data, not a graphics setting: the same at every quality level. */
	UPROPERTY(EditAnywhere, Category = "Sun", meta = (ClampMin = 16, ClampMax = 512)) int32 RayCount = 320;

	/** Share of the light within radius r is (r / BeamRadius) ^ this. 2 = even; lower = brighter core, softer rim. */
	UPROPERTY(EditAnywhere, Category = "Sun", meta = (ClampMin = 1, ClampMax = 2)) float CoreExponent = 1.7f;

	/** Distance from the source before light is inside the cave and starts to fade. Negative = from the layout's SlopePortal. */
	UPROPERTY(EditAnywhere, Category = "Sun") float FreeLength = -1.f;
	virtual float GetFreeLength() const;

	/** Total power over all rays. */
	UPROPERTY(EditAnywhere, Category = "Sun") FLinearColor Power = FLinearColor::White;

	/**
	 * Small parts around the source that its own rays pass through (the Perfect Mirror's panel and frame).
	 * Per component, not per actor: HOME's Perfect Mirror actor also carries the big plateau and sky meshes.
	 * Found again at most every 2 s, so a housing spawned after the source is still found.
	 */
	const TArray<TWeakObjectPtr<UPrimitiveComponent>>& GetHousing() const;
	/**
	 * The solver found a source ray stopped by Part right at the source. If Part is small (a prop, not rock), it joins the housing
	 * and true is returned: trace again. Needed because overlap queries miss meshes with complex-only collision.
	 */
	bool AdoptHousing(UPrimitiveComponent* Part, double HitDistance) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void FindHousing() const;
	mutable TArray<TWeakObjectPtr<UPrimitiveComponent>> Housing;
	mutable double HousingTime = -1.0;
};
