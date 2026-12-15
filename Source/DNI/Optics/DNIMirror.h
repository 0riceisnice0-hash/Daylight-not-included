// Mounted mirror. A player-built buildable: place it at the floor point below the pivot and it stays where it is pointed.
#pragma once

#include "Optics/DNIOpticStand.h"
#include "DNIMirror.generated.h"

class UBoxComponent;

/** X = yaw, Y = pitch, degrees. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDNIOnAimChanged, FVector2D, Aim);

UCLASS()
class ADNIMirror : public ADNIOpticStand
{
	GENERATED_BODY()

public:
	ADNIMirror();

	/** Turn by this many degrees. Yaw goes all the way round; pitch stops at the limits. */
	UFUNCTION(BlueprintCallable, Category = "Mirror") void AddAim(float YawDeg, float PitchDeg);
	UFUNCTION(BlueprintCallable, Category = "Mirror") void SetAim(float YawDeg, float PitchDeg);

	/** X = yaw, Y = pitch, degrees, relative to the actor: where the glass faces, not where the beam goes. */
	UFUNCTION(BlueprintPure, Category = "Mirror") FVector2D GetAim() const { return Aim; }
	UFUNCTION(BlueprintPure, Category = "Mirror") FVector2D GetMinAim() const { return MinAim; }
	UFUNCTION(BlueprintPure, Category = "Mirror") FVector2D GetMaxAim() const { return MaxAim; }

	/** World position of the pivot, and the way the glass faces. */
	FVector GetPivotLocation() const;
	FVector GetFacing() const;

	/** Fires only when the aim really changed. */
	UPROPERTY(BlueprintAssignable, Category = "Mirror") FDNIOnAimChanged OnAimChanged;

	virtual void InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out) override;

	virtual FVector GetHeadLocation(int32 Head) const override { return GetPivotLocation(); }
	virtual FVector GetBeamDirection(int32 Head) const override;
	virtual void AimBeam(int32 Head, const FVector& Direction) override;
	virtual float GetViewClearance() const override { return 98.f; }

	virtual void SaveState(FArchive& Ar) override;

	/** Share of the light that leaves again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mirror|Optics", meta = (ClampMin = 0, ClampMax = 1)) float Reflectivity = 0.88f;

	/** Glass half size (width, height). Light landing on the frame outside it is lost. */
	UPROPERTY(EditAnywhere, Category = "Mirror|Optics") FVector2D GlassHalfSize = FVector2D(58.0, 66.0);
	UPROPERTY(EditAnywhere, Category = "Mirror|Optics") float FrameWidth = 6.f;

	/** How far the glass sits in front of the pivot. Match it to SM_Mount_Panel. */
	UPROPERTY(EditAnywhere, Category = "Mirror|Optics") float GlassOffset = 3.f;

	UPROPERTY(EditAnywhere, Category = "Mirror|Aim") FVector2D MinAim = FVector2D(-180.0, -25.0);
	UPROPERTY(EditAnywhere, Category = "Mirror|Aim") FVector2D MaxAim = FVector2D(180.0, 85.0);

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void ApplyAim() override;

private:
	void ApplyMeshes();
	/** Direction of the light arriving at the glass, or the sun's when it is dark. */
	FVector GetIncomingDirection() const;

	UPROPERTY(VisibleAnywhere, Category = "Mirror") TObjectPtr<USceneComponent> YawPivot;
	UPROPERTY(VisibleAnywhere, Category = "Mirror") TObjectPtr<USceneComponent> PitchPivot;
	UPROPERTY(VisibleAnywhere, Category = "Mirror") TObjectPtr<UStaticMeshComponent> Yoke;
	UPROPERTY(VisibleAnywhere, Category = "Mirror") TObjectPtr<UStaticMeshComponent> Panel;

	/** What light actually hits, so the optics do not depend on the art's collision. */
	UPROPERTY(VisibleAnywhere, Category = "Mirror") TObjectPtr<UBoxComponent> Glass;

	FVector2D Aim = FVector2D::ZeroVector;
};
