#include "Optics/DNIRidgeCollector.h"

#include "CollisionQueryParams.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WorldPartitionStreamingSourceComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Optics/DNIAimModeComponent.h"
#include "Optics/DNIOpticsMath.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Optics/DNIValleyHeightfield.h"
#include "Player/DNIArt.h"
#include "Serialization/Archive.h"

#define LOCTEXT_NAMESPACE "DNIRidgeCollector"

namespace
{
	/** How far towards the sun the ridge's own shadow check looks, cm (the far side of the valley and its peaks). */
	constexpr double SunCheckLength = 3000000.0;

	void Visible(UStaticMeshComponent* Mesh)
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetMobility(EComponentMobility::Movable);
	}
}

ADNIRidgeCollector::ADNIRidgeCollector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	bUseAimPoint = false;
	BeamRadius = 200.f;
	RayCount = 320;
	// Never streamed out from under its own beam.
	bIsSpatiallyLoaded = false;

	Post = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Post"));
	Post->SetupAttachment(RootComponent);
	Visible(Post);
	YawPivot = CreateDefaultSubobject<USceneComponent>(TEXT("YawPivot"));
	YawPivot->SetupAttachment(RootComponent);
	PitchPivot = CreateDefaultSubobject<USceneComponent>(TEXT("PitchPivot"));
	PitchPivot->SetupAttachment(YawPivot);
	Yoke = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Yoke"));
	Yoke->SetupAttachment(YawPivot);
	Visible(Yoke);
	Frame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Frame"));
	Frame->SetupAttachment(PitchPivot);
	Visible(Frame);
	GlassMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GlassMesh"));
	GlassMesh->SetupAttachment(PitchPivot);
	Visible(GlassMesh);
	GlassMesh->SetCastShadow(false);

	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionObjectType(ECC_WorldDynamic);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);

	Streaming = CreateDefaultSubobject<UWorldPartitionStreamingSourceComponent>(TEXT("Streaming"));
}

void ADNIRidgeCollector::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	YawPivot->SetRelativeLocation(FVector(0.0, 0.0, PivotHeight));
	Body->SetBoxExtent(FVector(80.0, 80.0, PivotHeight * 0.5 + GlassHalfSize.Y));
	Body->SetRelativeLocation(FVector(0.0, 0.0, PivotHeight * 0.5));
	BeamRadius = static_cast<float>(FMath::Max(GlassHalfSize.X, GlassHalfSize.Y));
}

void ADNIRidgeCollector::BeginPlay()
{
	// ENVART's collector (Art/valley/env/collector.py, CC0 scans, materials on the meshes): full paths, unscaled. Engine shapes stand in
	// for any part that is not imported yet.
	const auto Art = [](const TCHAR* Name) -> UStaticMesh*
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Valley/Env/Meshes/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	};
	if (UStaticMesh* Mesh = Art(TEXT("SM_VR_CollPost")))
	{
		DNIArt::SetMesh(Post, Mesh);
		Post->SetRelativeTransform(FTransform::Identity);
		// The art post is built for the 3.8 m stand; a taller mast (the terrace needs ~10 m so the beam clears the slope below) stretches it
		// up to the pivot so the yoke never floats.
		const double Top = Mesh->GetBounds().GetBox().Max.Z;
		if (Top > 10.0 && Top < PivotHeight * 0.92)
		{
			Post->SetRelativeScale3D(FVector(1.0, 1.0, PivotHeight / Top));
		}
	}
	else
	{
		DNIArt::SetMesh(Post, DNIArt::Shape(TEXT("Cylinder")));
		Post->SetRelativeScale3D(FVector(0.35, 0.35, PivotHeight / 100.0));
		Post->SetRelativeLocation(FVector(0.0, 0.0, PivotHeight * 0.5));
	}
	if (UStaticMesh* Mesh = Art(TEXT("SM_VR_CollYoke")))
	{
		DNIArt::SetMesh(Yoke, Mesh);
	}
	if (UStaticMesh* Mesh = Art(TEXT("SM_VR_CollFrame")))
	{
		DNIArt::SetMesh(Frame, Mesh);
		Frame->SetRelativeTransform(FTransform::Identity);
	}
	else
	{
		DNIArt::SetMesh(Frame, DNIArt::Shape(TEXT("Cube")));
		Frame->SetRelativeScale3D(FVector(0.12, (GlassHalfSize.X * 2.0 + 24.0) / 100.0, (GlassHalfSize.Y * 2.0 + 24.0) / 100.0));
		Frame->SetRelativeLocation(FVector(-8.0, 0.0, 0.0));
	}
	if (UStaticMesh* Mesh = Art(TEXT("SM_VR_CollGlass")))
	{
		DNIArt::SetMesh(GlassMesh, Mesh);
		GlassMesh->SetRelativeTransform(FTransform::Identity);
	}
	else
	{
		DNIArt::SetMesh(GlassMesh, DNIArt::Shape(TEXT("Cube")));
		GlassMesh->SetRelativeScale3D(FVector(0.02, GlassHalfSize.X * 2.0 / 100.0, GlassHalfSize.Y * 2.0 / 100.0));
		GlassMesh->SetRelativeLocation(FVector::ZeroVector);
		if (UMaterialInterface* Glass = DNIArt::Material(TEXT("M_DNI_Mirror"), TEXT("Light/")))
		{
			GlassMesh->SetMaterial(0, Glass);
		}
	}
	OnConstruction(GetActorTransform());

	if (!bHasGoal)
	{
		FVector Start = InitialTarget;
		if (Start.IsNearlyZero())
		{
			const FVector Ahead = GetActorForwardVector().GetSafeNormal2D();
			Start = GetPivotLocation() + (Ahead * FMath::Cos(FMath::DegreesToRadians(20.0)) - FVector::UpVector * FMath::Sin(FMath::DegreesToRadians(20.0))) * 30000.0;
		}
		SetTarget(Start, true);
	}
	Super::BeginPlay();
}

FVector ADNIRidgeCollector::GetPivotLocation() const
{
	return GetActorTransform().TransformPosition(FVector(0.0, 0.0, PivotHeight));
}

FVector ADNIRidgeCollector::GetBeamDirection(int32 Head) const
{
	const FVector Out = (Current - GetPivotLocation()).GetSafeNormal();
	return Out.IsZero() ? GetActorForwardVector() : Out;
}

FVector ADNIRidgeCollector::EffectiveSun() const
{
	const UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this);
	const FVector Now = Optics ? Optics->GetSunDirection() : FVector(0.0, -1.0, -0.12).GetSafeNormal();
	if (SunAtAim.IsZero())
	{
		return Now;
	}
	// The clock drive follows the sun, but only Tracking of the way.
	return FMath::Lerp(SunAtAim, Now, static_cast<double>(Tracking)).GetSafeNormal(UE_SMALL_NUMBER, Now);
}

void ADNIRidgeCollector::SetTracking(float NewTracking)
{
	// Keep the glass where it is: the pose now becomes "aimed under this sun" for the new drive.
	const UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this);
	if (Optics && bHasGoal)
	{
		const FVector Sun = Optics->GetSunDirection();
		Current = GetPivotLocation() + DNIOptics::Reflect(Sun, Normal) * FVector::Dist(GetPivotLocation(), Current);
		Goal = Current;
		SunAtAim = Sun;
		bSlewing = false;
	}
	Tracking = FMath::Clamp(NewTracking, 0.f, 1.f);
	ApplyPose();
}

void ADNIRidgeCollector::SetTarget(const FVector& Point, bool bInstant)
{
	if ((Point - GetPivotLocation()).SizeSquared() < 100.0 * 100.0)
	{
		return;
	}
	const UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this);
	Goal = Point;
	SunAtAim = Optics ? Optics->GetSunDirection() : FVector::ZeroVector;
	if (bInstant || !bHasGoal)
	{
		Current = Point;
	}
	bHasGoal = true;
	bSlewing = !Current.Equals(Goal, 0.5);
	ApplyPose();
}

void ADNIRidgeCollector::AimBeam(int32 Head, const FVector& Direction)
{
	const FVector Dir = Direction.GetSafeNormal();
	if (Dir.IsZero())
	{
		return;
	}
	const FVector From = GetPivotLocation();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DNICollectorAim), true, this);
	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, From, From + Dir * 600000.0, ECC_Visibility, Params);
	SetTarget(bHit ? FVector(Hit.ImpactPoint) : From + Dir * FMath::Max(10000.0, FVector::Dist(From, Current)));
}

void ADNIRidgeCollector::ApplyPose()
{
	const FVector Pivot = GetPivotLocation();
	const FVector Out = (Current - Pivot).GetSafeNormal();
	const FVector Sun = EffectiveSun();
	FVector N = (Out - Sun).GetSafeNormal();
	if (N.IsZero())
	{
		N = Out;
	}
	if (!N.Equals(Normal, 1.e-7))
	{
		Normal = N;
		const FRotator World = N.Rotation();
		YawPivot->SetWorldRotation(FRotator(0.0, World.Yaw, 0.0));
		PitchPivot->SetRelativeRotation(FRotator(World.Pitch, 0.0, 0.0));
		if (UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this))
		{
			Optics->RequestSolve();
		}
	}
}

void ADNIRidgeCollector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bHasGoal)
	{
		return;
	}
	const FVector Pivot = GetPivotLocation();
	if (bSlewing)
	{
		const FVector A = Current - Pivot, B = Goal - Pivot;
		const double DA = A.Size(), DB = B.Size();
		const FVector UA = A / DA, UB = B / DB;
		const double Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(UA | UB, -1.0, 1.0)));
		const double Rate = FMath::Min(static_cast<double>(SlewMaxDegPerSec), FMath::Max(0.05, Angle * SlewGain));
		const double Step = Rate * DeltaSeconds;
		if (Angle <= Step || Angle < 1.e-4)
		{
			Current = Goal;
			bSlewing = false;
		}
		else
		{
			const double T = Step / Angle;
			const FVector Dir = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(UA, UB), T).RotateVector(UA);
			Current = Pivot + Dir * FMath::Lerp(DA, DB, T);
		}
	}
	// The sun moves; the clock drive follows it (mostly). Re-pose every frame: cheap, and only solves when the glass really turned.
	ApplyPose();
}

void ADNIRidgeCollector::UpdateSunlit() const
{
	const UWorld* World = GetWorld();
	const UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this);
	if (!World || !Optics)
	{
		Sunlit = 1.f;
		return;
	}
	const FVector Sun = Optics->GetSunDirection();
	const double Now = World->GetTimeSeconds();
	if (SunlitTime >= 0.0 && Now - SunlitTime < 0.25 && (Sun | SunlitFor) > 0.9999999)
	{
		return;
	}
	SunlitTime = Now;
	SunlitFor = Sun;
	// Five points on the glass: the middle and four towards the corners. A shadow edge crossing the glass dims it in steps of a fifth.
	FVector Right, Up;
	Normal.FindBestAxisVectors(Right, Up);
	Right = PitchPivot->GetRightVector();
	Up = PitchPivot->GetUpVector();
	const FVector2D Offsets[5] = { {0.0, 0.0}, {0.6, 0.6}, {-0.6, 0.6}, {0.6, -0.6}, {-0.6, -0.6} };
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DNICollectorSun), true, this);
	const FDNIValleyHeightfield& Field = Optics->GetHeightfield();
	int32 Lit = 0;
	for (const FVector2D& O : Offsets)
	{
		const FVector From = GetPivotLocation() + Right * (O.X * GlassHalfSize.X) + Up * (O.Y * GlassHalfSize.Y) + Normal * 5.0;
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, From, From - Sun * SunCheckLength, DNI_LightBeam, Params))
		{
			continue;
		}
		double BlockAt;
		if (Field.IsValid() && Field.FirstBlock(From, -Sun, Optics->HeightfieldSkip, SunCheckLength, Optics->HeightfieldMargin, BlockAt))
		{
			continue;
		}
		++Lit;
	}
	Sunlit = Lit / 5.f;
}

void ADNIRidgeCollector::EmitRays(TArray<FDNILightRay>& Out) const
{
	if (!bEnabled || !bHasGoal)
	{
		return;
	}
	const UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this);
	const FVector Sun = Optics ? Optics->GetSunDirection() : FVector(0.0, -1.0, -0.12).GetSafeNormal();
	const double Cos = -(Sun | Normal);
	if (Cos <= 0.01)
	{
		Sunlit = 0.f;
		return;     // the sun is behind the glass
	}
	UpdateSunlit();
	if (Sunlit <= 0.f)
	{
		return;
	}
	const FVector Pivot = GetPivotLocation();
	const FVector Right = PitchPivot->GetRightVector();
	const FVector Up = PitchPivot->GetUpVector();
	const double Distance = FMath::Max(1000.0, FVector::Dist(Pivot, Current));
	const double Half = FMath::Max(GlassHalfSize.X, GlassHalfSize.Y);
	// Where the glass would send the light if the drive followed the sun perfectly, and where it really goes now: the difference is
	// the clock drive's creep, applied to the whole bundle.
	const FVector Nominal = (Current - Pivot).GetSafeNormal();
	const FVector Actual = DNIOptics::Reflect(Sun, Normal);
	const FQuat Creep = FQuat::FindBetweenNormals(Nominal, Actual);
	// The patch is laid out across the beam at the aim point: a hot core (CoreShare of the light, even, SpotRadius) inside a soft halo
	// (the rest, even, out to HaloRadius). The glass is shaped for it (a slightly concave, faceted heliostat).
	FVector AcrossU = FVector::CrossProduct(FVector::UpVector, Nominal).GetSafeNormal();
	if (AcrossU.IsZero())
	{
		AcrossU = Right;
	}
	const FVector AcrossV = FVector::CrossProduct(Nominal, AcrossU).GetSafeNormal();
	const double Core = FMath::Max(1.0, static_cast<double>(SpotRadius));
	const double Halo = FMath::Max(Core, static_cast<double>(HaloRadius));
	const double Share = FMath::Clamp(static_cast<double>(CoreShare), 0.05, 1.0);
	const int32 Count = FMath::Clamp(RayCount, 16, 1024);
	const FLinearColor Each = Power * static_cast<float>(Reflectivity * Cos * Sunlit / Count);
	Out.Reserve(Out.Num() + Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector2D Disc = DNIOptics::SunflowerPoint(Index, Count);
		const double R2 = Disc.SizeSquared();
		const double Land = R2 <= Share ? Core * FMath::Sqrt(R2 / Share)
			: FMath::Sqrt(Core * Core + (Halo * Halo - Core * Core) * (R2 - Share) / FMath::Max(1.0 - Share, 1.e-6));
		const FVector2D Unit = R2 > 1.e-12 ? Disc / FMath::Sqrt(R2) : FVector2D::ZeroVector;
		const FVector Offset = Right * (Disc.X * GlassHalfSize.X) + Up * (Disc.Y * GlassHalfSize.Y);
		FDNILightRay& Ray = Out.AddDefaulted_GetRef();
		Ray.Origin = Pivot + Offset + Normal * 2.0;
		const FVector Aim = Current + AcrossU * (Unit.X * Land) + AcrossV * (Unit.Y * Land);
		Ray.Direction = Creep.RotateVector((Aim - Ray.Origin).GetSafeNormal());
		Ray.Power = Each;
		Ray.BundleRadius = static_cast<float>(Half);
		Ray.Spread = static_cast<float>((Halo - Half) / Distance);
		Ray.Emitter = const_cast<ADNIRidgeCollector*>(this);
		// Already reflected once (off this glass): drawn as a reflected beam, not as the sun's own shaft from the sky behind it.
		Ray.Bounce = 1;
	}
}

FText ADNIRidgeCollector::GetAimTitle() const
{
	if (Sunlit <= 0.f)
	{
		return LOCTEXT("TitleShade", "Ridge collector: the ridge is in shadow");
	}
	if (!bSlewing)
	{
		// The crosshair is where you want it; if a roof or a wall is in the way the light lands short. Say so.
		if (const UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this))
		{
			const FDNIBeamReport Report = Optics->ReportBeam(this, 0);
			const FVector Glass = GetPivotLocation();
			if (Report.bValid && FVector::Dist(Report.Landing, Goal) > 300.0 && FVector::Dist(Glass, Report.Landing) < FVector::Dist(Glass, Goal))
			{
				return FText::Format(LOCTEXT("TitleShort", "Ridge collector: something {0} m short of the mark is in the way"),
					FText::AsNumber(FMath::RoundToInt(FVector::Dist(Report.Landing, Goal) / 100.0)));
			}
		}
	}
	return FText::Format(LOCTEXT("Title", "Ridge collector, {0} m away"), FText::AsNumber(FMath::RoundToInt(FVector::Dist(GetPivotLocation(), Goal) / 100.0)));
}

FText ADNIRidgeCollector::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	return Sunlit > 0.f ? LOCTEXT("Hint", "Aim the collector") : LOCTEXT("HintShade", "Aim the collector (in shadow)");
}

void ADNIRidgeCollector::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	if (UDNIAimModeComponent* Aim = Player ? Player->FindComponentByClass<UDNIAimModeComponent>() : nullptr)
	{
		Aim->Begin(this, 0);
	}
}

FName ADNIRidgeCollector::GetSaveId() const
{
	// Placed in the map: saved by name. Built or spawned at run time: respawned from class and transform.
	return IsNetStartupActor() ? GetFName() : NAME_None;
}

void ADNIRidgeCollector::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version;
	FVector SavedGoal = Goal, SavedSun = SunAtAim;
	bool bSavedGoal = bHasGoal;
	Ar << SavedGoal << SavedSun << bSavedGoal;
	if (Ar.IsLoading() && bSavedGoal)
	{
		bHasGoal = false;
		SetTarget(SavedGoal, true);
		SunAtAim = SavedSun;
		ApplyPose();
	}
}

ADNIRidgeCollector* ADNIRidgeCollector::FindNearest(const UWorld* World, const FVector& Near)
{
	ADNIRidgeCollector* Best = nullptr;
	double BestD = UE_BIG_NUMBER;
	for (TActorIterator<ADNIRidgeCollector> It(const_cast<UWorld*>(World)); It; ++It)
	{
		const double D = FVector::DistSquared(It->GetActorLocation(), Near);
		if (D < BestD)
		{
			BestD = D;
			Best = *It;
		}
	}
	return Best;
}

// ------------------------------------------------------------------------------------------------------------ the yard control box

ADNICollectorControl::ADNICollectorControl()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Post = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Post"));
	Post->SetupAttachment(RootComponent);
	Box = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Box"));
	Box->SetupAttachment(RootComponent);
	Wheel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Wheel"));
	Wheel->SetupAttachment(RootComponent);
	for (UStaticMeshComponent* Part : { Post.Get(), Box.Get(), Wheel.Get() })
	{
		Part->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Part->SetCollisionResponseToAllChannels(ECR_Block);
		Part->SetCollisionResponseToChannel(DNI_LightBeam, ECR_Ignore);
		Part->SetCanEverAffectNavigation(false);
	}
}

void ADNICollectorControl::BeginPlay()
{
	Super::BeginPlay();
	// Stand-in: a timber post with a steel box and a hand wheel at chest height (ENVART to dress).
	DNIArt::SetMesh(Post, DNIArt::Shape(TEXT("Cube")));
	Post->SetRelativeScale3D(FVector(0.14, 0.14, 1.2));
	Post->SetRelativeLocation(FVector(0.0, 0.0, 60.0));
	DNIArt::SetMesh(Box, DNIArt::Shape(TEXT("Cube")));
	Box->SetRelativeScale3D(FVector(0.22, 0.4, 0.32));
	Box->SetRelativeLocation(FVector(10.0, 0.0, 118.0));
	DNIArt::SetMesh(Wheel, DNIArt::Shape(TEXT("Cylinder")));
	Wheel->SetRelativeRotation(FRotator(90.0, 0.0, 0.0));
	Wheel->SetRelativeLocation(FVector(24.0, 0.0, 118.0));
	Wheel->SetRelativeScale3D(FVector(0.28, 0.28, 0.04));
}

ADNIRidgeCollector* ADNICollectorControl::GetCollector() const
{
	return Collector ? Collector.Get() : ADNIRidgeCollector::FindNearest(GetWorld(), GetActorLocation());
}

FText ADNICollectorControl::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	const ADNIRidgeCollector* Target = GetCollector();
	if (!Target)
	{
		return FText::GetEmpty();
	}
	return Target->GetSunlit() > 0.f ? LOCTEXT("ControlHint", "Aim the ridge collector") : LOCTEXT("ControlHintShade", "Aim the ridge collector (ridge in shadow)");
}

void ADNICollectorControl::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	ADNIRidgeCollector* Target = GetCollector();
	if (UDNIAimModeComponent* Aim = Player && Target ? Player->FindComponentByClass<UDNIAimModeComponent>() : nullptr)
	{
		Aim->Begin(Target, 0);
	}
}

#undef LOCTEXT_NAMESPACE
