#include "Optics/DNILightingRig.h"
#include "Player/DNIArt.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Optics/DNIBeamVisuals.h"

static TAutoConsoleVariable<float> CVarAmbientScale(
	TEXT("dni.Beam.AmbientScale"), 1.8f, TEXT("Multiplies the cave's cool fill light."), ECVF_Scalability);
static TAutoConsoleVariable<int32> CVarPoolShadows(
	TEXT("dni.Beam.PoolShadows"), 1, TEXT("1 = the few far light pools marked for it cast shadows."), ECVF_Scalability);
static TAutoConsoleVariable<int32> CVarSkySpillShadows(
	TEXT("dni.Beam.SkySpillShadows"), 1, TEXT("1 = the soft sky light from the opening casts shadows."), ECVF_Scalability);

// The settings menu owns the value and sets it by this name.
static TAutoConsoleVariable<float> CVarSunGlare(
	TEXT("dni.SunGlare"), 70.f, TEXT("How much looking into the sun or a beam dazzles, 0 to 100. 0 = not at all."));

static TAutoConsoleVariable<float> CVarLookEV(
	TEXT("dni.Look.EV"), -99.f, TEXT("Fixed exposure in EV100 (higher = darker). -99 = the rig's own FixedExposureEV."));
static TAutoConsoleVariable<float> CVarBeamTube(
	TEXT("dni.Look.BeamTube"), 0.f, TEXT("Brightness of the plain golden sun shaft the rig draws along the solver's segments. 0 = off (Beta 3: it read as a solid pole; the dusty shaft is the beam)."));
static TAutoConsoleVariable<int32> CVarFireflies(
	TEXT("dni.Fireflies"), 24, TEXT("Most fireflies drifting round home. 0 = none."), ECVF_Scalability);
static TAutoConsoleVariable<int32> CVarLanternShadows(
	TEXT("dni.LanternShadows"), 1, TEXT("1 = the hut's lanterns marked for it cast soft shadows."), ECVF_Scalability);

namespace
{
	constexpr int32 FarmPools = 2;
	constexpr int32 MaxFireflies = 32;
	const TCHAR* FireflyPath = TEXT("/Game/Materials/Light/M_DNI_Glow.M_DNI_Glow");

	FDNILantern MakeLantern(const FVector& Location, float Radius, float Intensity, bool bShadow = false,
		const FLinearColor& Colour = FLinearColor(1.f, 0.60f, 0.26f))
	{
		FDNILantern Lantern;
		Lantern.Location = Location;
		Lantern.Radius = Radius;
		Lantern.Intensity = Intensity;
		Lantern.Colour = Colour;
		Lantern.bShadow = bShadow;
		return Lantern;
	}

	float Hash01(int32 Index, int32 Salt)
	{
		return (MurmurFinalize32(static_cast<uint32>(Index) * 2654435761u ^ (static_cast<uint32>(Salt) * 0x9E3779B9u)) & 0xFFFFFF) / 16777216.f;
	}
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
	OutsideSun->SetWorldRotation(SunDirection.Rotation());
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

	RimSun = CreateDefaultSubobject<USpotLightComponent>(TEXT("RimSun"));
	RimSun->SetupAttachment(RootComponent);
	// Stops just below the opening: everything further down is lit by the solver's beam.
	MakeSoft(RimSun, 1500.f, 0.6f);
	RimSun->InnerConeAngle = 30.f;
	RimSun->OuterConeAngle = 36.f;

	// Cool blue-green shade over the farm hall (x runs away from home towards -X), a little weaker towards the dark far end.
	// CRAFT (Beta 3): cooler and weaker, so shadows stay shadows and the rock reads blue-grey against warm sun and lamplight.
	const FLinearColor Shade(0.46f, 0.56f, 0.70f), Teal(0.40f, 0.58f, 0.62f), Blue(0.44f, 0.54f, 0.78f), Moss(0.44f, 0.60f, 0.52f);
	Pools = {
		MakePool(FVector(-600.0, -300.0, 1800.0), 3600.f, 1.45f, Shade),
		MakePool(FVector(-3200.0, -300.0, 1800.0), 3600.f, 1.3f, Shade),
		MakePool(FVector(-5600.0, -1800.0, 1600.0), 3000.f, 0.8f, Teal),
		MakePool(FVector(-2200.0, -2500.0, 1900.0), 3000.f, 0.9f, Moss),
		MakePool(FVector(-5200.0, 1000.0, 1900.0), 3000.f, 0.7f, Blue),
		MakePool(FVector(900.0, -2400.0, 1800.0), 3000.f, 0.9f, Teal),
		MakePool(FVector(-1500.0, 1800.0, 2300.0), 2600.f, 0.9f, FLinearColor(0.60f, 0.70f, 0.80f), true),
		MakePool(FVector(-6000.0, -500.0, 900.0), 2600.f, 0.45f, Blue),
		// Warm bounce low over the farm floor, as if lantern light and sandstone were throwing it back.
		MakePool(FVector(-1800.0, -500.0, 350.0), 3400.f, 0.3f, FLinearColor(1.f, 0.74f, 0.48f)),
		MakePool(FVector(-4300.0, -500.0, 350.0), 3200.f, 0.25f, FLinearColor(1.f, 0.74f, 0.48f)) };
	// Home: honey light low and close, a bigger softer warm fill, and wall lanterns that show where home is from the far end of the hall.
	// ADNIHome carries its own six warm lanterns (HOME, bOwnLights). The rig adds only what the hut cannot: a broad honey fill that lets home
	// glow into the hall, and two wall lanterns that show from the far end where home is.
	Lanterns = {
		MakeLantern(FVector(2650.0, 1650.0, 380.0), 1100.f, 0.15f, false, FLinearColor(1.f, 0.66f, 0.34f)),
		MakeLantern(FVector(2300.0, 700.0, 240.0), 800.f, 0.9f),
		// CRAFT (V5 lighting pass): was a small warm lantern here. Now cool air over the farm corner (beds, belt, machines), so dark
		// paint and steel read as shapes against the rock instead of black cut-outs; the warmth comes from the sun and the hut.
		MakeLantern(FVector(1500.0, 1700.0, 900.0), 2300.f, 1.1f, false, FLinearColor(0.50f, 0.60f, 0.76f)),
		// The beam's bounce: the Sunspot throws warm light into the stone and kit round it (V5: stronger and tighter, 0.8 / 2000).
		MakeLantern(DNIHollow::SunspotCentre + FVector(0.0, 0.0, 120.0), 1500.f, 1.7f, false, FLinearColor(1.f, 0.78f, 0.50f)),
		// Warm lanterns on the hall walls, so the far side reads as a place and not a void.
		MakeLantern(FVector(-1500.0, -3300.0, 260.0), 1500.f, 1.3f),
		MakeLantern(FVector(-4000.0, -3300.0, 260.0), 1500.f, 1.2f),
		MakeLantern(FVector(-6450.0, -1200.0, 260.0), 1500.f, 1.2f),
		MakeLantern(FVector(-6450.0, 900.0, 260.0), 1500.f, 1.2f),
		MakeLantern(FVector(-3300.0, 2350.0, 260.0), 1400.f, 1.0f) };
	for (int32 Index = 0; Index < Lanterns.Num(); ++Index)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Lantern%d"), Index));
		Light->SetupAttachment(RootComponent);
		MakeSoft(Light, Lanterns[Index].Radius, 2.f);
		Light->SourceRadius = 14.f;
		LanternLights.Add(Light);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	Fireflies = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Fireflies"));
	Fireflies->SetupAttachment(RootComponent);
	DNIArt::SetMesh(Fireflies, Plane.Object);
	Fireflies->NumCustomDataFloats = 1;
	Fireflies->SetMobility(EComponentMobility::Movable);
	Fireflies->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fireflies->SetCastShadow(false);
	Fireflies->bAffectDynamicIndirectLighting = false;
	Fireflies->bAffectDistanceFieldLighting = false;
	Fireflies->bVisibleInRayTracing = false;
	Fireflies->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	BeamTube = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeamTube"));
	BeamTube->SetupAttachment(RootComponent);
	DNIArt::SetMesh(BeamTube, Cylinder.Object);
	BeamTube->SetMobility(EComponentMobility::Movable);
	BeamTube->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BeamTube->SetCastShadow(false);
	BeamTube->bAffectDynamicIndirectLighting = false;
	BeamTube->bAffectDistanceFieldLighting = false;
	BeamTube->bVisibleInRayTracing = false;
	BeamTube->SetVisibility(false);
	for (int32 Index = 0; Index < Pools.Num(); ++Index)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Pool%d"), Index));
		Light->SetupAttachment(RootComponent);
		MakeSoft(Light, Pools[Index].Radius, 2.f);
		PoolLights.Add(Light);
	}
	PlaceHollowLights();
}

void ADNILightingRig::WriteLightCollection()
{
	// The floor draws the Sunspot and the crystals glint along the beam from these. BUILDER's overlay writes GridOn and the home zone.
	const UMaterialParameterCollection* Collection = LoadObject<UMaterialParameterCollection>(
		nullptr, TEXT("/Game/Materials/Light/MPC_DNI_Light.MPC_DNI_Light"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Collection || !GetWorld())
	{
		return;
	}
	UMaterialParameterCollectionInstance* Instance = GetWorld()->GetParameterCollectionInstance(Collection);
	const FVector Dir = SunDirection.GetSafeNormal();
	Instance->SetVectorParameterValue(TEXT("SunspotCentre"), FLinearColor(Sunspot));
	Instance->SetVectorParameterValue(TEXT("SunspotRadii"), FLinearColor(SunspotRadii.X, SunspotRadii.Y, 0.f, 0.f));
	Instance->SetVectorParameterValue(TEXT("BeamPoint"), FLinearColor(Sunspot - Dir * 4000.0));
	Instance->SetVectorParameterValue(TEXT("BeamDir"), FLinearColor(Dir));
}

void ADNILightingRig::PlaceHollowLights()
{
	const FRotator Down = SunDirection.Rotation();
	// Just inside the tunnel mouth, along the shaft: daylight spilling onto the ramp and the near wall.
	SkySpill->SetRelativeLocationAndRotation(TunnelMouth + SunDirection * 120.0, Down);
	// Up the tunnel: it lights the tunnel lining. Everything below the mouth is the solver's beam.
	RimSun->SetRelativeLocationAndRotation(TunnelMouth - SunDirection * 1150.0, Down);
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
	if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, FireflyPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		FireflyMaterial = UMaterialInstanceDynamic::Create(Glow, this);
		FireflyMaterial->SetVectorParameterValue(TEXT("Colour"), FireflyColour);
		Fireflies->SetMaterial(0, FireflyMaterial);
		Fireflies->SetVisibility(true);
	}
	if (UMaterialInterface* Tube = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Light/M_DNI_BeamTube.M_DNI_BeamTube"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		BeamTubeMaterial = UMaterialInstanceDynamic::Create(Tube, this);
		BeamTube->SetMaterial(0, BeamTubeMaterial);
	}
	WriteLightCollection();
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
	Clock += FMath::Min(DeltaTime, 0.1f);
	UpdateGlare(FMath::Min(DeltaTime, 0.1f));
	UpdateLanterns();
	UpdateFireflies(FMath::Min(DeltaTime, 0.1f));
	UpdateBeamTube();
}

void ADNILightingRig::UpdateBeamTube()
{
	const float Wanted = CVarBeamTube.GetValueOnGameThread();
	const UDNIOpticsSubsystem* Optics = GetWorld() ? UWorld::GetSubsystem<UDNIOpticsSubsystem>(GetWorld()) : nullptr;
	bool bShow = BeamTubeMaterial && Optics && Wanted > 0.f;
	FVector Start = FVector::ZeroVector, End = FVector::ZeroVector;
	float Radius = 0.f;
	if (bShow)
	{
		// The sun's bundle is parallel: its mean start and end give the axis, and the longest radius gives the width.
		int32 Count = 0;
		for (const FDNIBeamSegment& Segment : Optics->GetLastSegments())
		{
			if (Segment.Bounce != 0)
			{
				continue;
			}
			Start += Segment.Start;
			End += Segment.End;
			Radius = FMath::Max(Radius, FMath::Max(Segment.StartRadius, Segment.EndRadius));
			++Count;
		}
		bShow = Count > 0;
		if (bShow)
		{
			Start /= Count;
			End /= Count;
		}
	}
	const FVector Along = End - Start;
	const double Length = Along.Size();
	bShow = bShow && Length > 100.0;
	BeamTube->SetVisibility(bShow);
	if (!bShow)
	{
		return;
	}
	const FVector Axis = Along / Length;
	// Slightly wider than the solver's bundle, so the haze wraps the beam without spilling far outside it.
	const double Width = FMath::Max(Radius, 30.f) * 1.25;
	BeamTube->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Axis).ToQuat(), (Start + End) * 0.5, FVector(Width / 50.0, Width / 50.0, Length / 100.0)));
	BeamTubeMaterial->SetVectorParameterValue(TEXT("Start"), FLinearColor(Start));
	BeamTubeMaterial->SetVectorParameterValue(TEXT("Dir"), FLinearColor(Axis));
	BeamTubeMaterial->SetScalarParameterValue(TEXT("Length"), static_cast<float>(Length));
	BeamTubeMaterial->SetScalarParameterValue(TEXT("Strength"), Wanted);
}

void ADNILightingRig::UpdateLanterns()
{
	// A candle breathes: two slow waves per lantern, never in step, and never near zero.
	for (int32 Index = 0; Index < LanternLights.Num(); ++Index)
	{
		if (!LanternLights[Index] || !Lanterns.IsValidIndex(Index))
		{
			continue;
		}
		const float Phase = Index * 2.399f;
		const float Wave = 0.6f * FMath::Sin(Clock * 1.7f + Phase) + 0.4f * FMath::Sin(Clock * 4.3f + Phase * 1.7f);
		LanternLights[Index]->SetIntensity(Lanterns[Index].Intensity * LanternScale * (1.f + LanternFlicker * Wave));
	}
}

void ADNILightingRig::UpdateFireflies(float DeltaTime)
{
	if (!Fireflies || !Fireflies->GetVisibleFlag())
	{
		return;
	}
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const int32 Wanted = FMath::Clamp(CVarFireflies.GetValueOnGameThread(), 0, MaxFireflies);
	if (!Player)
	{
		return;
	}
	if (Fireflies->GetInstanceCount() < MaxFireflies)
	{
		TArray<FTransform> Spare;
		Spare.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), MaxFireflies - Fireflies->GetInstanceCount());
		Fireflies->AddInstances(Spare, false, true);
	}
	FVector Eye;
	FRotator View;
	Player->GetPlayerViewPoint(Eye, View);
	const int32 Touch = FMath::Max(Wanted, FirefliesPlaced);
	FirefliesPlaced = Wanted;
	if (Touch == 0)
	{
		return;
	}
	TArray<FTransform> Transforms;
	Transforms.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), Touch);
	for (int32 Index = 0; Index < Wanted; ++Index)
	{
		const float A = Hash01(Index, 1) * UE_TWO_PI, B = Hash01(Index, 2) * UE_TWO_PI;
		const float Reach = FireflyRadius * (0.25f + 0.75f * Hash01(Index, 3));
		const float SpeedA = 0.10f + 0.16f * Hash01(Index, 4), SpeedB = 0.12f + 0.18f * Hash01(Index, 5);
		// Mostly out over the farm side of home (-X), none inside the hut's own walls.
		const float X = -Reach * (0.15f + 0.85f * FMath::Abs(FMath::Cos(A + Clock * SpeedA)));
		const float Y = Reach * 0.9f * FMath::Sin(B + Clock * SpeedB);
		const float Z = 140.f + 120.f * Hash01(Index, 6) + 70.f * FMath::Sin(Clock * (0.4f + Hash01(Index, 7)) + A);
		const FVector Location = HomeCentre + FVector(X - 260.f, Y, Z);
		// Blink: a slow swell, mostly dark, then a soft glow.
		const float Pulse = FMath::Pow(FMath::Clamp(0.5f + 0.5f * FMath::Sin(Clock * (0.7f + Hash01(Index, 8) * 0.9f) + B * 3.f), 0.f, 1.f), 3.f);
		const FVector ToEye = (Eye - Location).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
		Transforms[Index] = FTransform(FRotationMatrix::MakeFromZ(ToEye).ToQuat(), Location, FVector(0.07));
		Fireflies->SetCustomDataValue(Index, 0, FireflyBrightness * (0.12f + 0.88f * Pulse), false);
	}
	Fireflies->BatchUpdateInstancesTransforms(0, Transforms, true, true, true);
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
		Light->SetVolumetricScatteringIntensity(bFarm ? 0.f : 0.15f);
	}

	PlaceHollowLights();
	for (int32 Index = 0; Index < LanternLights.Num(); ++Index)
	{
		UPointLightComponent* Light = LanternLights[Index];
		const bool bUsed = Light && Lanterns.IsValidIndex(Index);
		if (Light)
		{
			Light->SetVisibility(bUsed);
		}
		if (!bUsed)
		{
			continue;
		}
		const FDNILantern& Lantern = Lanterns[Index];
		Light->SetRelativeLocation(Lantern.Location);
		Light->SetAttenuationRadius(Lantern.Radius);
		Light->SetIntensity(Lantern.Intensity * LanternScale);
		Light->SetLightColor(Lantern.Colour);
		Light->SetCastShadows(Lantern.bShadow && CVarLanternShadows.GetValueOnGameThread() > 0);
		Light->SetVolumetricScatteringIntensity(0.2f);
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
	const float Override = CVarLookEV.GetValueOnGameThread();
	const float Fixed = Override > -50.f ? Override : FixedExposureEV;
	const bool bFixed = Fixed > -50.f;
	S.bOverride_AutoExposureMinBrightness = true;
	S.AutoExposureMinBrightness = bFixed ? Fixed : MinExposureEV;
	S.bOverride_AutoExposureMaxBrightness = true;
	S.AutoExposureMaxBrightness = bFixed ? Fixed : FMath::Max(MinExposureEV, MaxExposureEV);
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
	S.ColorSaturation = FVector4(1.0, 1.0, 1.0, 1.10);
	S.bOverride_ColorGainShadows = true;
	S.ColorGainShadows = FVector4(0.93, 1.02, 1.06, 1.0);
	S.bOverride_ColorGainMidtones = true;
	S.ColorGainMidtones = FVector4(1.02, 1.0, 0.97, 1.0);
	S.bOverride_ColorGainHighlights = true;
	S.ColorGainHighlights = FVector4(1.06, 1.0, 0.90, 1.0);

	// A little sky leaks past Lumen's occlusion, so far corners never reach pure black.
	S.bOverride_LumenSkylightLeaking = true;
	S.LumenSkylightLeaking = 0.04f;

	Post->MarkRenderStateDirty();
}
