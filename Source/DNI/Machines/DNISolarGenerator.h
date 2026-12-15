// 2 x 2 solar generator: a panel on a gimbal that turns to the light it gets. Output = credited light x 100 W (x upgrade).
// The dial needle, the lamp, the glowing cells and a soft light all show the output from across the cave.
#pragma once

#include "Core/DNITypes.h"
#include "Machines/DNIMachine.h"
#include "DNISolarGenerator.generated.h"

class UPointLightComponent;

UCLASS()
class DNI_API ADNISolarGenerator : public ADNIMachine, public IDNILightReceiver
{
	GENERATED_BODY()

public:
	/** Watts for the whole Perfect Mirror beam. */
	static constexpr float WattsPerBeam = 100.f;

	ADNISolarGenerator();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaTime) override;
	virtual void ReceiveLight(const FDNIReceivedLight& Light) override {}

	/** Watts made now (smoothed). */
	float GetWatts() const { return Watts; }
	/** Light credited now, 1 = whole beam. */
	float GetLight() const { return Smoothed; }
	/** Where the light volume was last sent to OPTICS (for Report). */
	FVector GetPanelAt() const { return SentAt; }

	/** Self-test: ignore the solver and pretend this much light lands (negative = use the solver again). */
	void SetTestLight(float Light) { TestLight = Light; }

protected:
	virtual void SaveMachine(FArchive& Ar) override;
	virtual FText DescribeState() const override;

private:
	FTransform PanelTransform() const;

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Mast;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> Gimbal;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Panel;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> PanelFrame;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> DialPost;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Dial;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> NeedlePivot;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Needle;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UPointLightComponent> Glow;

	int32 VolumeHandle = INDEX_NONE;
	FQuat ShownPanel = FQuat::Identity;
	FQuat SentPanel = FQuat::Identity;
	FVector SentAt = FVector::ZeroVector;
	float Smoothed = 0.f;
	float Watts = 0.f;
	float NeedleAt = 0.f;
	float TestLight = -1.f;
	bool bHumming = false;
};
