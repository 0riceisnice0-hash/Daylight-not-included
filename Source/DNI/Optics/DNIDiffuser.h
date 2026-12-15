// Diffuser: a frosted dome on a post. A beam landing on it becomes soft light over a square of cells below; higher = wider and dimmer.
#pragma once

#include "Optics/DNIOpticStand.h"
#include "DNIDiffuser.generated.h"

class USphereComponent;
class USpotLightComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;

/** One lit cell under a diffuser. Shares add up to 1 over the square (blocked cells keep their share and lose it). */
struct FDNIGlowCell
{
	FIntPoint Cell = FIntPoint::ZeroValue;
	int32 Level = 0;
	float Share = 0.f;
	bool bBlocked = false;
	FVector Point = FVector::ZeroVector;
};

UCLASS()
class DNI_API ADNIDiffuser : public ADNIOpticStand
{
	GENERATED_BODY()

public:
	ADNIDiffuser();

	virtual void InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out) override;
	virtual bool CanAim() const override { return false; }
	virtual bool FitsHeightToLight() const override { return false; }
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void DrawOpticDebug(ULineBatchComponent* Lines) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** Cells it lights, with their shares. Cached; occlusion is re-checked about once a second. */
	void GetGlowCells(TArray<FDNIGlowCell, TInlineAllocator<96>>& Out) const;
	/** Half size of the lit square in cells (1 = 3 x 3) for the level it stands on. */
	int32 GetSquareHalf() const;
	/** Called by the solver after spreading: what went out as glow this solve. */
	void SetGlowPower(const FLinearColor& Power);
	float GetGlowPower() const { return GlowPower.GetLuminance(); }
	FVector GetDomeCentre() const;

	/** Of what lands on the dome, the share that comes out as glow. */
	UPROPERTY(EditAnywhere, Category = "Diffuser", meta = (ClampMin = 0, ClampMax = 1)) float Throughput = 0.85f;
	UPROPERTY(EditAnywhere, Category = "Diffuser") float DomeRadius = 40.f;
	/** DomeMesh centre above the actor's floor. */
	UPROPERTY(EditAnywhere, Category = "Diffuser") float DomeHeight = 58.f;
	/** Brightness of the visible glow light for a full beam. Looks only. */
	UPROPERTY(EditAnywhere, Category = "Diffuser|Look") float GlowLightIntensity = 14.f;
	UPROPERTY(EditAnywhere, Category = "Diffuser|Look") FLinearColor GlowColour = FLinearColor(1.f, 0.83f, 0.6f);

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void ApplyAim() override;

private:
	virtual void ApplyMeshes() override;
	void UpdateLook();

	UPROPERTY(VisibleAnywhere, Category = "Diffuser") TObjectPtr<UStaticMeshComponent> DomeMesh;
	UPROPERTY(VisibleAnywhere, Category = "Diffuser") TObjectPtr<USphereComponent> Sensor;
	UPROPERTY(VisibleAnywhere, Category = "Diffuser") TObjectPtr<USpotLightComponent> GlowLight;
	UPROPERTY(VisibleAnywhere, Category = "Diffuser") TObjectPtr<UPointLightComponent> DomeLight;
	UPROPERTY(VisibleAnywhere, Category = "Diffuser") TObjectPtr<UStaticMeshComponent> Square;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SquareMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> DomeMaterial;

	FLinearColor GlowPower = FLinearColor::Black;
	float ShownPower = 0.f;
	int32 LastGlowSolve = -1;

	mutable TArray<FDNIGlowCell, TInlineAllocator<96>> Cached;
	mutable FTransform CachedAt = FTransform(FVector(UE_BIG_NUMBER));
	mutable double CachedTime = -100.0;
};
