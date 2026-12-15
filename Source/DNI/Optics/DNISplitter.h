// Beam splitter: whatever lands on its glass globe leaves as two equal, narrower beams, each aimed by its own head.
#pragma once

#include "Optics/DNIOpticStand.h"
#include "DNISplitter.generated.h"

class USphereComponent;

UCLASS()
class ADNISplitter : public ADNIOpticStand
{
	GENERATED_BODY()

public:
	static constexpr int32 HeadCount = 2;      // 0 is on the left seen from behind, 1 on the right

	ADNISplitter();

	virtual void InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out) override;

	virtual int32 HeadFromPart(const UPrimitiveComponent* Part) const override;
	virtual FVector GetHeadLocation(int32 Head) const override;
	virtual FVector GetBeamDirection(int32 Head) const override;
	virtual void AimBeam(int32 Head, const FVector& Direction) override;
	virtual float GetViewClearance() const override { return 70.f; }

	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void SaveState(FArchive& Ar) override;

	/** Share of the light that leaves again, over both heads together. */
	UPROPERTY(EditAnywhere, Category = "Splitter", meta = (ClampMin = 0, ClampMax = 1)) float Throughput = 0.94f;
	UPROPERTY(EditAnywhere, Category = "Splitter") float GlobeRadius = 48.f;
	/** Outgoing beam width over incoming. Below 1 the beams come out narrower and stronger. */
	UPROPERTY(EditAnywhere, Category = "Splitter", meta = (ClampMin = 0.2, ClampMax = 1)) float Narrowing = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Splitter") FVector2D PitchLimits = FVector2D(-65.0, 75.0);

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void ApplyAim() override;

private:
	void ApplyMeshes();

	UPROPERTY(VisibleAnywhere, Category = "Splitter") TObjectPtr<USceneComponent> Neck;
	UPROPERTY(VisibleAnywhere, Category = "Splitter") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "Splitter") TObjectPtr<USphereComponent> Globe;
	UPROPERTY(VisibleAnywhere, Category = "Splitter") TArray<TObjectPtr<USphereComponent>> HeadTargets;
	UPROPERTY(VisibleAnywhere, Category = "Splitter") TArray<TObjectPtr<UStaticMeshComponent>> HeadMeshes;

	/** Yaw and pitch of each head relative to the actor. */
	FVector2D Aims[HeadCount] = { FVector2D(-14.0, -5.0), FVector2D(14.0, -5.0) };
};
