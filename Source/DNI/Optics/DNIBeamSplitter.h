// Beam splitter: a glass cube with a half-silvered pane across its diagonal. Half the light passes straight on, half turns 90 degrees.
// The pane turns about the incoming beam, so aiming picks which way the turned half goes.
#pragma once

#include "Optics/DNIOpticStand.h"
#include "DNIBeamSplitter.generated.h"

class UBoxComponent;

UCLASS()
class DNI_API ADNIBeamSplitter : public ADNIOpticStand
{
	GENERATED_BODY()

public:
	static constexpr int32 PassHead = 0;
	static constexpr int32 TurnHead = 1;

	ADNIBeamSplitter();

	virtual void InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out) override;

	virtual int32 GetAimHead() const override { return TurnHead; }
	virtual FText GetAimTitle() const override;
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual FVector GetHeadLocation(int32 InHead) const override;
	virtual FVector GetBeamDirection(int32 InHead) const override;
	virtual void AimBeam(int32 InHead, const FVector& Direction) override;
	virtual void AutoAim(const FVector& Incoming) override;
	virtual void DrawOpticDebug(ULineBatchComponent* Lines) const override;
	virtual void SaveAim(FArchive& Ar) override;

	/** Normal of the half-silvered pane, world. */
	FVector GetPaneNormal() const;

	/** Of what lands on the glass, shared equally by the two halves. */
	UPROPERTY(EditAnywhere, Category = "Splitter", meta = (ClampMin = 0, ClampMax = 1)) float Throughput = 0.92f;
	/** Half size of the glass cube. Big enough to take a whole 45 cm beam. */
	UPROPERTY(EditAnywhere, Category = "Splitter") float CubeHalf = 46.f;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void ApplyAim() override;

private:
	virtual void ApplyMeshes() override;
	/** Sets the cube so light along In turns towards Turn (made square to In). */
	void SetFrame(const FVector& In, const FVector& Turn);

	UPROPERTY(VisibleAnywhere, Category = "Splitter") TObjectPtr<USceneComponent> Head;
	UPROPERTY(VisibleAnywhere, Category = "Splitter") TObjectPtr<UStaticMeshComponent> CubeMesh;
	UPROPERTY(VisibleAnywhere, Category = "Splitter") TObjectPtr<UStaticMeshComponent> PaneMesh;
	UPROPERTY(VisibleAnywhere, Category = "Splitter") TObjectPtr<UBoxComponent> Cube;

	/** Cube frame relative to the actor: X = the light it expects, Y = where it turns that light. */
	FQuat Frame = FQuat::Identity;
	bool bFrameSet = false;
};
