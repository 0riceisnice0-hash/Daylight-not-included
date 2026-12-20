#include "Valley/DNIValleyLook.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Optics/DNIBeamVisuals.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "UObject/ConstructorHelpers.h"

static TAutoConsoleVariable<int32> CVarLookStyle(
	TEXT("dni.Look.Style"), -1, TEXT("Valley look: 0 = naturalistic, 1 = calm surfaces and simplified shapes. -1 = the map's own choice."));
static TAutoConsoleVariable<float> CVarValleyEV(
	TEXT("dni.Look.ValleyEV"), -99.f, TEXT("Fixed valley exposure in EV100 (higher = darker). -99 = auto within the map's range."));
static TAutoConsoleVariable<float> CVarSolarHour(
	TEXT("dni.Sun.Hour"), -1.f, TEXT("Valley sun: local solar time in hours (12 = noon). -1 = the map's own."));
static TAutoConsoleVariable<int32> CVarClouds(
	TEXT("dni.Look.Clouds"), 1, TEXT("Valley: 1 = volumetric cloud layer, 0 = clear sky."), ECVF_Scalability);
static TAutoConsoleVariable<float> CVarSunDay(
	TEXT("dni.Sun.Day"), -1.f, TEXT("Valley sun: day of the year (1 = 1 Jan). -1 = the map's own."));

namespace
{
	const TCHAR* GlarePath = TEXT("/Game/Materials/Light/M_DNI_Glare.M_DNI_Glare");
	const TCHAR* CollectionPath = TEXT("/Game/Valley/Env/MPC_DNI_Valley.MPC_DNI_Valley");
}

ADNIValleyLook::ADNIValleyLook()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->bAtmosphereSunLight = true;
	Sun->AtmosphereSunLightIndex = 0;
	Sun->CastShadows = true;
	Sun->bAffectGlobalIllumination = true;
	// Kilometres of shadow: a 14-degree sun throws the south ridge's shadow ~4x its height across the floor. Virtual shadow maps cover
	// that on Medium and up; on Low (no VSM) the far cascades carry the terrain's shadow so the town is still in shade.
	Sun->DynamicShadowDistanceMovableLight = 30000.f;
	Sun->DynamicShadowCascades = 3;
	Sun->FarShadowCascadeCount = 3;
	Sun->FarShadowDistance = 800000.f;
	Sun->bUseRayTracedDistanceFieldShadows = true;
	Sun->DistanceFieldShadowDistance = 60000.f;
	Sun->LightSourceAngle = 0.53f;
	Sun->VolumetricScatteringIntensity = 0.f;
	Sun->ForwardShadingPriority = 1;

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(RootComponent);
	Atmosphere->TransformMode = ESkyAtmosphereTransformMode::PlanetTopAtComponentTransform;

	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->SourceType = ESkyLightSourceType::SLS_CapturedScene;
	Sky->bRealTimeCapture = true;
	// Distance-field AO when Lumen is off: the gap between two houses is darker than the open street.
	Sky->CastShadows = true;
	Sky->OcclusionMaxDistance = 3000.f;
	Sky->bLowerHemisphereIsBlack = false;
	Sky->VolumetricScatteringIntensity = 0.f;

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(RootComponent);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CloudMaterial(TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst"));
	if (CloudMaterial.Succeeded())
	{
		Clouds->SetMaterial(CloudMaterial.Object);
	}

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(RootComponent);

	Post = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Post"));
	Post->SetupAttachment(RootComponent);
	Post->bUnbound = true;
}

ADNIValleyLook* ADNIValleyLook::Find(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<ADNIValleyLook> It(const_cast<UWorld*>(World)); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

FVector ADNIValleyLook::ToSun() const
{
	// (OPTICS) One sun everywhere, the material collection and elevation included: the optics arc in game, the arc's start in the
	// editor. The real-calendar maths below is kept for reference only.
	if (const UDNIOpticsSubsystem* Optics = GetWorld() ? UWorld::GetSubsystem<UDNIOpticsSubsystem>(GetWorld()) : nullptr)
	{
		return -Optics->GetSunDirection();
	}
	if (!bRealCalendarSun)
	{
		return -UDNIOpticsSubsystem::DefaultSunDirection();
	}
	const float DayOverride = CVarSunDay.GetValueOnGameThread();
	const float HourOverride = CVarSolarHour.GetValueOnGameThread();
	const double Day = DayOverride > 0.f ? DayOverride : DayOfYear;
	const double Hour = HourOverride >= 0.f ? HourOverride : SolarHour;
	// Declination (Cooper), hour angle 15 deg per hour from solar noon.
	const double Decl = FMath::DegreesToRadians(23.44 * FMath::Sin(FMath::DegreesToRadians(360.0 / 365.0 * (284.0 + Day))));
	const double Lat = FMath::DegreesToRadians(LatitudeDeg);
	const double HA = FMath::DegreesToRadians(15.0 * (Hour - 12.0));
	const double SinEl = FMath::Sin(Lat) * FMath::Sin(Decl) + FMath::Cos(Lat) * FMath::Cos(Decl) * FMath::Cos(HA);
	const double El = FMath::Asin(FMath::Clamp(SinEl, -1.0, 1.0));
	// Azimuth from north, clockwise (east = 90).
	const double CosAz = (FMath::Sin(Decl) - FMath::Sin(El) * FMath::Sin(Lat)) / FMath::Max(1e-6, FMath::Cos(El) * FMath::Cos(Lat));
	double Az = FMath::Acos(FMath::Clamp(CosAz, -1.0, 1.0));
	if (HA > 0.0)
	{
		Az = 2.0 * UE_DOUBLE_PI - Az;
	}
	const double NY = FMath::DegreesToRadians(NorthYaw);
	const FVector North(FMath::Cos(NY), FMath::Sin(NY), 0.0);
	const FVector East(FMath::Cos(NY + UE_DOUBLE_HALF_PI), FMath::Sin(NY + UE_DOUBLE_HALF_PI), 0.0);
	const double Flat = FMath::Cos(El);
	return (North * (Flat * FMath::Cos(Az)) + East * (Flat * FMath::Sin(Az)) + FVector::UpVector * FMath::Sin(El)).GetSafeNormal();
}

FVector ADNIValleyLook::GetSunDirection() const
{
	// (siblings plan) OPTICS owns the sun path; the look follows it so the sky, shadows and the solver's rays are one sun.
	if (const UDNIOpticsSubsystem* Optics = GetWorld() ? UWorld::GetSubsystem<UDNIOpticsSubsystem>(GetWorld()) : nullptr)
	{
		return Optics->GetSunDirection();
	}
	return -ToSun();
}

float ADNIValleyLook::GetSunElevation() const
{
	return FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(-GetSunDirection().Z, -1.0, 1.0)));
}

void ADNIValleyLook::SetSolarHour(float Hour)
{
	SolarHour = FMath::Fmod(FMath::Max(0.f, Hour), 24.f);
	UpdateSun();
}

int32 ADNIValleyLook::GetStyle() const
{
	const int32 Override = CVarLookStyle.GetValueOnAnyThread();
	return Override >= 0 ? FMath::Clamp(Override, 0, 1) : 0;
}

void ADNIValleyLook::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyLook();
}

void ADNIValleyLook::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* Glare = LoadObject<UMaterialInterface>(nullptr, GlarePath, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		GlareMaterial = UMaterialInstanceDynamic::Create(Glare, this);
		Post->Settings.WeightedBlendables.Array.Add(FWeightedBlendable(0.f, GlareMaterial));
	}
	ApplyLook();
	CVarHandle = IConsoleManager::Get().RegisterConsoleVariableSink_Handle(FConsoleCommandDelegate::CreateUObject(this, &ADNIValleyLook::ApplyLook));
}

void ADNIValleyLook::EndPlay(const EEndPlayReason::Type Reason)
{
	IConsoleManager::Get().UnregisterConsoleVariableSink_Handle(CVarHandle);
	Super::EndPlay(Reason);
}

void ADNIValleyLook::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const float Step = FMath::Min(DeltaTime, 0.1f);
	if (TimeScale != 0.f)
	{
		SolarHour = FMath::Fmod(SolarHour + TimeScale * Step + 24.f, 24.f);
		UpdateSun();
	}
	UpdateGlare(Step);
	// One sun: OPTICS' path is the authority (GetSunDirection reads it); the light and the sky follow it every frame.
	UpdateSun();
	if (Beams.IsValid())
	{
		Beams->SetOutdoorScales(BeamPatchScale, BeamShaftScale);
	}
}

void ADNIValleyLook::UpdateSun()
{
	if (Sun)
	{
		Sun->SetWorldRotation(GetSunDirection().Rotation());
	}
	WriteCollection();
}

void ADNIValleyLook::WriteCollection()
{
	UWorld* World = GetWorld();
	const UMaterialParameterCollection* Collection = World ? LoadObject<UMaterialParameterCollection>(nullptr, CollectionPath, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	if (!Collection)
	{
		return;
	}
	UMaterialParameterCollectionInstance* Instance = World->GetParameterCollectionInstance(Collection);
	if (!Instance)
	{
		return;
	}
	Instance->SetScalarParameterValue(TEXT("Calm"), static_cast<float>(GetStyle()));
	Instance->SetVectorParameterValue(TEXT("ToSun"), FLinearColor(-GetSunDirection()));
}

void ADNIValleyLook::UpdateGlare(float DeltaTime)
{
	const APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!Beams.IsValid())
	{
		for (TActorIterator<ADNIBeamVisuals> It(GetWorld()); It; ++It)
		{
			Beams = *It;
			break;
		}
	}
	const IConsoleVariable* GlareVar = IConsoleManager::Get().FindConsoleVariable(TEXT("dni.SunGlare"));
	// (siblings brief: "the sunlit ridge should be brighter, not a white glare disc") no glare overlay outdoors unless asked for.
	const float Wanted = bGlare ? FMath::Clamp((GlareVar ? GlareVar->GetFloat() : 70.f) / 100.f, 0.f, 1.f) : 0.f;
	float Light = 0.f;
	if (Player && Beams.IsValid() && Wanted > 0.f)
	{
		FVector Eye, Source;
		FRotator View;
		Player->GetPlayerViewPoint(Eye, View);
		Light = Beams->GetGlare(Eye, View.Vector(), Source);
		if (Light > 0.f)
		{
			GlareSource = Flash < 0.02f ? Source : FMath::Lerp(GlareSource, Source, 1.0 - FMath::Exp(-DeltaTime / 0.08)).GetSafeNormal(UE_SMALL_NUMBER, Source);
		}
	}
	Flash += (Light - Flash) * (1.f - FMath::Exp(-DeltaTime / (Light > Flash ? GlareRise : GlareFall)));
	Used += (Light - Used) * (1.f - FMath::Exp(-DeltaTime / (Light > Used ? 1.2f : 0.1f)));
	const float Shown = Wanted * Flash * (1.f - GlareGetUsedTo * Used);
	FPostProcessSettings& S = Post->Settings;
	S.BloomIntensity = Bloom + GlareBloom * Shown;
	if (GlareMaterial && S.WeightedBlendables.Array.Num() > 0)
	{
		S.WeightedBlendables.Array.Last().Weight = Shown > 0.004f ? 1.f : 0.f;
		GlareMaterial->SetScalarParameterValue(TEXT("Amount"), Shown);
		GlareMaterial->SetVectorParameterValue(TEXT("Source"), FLinearColor(GlareSource));
	}
}

void ADNIValleyLook::ApplyLook()
{
	UpdateSun();
	Sun->SetIntensity(SunIntensity);
	Sun->SetLightColor(SunColour);

	Atmosphere->SetMieScatteringScale(0.003996f * MieScale);
	Atmosphere->SetAerialPespectiveViewDistanceScale(AerialPerspective);
	Atmosphere->SetWorldLocation(FVector(GetActorLocation().X, GetActorLocation().Y, SeaLevelZ));

	Clouds->SetLayerBottomAltitude(CloudBottomKm);
	Clouds->SetLayerHeight(CloudThicknessKm);
	Clouds->SetVisibility(CVarClouds.GetValueOnGameThread() > 0);
	Sky->SetIntensity(SkyLightIntensity);
	Sky->SetLowerHemisphereColor(GroundBounce);

	Fog->SetWorldLocation(FVector(GetActorLocation().X, GetActorLocation().Y, FogBaseHeight));
	Fog->SetFogDensity(FogDensity);
	Fog->SetFogHeightFalloff(FogFalloff);
	Fog->SetFogInscatteringColor(FogColour);
	Fog->SetStartDistance(FogStart);
	Fog->SetFogMaxOpacity(FogMaxOpacity);
	Fog->SetDirectionalInscatteringExponent(8.f);
	Fog->SetDirectionalInscatteringColor(FLinearColor(0.30f, 0.24f, 0.16f));
	Fog->SetVolumetricFog(false);

	FPostProcessSettings& S = Post->Settings;
	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = AEM_Histogram;
	const float Fixed = CVarValleyEV.GetValueOnGameThread();
	const bool bFixed = Fixed > -50.f;
	S.bOverride_AutoExposureMinBrightness = true;
	S.AutoExposureMinBrightness = bFixed ? Fixed : MinExposureEV;
	S.bOverride_AutoExposureMaxBrightness = true;
	S.AutoExposureMaxBrightness = bFixed ? Fixed : FMath::Max(MinExposureEV, MaxExposureEV);
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = ExposureCompensation;
	S.bOverride_AutoExposureSpeedUp = true;
	S.AutoExposureSpeedUp = 1.2f;
	S.bOverride_AutoExposureSpeedDown = true;
	S.AutoExposureSpeedDown = 0.8f;
	// Meter the lower-middle of the frame more: the street, not the sky.
	S.bOverride_AutoExposureLowPercent = true;
	S.AutoExposureLowPercent = 15.f;
	S.bOverride_AutoExposureHighPercent = true;
	S.AutoExposureHighPercent = 85.f;

	S.bOverride_LocalExposureHighlightContrastScale = true;
	S.LocalExposureHighlightContrastScale = HighlightContrast;
	S.bOverride_LocalExposureShadowContrastScale = true;
	S.LocalExposureShadowContrastScale = ShadowContrast;

	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = Bloom;
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = Vignette;
	S.bOverride_MotionBlurAmount = true;
	S.MotionBlurAmount = 0.f;

	// Winter grade: shade leans blue, sunlight stays warm, saturation a touch down except where the beam lands.
	S.bOverride_WhiteTemp = true;
	S.WhiteTemp = 6300.f;
	S.bOverride_ColorSaturation = true;
	S.ColorSaturation = FVector4(1.0, 1.0, 1.0, 0.96);
	S.bOverride_ColorGainShadows = true;
	S.ColorGainShadows = FVector4(0.95, 1.0, 1.06, 1.0);
	S.bOverride_ColorGainHighlights = true;
	S.ColorGainHighlights = FVector4(1.04, 1.0, 0.95, 1.0);
	S.bOverride_LumenSkylightLeaking = true;
	S.LumenSkylightLeaking = 0.02f;

	const int32 Style = GetStyle();
	if (Style != LastStyle)
	{
		LastStyle = Style;
	}
	Post->MarkRenderStateDirty();
}
