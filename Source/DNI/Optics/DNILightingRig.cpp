#include "Optics/DNILightingRig.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Core/DNILayout2.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Optics/DNIBeamVisuals.h"

static TAutoConsoleVariable<float> CVarAmbientScale(
	TEXT("dni.Beam.AmbientScale"), 1.f, TEXT("Multiplies the cave's cool fill light."), ECVF_Scalability);
static TAutoConsoleVariable<int32> CVarPoolShadows(
	TEXT("dni.Beam.PoolShadows"), 1, TEXT("1 = the few far light pools marked for it cast shadows."), ECVF_Scalability);
static TAutoConsoleVariable<int32> CVarSkySpillShadows(
	TEXT("dni.Beam.SkySpillShadows"), 1, TEXT("1 = the soft sky light from the opening casts shadows."), ECVF_Scalability);

// The settings menu owns the value and sets it by this name.
static TAutoConsoleVariable<float> CVarSunGlare(
	TEXT("dni.SunGlare"), 70.f, TEXT("How much looking into the sun or a beam dazzles, 0 to 100. 0 = not at all."));

namespace
{
	constexpr int32 FarmPools = 2;
	const TCHAR* GlarePath = TEXT("/Game/Materials/Light/M_DNI_Glare.M_DNI_Glare");

	FDNICavePool MakePool(const FVector& Location, float Radius, float Intensity, const FLinearColor& Colour, bool bShadow = false)
	{
		FDNICavePool Pool;
		Pool.Location = Location;
		Pool.Radius = Radius;
		Pool.Intensity = Intensity;
		Pool.Colour = Colour;
		Pool.bShadow = bShadow;
		return Pool;
	}

	/** Constant brightness inside the radius instead of 1/d^2, so a light does not burn the rock next to it. */
	void MakeSoft(UPointLightComponent* Light, float Radius, float Falloff)
	{
		Light->SetMobility(EComponentMobility::Movable);
		Light->bUseInverseSquaredFalloff = false;
		Light->LightFalloffExponent = Falloff;
		Light->AttenuationRadius = Radius;
		Light->SpecularScale = 0.f;
		Light->CastShadows = false;
		Light->VolumetricScatteringIntensity = 0.f;
	}
}

ADNILightingRig::ADNILightingRig()
{
	PrimaryActorTick.bCanEverTick = true;
	// After the player has moved and the beam has been solved.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->SourceType = ESkyLightSourceType::SLS_CapturedScene;
	Sky->bRealTimeCapture = true;
	Sky->VolumetricScatteringIntensity = 0.f;

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(RootComponent);
	Atmosphere->MieScatteringScale = 0.0006f;

	OutsideSun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("OutsideSun"));
	OutsideSun->SetupAttachment(RootComponent);
	OutsideSun->SetMobility(EComponentMobility::Movable);
	OutsideSun->SetWorldRotation(DNICavern::SunDirection().Rotation());
	// Scenery only. Inside the cave, sunlight comes from the solver and nowhere else.
	OutsideSun->LightingChannels.bChannel0 = false;
	OutsideSun->LightingChannels.bChannel1 = true;
	OutsideSun->bAffectGlobalIllumination = false;
	OutsideSun->CastShadows = false;
	OutsideSun->VolumetricScatteringIntensity = 0.f;
	OutsideSun->bAtmosphereSunLight = true;
	// The crack looks straight up at the sun. Without its disc and halo the opening stays a sliver of blue.
	OutsideSun->AtmosphereSunDiskColorScale = FLinearColor::Black;

	const auto MakeShape = [this](const TCHAR* Name, const FRotator& Rotation)
	{
		UDirectionalLightComponent* Light = CreateDefaultSubobject<UDirectionalLightComponent>(Name);
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetWorldRotation(Rotation);
		Light->CastShadows = false;
		Light->bAffectGlobalIllumination = false;
		Light->bAtmosphereSunLight = false;
		Light->SpecularScale = 0.f;
		Light->VolumetricScatteringIntensity = 0.f;
		return Light;
	};
	ShapeAbove = MakeShape(TEXT("ShapeAbove"), FRotator(-48.0, 35.0, 0.0));
	ShapeBelow = MakeShape(TEXT("ShapeBelow"), FRotator(24.0, -125.0, 0.0));
	// Fog, water and see-through things can use only one directional light. Equal priorities print a warning on screen.
	ShapeAbove->ForwardShadingPriority = 2;
	OutsideSun->ForwardShadingPriority = 1;
	ShapeBelow->ForwardShadingPriority = 0;

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(RootComponent);
	Fog->SetRelativeLocation(FVector(0.0, 0.0, -300.0));

	Post = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Post"));
	Post->SetupAttachment(RootComponent);
	Post->bUnbound = true;

	SkySpill = CreateDefaultSubobject<USpotLightComponent>(TEXT("SkySpill"));
	SkySpill->SetupAttachment(RootComponent);
	MakeSoft(SkySpill, 4600.f, 1.f);
	SkySpill->InnerConeAngle = 6.f;
	SkySpill->OuterConeAngle = 44.f;
	SkySpill->SourceRadius = 90.f;
	// Just inside the opening, along the shaft.
	SkySpill->SetRelativeLocationAndRotation(DNICavern::Crack + DNICavern::SunDirection() * 120.0, DNICavern::SunDirection().Rotation());

	RimSun = CreateDefaultSubobject<USpotLightComponent>(TEXT("RimSun"));
	RimSun->SetupAttachment(RootComponent);
	// Stops just below the opening: everything further down is lit by the solver's beam.
	MakeSoft(RimSun, 1500.f, 0.6f);
	RimSun->InnerConeAngle = 30.f;
	RimSun->OuterConeAngle = 36.f;
	RimSun->SetRelativeLocationAndRotation(DNICavern::Crack - DNICavern::SunDirection() * 1150.0, DNICavern::SunDirection().Rotation());

	const FLinearColor Blue(0.44f, 0.56f, 0.76f), Teal(0.40f, 0.58f, 0.66f), Violet(0.54f, 0.52f, 0.74f);
	Pools = {
		MakePool(FVector(-450.0, 350.0, 720.0), 2300.f, 1.1f, FLinearColor(0.52f, 0.57f, 0.68f)),
		MakePool(FVector(1150.0, 500.0, 950.0), 2300.f, 1.0f, FLinearColor(0.52f, 0.57f, 0.68f)),
		MakePool(FVector(3400.0, 100.0, 750.0), 1900.f, 1.2f, Blue),
		MakePool(FVector(5000.0, -2400.0, 250.0), 2300.f, 1.0f, Teal),
		MakePool(FVector(4200.0, 3300.0, 1150.0), 2200.f, 1.2f, Violet),
		MakePool(FVector(7300.0, 1900.0, 1500.0), 2700.f, 1.5f, Blue, true),
		MakePool(FVector(8200.0, -2600.0, 150.0), 2500.f, 1.3f, Teal),
		MakePool(FVector(6500.0, 0.0, 500.0), 2100.f, 1.2f, Blue, true),
		MakePool(FVector(3700.0, -4600.0, 950.0), 1900.f, 1.2f, Violet),
		MakePool(FVector(4300.0, 300.0, -750.0), 1900.f, 1.3f, Teal),
		MakePool(FVector(3000.0, 1700.0, 900.0), 1900.f, 0.8f, Blue),
		MakePool(FVector(2500.0, -1500.0, 700.0), 1800.f, 0.7f, Violet) };
	for (int32 Index = 0; Index < Pools.Num(); ++Index)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Pool%d"), Index));
		Light->SetupAttachment(RootComponent);
		MakeSoft(Light, Pools[Index].Radius, 2.f);
		PoolLights.Add(Light);
	}
}

void ADNILightingRig::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyRig();
}

void ADNILightingRig::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* Glare = LoadObject<UMaterialInterface>(nullptr, GlarePath, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		GlareMaterial = UMaterialInstanceDynamic::Create(Glare, this);
		// Weight 0 costs nothing: the pass is skipped until there is something to show.
		Post->Settings.WeightedBlendables.Array.Add(FWeightedBlendable(0.f, GlareMaterial));
	}
	ApplyRig();
	CVarHandle = IConsoleManager::Get().RegisterConsoleVariableSink_Handle(FConsoleCommandDelegate::CreateUObject(this, &ADNILightingRig::ApplyRig));
}

void ADNILightingRig::EndPlay(const EEndPlayReason::Type Reason)
{
	IConsoleManager::Get().UnregisterConsoleVariableSink_Handle(CVarHandle);
	Super::EndPlay(Reason);
}

void ADNILightingRig::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateGlare(FMath::Min(DeltaTime, 0.1f));
}

void ADNILightingRig::UpdateGlare(float DeltaTime)
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Beams.IsValid())
	{
		for (TActorIterator<ADNIBeamVisuals> It(GetWorld()); It; ++It)
		{
			Beams = *It;
			break;
		}
	}
	const float Wanted = FMath::Clamp(CVarSunGlare.GetValueOnGameThread() / 100.f, 0.f, 1.f);
	float Light = 0.f;
	if (Player && Beams.IsValid() && Wanted > 0.f)
	{
		FVector Eye, Source;
		FRotator View;
		Player->GetPlayerViewPoint(Eye, View);
		Light = Beams->GetGlare(Eye, View.Vector(), Source);
		if (Light > 0.f)
		{
			// Sliding from one beam to another must not make the bright spot jump.
			GlareSource = Flash < 0.02f ? Source : FMath::Lerp(GlareSource, Source, 1.0 - FMath::Exp(-DeltaTime / 0.08)).GetSafeNormal(UE_SMALL_NUMBER, Source);
		}
	}
	// Quick up, quick down, never a jump: a beam swaying over the eyes swells, it does not flash. Nothing lingers once you look away.
	Flash += (Light - Flash) * (1.f - FMath::Exp(-DeltaTime / (Light > Flash ? GlareRise : GlareFall)));
	Used += (Light - Used) * (1.f - FMath::Exp(-DeltaTime / (Light > Used ? 1.2f : 0.1f)));

	const float Shown = Wanted * Flash * (1.f - GlareGetUsedTo * Used);
	FPostProcessSettings& S = Post->Settings;
	S.BloomIntensity = Bloom + GlareBloom * Shown;
	S.AutoExposureBias = ExposureCompensation - GlareAfterDark * Wanted * Used * (1.f - 0.5f * Flash);
	if (GlareMaterial && S.WeightedBlendables.Array.Num() > 0)
	{
		S.WeightedBlendables.Array.Last().Weight = Shown > 0.004f ? 1.f : 0.f;
		GlareMaterial->SetScalarParameterValue(TEXT("Amount"), Shown);
		GlareMaterial->SetVectorParameterValue(TEXT("Source"), FLinearColor(GlareSource));
	}
}

void ADNILightingRig::ApplyRig()
{
	const bool bLumen = DNIBeam::IsLumenOn();
	const float Ambient = FMath::Max(0.f, CVarAmbientScale.GetValueOnGameThread());

	Sky->SetIntensity(bLumen ? SkyIntensityLumen : SkyIntensityNoLumen);

	for (int32 Index = 0; Index < PoolLights.Num(); ++Index)
	{
		UPointLightComponent* Light = PoolLights[Index];
		const bool bUsed = Light && Pools.IsValidIndex(Index);
		if (Light)
		{
			Light->SetVisibility(bUsed);
		}
		if (!bUsed)
		{
			continue;
		}
		const FDNICavePool& Pool = Pools[Index];
		const bool bFarm = Index < FarmPools;
		Light->SetRelativeLocation(Pool.Location);
		Light->SetAttenuationRadius(Pool.Radius);
		Light->SetIntensity(Pool.Intensity * Ambient * (bFarm ? FarmFill : FarPools));
		Light->SetLightColor(Pool.Colour);
		Light->SetCastShadows(Pool.bShadow && CVarPoolShadows.GetValueOnGameThread() > 0);
		// Far pools give the wet rock a glint and the haze a little body.
		Light->SetSpecularScale(bFarm ? 0.f : 0.6f);
		Light->SetVolumetricScatteringIntensity(bFarm ? 0.f : 0.5f);
	}

	ShapeAbove->SetIntensity(ShapeLight * Ambient);
	ShapeAbove->SetLightColor(ShapeColour);
	ShapeBelow->SetIntensity(ShapeLight * 0.45f * Ambient);
	ShapeBelow->SetLightColor(ShapeColour);

	SkySpill->SetIntensity(SkySpillIntensity * Ambient);
	SkySpill->SetLightColor(SkySpillColour);
	SkySpill->SetCastShadows(CVarSkySpillShadows.GetValueOnGameThread() > 0);

	RimSun->SetIntensity(RimSunIntensity);
	RimSun->SetLightColor(OutsideSunColour);
	RimSun->SetCastShadows(CVarSkySpillShadows.GetValueOnGameThread() > 0);

	OutsideSun->SetIntensity(OutsideSunIntensity);
	OutsideSun->SetLightColor(OutsideSunColour);
	Atmosphere->SetSkyLuminanceFactor(FLinearColor(SkyBrightness, SkyBrightness, SkyBrightness));

	Fog->SetFogDensity(FogDensity);
	Fog->SetFogHeightFalloff(FogFalloff);
	Fog->SetFogInscatteringColor(FogColour);
	// Pale haze must not cover the view out of the opening.
	Fog->SetFogMaxOpacity(0.75f);
	// The cave is fogged end to end, the sky behind the crack is not.
	Fog->SetFogCutoffDistance(14000.f);
	Fog->SetVolumetricFog(true);
	Fog->SetVolumetricFogScatteringDistribution(0.45f);
	Fog->SetVolumetricFogExtinctionScale(1.f);
	Fog->SetVolumetricFogDistance(5000.f);

	FPostProcessSettings& S = Post->Settings;
	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = AEM_Histogram;
	S.bOverride_AutoExposureMinBrightness = true;
	S.AutoExposureMinBrightness = MinExposureEV;
	S.bOverride_AutoExposureMaxBrightness = true;
	S.AutoExposureMaxBrightness = FMath::Max(MinExposureEV, MaxExposureEV);
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = ExposureCompensation;
	S.bOverride_AutoExposureSpeedUp = true;
	S.AutoExposureSpeedUp = 1.5f;
	S.bOverride_AutoExposureSpeedDown = true;
	S.AutoExposureSpeedDown = 0.7f;

	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = Bloom;
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = Vignette;
	S.bOverride_MotionBlurAmount = true;
	S.MotionBlurAmount = 0.f;

	// Shadows lean blue, highlights lean warm, both only just.
	S.bOverride_ColorSaturation = true;
	S.ColorSaturation = FVector4(1.0, 1.0, 1.0, 1.06);
	S.bOverride_ColorGainShadows = true;
	S.ColorGainShadows = FVector4(0.95, 1.0, 1.08, 1.0);
	S.bOverride_ColorGainHighlights = true;
	S.ColorGainHighlights = FVector4(1.04, 1.0, 0.95, 1.0);

	// A little sky leaks past Lumen's occlusion, so far corners never reach pure black.
	S.bOverride_LumenSkylightLeaking = true;
	S.LumenSkylightLeaking = 0.04f;

	Post->MarkRenderStateDirty();
}
