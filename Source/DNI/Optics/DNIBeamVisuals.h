// Draws the solver's result: lit surfaces, dusty shaft, motes, landing glow. Decides nothing about where light goes.
#pragma once

#include "Core/DNITypes.h"
#include "GameFramework/Actor.h"
#include "DNIBeamVisuals.generated.h"

struct FDNIBeamSegment;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture2D;

namespace DNIBeam
{
	bool IsLumenOn();
	bool IsVolumetricFogOn();
	bool AreLightFunctionsOn();
}

/** Pooled components for one straight run of beam (sun to mirror, mirror to wall...). */
USTRUCT()
struct FDNIBeamLegSlot
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Shaft;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> ShaftMaterial;
	UPROPERTY() TObjectPtr<USpotLightComponent> Light;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> LightMaterial;
	UPROPERTY() TObjectPtr<UTexture2D> Map;
};

/** Spawned by UDNIOpticsSubsystem unless the level already has one. */
UCLASS()
class ADNIBeamVisuals : public AActor
{
	GENERATED_BODY()

public:
	ADNIBeamVisuals();

	/** Rebuild from a solve. */
	void Refresh(TConstArrayView<FDNIBeamSegment> Segments);

	/** Per frame: motes drift, sprites face the camera. */
	void Animate(float DeltaTime);

	/**
	 * How strongly light shines straight into an eye at Eye that looks along Look: 0 = not in a beam or looking away, 1 = into the full sun.
	 * OutSource is the direction to whatever is dazzling it.
	 */
	float GetGlare(const FVector& Eye, const FVector& Look, FVector& OutSource) const;

	/** Outdoor maps (ADNIValleyLook) rescale the cave-tuned beam: lit patch brightness and dusty shaft. 1 = the cave's. */
	void SetOutdoorScales(float InPatch, float InShaft) { OutdoorPatch = InPatch; OutdoorShaft = InShaft; bOutdoor = true; }

	/** True when Point is inside a drawn beam with light in it. */
	bool IsInBeam(const FVector& Point) const;

	/** Colour of full-strength sunlight. */
	UPROPERTY(EditAnywhere, Category = "Beam") FLinearColor SunColour = FLinearColor(1.f, 0.77f, 0.46f);

	/** Brightness of a surface the full beam lands on. */
	UPROPERTY(EditAnywhere, Category = "Beam", meta = (ClampMin = 0)) float SurfaceIntensity = 42.f;

	/** How much of the landing light Lumen carries on into the cave. Above 1 is a stylistic push. */
	UPROPERTY(EditAnywhere, Category = "Beam", meta = (ClampMin = 0)) float BounceBoost = 5.f;

	UPROPERTY(EditAnywhere, Category = "Beam|Dust", meta = (ClampMin = 0)) float ShaftBrightness = 0.42f;

	/** The hot middle of a beam, over the soft glow around it. */
	UPROPERTY(EditAnywhere, Category = "Beam|Dust", meta = (ClampMin = 0)) float CoreBrightness = 1.1f;
	UPROPERTY(EditAnywhere, Category = "Beam|Dust") FLinearColor CoreColour = FLinearColor(1.f, 0.92f, 0.76f);

	/** Light a beam sheds on the rock it passes. */
	UPROPERTY(EditAnywhere, Category = "Beam|Landing", meta = (ClampMin = 0)) float SpillIntensity = 0.55f;

	/** The sun itself, seen up the shaft: size of the disc in degrees, and brightness. */
	UPROPERTY(EditAnywhere, Category = "Beam|Sun", meta = (ClampMin = 0.2, ClampMax = 4)) float SunSize = 1.5f;
	UPROPERTY(EditAnywhere, Category = "Beam|Sun", meta = (ClampMin = 0)) float SunBrightness = 60.f;

	/** Edge definition of the sun shaft, of reflected beams, and of the one being aimed. 0 = melts into the air, 1 = clean cut. */
	UPROPERTY(EditAnywhere, Category = "Beam|Dust", meta = (ClampMin = 0, ClampMax = 1)) float SunSharpness = 0.f;
	UPROPERTY(EditAnywhere, Category = "Beam|Dust", meta = (ClampMin = 0, ClampMax = 1)) float ReflectedSharpness = 0.9f;
	UPROPERTY(EditAnywhere, Category = "Beam|Dust", meta = (ClampMin = 0, ClampMax = 1)) float AimedSharpness = 1.f;

	/** Patch brightness of the beam being aimed, over a normal one. */
	UPROPERTY(EditAnywhere, Category = "Beam|Landing", meta = (ClampMin = 1)) float AimedBoost = 2.6f;

	/** Extra shaft brightness when volumetric fog is off. */
	UPROPERTY(EditAnywhere, Category = "Beam|Dust", meta = (ClampMin = 0)) float ShaftBoostWithoutFog = 1.15f;

	/** Light given to volumetric fog. Low on purpose: the fog grid is too coarse to draw the shaft itself. */
	UPROPERTY(EditAnywhere, Category = "Beam|Dust", meta = (ClampMin = 0)) float FogScattering = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Beam|Dust", meta = (ClampMin = 0)) float MoteBrightness = 5.f;
	UPROPERTY(EditAnywhere, Category = "Beam|Dust", meta = (ClampMin = 8)) float MoteSpacing = 21.f;

	/** Motes are only drawn this close to the camera, so a long shaft keeps its sparkle where it can be seen. */
	UPROPERTY(EditAnywhere, Category = "Beam|Dust", meta = (ClampMin = 200)) float MoteRange = 1000.f;

	/** Unshadowed warm light just off each landing point. */
	UPROPERTY(EditAnywhere, Category = "Beam|Landing", meta = (ClampMin = 0)) float FillIntensity = 1.6f;
	UPROPERTY(EditAnywhere, Category = "Beam|Landing", meta = (ClampMin = 0)) float FillBoostWithoutLumen = 1.6f;
	UPROPERTY(EditAnywhere, Category = "Beam|Landing", meta = (ClampMin = 1)) float FillRadius = 800.f;
	UPROPERTY(EditAnywhere, Category = "Beam|Landing") FLinearColor FillColour = FLinearColor(1.f, 0.66f, 0.34f);
	UPROPERTY(EditAnywhere, Category = "Beam|Landing", meta = (ClampMin = 0)) float GlowBrightness = 0.45f;

protected:
	virtual void BeginPlay() override;

private:
	/** A straight bundle of rays plus a small map across its section: where light starts, stops and how strong it is. */
	struct FLeg
	{
		TWeakObjectPtr<AActor> Emitter;
		int32 Bounce = 0;
		bool bAimed = false;
		float Sharpness = 0.f;
		FVector Origin = FVector::ZeroVector;
		FVector Axis = FVector::ForwardVector;
		FVector U = FVector::RightVector;
		FVector V = FVector::UpVector;
		float HalfWidth = 0.f;
		float Length = 0.f;
		float Spread = 0.f;
		FLinearColor Power = FLinearColor::Black;
		TArray<int32> Rays;
		TArray<FVector3f> Map;

		/** (start, end, strength) at distance S along the axis and offset from it. */
		FVector3f Sample(float S, float OffU, float OffV) const;
	};

	struct FSprite
	{
		FVector Location = FVector::ZeroVector;
		float Size = 0.f;
		float Brightness = 0.f;
	};

	void BuildLegs(TConstArrayView<FDNIBeamSegment> Segments);
	void SplitByStart(TConstArrayView<FDNIBeamSegment> Segments);
	void BuildMap(FLeg& Leg, TConstArrayView<FDNIBeamSegment> Segments) const;
	FDNIBeamLegSlot& GetSlot(int32 Index);
	void UploadMap(FDNIBeamLegSlot& Slot, const FLeg& Leg) const;
	void DrawLeg(int32 Index, TConstArrayView<FDNIBeamSegment> Segments);
	void DrawLandings(TConstArrayView<FDNIBeamSegment> Segments);
	void ReportMisses(TConstArrayView<FDNIBeamSegment> Segments) const;
	void CollectMotes(TArray<FSprite>& Out, const FVector& Eye) const;
	void PlaceSprites(UInstancedStaticMeshComponent* Component, TConstArrayView<FSprite> Sprites, int32 Capacity, const FVector& Eye, int32& InOutUsed) const;

	UPROPERTY() TArray<FDNIBeamLegSlot> Slots;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Fills;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Motes;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Glows;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> SunDisc;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeShape;
	UPROPERTY() TObjectPtr<UStaticMesh> PlaneShape;
	UPROPERTY() TObjectPtr<UMaterialInterface> ShaftBase;
	UPROPERTY() TObjectPtr<UMaterialInterface> LightBase;

	TArray<FLeg> Legs;
	TArray<FSprite> GlowSprites;
	uint32 LastHash = 0;
	float Clock = 0.f;
	float OutdoorPatch = 1.f;
	float OutdoorShaft = 1.f;
	/** (TERRAIN, siblings brief) Outdoors the sky atmosphere draws the real sun disk behind the terrain; the cave's billboard sun drew a white
	 *  disc THROUGH the mountains (CRITIC H03/H07), so it is hidden on outdoor maps. */
	bool bOutdoor = false;
	int32 MotesUsed = 0;
	int32 GlowsUsed = 0;
};
