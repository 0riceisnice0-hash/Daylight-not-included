// ENVART (valley): the outdoor light of the Valley map. One per map, anywhere. Real low winter sun over Rjukan (59.88 N), sky,
// snow-cold skylight, thin blue haze, exposure tuned for a town in shade under sunlit ridges, and the two looks the user asked to compare.
// It is the AUTHORITY for where the sun is: the optics solver, shadows and the sky all read GetSunDirection().
#pragma once

#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "DNIValleyLook.generated.h"

class ADNIBeamVisuals;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UMaterialInstanceDynamic;
class UPostProcessComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UVolumetricCloudComponent;

UCLASS()
class DNI_API ADNIValleyLook : public AActor
{
	GENERATED_BODY()

public:
	ADNIValleyLook();

	/** The one in this world, or null (cave maps have none). */
	static ADNIValleyLook* Find(const UWorld* World);

	/** Direction sunlight travels (unit, pointing down when the sun is up). */
	UFUNCTION(BlueprintCallable, Category = "Valley|Sun") FVector GetSunDirection() const;
	/** Sun height above the horizon, degrees. */
	UFUNCTION(BlueprintCallable, Category = "Valley|Sun") float GetSunElevation() const;
	UFUNCTION(BlueprintCallable, Category = "Valley|Sun") void SetSolarHour(float Hour);
	UFUNCTION(BlueprintCallable, Category = "Valley|Sun") float GetSolarHour() const { return SolarHour; }

	/** 0 = naturalistic, 1 = calm (quieter surfaces, simplified shapes). dni.Look.Style overrides when >= 0. */
	UFUNCTION(BlueprintCallable, Category = "Valley|Look") int32 GetStyle() const;

	/** Push the properties into the components. Runs on construction, on play and when a CVar changes. */
	UFUNCTION(CallInEditor, Category = "Valley") void ApplyLook();

	virtual void Tick(float DeltaTime) override;

	// ---- Sun: real solar geometry ----
	UPROPERTY(EditAnywhere, Category = "Valley|Sun") float LatitudeDeg = 59.88f;
	/** 1 = 1 Jan. 40 (9 Feb): noon sun ~14 deg, so the north-side ridge is in sun and the floor is not (Rjukan's floor is shaded Oct-Mar). */
	UPROPERTY(EditAnywhere, Category = "Valley|Sun", meta = (ClampMin = 1, ClampMax = 365)) float DayOfYear = 40.f;
	/** Local solar time, hours (12 = noon, sun due south). */
	UPROPERTY(EditAnywhere, Category = "Valley|Sun", meta = (ClampMin = 0, ClampMax = 24)) float SolarHour = 12.3f;
	/** Solar hours per real second. 0 = the sun stands still (OPTICS drives it with SetSolarHour when the day moves). */
	UPROPERTY(EditAnywhere, Category = "Valley|Sun") float TimeScale = 0.f;
	/** (OPTICS) Editor only: preview the real-calendar sun instead of the game's arc. In game OPTICS' arc always wins. */
	UPROPERTY(EditAnywhere, Category = "Valley|Sun") bool bRealCalendarSun = false;
	/** The cave's view-glare overlay (dni.SunGlare). Off in the valley: it drew a white disc through the mountains. */
	UPROPERTY(EditAnywhere, Category = "Valley|Look") bool bGlare = false;
	/** World yaw (degrees) that points to geographic north. UE georeferencing: +X east, +Y south, so north = -90. */
	UPROPERTY(EditAnywhere, Category = "Valley|Sun") float NorthYaw = -90.f;

	/** Sun illuminance before the atmosphere (it reddens and dims a low sun by itself). */
	UPROPERTY(EditAnywhere, Category = "Valley|Sun", meta = (ClampMin = 0)) float SunIntensity = 10.f;
	UPROPERTY(EditAnywhere, Category = "Valley|Sun") FLinearColor SunColour = FLinearColor(1.f, 0.93f, 0.84f);

	// ---- Sky ----
	/** World Z of sea level (cm). The atmosphere starts there, so the square (296.6 m, Kartverket) gets the right thinner air. */
	UPROPERTY(EditAnywhere, Category = "Valley|Sky") float SeaLevelZ = -29660.f;
	/** (summer, TERRAIN) a bit more sky: the town is in deep mountain SHADE in daylight, not night (siblings brief). */
	UPROPERTY(EditAnywhere, Category = "Valley|Sky", meta = (ClampMin = 0)) float SkyLightIntensity = 1.4f;
	/** Bounce off green summer ground below the horizon. */
	UPROPERTY(EditAnywhere, Category = "Valley|Sky") FLinearColor GroundBounce = FLinearColor(0.09f, 0.11f, 0.07f);
	/** Summer air: a little more haze than the old winter look, so 2-5 km reads as distance. */
	UPROPERTY(EditAnywhere, Category = "Valley|Sky", meta = (ClampMin = 0)) float MieScale = 0.55f;
	/** How strongly the atmosphere tints distance (aerial perspective). 1 = physical. */
	UPROPERTY(EditAnywhere, Category = "Valley|Sky", meta = (ClampMin = 0)) float AerialPerspective = 1.0f;

	/** Cloud layer: bottom above sea level and thickness, km. */
	UPROPERTY(EditAnywhere, Category = "Valley|Sky") float CloudBottomKm = 2.6f;
	UPROPERTY(EditAnywhere, Category = "Valley|Sky") float CloudThicknessKm = 3.5f;

	// ---- Haze: thin, cold, low in the valley. Never a white wall. ----
	UPROPERTY(EditAnywhere, Category = "Valley|Fog", meta = (ClampMin = 0)) float FogDensity = 0.0018f;
	UPROPERTY(EditAnywhere, Category = "Valley|Fog", meta = (ClampMin = 0)) float FogFalloff = 0.09f;
	/** World height (cm) where the haze is at FogDensity: the valley floor. Thins above it. */
	UPROPERTY(EditAnywhere, Category = "Valley|Fog") float FogBaseHeight = 0.f;
	UPROPERTY(EditAnywhere, Category = "Valley|Fog") FLinearColor FogColour = FLinearColor(0.30f, 0.36f, 0.44f);
	UPROPERTY(EditAnywhere, Category = "Valley|Fog", meta = (ClampMin = 0)) float FogStart = 15000.f;
	UPROPERTY(EditAnywhere, Category = "Valley|Fog", meta = (ClampMin = 0, ClampMax = 1)) float FogMaxOpacity = 0.4f;

	// ---- Camera ----
	/** Auto exposure range, EV100. The town in shade sets the exposure; the sunlit ridge is allowed to sit bright. */
	UPROPERTY(EditAnywhere, Category = "Valley|Camera") float MinExposureEV = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Valley|Camera") float MaxExposureEV = 3.0f;
	UPROPERTY(EditAnywhere, Category = "Valley|Camera") float ExposureCompensation = 0.5f;
	/** Local exposure: keeps the bright ridge from burning out while the street stays readable. 1 = off. */
	UPROPERTY(EditAnywhere, Category = "Valley|Camera", meta = (ClampMin = 0, ClampMax = 1)) float HighlightContrast = 0.75f;
	UPROPERTY(EditAnywhere, Category = "Valley|Camera", meta = (ClampMin = 0, ClampMax = 1)) float ShadowContrast = 0.9f;
	UPROPERTY(EditAnywhere, Category = "Valley|Camera") float Bloom = 0.25f;
	UPROPERTY(EditAnywhere, Category = "Valley|Camera") float Vignette = 0.2f;

	// ---- The beam outdoors (the beam visuals were tuned in the cave). ----
	/** Brightness of the lit patch where a beam lands. */
	UPROPERTY(EditAnywhere, Category = "Valley|Beam", meta = (ClampMin = 0)) float BeamPatchScale = 1.f;
	/** Dusty shaft along the beam. Clear winter air: faint, so aim reads as a thread, never a glowing cone. */
	UPROPERTY(EditAnywhere, Category = "Valley|Beam", meta = (ClampMin = 0)) float BeamShaftScale = 0.35f;

	// ---- Glare when looking into the sun or a beam (same feel as the cave). ----
	UPROPERTY(EditAnywhere, Category = "Valley|Glare", meta = (ClampMin = 0.05)) float GlareRise = 0.10f;
	UPROPERTY(EditAnywhere, Category = "Valley|Glare", meta = (ClampMin = 0.05)) float GlareFall = 0.07f;
	UPROPERTY(EditAnywhere, Category = "Valley|Glare", meta = (ClampMin = 0, ClampMax = 1)) float GlareGetUsedTo = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Valley|Glare", meta = (ClampMin = 0)) float GlareBloom = 1.0f;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	FVector ToSun() const;
	void UpdateSun();
	void UpdateGlare(float DeltaTime);
	void WriteCollection();

	UPROPERTY(VisibleAnywhere, Category = "Valley") TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere, Category = "Valley") TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY(VisibleAnywhere, Category = "Valley") TObjectPtr<USkyLightComponent> Sky;
	UPROPERTY(VisibleAnywhere, Category = "Valley") TObjectPtr<UExponentialHeightFogComponent> Fog;
	/** Winter cloud layer (engine's simple volumetric cloud), so the sky is not a flat blue card. dni.Look.Clouds 0 hides it. */
	UPROPERTY(VisibleAnywhere, Category = "Valley") TObjectPtr<UVolumetricCloudComponent> Clouds;
	UPROPERTY(VisibleAnywhere, Category = "Valley") TObjectPtr<UPostProcessComponent> Post;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GlareMaterial;

	TWeakObjectPtr<ADNIBeamVisuals> Beams;
	FVector GlareSource = FVector::UpVector;
	float Flash = 0.f;
	float Used = 0.f;
	int32 LastStyle = -1;
	FConsoleVariableSinkHandle CVarHandle;
};
