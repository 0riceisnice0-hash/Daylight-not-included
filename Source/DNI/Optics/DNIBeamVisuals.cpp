#include "Optics/DNIBeamVisuals.h"
#include "Player/DNIArt.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Optics/DNIOpticsLayout.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/Float16Color.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TextureResource.h"
#include "UObject/ConstructorHelpers.h"

static TAutoConsoleVariable<int32> CVarShaft(TEXT("dni.Beam.Shaft"), 1, TEXT("1 = draw the dusty shaft of light."), ECVF_Scalability);
static TAutoConsoleVariable<int32> CVarShaftSteps(TEXT("dni.Beam.ShaftSteps"), 20, TEXT("Samples per pixel through the shaft, 6 to 32."), ECVF_Scalability);
static TAutoConsoleVariable<float> CVarShaftScale(TEXT("dni.Beam.ShaftScale"), 1.f, TEXT("Multiplies shaft brightness."), ECVF_Scalability);
static TAutoConsoleVariable<int32> CVarMotes(TEXT("dni.Beam.Motes"), 260, TEXT("Most dust motes drawn at once. 0 = none."), ECVF_Scalability);
static TAutoConsoleVariable<int32> CVarShadows(TEXT("dni.Beam.Shadows"), 1, TEXT("1 = beam lights cast shadow maps. Rays are blocked either way."), ECVF_Scalability);
static TAutoConsoleVariable<int32> CVarMaxLights(TEXT("dni.Beam.MaxLights"), 8, TEXT("Most beam runs that get their own light."), ECVF_Scalability);
static TAutoConsoleVariable<int32> CVarShadowLights(TEXT("dni.Beam.ShadowLights"), 3, TEXT("Most beam lights with shadow maps, aimed and brightest first."), ECVF_Scalability);
static TAutoConsoleVariable<float> CVarFogScale(TEXT("dni.Beam.FogScale"), 1.f, TEXT("Multiplies the beam's glow in volumetric fog."), ECVF_Scalability);
static TAutoConsoleVariable<float> CVarFillScale(TEXT("dni.Beam.FillScale"), 1.f, TEXT("Multiplies the warm light around landing points."), ECVF_Scalability);
static TAutoConsoleVariable<int32> CVarShowRays(TEXT("dni.Beam.ShowRays"), 0, TEXT("1 = draw the solver's rays over the beam and log any ray end the drawing misses."));
static TAutoConsoleVariable<int32> CVarLandingGlow(TEXT("dni.Beam.LandingGlow"), 0,
	TEXT("1 = also draw a glow sprite just off each landing (Beta 2). Off: the landing is the light on the surface itself, with a readable edge."), ECVF_Scalability);
static TAutoConsoleVariable<float> CVarGlowScale(TEXT("dni.Beam.GlowScale"), 1.f, TEXT("Multiplies the glow at the opening, mirror and landing points."), ECVF_Scalability);

namespace
{
	constexpr int32 MapSize = 64;
	constexpr int32 MaxLegs = 10;
	constexpr int32 MaxFills = 5;
	constexpr int32 MaxLandingFills = 3;
	/** The sun shaft is drawn from this far above the opening, so it plainly comes in from outside. */
	constexpr float SkyReach = 0.f;
	constexpr int32 MaxGlows = 16;
	constexpr int32 MaxMotes = 1000;

	const TCHAR* ShaftPath = TEXT("/Game/Materials/Light/M_DNI_BeamShaft.M_DNI_BeamShaft");
	const TCHAR* LightPath = TEXT("/Game/Materials/Light/M_DNI_BeamLight.M_DNI_BeamLight");
	const TCHAR* DustPath = TEXT("/Game/Materials/Light/M_DNI_Dust.M_DNI_Dust");
	const TCHAR* GlowPath = TEXT("/Game/Materials/Light/M_DNI_Glow.M_DNI_Glow");
	const TCHAR* SunPath = TEXT("/Game/Materials/Light/M_DNI_Sun.M_DNI_Sun");

	int32 ReadCVar(const TCHAR* Name, int32 Default)
	{
		const IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name);
		return Var ? Var->GetInt() : Default;
	}

	UMaterialInterface* LoadLightMaterial(const TCHAR* Path)
	{
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Material)
		{
			UE_LOG(LogDNI, Warning, TEXT("%s is missing: run tools/materials_light.py. The beam still works but looks plainer."), Path);
		}
		return Material;
	}

	float Random01(uint32 Hash, uint32 Salt)
	{
		return (MurmurFinalize32(Hash ^ (Salt * 0x9E3779B9u)) & 0xFFFFFF) / 16777216.f;
	}

	void MakeVisualOnly(UPrimitiveComponent* Component)
	{
		Component->SetMobility(EComponentMobility::Movable);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCastShadow(false);
		Component->SetReceivesDecals(false);
		Component->SetCanEverAffectNavigation(false);
		Component->bAffectDynamicIndirectLighting = false;
		Component->bAffectDistanceFieldLighting = false;
		Component->bVisibleInRayTracing = false;
	}

	FTransform Vanished()
	{
		return FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
	}
}

bool DNIBeam::IsLumenOn()
{
	return ReadCVar(TEXT("r.DynamicGlobalIlluminationMethod"), 1) == 1 && ReadCVar(TEXT("r.Lumen.DiffuseIndirect.Allow"), 1) != 0;
}

bool DNIBeam::IsVolumetricFogOn()
{
	return ReadCVar(TEXT("r.VolumetricFog"), 1) != 0;
}

bool DNIBeam::AreLightFunctionsOn()
{
	return ReadCVar(TEXT("r.LightFunctionQuality"), 1) > 0;
}

ADNIBeamVisuals::ADNIBeamVisuals()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	CubeShape = Cube.Object;
	PlaneShape = Plane.Object;

	Motes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Motes"));
	Glows = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Glows"));
	for (UInstancedStaticMeshComponent* Component : { Motes.Get(), Glows.Get() })
	{
		Component->SetupAttachment(RootComponent);
		DNIArt::SetMesh(Component, PlaneShape);
		Component->NumCustomDataFloats = 1;
		MakeVisualOnly(Component);
	}
	SunDisc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SunDisc"));
	SunDisc->SetupAttachment(RootComponent);
	DNIArt::SetMesh(SunDisc, PlaneShape);
	MakeVisualOnly(SunDisc);
}

void ADNIBeamVisuals::BeginPlay()
{
	Super::BeginPlay();
	// Everything here is placed in world space.
	SetActorTransform(FTransform::Identity);

	ShaftBase = LoadLightMaterial(ShaftPath);
	LightBase = LoadLightMaterial(LightPath);

	// Without its material a sprite would be an opaque grey square, so it is not drawn at all.
	const auto Dress = [](UStaticMeshComponent* Component, UMaterialInterface* Material)
	{
		Component->SetMaterial(0, Material);
		Component->SetVisibility(Material != nullptr);
	};
	Dress(Motes, LoadLightMaterial(DustPath));
	Dress(Glows, LoadLightMaterial(GlowPath));
	Dress(SunDisc, LoadLightMaterial(SunPath));
	if (UMaterialInstanceDynamic* Sun = SunDisc->GetMaterial(0) ? SunDisc->CreateDynamicMaterialInstance(0) : nullptr)
	{
		Sun->SetScalarParameterValue(TEXT("Strength"), SunBrightness);
		Sun->SetVectorParameterValue(TEXT("Colour"), CoreColour);
	}
}

FVector3f ADNIBeamVisuals::FLeg::Sample(float S, float OffU, float OffV) const
{
	const float Scale = HalfWidth * (1.f + Spread * S);
	const int32 X = FMath::FloorToInt32((OffU / Scale * 0.5f + 0.5f) * MapSize);
	const int32 Y = FMath::FloorToInt32((OffV / Scale * 0.5f + 0.5f) * MapSize);
	if (X < 0 || Y < 0 || X >= MapSize || Y >= MapSize)
	{
		return FVector3f::ZeroVector;
	}
	return Map[Y * MapSize + X];
}

void ADNIBeamVisuals::Refresh(TConstArrayView<FDNIBeamSegment> Segments)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(DNI_BeamVisuals);

	// Idle re-solves almost always give the same answer: skip the rebuild then.
	const UDNIOpticsSubsystem* Optics = UWorld::GetSubsystem<UDNIOpticsSubsystem>(GetWorld());
	const AActor* Aimed = Optics ? Optics->GetAimedEmitter() : nullptr;
	uint32 Hash = HashCombineFast(GetTypeHash(Segments.Num()), GetTypeHash(Aimed));
	for (const FDNIBeamSegment& Segment : Segments)
	{
		Hash = HashCombineFast(Hash, GetTypeHash(Segment.Start));
		Hash = HashCombineFast(Hash, GetTypeHash(Segment.End));
		Hash = HashCombineFast(Hash, GetTypeHash(Segment.Power));
	}
	const float Settings[] = {
		static_cast<float>(CVarShaft.GetValueOnGameThread()),
		static_cast<float>(CVarShaftSteps.GetValueOnGameThread()),
		CVarShaftScale.GetValueOnGameThread(),
		static_cast<float>(CVarShadows.GetValueOnGameThread()),
		static_cast<float>(CVarMaxLights.GetValueOnGameThread()),
		static_cast<float>(CVarShadowLights.GetValueOnGameThread()),
		CVarFogScale.GetValueOnGameThread(),
		CVarFillScale.GetValueOnGameThread(),
		CVarGlowScale.GetValueOnGameThread(),
		DNIBeam::IsLumenOn() ? 1.f : 0.f,
		DNIBeam::IsVolumetricFogOn() ? 1.f : 0.f,
		DNIBeam::AreLightFunctionsOn() ? 1.f : 0.f };
	for (const float Setting : Settings)
	{
		Hash = HashCombineFast(Hash, GetTypeHash(Setting));
	}
	if (Hash == LastHash)
	{
		return;
	}
	LastHash = Hash;

	BuildLegs(Segments);
	for (int32 Index = 0; Index < Legs.Num(); ++Index)
	{
		DrawLeg(Index, Segments);
	}
	for (int32 Index = Legs.Num(); Index < Slots.Num(); ++Index)
	{
		Slots[Index].Shaft->SetVisibility(false);
		Slots[Index].Light->SetVisibility(false);
	}
	DrawLandings(Segments);
	if (CVarShowRays.GetValueOnGameThread() > 0)
	{
		ReportMisses(Segments);
	}
}

void ADNIBeamVisuals::ReportMisses(TConstArrayView<FDNIBeamSegment> Segments) const
{
	// Every ray end that reached a surface must lie inside a drawn beam, at its far end, with light in the map there.
	int32 Ends = 0;
	int32 Missed = 0;
	FVector Worst = FVector::ZeroVector;
	for (int32 Index = 0; Index < Segments.Num(); ++Index)
	{
		const FDNIBeamSegment& Segment = Segments[Index];
		if (!Segment.bHit || Segment.Power.GetLuminance() < 0.002f)
		{
			continue;
		}
		++Ends;
		bool bFound = false;
		for (const FLeg& Leg : Legs)
		{
			if (!Leg.Rays.Contains(Index))
			{
				continue;
			}
			const FVector Local = Segment.End - Leg.Origin;
			const float S = static_cast<float>(Local | Leg.Axis);
			const FVector3f Cell = Leg.Sample(S, static_cast<float>(Local | Leg.U), static_cast<float>(Local | Leg.V));
			bFound = Cell.Z > 0.02f && S >= Cell.X - 6.f && S <= Cell.Y + 18.f;
			break;
		}
		if (!bFound)
		{
			++Missed;
			Worst = Segment.End;
		}
	}
	UE_LOG(LogDNI, Log, TEXT("dni.Beam.ShowRays: %d of %d ray ends outside the drawn beam%s"), Missed, Ends,
		Missed ? *FString::Printf(TEXT(", e.g. at %s"), *Worst.ToCompactString()) : TEXT(""));
}

void ADNIBeamVisuals::BuildLegs(TConstArrayView<FDNIBeamSegment> Segments)
{
	Legs.Reset();
	for (int32 Index = 0; Index < Segments.Num(); ++Index)
	{
		const FDNIBeamSegment& Segment = Segments[Index];
		const FVector Direction = (Segment.End - Segment.Start).GetSafeNormal();
		if (Direction.IsZero())
		{
			continue;
		}
		FLeg* Leg = Legs.FindByPredicate([&](const FLeg& Candidate)
		{
			return Candidate.Bounce == Segment.Bounce && Candidate.Emitter == Segment.Emitter
				&& FVector::DotProduct(Candidate.Axis, Direction) > 0.998;
		});
		if (!Leg)
		{
			Leg = &Legs.AddDefaulted_GetRef();
			Leg->Emitter = Segment.Emitter;
			Leg->Bounce = Segment.Bounce;
			Leg->Axis = Direction;
		}
		Leg->Rays.Add(Index);
		Leg->Power += Segment.Power;
	}

	SplitByStart(Segments);

	const UDNIOpticsSubsystem* Optics = UWorld::GetSubsystem<UDNIOpticsSubsystem>(GetWorld());
	const AActor* Aimed = Optics ? Optics->GetAimedEmitter() : nullptr;
	for (FLeg& Leg : Legs)
	{
		Leg.bAimed = Aimed && Leg.Emitter == Aimed;
		Leg.Sharpness = Leg.bAimed ? AimedSharpness : Leg.Bounce == 0 ? SunSharpness : ReflectedSharpness;
	}
	// Lights and shadow maps are handed out in this order.
	Legs.StableSort([](const FLeg& A, const FLeg& B)
	{
		return A.bAimed != B.bAimed ? A.bAimed : A.Power.GetLuminance() > B.Power.GetLuminance();
	});
	if (Legs.Num() > MaxLegs)
	{
		Legs.SetNum(MaxLegs);
	}
	for (FLeg& Leg : Legs)
	{
		BuildMap(Leg, Segments);
	}
}

void ADNIBeamVisuals::SplitByStart(TConstArrayView<FDNIBeamSegment> Segments)
{
	// One optic can send two nearly parallel beams side by side. Empty air between them means they are separate.
	constexpr double Gap = 14.0;
	const int32 Count = Legs.Num();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (Legs[Index].Bounce == 0 || Legs[Index].Rays.Num() < 4)
		{
			continue;
		}
		const FVector Axis = Legs[Index].Axis;
		const FVector First = Segments[Legs[Index].Rays[0]].Start;
		FVector Across = FVector::ZeroVector;
		for (const int32 Ray : Legs[Index].Rays)
		{
			const FVector Offset = FVector::VectorPlaneProject(Segments[Ray].Start - First, Axis);
			if (Offset.SizeSquared() > Across.SizeSquared())
			{
				Across = Offset;
			}
		}
		if (!Across.Normalize())
		{
			continue;
		}
		Legs[Index].Rays.Sort([&](int32 A, int32 B) { return (Segments[A].Start | Across) < (Segments[B].Start | Across); });

		int32 Cut = INDEX_NONE;
		double Widest = Gap;
		for (int32 Ray = 1; Ray < Legs[Index].Rays.Num(); ++Ray)
		{
			const double Step = (Segments[Legs[Index].Rays[Ray]].Start - Segments[Legs[Index].Rays[Ray - 1]].Start) | Across;
			if (Step > Widest)
			{
				Widest = Step;
				Cut = Ray;
			}
		}
		if (Cut == INDEX_NONE)
		{
			continue;
		}
		FLeg Other = Legs[Index];
		Other.Rays.RemoveAt(0, Cut);
		Legs[Index].Rays.SetNum(Cut);
		for (FLeg* Leg : { &Other, &Legs[Index] })
		{
			Leg->Power = FLinearColor::Black;
			for (const int32 Ray : Leg->Rays)
			{
				Leg->Power += Segments[Ray].Power;
			}
		}
		Legs.Add(MoveTemp(Other));
	}
}

void ADNIBeamVisuals::BuildMap(FLeg& Leg, TConstArrayView<FDNIBeamSegment> Segments) const
{
	const float Count = static_cast<float>(Leg.Rays.Num());
	FVector AxisSum = FVector::ZeroVector;
	FVector StartSum = FVector::ZeroVector;
	for (const int32 Ray : Leg.Rays)
	{
		const FDNIBeamSegment& Segment = Segments[Ray];
		AxisSum += (Segment.End - Segment.Start).GetSafeNormal();
		StartSum += Segment.Start;
	}
	Leg.Axis = AxisSum.GetSafeNormal();
	Leg.Axis.FindBestAxisVectors(Leg.U, Leg.V);
	const FVector Centre = StartSum / Count;

	float MinStart = UE_BIG_NUMBER;
	float MaxEnd = -UE_BIG_NUMBER;
	float MaxOffset = 0.f;
	for (const int32 Ray : Leg.Rays)
	{
		const FVector Start = Segments[Ray].Start - Centre;
		const float S = static_cast<float>(Start | Leg.Axis);
		MinStart = FMath::Min(MinStart, S);
		MaxEnd = FMath::Max(MaxEnd, static_cast<float>((Segments[Ray].End - Centre) | Leg.Axis));
		MaxOffset = FMath::Max(MaxOffset, static_cast<float>((Start - Leg.Axis * S).Size()));
	}
	const bool bSun = Leg.Bounce == 0;
	if (bSun)
	{
		MinStart -= SkyReach;
	}
	Leg.Origin = Centre + Leg.Axis * MinStart;
	Leg.Length = FMath::Max(MaxEnd - MinStart, 1.f);
	// How fast the beam widens, from where the rays really go: the bundle radius they carry is only an estimate.
	// Offsets across the beam grow as (1 + Spread * S); fitted by least squares, exactly 0 for parallel rays.
	Leg.Spread = 0.f;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		double Along = 0.0, Square = 0.0;
		for (const int32 Ray : Leg.Rays)
		{
			const FDNIBeamSegment& Segment = Segments[Ray];
			const FVector Direction = (Segment.End - Segment.Start).GetSafeNormal();
			const FVector Start = Segment.Start - Leg.Origin;
			const double S = Start | Leg.Axis;
			const FVector Across = (Start - Leg.Axis * S) / FMath::Max(0.05, 1.0 + Leg.Spread * S);
			const FVector Drift = (Direction - Leg.Axis * (Direction | Leg.Axis)) / FMath::Max(0.05, Direction | Leg.Axis);
			Along += Across | Drift;
			Square += Across | Across;
		}
		Leg.Spread = Square > 1.0 ? FMath::Max(static_cast<float>(Along / Square), -0.9f / Leg.Length) : 0.f;
	}

	// Each ray stands for a soft blob of light; overlapped, they make an even beam. The edge is cut clean further down.
	// Sized from the disc the rays cover, so a half-clipped beam keeps the same grain as a whole one.
	const float Blob = FMath::Clamp(MaxOffset * 1.9f / FMath::Sqrt(Count), 1.5f, 12.f);
	Leg.HalfWidth = MaxOffset + Blob * 2.5f;
	const float Texel = 2.f * Leg.HalfWidth / MapSize;
	const int32 Reach = FMath::Clamp(FMath::CeilToInt32(Blob * 2.5f / Texel), 1, MapSize);
	const float Normalise = FMath::Square(DNIOpticsLayout::SourceRadius()) / (2.f * Blob * Blob);

	Leg.Map.Init(FVector3f(0.f, Leg.Length, 0.f), MapSize * MapSize);
	TArray<float, TInlineAllocator<MapSize * MapSize>> Nearest;
	Nearest.Init(0.f, MapSize * MapSize);

	for (const int32 Ray : Leg.Rays)
	{
		const FDNIBeamSegment& Segment = Segments[Ray];
		const FVector Start = Segment.Start - Leg.Origin;
		const float Grown = FMath::Max(0.05f, 1.f + Leg.Spread * static_cast<float>(Start | Leg.Axis));
		const float OffU = static_cast<float>(Start | Leg.U) / Grown;
		const float OffV = static_cast<float>(Start | Leg.V) / Grown;
		const float From = bSun ? 0.f : static_cast<float>(Start | Leg.Axis);
		const float To = static_cast<float>((Segment.End - Leg.Origin) | Leg.Axis);
		const int32 CentreX = FMath::FloorToInt32((OffU / Leg.HalfWidth * 0.5f + 0.5f) * MapSize);
		const int32 CentreY = FMath::FloorToInt32((OffV / Leg.HalfWidth * 0.5f + 0.5f) * MapSize);

		for (int32 Y = FMath::Max(0, CentreY - Reach); Y <= FMath::Min(MapSize - 1, CentreY + Reach); ++Y)
		{
			for (int32 X = FMath::Max(0, CentreX - Reach); X <= FMath::Min(MapSize - 1, CentreX + Reach); ++X)
			{
				const float DU = (X + 0.5f) * Texel - Leg.HalfWidth - OffU;
				const float DV = (Y + 0.5f) * Texel - Leg.HalfWidth - OffV;
				const float Weight = FMath::Exp(-(DU * DU + DV * DV) / (2.f * Blob * Blob));
				const int32 Cell = Y * MapSize + X;
				// The patch shows what arrives: after loss with distance and after any plant the ray crossed.
				Leg.Map[Cell].Z += Weight * Segment.Arrived.GetLuminance() * Normalise;
				if (Weight > Nearest[Cell])
				{
					// Depth comes from one ray, never a blend: between a near post and a far wall there is nothing to light.
					Nearest[Cell] = Weight;
					Leg.Map[Cell].X = From;
					Leg.Map[Cell].Y = To;
				}
			}
		}
	}

	// Find the beam's outline: where the density falls to half of what it is just inside the rim.
	TArray<float, TInlineAllocator<512>> AtRays;
	for (const int32 Ray : Leg.Rays)
	{
		const FVector Start = Segments[Ray].Start - Leg.Origin;
		const float Grown = FMath::Max(0.05f, 1.f + Leg.Spread * static_cast<float>(Start | Leg.Axis));
		const int32 X = FMath::Clamp(FMath::FloorToInt32((static_cast<float>(Start | Leg.U) / Grown / Leg.HalfWidth * 0.5f + 0.5f) * MapSize), 0, MapSize - 1);
		const int32 Y = FMath::Clamp(FMath::FloorToInt32((static_cast<float>(Start | Leg.V) / Grown / Leg.HalfWidth * 0.5f + 0.5f) * MapSize), 0, MapSize - 1);
		AtRays.Add(Leg.Map[Y * MapSize + X].Z);
	}
	AtRays.Sort();
	const float Rim = FMath::Max(UE_KINDA_SMALL_NUMBER, FMath::Min(AtRays[AtRays.Num() / 10] * 1.8f, AtRays[AtRays.Num() / 2]));
	const float Feather = FMath::Lerp(0.45f, 0.14f, Leg.Sharpness);
	for (FVector3f& Cell : Leg.Map)
	{
		// The sun is far stronger in its core. Compressed, or the middle of the patch burns out and the rim looks dim.
		Cell.Z = FMath::Pow(Cell.Z, 0.55f) * FMath::SmoothStep(0.5f - Feather, 0.5f + Feather, Cell.Z / Rim);
	}
}

FDNIBeamLegSlot& ADNIBeamVisuals::GetSlot(int32 Index)
{
	while (Slots.Num() <= Index)
	{
		FDNIBeamLegSlot& Slot = Slots.AddDefaulted_GetRef();

		Slot.Map = UTexture2D::CreateTransient(MapSize, MapSize, PF_FloatRGBA);
		Slot.Map->SRGB = false;
		Slot.Map->Filter = TF_Bilinear;
		Slot.Map->AddressX = TA_Clamp;
		Slot.Map->AddressY = TA_Clamp;
		Slot.Map->NeverStream = true;
		Slot.Map->UpdateResource();

		Slot.Shaft = NewObject<UStaticMeshComponent>(this);
		Slot.Shaft->SetupAttachment(RootComponent);
		DNIArt::SetMesh(Slot.Shaft, CubeShape);
		MakeVisualOnly(Slot.Shaft);
		if (ShaftBase)
		{
			Slot.ShaftMaterial = UMaterialInstanceDynamic::Create(ShaftBase, this);
			Slot.ShaftMaterial->SetTextureParameterValue(TEXT("BeamMap"), Slot.Map);
			Slot.Shaft->SetMaterial(0, Slot.ShaftMaterial);
		}
		Slot.Shaft->RegisterComponent();

		USpotLightComponent* Light = NewObject<USpotLightComponent>(this);
		Slot.Light = Light;
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		// A parallel beam does not fade with distance.
		Light->bUseInverseSquaredFalloff = false;
		Light->LightFalloffExponent = 0.05f;
		Light->SourceRadius = 3.f;
		// MegaLights only takes flat light functions; this one needs world position.
		Light->bAllowMegaLights = false;
		if (LightBase)
		{
			Slot.LightMaterial = UMaterialInstanceDynamic::Create(LightBase, this);
			Slot.LightMaterial->SetTextureParameterValue(TEXT("BeamMap"), Slot.Map);
			Light->LightFunctionMaterial = Slot.LightMaterial;
			Light->LightFunctionFadeDistance = 100000.f;
			Light->DisabledBrightness = 1.f;
		}
		Light->RegisterComponent();
	}
	return Slots[Index];
}

void ADNIBeamVisuals::UploadMap(FDNIBeamLegSlot& Slot, const FLeg& Leg) const
{
	constexpr int32 Count = MapSize * MapSize;
	FFloat16Color* Data = new FFloat16Color[Count];
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector3f& Cell = Leg.Map[Index];
		Data[Index] = FFloat16Color(FLinearColor(Cell.X, Cell.Y, Cell.Z, 1.f));
	}
	const FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, MapSize, MapSize);
	Slot.Map->UpdateTextureRegions(0, 1, Region, MapSize * sizeof(FFloat16Color), sizeof(FFloat16Color), reinterpret_cast<uint8*>(Data),
		[](uint8* Bytes, const FUpdateTextureRegion2D* Regions)
		{
			delete[] reinterpret_cast<FFloat16Color*>(Bytes);
			delete Regions;
		});
}

void ADNIBeamVisuals::DrawLeg(int32 Index, TConstArrayView<FDNIBeamSegment> Segments)
{
	const FLeg& Leg = Legs[Index];
	FDNIBeamLegSlot& Slot = GetSlot(Index);
	UploadMap(Slot, Leg);

	// The map holds strength, so colour here is hue only.
	const float Luminance = FMath::Max(Leg.Power.GetLuminance(), UE_KINDA_SMALL_NUMBER);
	const FLinearColor Colour = SunColour * (Leg.Power / Luminance);

	const auto SetShared = [&Leg](UMaterialInstanceDynamic* Material)
	{
		Material->SetVectorParameterValue(TEXT("BeamOrigin"), FLinearColor(Leg.Origin));
		Material->SetVectorParameterValue(TEXT("BeamAxis"), FLinearColor(Leg.Axis));
		Material->SetVectorParameterValue(TEXT("BeamU"), FLinearColor(Leg.U));
		Material->SetVectorParameterValue(TEXT("BeamV"), FLinearColor(Leg.V));
		Material->SetScalarParameterValue(TEXT("BeamHalfWidth"), Leg.HalfWidth);
		Material->SetScalarParameterValue(TEXT("BeamLength"), Leg.Length);
		Material->SetScalarParameterValue(TEXT("BeamSpread"), Leg.Spread);
	};

	const bool bShaft = Slot.ShaftMaterial && CVarShaft.GetValueOnGameThread() > 0;
	Slot.Shaft->SetVisibility(bShaft);
	if (bShaft)
	{
		SetShared(Slot.ShaftMaterial);
		Slot.ShaftMaterial->SetVectorParameterValue(TEXT("BeamColour"), Colour);
		Slot.ShaftMaterial->SetScalarParameterValue(TEXT("Brightness"), ShaftBrightness * OutdoorShaft * CVarShaftScale.GetValueOnGameThread()
			* (DNIBeam::IsVolumetricFogOn() ? 1.f : ShaftBoostWithoutFog));
		Slot.ShaftMaterial->SetScalarParameterValue(TEXT("Steps"), static_cast<float>(FMath::Clamp(CVarShaftSteps.GetValueOnGameThread(), 6, 32)));
		// Sunlight fades in outside, where the rock hides it: at the opening it is already at full strength.
		Slot.ShaftMaterial->SetScalarParameterValue(TEXT("FadeIn"), Leg.Bounce == 0 ? 900.f : 1.f);
		Slot.ShaftMaterial->SetScalarParameterValue(TEXT("Core"), CoreBrightness);
		Slot.ShaftMaterial->SetVectorParameterValue(TEXT("CoreColour"), CoreColour * (Leg.Power / Luminance));
		// The player often stands inside the sun shaft, and a hand mirror's beam starts right by the camera. Dust that close is only fog.
		Slot.ShaftMaterial->SetScalarParameterValue(TEXT("NearFade"), Leg.Bounce == 0 ? 260.f : Leg.bAimed ? 260.f : 120.f);
		Slot.ShaftMaterial->SetScalarParameterValue(TEXT("Sharpness"), Leg.Sharpness);

		const double Width = 2.0 * Leg.HalfWidth * FMath::Max(1.f, 1.f + Leg.Spread * Leg.Length);
		Slot.Shaft->SetWorldTransform(FTransform(
			FRotationMatrix::MakeFromXY(Leg.Axis, Leg.U).ToQuat(),
			Leg.Origin + Leg.Axis * (Leg.Length * 0.5),
			FVector(Leg.Length + 4.0, Width, Width) / 100.0));
	}

	const bool bLight = Index < CVarMaxLights.GetValueOnGameThread();
	Slot.Light->SetVisibility(bLight);
	if (!bLight)
	{
		return;
	}

	double StartSum = 0.0, EndSum = 0.0, RadiusSum = 0.0, WeightSum = UE_DOUBLE_SMALL_NUMBER;
	for (const int32 Ray : Leg.Rays)
	{
		const FDNIBeamSegment& Segment = Segments[Ray];
		const double Weight = Segment.Power.GetLuminance();
		WeightSum += Weight;
		StartSum += Weight * ((Segment.Start - Leg.Origin) | Leg.Axis);
		EndSum += Weight * ((Segment.End - Leg.Origin) | Leg.Axis);
		RadiusSum += Weight * Segment.EndRadius;
	}
	// Just in front of whatever emitted it, or the mirror would shadow its own beam.
	const double Apex = StartSum / WeightSum + 3.0;

	// The light function trims the cone to the beam's real shape, so the cone only has to contain it.
	// Without light functions the cone itself has to fit.
	const bool bTrimmed = Slot.LightMaterial && DNIBeam::AreLightFunctionsOn();
	double Tangent = RadiusSum / WeightSum / FMath::Max(EndSum / WeightSum - Apex, 20.0);
	if (bTrimmed)
	{
		Tangent = 0.0;
		for (const int32 Ray : Leg.Rays)
		{
			const double End = (Segments[Ray].End - Leg.Origin) | Leg.Axis;
			Tangent = FMath::Max(Tangent, Leg.HalfWidth * (1.0 + Leg.Spread * End) / FMath::Max(End - Apex, 12.0));
		}
	}
	const float Cone = FMath::Clamp(static_cast<float>(FMath::RadiansToDegrees(FMath::Atan(Tangent))) * 1.05f, 1.5f, 70.f);

	Slot.Light->SetWorldLocationAndRotation(Leg.Origin + Leg.Axis * Apex, Leg.Axis.Rotation());
	Slot.Light->SetOuterConeAngle(Cone);
	Slot.Light->SetInnerConeAngle(Cone * (bTrimmed ? 0.97f : 0.7f));
	Slot.Light->SetAttenuationRadius((Leg.Length + 120.f) / FMath::Cos(FMath::DegreesToRadians(Cone)));
	Slot.Light->SetLightColor(Colour, false);
	Slot.Light->SetIntensity(SurfaceIntensity * OutdoorPatch * (Leg.bAimed ? AimedBoost : 1.f) * (bTrimmed ? 2.f : FMath::Min(1.f, FMath::Sqrt(FMath::Max(Luminance, 0.f)))));
	Slot.Light->SetIndirectLightingIntensity(BounceBoost);
	// Fog ignores light functions, so a cone opened wide for a close obstacle would show as a wedge: fade it out.
	const float FogFit = FMath::Clamp(0.15f / static_cast<float>(FMath::Max(Tangent, 0.01)), 0.f, 1.f);
	Slot.Light->SetVolumetricScatteringIntensity(FogScattering * FogFit * FogFit * FMath::Max(0.f, CVarFogScale.GetValueOnGameThread()));
	Slot.Light->SetCastShadows(CVarShadows.GetValueOnGameThread() > 0 && Index < CVarShadowLights.GetValueOnGameThread());
	if (Slot.LightMaterial)
	{
		SetShared(Slot.LightMaterial);
		// Hammered metal throws a faint net of light. The sun's own patch has none.
		Slot.LightMaterial->SetScalarParameterValue(TEXT("Caustic"), Leg.Bounce == 0 ? 0.f : 1.f);
	}
}

void ADNIBeamVisuals::DrawLandings(TConstArrayView<FDNIBeamSegment> Segments)
{
	// Power-weighted sums until divided by Weight.
	struct FLanding
	{
		FVector Location = FVector::ZeroVector;
		FVector Normal = FVector::ZeroVector;
		FLinearColor Power = FLinearColor::Black;
		float Weight = 0.f;

		void Add(const FDNIBeamSegment& Segment)
		{
			const float Share = Segment.Arrived.GetLuminance();
			Location += Segment.End * Share;
			Normal += Segment.HitNormal * Share;
			Power += Segment.Arrived;
			Weight += Share;
		}
		FVector OffSurface(double Distance) const { return Location / Weight + Normal.GetSafeNormal() * Distance; }
	};
	constexpr float MinWeight = 0.004f;
	constexpr double SplitDistance = 110.0;
	const float GlowScale = GlowBrightness * FMath::Max(0.f, CVarGlowScale.GetValueOnGameThread());

	TArray<FLanding> Landings;
	GlowSprites.Reset();

	for (const FLeg& Leg : Legs)
	{
		FLanding Optic;
		TArray<TPair<double, int32>> Ends;
		for (const int32 Ray : Leg.Rays)
		{
			const FDNIBeamSegment& Segment = Segments[Ray];
			if (Segment.bContinues)
			{
				Optic.Add(Segment);
			}
			else if (Segment.bHit)
			{
				Ends.Emplace((Segment.End - Leg.Origin) | Leg.Axis, Ray);
			}
		}
		if (Optic.Weight > MinWeight)
		{
			GlowSprites.Add(FSprite{ Optic.OffSurface(6.0), 120.f, Optic.Weight * GlowScale * 0.6f });
		}
		if (Leg.Bounce == 0)
		{
			GlowSprites.Add(FSprite{ Leg.Origin + Leg.Axis * (SkyReach + 500.0), 300.f, Leg.Power.GetLuminance() * GlowScale * 0.2f });
		}

		// One landing per surface reached: a post in front of a wall makes two.
		Ends.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B)
		{
			return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value;
		});
		for (int32 Index = 0; Index < Ends.Num(); ++Index)
		{
			if (Index == 0 || Ends[Index].Key - Ends[Index - 1].Key > SplitDistance)
			{
				Landings.AddDefaulted();
			}
			Landings.Last().Add(Segments[Ends[Index].Value]);
		}
	}
	Landings.RemoveAll([](const FLanding& Landing) { return Landing.Weight <= MinWeight; });
	Landings.StableSort([](const FLanding& A, const FLanding& B) { return A.Weight > B.Weight; });

	struct FFill
	{
		FVector Location;
		FLinearColor Colour;
		float Intensity;
	};
	TArray<FFill, TInlineAllocator<MaxFills>> Wanted;
	const float Fill = FillIntensity * FMath::Max(0.f, CVarFillScale.GetValueOnGameThread()) * (DNIBeam::IsLumenOn() ? 1.f : FillBoostWithoutLumen);
	for (int32 Index = 0; Index < FMath::Min(Landings.Num(), MaxLandingFills); ++Index)
	{
		const FLanding& Landing = Landings[Index];
		// Well off the surface and soft: a little warmth thrown back into the stone around, never a hot spot that blurs the footprint's edge.
		Wanted.Add(FFill{ Landing.OffSurface(110.0), FillColour * (Landing.Power / Landing.Weight), Fill * Landing.Weight });
	}
	// Dust in a beam lights the rock beside it. The two strongest beams are enough to sell it.
	for (const FLeg& Leg : Legs)
	{
		const float Strength = Leg.Power.GetLuminance();
		if (Wanted.Num() < MaxFills && Strength > 0.15f)
		{
			const double Start = Leg.Bounce == 0 ? SkyReach : 0.0;
			const double Along = Start + (Leg.Length - Start) * (Leg.Bounce == 0 ? 0.28 : 0.5);
			Wanted.Add(FFill{ Leg.Origin + Leg.Axis * Along, FillColour * (Leg.Power / Strength), Fill * SpillIntensity * FMath::Min(Strength, 1.f) });
		}
	}
	for (int32 Index = 0; Index < MaxFills; ++Index)
	{
		if (!Wanted.IsValidIndex(Index) || Fill <= 0.f)
		{
			if (Fills.IsValidIndex(Index))
			{
				Fills[Index]->SetVisibility(false);
			}
			continue;
		}
		if (!Fills.IsValidIndex(Index))
		{
			UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
			Light->SetupAttachment(RootComponent);
			Light->SetMobility(EComponentMobility::Movable);
			Light->bUseInverseSquaredFalloff = false;
			Light->LightFalloffExponent = 2.5f;
			Light->AttenuationRadius = FillRadius;
			Light->SpecularScale = 0.f;
			Light->CastShadows = false;
			Light->VolumetricScatteringIntensity = 0.5f;
			Light->RegisterComponent();
			Fills.Add(Light);
		}
		UPointLightComponent* Light = Fills[Index];
		Light->SetVisibility(true);
		Light->SetWorldLocation(Wanted[Index].Location);
		Light->SetLightColor(Wanted[Index].Colour, false);
		Light->SetIntensity(Wanted[Index].Intensity);
	}
	for (const FLanding& Landing : Landings)
	{
		if (CVarLandingGlow.GetValueOnGameThread() > 0 && GlowSprites.Num() < MaxGlows)
		{
			GlowSprites.Add(FSprite{ Landing.OffSurface(14.0), 190.f, Landing.Weight * GlowScale });
		}
	}
}

void ADNIBeamVisuals::CollectMotes(TArray<FSprite>& Out, const FVector& Eye) const
{
	const int32 Budget = FMath::Clamp(CVarMotes.GetValueOnGameThread(), 0, MaxMotes);
	const double Cell = FMath::Max(8.f, MoteSpacing);
	// The stretch of each beam near enough to see its dust.
	TArray<FVector2D, TInlineAllocator<MaxLegs>> Spans;
	double Expected = 0.0;
	for (const FLeg& Leg : Legs)
	{
		const double Nearest = (Eye - Leg.Origin) | Leg.Axis;
		const double Off = FVector::DistSquared(Eye, Leg.Origin + Leg.Axis * Nearest);
		const double Reach = FMath::Sqrt(FMath::Max(0.0, FMath::Square(static_cast<double>(MoteRange)) - Off));
		const FVector2D Span(FMath::Max(0.0, Nearest - Reach), FMath::Min(static_cast<double>(Leg.Length), Nearest + Reach));
		Spans.Add(Span);
		Expected += UE_DOUBLE_PI * FMath::Square(Leg.HalfWidth * 0.85) * FMath::Max(0.0, Span.Y - Span.X) / (Cell * Cell * Cell);
	}
	if (Budget == 0 || Expected <= 0.0)
	{
		return;
	}
	const float Keep = static_cast<float>(FMath::Min(1.1, 0.9 * Budget / Expected));

	// Dust hangs in the whole cave; the beam only reveals the part it crosses. So motes live on a world grid
	// and do not ride along when the beam swings.
	for (int32 LegIndex = 0; LegIndex < Legs.Num(); ++LegIndex)
	{
		const FLeg& Leg = Legs[LegIndex];
		const FVector2D Span = Spans[LegIndex];
		if (Span.Y <= Span.X)
		{
			continue;
		}
		int32 Main = 0;
		if (FMath::Abs(Leg.Axis[1]) > FMath::Abs(Leg.Axis[Main])) { Main = 1; }
		if (FMath::Abs(Leg.Axis[2]) > FMath::Abs(Leg.Axis[Main])) { Main = 2; }
		const int32 B = (Main + 1) % 3;
		const int32 C = (Main + 2) % 3;
		const double Along = Leg.Axis[Main];
		const double Wide = Leg.HalfWidth * FMath::Max(1.f, 1.f + Leg.Spread * Leg.Length);
		// Half size of the slanted cut through the beam, plus one cell for drift and grid steps.
		const double ReachB = Wide * FMath::Sqrt(1.0 + FMath::Square(Leg.Axis[B] / Along)) + Cell;
		const double ReachC = Wide * FMath::Sqrt(1.0 + FMath::Square(Leg.Axis[C] / Along)) + Cell;
		const double MainA = Leg.Origin[Main];
		const double SpanA = MainA + Along * Span.X;
		const double SpanB = MainA + Along * Span.Y;
		const int32 First = FMath::FloorToInt32(FMath::Min(SpanA, SpanB) / Cell);
		const int32 Last = FMath::FloorToInt32(FMath::Max(SpanA, SpanB) / Cell);

		FIntVector Id;
		for (Id[Main] = First; Id[Main] <= Last; ++Id[Main])
		{
			const FVector OnAxis = Leg.Origin + Leg.Axis * (((Id[Main] + 0.5) * Cell - MainA) / Along);
			const int32 LastB = FMath::FloorToInt32((OnAxis[B] + ReachB) / Cell);
			const int32 LastC = FMath::FloorToInt32((OnAxis[C] + ReachC) / Cell);
			for (Id[B] = FMath::FloorToInt32((OnAxis[B] - ReachB) / Cell); Id[B] <= LastB; ++Id[B])
			{
				for (Id[C] = FMath::FloorToInt32((OnAxis[C] - ReachC) / Cell); Id[C] <= LastC; ++Id[C])
				{
					const uint32 Hash = GetTypeHash(Id);
					const float Chance = FMath::Clamp((Keep - Random01(Hash, 1)) * 10.f, 0.f, 1.f);
					if (Chance <= 0.f)
					{
						continue;
					}
					const float Phase = Random01(Hash, 2) * UE_TWO_PI;
					const float Rate = 0.12f + 0.22f * Random01(Hash, 3);
					const FVector Drift(
						FMath::Sin(Clock * Rate + Phase) * 9.f,
						FMath::Cos(Clock * Rate * 0.83f + Phase * 1.7f) * 9.f,
						FMath::Sin(Clock * Rate * 0.61f + Phase * 2.3f) * 7.f);
					const FVector Location = (FVector(Id.X, Id.Y, Id.Z) + FVector(Random01(Hash, 4), Random01(Hash, 5), Random01(Hash, 6))) * Cell + Drift;

					const FVector Local = Location - Leg.Origin;
					const float S = static_cast<float>(Local | Leg.Axis);
					const FVector3f Lit = Leg.Sample(S, static_cast<float>(Local | Leg.U), static_cast<float>(Local | Leg.V));
					if (Lit.Z < 0.02f || S < Lit.X || S > Lit.Y)
					{
						continue;
					}
					const float Distance = static_cast<float>(FVector::Dist(Location, Eye));
					const float Radius = FMath::Lerp(0.18f, 0.6f, FMath::Square(Random01(Hash, 7)));
					// Keep far motes about a pixel wide and dim them instead, or they flicker.
					const float Drawn = FMath::Max(Radius, Distance * 0.0011f);
					const float Twinkle = 0.65f + 0.35f * FMath::Sin(Clock * (0.6f + Rate * 4.f) + Phase * 3.f);
					const float NearFade = FMath::SmoothStep(70.f, 190.f, Distance) * (1.f - FMath::SmoothStep(MoteRange * 0.75f, MoteRange, Distance));
					Out.Add(FSprite{ Location, Drawn * 4.f, MoteBrightness * Lit.Z * Chance * Twinkle * NearFade * FMath::Square(Radius / Drawn) });
					if (Out.Num() >= Budget)
					{
						return;
					}
				}
			}
		}
	}
}

void ADNIBeamVisuals::PlaceSprites(UInstancedStaticMeshComponent* Component, TConstArrayView<FSprite> Sprites, int32 Capacity, const FVector& Eye, int32& InOutUsed) const
{
	if (!Component->GetVisibleFlag())
	{
		return;
	}
	if (Component->GetInstanceCount() < Capacity)
	{
		TArray<FTransform> Spare;
		Spare.Init(Vanished(), Capacity - Component->GetInstanceCount());
		Component->AddInstances(Spare, false, true);
	}

	// Instances past the live ones are shrunk to nothing rather than removed.
	const int32 Live = FMath::Min(Sprites.Num(), Component->GetInstanceCount());
	const int32 Touch = FMath::Max(Live, InOutUsed);
	InOutUsed = Live;
	if (Touch == 0)
	{
		return;
	}
	TArray<FTransform> Transforms;
	Transforms.Init(Vanished(), Touch);
	for (int32 Index = 0; Index < Live; ++Index)
	{
		const FSprite& Sprite = Sprites[Index];
		const FVector ToEye = (Eye - Sprite.Location).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
		Transforms[Index] = FTransform(FRotationMatrix::MakeFromZ(ToEye).ToQuat(), Sprite.Location, FVector(Sprite.Size / 100.0));
		Component->SetCustomDataValue(Index, 0, Sprite.Brightness, false);
	}
	Component->BatchUpdateInstancesTransforms(0, Transforms, true, true, true);
}

void ADNIBeamVisuals::Animate(float DeltaTime)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(DNI_BeamAnimate);
	Clock += DeltaTime;

	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player)
	{
		return;
	}
	FVector Eye;
	FRotator View;
	Player->GetPlayerViewPoint(Eye, View);

	TArray<FSprite> Dust;
	CollectMotes(Dust, Eye);
	PlaceSprites(Motes, Dust, FMath::Clamp(CVarMotes.GetValueOnGameThread(), 0, MaxMotes), Eye, MotesUsed);
	PlaceSprites(Glows, GlowSprites, MaxGlows, Eye, GlowsUsed);

	if (CVarShowRays.GetValueOnGameThread() > 0)
	{
		if (const UDNIOpticsSubsystem* Solver = UWorld::GetSubsystem<UDNIOpticsSubsystem>(GetWorld()))
		{
			for (const FDNIBeamSegment& Segment : Solver->GetLastSegments())
			{
				const FColor Colour = Segment.Bounce == 0 ? FColor::Green : Segment.Bounce == 1 ? FColor::Yellow : FColor::Orange;
				DrawDebugLine(GetWorld(), Segment.Start, Segment.End, Colour, false, -1.f, SDPG_Foreground, 0.f);
				if (Segment.bHit)
				{
					DrawDebugCrosshairs(GetWorld(), Segment.End, FRotator::ZeroRotator, 4.f, Colour, false, -1.f, SDPG_Foreground);
				}
			}
		}
		// What is drawn: the outline of each beam at its start and end.
		for (const FLeg& Leg : Legs)
		{
			for (int32 Side = 0; Side < 8; ++Side)
			{
				const double Angle = UE_TWO_PI * Side / 8.0;
				const FVector Across = Leg.U * FMath::Cos(Angle) + Leg.V * FMath::Sin(Angle);
				const FVector From = Leg.Origin + Across * Leg.HalfWidth;
				const FVector To = Leg.Origin + Leg.Axis * Leg.Length + Across * Leg.HalfWidth * (1.0 + Leg.Spread * Leg.Length);
				DrawDebugLine(GetWorld(), From, To, FColor::Cyan, false, -1.f, SDPG_Foreground, 0.f);
			}
		}
	}

	// Always the same way off, like the real sun, so it shows only where the opening lines up with it.
	const UDNIOpticsSubsystem* Optics = UWorld::GetSubsystem<UDNIOpticsSubsystem>(GetWorld());
	const FVector ToSun = Optics ? -Optics->GetSunDirection() : -DNIOpticsLayout::SourceDirection();
	constexpr double SunDistance = 20000.0;
	// The disc fills a tenth of the plane, the rest is for its rays.
	const double Plane = 2.0 * SunDistance * FMath::Tan(FMath::DegreesToRadians(SunSize * 0.5)) * 10.0;
	SunDisc->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(-ToSun).ToQuat(), Eye + ToSun * SunDistance, FVector(Plane / 100.0)));
	if (bOutdoor && SunDisc->IsVisible())
	{
		SunDisc->SetVisibility(false);
	}
}

bool ADNIBeamVisuals::IsInBeam(const FVector& Point) const
{
	for (const FLeg& Leg : Legs)
	{
		const FVector Local = Point - Leg.Origin;
		const float S = static_cast<float>(Local | Leg.Axis);
		const FVector3f Cell = Leg.Sample(S, static_cast<float>(Local | Leg.U), static_cast<float>(Local | Leg.V));
		if (Cell.Z > 0.05f && S >= Cell.X && S <= Cell.Y)
		{
			return true;
		}
	}
	return false;
}

float ADNIBeamVisuals::GetGlare(const FVector& Eye, const FVector& Look, FVector& OutSource) const
{
	float Best = 0.f;
	for (const FLeg& Leg : Legs)
	{
		const FVector Local = Eye - Leg.Origin;
		const float S = static_cast<float>(Local | Leg.Axis);
		// Averaged over a head's width, so brushing the rim is gentle and the edge never flickers.
		float Lit = 0.f;
		for (const FVector2f& Off : { FVector2f(0.f, 0.f), FVector2f(9.f, 0.f), FVector2f(-9.f, 0.f), FVector2f(0.f, 9.f), FVector2f(0.f, -9.f) })
		{
			const FVector3f Cell = Leg.Sample(S, static_cast<float>(Local | Leg.U) + Off.X, static_cast<float>(Local | Leg.V) + Off.Y);
			Lit += S >= Cell.X && S <= Cell.Y + 20.f ? FMath::Min(Cell.Z, 1.2f) * 0.2f : 0.f;
		}
		const float Facing = FMath::SmoothStep(0.55f, 0.985f, static_cast<float>(-(Look | Leg.Axis)));
		const float Amount = FMath::Min(1.f, Lit * Facing);
		if (Amount > Best)
		{
			Best = Amount;
			OutSource = -Leg.Axis;
		}
	}
	return Best;
}
