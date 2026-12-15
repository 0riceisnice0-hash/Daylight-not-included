// Prism (quad splitter): one beam in, four beams out, a quarter turn apart around the prism's upright axis, all at one aimed tilt.
#pragma once

#include "Optics/DNIOpticStand.h"
#include "DNIPrism.generated.h"

class USphereComponent;

UCLASS()
class DNI_API ADNIPrism : public ADNIOpticStand
{
	GENERATED_BODY()

public:
	static constexpr int32 HeadCount = 4;

	ADNIPrism();

	virtual void InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out) override;

	virtual FText GetAimTitle() const override;
	virtual FVector GetHeadLocation(int32 InHead) const override;
	virtual FVector GetBeamDirection(int32 InHead) const override;
	virtual void AimBeam(int32 InHead, const FVector& Direction) override;
	virtual void AutoAim(const FVector& Incoming) override;
	virtual void DrawOpticDebug(ULineBatchComponent* Lines) const override;
	virtual void SaveAim(FArchive& Ar) override;

	/** Of what lands on the prism, shared equally by the four beams. */
	UPROPERTY(EditAnywhere, Category = "Prism", meta = (ClampMin = 0, ClampMax = 1)) float Throughput = 0.92f;
	UPROPERTY(EditAnywhere, Category = "Prism") float Radius = 46.f;
	/** Tilt limits of the fan, degrees (negative = down). */
	UPROPERTY(EditAnywhere, Category = "Prism") FVector2D PitchLimits = FVector2D(-70.0, 35.0);

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void ApplyAim() override;

private:
	virtual void ApplyMeshes() override;
	void SetFan(double Yaw, double Pitch);

	UPROPERTY(VisibleAnywhere, Category = "Prism") TObjectPtr<USceneComponent> Head;
	UPROPERTY(VisibleAnywhere, Category = "Prism") TObjectPtr<UStaticMeshComponent> Crystal;
	UPROPERTY(VisibleAnywhere, Category = "Prism") TObjectPtr<USphereComponent> Sensor;

	/** Beam 0's yaw (relative to the actor) and the shared pitch, degrees. */
	double FanYaw = 0.0;
	double FanPitch = -20.0;
	bool bFanSet = false;
};
