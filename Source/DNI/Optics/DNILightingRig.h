// Everything that lights the cave except the beam. One per level, at the world origin.
#pragma once

#include "Core/DNILayout3.h"
#include "Core/DNITypes.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "DNILightingRig.generated.h"

class ADNIBeamVisuals;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UDirectionalLightComponent;
class UMaterialInstanceDynamic;
class UExponentialHeightFogComponent;
class UPointLightComponent;
class UPostProcessComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class USpotLightComponent;

/** A patch of dim light hanging in the dark. Rock between and in front of them stays black, which is what shows the distance. */
USTRUCT()
struct FDNICavePool
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Pool") FVector Location = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, Category = "Pool") float Radius = 1000.f;
	UPROPERTY(EditAnywhere, Category = "Pool") float Intensity = 1.f;
	UPROPERTY(EditAnywhere, Category = "Pool") FLinearColor Colour = FLinearColor(0.30f, 0.50f, 0.85f);
	/** Casts shadows on higher quality levels. Only worth it where a column or ledge cuts across the pool. */
	UPROPERTY(EditAnywhere, Category = "Pool") bool bShadow = false;
};

/** A warm lantern. Light only: it never feeds a plant or a generator, because only the optics solver does that. */
USTRUCT()
struct FDNILantern
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Lantern") FVector Location = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, Category = "Lantern") float Radius = 700.f;
	UPROPERTY(EditAnywhere, Category = "Lantern") float Intensity = 2.f;
	UPROPERTY(EditAnywhere, Category = "Lantern") FLinearColor Colour = FLinearColor(1.f, 0.60f, 0.26f);
	/** Lanterns that cast a shadow on High and up (the hut's own: a post or a table throws a soft shadow). */
	UPROPERTY(EditAnywhere, Category = "Lantern") bool bShadow = false;
};

UCLASS()
class ADNILightingRig : public AActor
{
	GENERATED_BODY()

public:
	ADNILightingRig();

	virtual void Tick(float DeltaTime) override;

	/** Push the properties below into the components. Runs on construction, on play and when a graphics CVar changes. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Rig") void ApplyRig();

	/** The Hollow's frame (docs/BETA2_DESIGN.md section 1), cm. WORLD's DNILayout3.h has the final numbers: set these from it. */
	UPROPERTY(EditAnywhere, Category = "Rig|Hollow") FVector SunDirection = DNIHollow::SunDirection;
	/** Where the tunnel comes out into the hall (top of the ramp). */
	UPROPERTY(EditAnywhere, Category = "Rig|Hollow") FVector TunnelMouth = DNIHollow::SlopePortal;
	UPROPERTY(EditAnywhere, Category = "Rig|Hollow") FVector HomeCentre = FVector(2750.0, 1650.0, 0.0);
	/** Where the beam lands on the floor: the permanently bleached stone, and the line crystals glint along. Written to MPC_DNI_Light. */
	UPROPERTY(EditAnywhere, Category = "Rig|Hollow") FVector Sunspot = DNIHollow::SunspotCentre;
	/** Half-sizes of the bleached patch and its worn ring (X along the beam, Y across). The beam itself is about 45 cm in radius. */
	UPROPERTY(EditAnywhere, Category = "Rig|Hollow") FVector2D SunspotRadii = FVector2D(160.0, 85.0);

	/** Warm honey light in and round the hut. Cosy, and never a plant light. */
	UPROPERTY(EditAnywhere, Category = "Rig|Home") TArray<FDNILantern> Lanterns;
	UPROPERTY(EditAnywhere, Category = "Rig|Home", meta = (ClampMin = 0)) float LanternScale = 1.f;
	/** How far a lantern's brightness wanders, as a fraction. A candle breathes; it does not strobe. */
	UPROPERTY(EditAnywhere, Category = "Rig|Home", meta = (ClampMin = 0, ClampMax = 0.2)) float LanternFlicker = 0.035f;

	/** Fireflies drifting round home. The count is the most drawn; dni.Fireflies lowers it. */
	UPROPERTY(EditAnywhere, Category = "Rig|Fireflies") float FireflyRadius = 900.f;
	UPROPERTY(EditAnywhere, Category = "Rig|Fireflies") float FireflyBrightness = 2.4f;
	UPROPERTY(EditAnywhere, Category = "Rig|Fireflies") FLinearColor FireflyColour = FLinearColor(1.f, 0.80f, 0.38f);

	/** The first one or two sit over the farm, the rest mark out the far side. Change the count only in the defaults: components are made once. */
	UPROPERTY(EditAnywhere, Category = "Rig|Ambient") TArray<FDNICavePool> Pools;
	UPROPERTY(EditAnywhere, Category = "Rig|Ambient", meta = (ClampMin = 0)) float FarmFill = 1.f;
	UPROPERTY(EditAnywhere, Category = "Rig|Ambient", meta = (ClampMin = 0)) float FarPools = 3.0f;   // CRAFT V5: was 2.2; the hall went black beyond ~5 m with the scanned rock

	/** Barely-there light over everything, from above and weaker from below, so dark rock keeps its shape. */
	UPROPERTY(EditAnywhere, Category = "Rig|Ambient", meta = (ClampMin = 0)) float ShapeLight = 1.5f;   // CRAFT V5: was 0.65. Unshadowed cool key from above: rock keeps form across the hall
	UPROPERTY(EditAnywhere, Category = "Rig|Ambient") FLinearColor ShapeColour = FLinearColor(0.56f, 0.64f, 0.80f);   // cooler: blue-grey rock, warmth comes from sun and lamps

	/** Soft sky glow falling in through the opening. Gives the rock a lit side and a dark side. */
	UPROPERTY(EditAnywhere, Category = "Rig|Ambient") FLinearColor SkySpillColour = FLinearColor(0.42f, 0.60f, 0.86f);
	UPROPERTY(EditAnywhere, Category = "Rig|Ambient", meta = (ClampMin = 0)) float SkySpillIntensity = 0.5f;

	/** Sky light with Lumen on (occluded by the cave) and off (not occluded, so lower). */
	UPROPERTY(EditAnywhere, Category = "Rig|Ambient", meta = (ClampMin = 0)) float SkyIntensityLumen = 0.1f;
	UPROPERTY(EditAnywhere, Category = "Rig|Ambient", meta = (ClampMin = 0)) float SkyIntensityNoLumen = 0.015f;

	/** Daylight on the outside scenery only (lighting channel 1). */
	UPROPERTY(EditAnywhere, Category = "Rig|Outside") float OutsideSunIntensity = 3.f;
	/** Brightens the sliver of sky without burning out the village. The sky light sees it too: lower its intensities to match. */
	UPROPERTY(EditAnywhere, Category = "Rig|Outside", meta = (ClampMin = 0)) float SkyBrightness = 8.f;
	UPROPERTY(EditAnywhere, Category = "Rig|Outside") FLinearColor OutsideSunColour = FLinearColor(1.f, 0.87f, 0.68f);

	UPROPERTY(EditAnywhere, Category = "Rig|Fog", meta = (ClampMin = 0)) float FogDensity = 0.032f;
	/** Haze lies thicker in the deep. Higher = thins faster with height. */
	UPROPERTY(EditAnywhere, Category = "Rig|Fog", meta = (ClampMin = 0)) float FogFalloff = 0.35f;
	UPROPERTY(EditAnywhere, Category = "Rig|Fog") FLinearColor FogColour = FLinearColor(0.018f, 0.036f, 0.044f);

	/** Exposure limits (EV100). A narrow range: looking away from the beam must not turn night into day. */
	/** A fixed exposure (EV100: higher = darker picture), so the eyes never adapt and home never burns out. Below -50 = use the auto range below. dni.Look.EV overrides it. */
	UPROPERTY(EditAnywhere, Category = "Rig|Camera") float FixedExposureEV = 1.15f;
	UPROPERTY(EditAnywhere, Category = "Rig|Camera") float MinExposureEV = 0.4f;
	UPROPERTY(EditAnywhere, Category = "Rig|Camera") float MaxExposureEV = 1.4f;
	UPROPERTY(EditAnywhere, Category = "Rig|Camera") float ExposureCompensation = 0.f;
	UPROPERTY(EditAnywhere, Category = "Rig|Camera") float Bloom = 0.12f;
	UPROPERTY(EditAnywhere, Category = "Rig|Camera") float Vignette = 0.28f;

	/** Warm sun on the broken edge of the opening, so the light plainly comes from out there. */
	UPROPERTY(EditAnywhere, Category = "Rig|Outside", meta = (ClampMin = 0)) float RimSunIntensity = 3.f;

	/** Looking into the sun or a beam: seconds to dazzle and to clear (gone within about 0.3 s of looking away), and how far the eyes get used to it while they stay there. */
	UPROPERTY(EditAnywhere, Category = "Rig|Glare", meta = (ClampMin = 0.05)) float GlareRise = 0.10f;
	UPROPERTY(EditAnywhere, Category = "Rig|Glare", meta = (ClampMin = 0.05)) float GlareFall = 0.07f;
	UPROPERTY(EditAnywhere, Category = "Rig|Glare", meta = (ClampMin = 0, ClampMax = 1)) float GlareGetUsedTo = 0.5f;
	/** Darkness just after leaving the light, in exposure stops. */
	UPROPERTY(EditAnywhere, Category = "Rig|Glare", meta = (ClampMin = 0)) float GlareAfterDark = 0.f;
	UPROPERTY(EditAnywhere, Category = "Rig|Glare", meta = (ClampMin = 0)) float GlareBloom = 1.1f;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void UpdateGlare(float DeltaTime);
	void UpdateFireflies(float DeltaTime);
	void UpdateLanterns();
	void PlaceHollowLights();
	void WriteLightCollection();
	void UpdateBeamTube();

	UPROPERTY(VisibleAnywhere, Category = "Rig") TObjectPtr<USpotLightComponent> RimSun;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GlareMaterial;
	TWeakObjectPtr<const ADNIBeamVisuals> Beams;
	FVector GlareSource = FVector::UpVector;
	float Flash = 0.f;
	float Used = 0.f;

	UPROPERTY(VisibleAnywhere, Category = "Rig") TObjectPtr<USkyLightComponent> Sky;
	UPROPERTY(VisibleAnywhere, Category = "Rig") TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY(VisibleAnywhere, Category = "Rig") TObjectPtr<UDirectionalLightComponent> OutsideSun;
	UPROPERTY(VisibleAnywhere, Category = "Rig") TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(VisibleAnywhere, Category = "Rig") TObjectPtr<UPostProcessComponent> Post;
	UPROPERTY(VisibleAnywhere, Category = "Rig") TObjectPtr<USpotLightComponent> SkySpill;
	UPROPERTY(VisibleAnywhere, Category = "Rig") TArray<TObjectPtr<UPointLightComponent>> PoolLights;
	UPROPERTY(VisibleAnywhere, Category = "Rig") TObjectPtr<UDirectionalLightComponent> ShapeAbove;
	UPROPERTY(VisibleAnywhere, Category = "Rig") TObjectPtr<UDirectionalLightComponent> ShapeBelow;

	UPROPERTY(VisibleAnywhere, Category = "Rig") TArray<TObjectPtr<UPointLightComponent>> LanternLights;
	UPROPERTY(VisibleAnywhere, Category = "Rig") TObjectPtr<UInstancedStaticMeshComponent> Fireflies;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FireflyMaterial;
	/** A plain golden shaft along the sun's real solver segments, independent of the beam map. dni.Look.BeamTube scales it (0 = off). */
	UPROPERTY(VisibleAnywhere, Category = "Rig") TObjectPtr<UStaticMeshComponent> BeamTube;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BeamTubeMaterial;
	float Clock = 0.f;
	int32 FirefliesPlaced = 0;

	FConsoleVariableSinkHandle CVarHandle;
};
