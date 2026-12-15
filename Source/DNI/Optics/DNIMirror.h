// The placed mirror: flat glass on a yoke, aimed freely in 3D. Reflectivity comes from the mirror tier upgrade.
#pragma once

#include "Optics/DNIOpticStand.h"
#include "DNIMirror.generated.h"

class UBoxComponent;

/** X = yaw, Y = pitch, degrees. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDNIOnAimChanged, FVector2D, Aim);

UCLASS()
class DNI_API ADNIMirror : public ADNIOpticStand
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
	FVector GetGlassFacing() const;

	/** Share of the light that leaves again right now (Reflectivity, or the upgrade tier when that is below 0). */
	float GetReflectivity() const;

	/** Fires only when the aim really changed. */
	UPROPERTY(BlueprintAssignable, Category = "Mirror") FDNIOnAimChanged OnAimChanged;

	virtual void InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out) override;

	virtual FText GetAimTitle() const override;
	virtual FVector GetHeadLocation(int32 Head) const override { return GetPivotLocation(); }
	virtual FVector GetBeamDirection(int32 Head) const override;
	virtual void AimBeam(int32 Head, const FVector& Direction) override;
	virtual float GetViewClearance() const override { return 98.f; }
	virtual void DrawOpticDebug(ULineBatchComponent* Lines) const override;

	virtual void SaveAim(FArchive& Ar) override;

	/** Fixed share reflected; below 0 = follow the mirror tier upgrade (normal). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mirror|Optics", meta = (ClampMax = 1)) float Reflectivity = -1.f;

	/** Glass half size (width, height). Light landing on the frame outside it is lost. Fits in one cell. */
	UPROPERTY(EditAnywhere, Category = "Mirror|Optics") FVector2D GlassHalfSize = FVector2D(57.0, 57.0);
	UPROPERTY(EditAnywhere, Category = "Mirror|Optics") float FrameWidth = 5.f;

	/** How far the glass sits in front of the pivot. Match it to the panel art. */
	UPROPERTY(EditAnywhere, Category = "Mirror|Optics") float GlassOffset = 3.f;

	UPROPERTY(EditAnywhere, Category = "Mirror|Aim") FVector2D MinAim = FVector2D(-180.0, -80.0);
	UPROPERTY(EditAnywhere, Category = "Mirror|Aim") FVector2D MaxAim = FVector2D(180.0, 89.0);

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void ApplyAim() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
public:
	/** The glass turns on its centre: it must clear the floor even when stood upright. */
	virtual float GetMinPivot() const override { return static_cast<float>(GlassHalfSize.Y) + FrameWidth + 4.f; }
protected:

private:
	virtual void ApplyMeshes() override;

	UPROPERTY(VisibleAnywhere, Category = "Mirror") TObjectPtr<USceneComponent> YawPivot;
	UPROPERTY(VisibleAnywhere, Category = "Mirror") TObjectPtr<USceneComponent> PitchPivot;
	UPROPERTY(VisibleAnywhere, Category = "Mirror") TObjectPtr<UStaticMeshComponent> Yoke;
	UPROPERTY(VisibleAnywhere, Category = "Mirror") TObjectPtr<UStaticMeshComponent> Panel;

	/** FACTORYART's glass quad (SM_Opt_MirrorGlass); empty with the older art. */
	UPROPERTY(VisibleAnywhere, Category = "Mirror") TObjectPtr<UStaticMeshComponent> GlassMesh;

	/** FACTORYART's mirror is 62 cm glass; scaled to 115 cm so it catches a whole 45 cm-radius beam up to ~40 degrees incidence.
	 * The fork only widens to hold it. */
	static constexpr double ArtScale = 1.85;
	static constexpr double ForkScale = 1.3;
	/** The frame shows the mirror tier; swapped when an upgrade is bought. */
	void OnUpgradesChanged();
	int32 ShownTier = -1;
	FDelegateHandle UpgradesHandle;

	/** What light actually hits, so the optics do not depend on the art's collision. */
	UPROPERTY(VisibleAnywhere, Category = "Mirror") TObjectPtr<UBoxComponent> Glass;

	FVector2D Aim = FVector2D::ZeroVector;
	bool bAimSet = false;
};
