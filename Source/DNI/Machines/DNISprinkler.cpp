#include "Machines/DNISprinkler.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Machines/DNIMachineLinks.h"
#include "Machines/DNIPowerSubsystem.h"
#include "Player/DNIArt.h"

#define LOCTEXT_NAMESPACE "DNISprinkler"

namespace
{
	constexpr double HeadZ = 58.0;
	constexpr int32 DropCount = 84;
	constexpr int32 Jets = 2;          // two nozzle arms, opposite
	constexpr double NozzleReach = 26.0; // SM_Mac_SprNozzle spray exit (26, 0, 3)
	constexpr float Flight = 0.8f;
	constexpr double Gravity = 980.0;
	/** Where drops land: about the top of a bed's soil. */
	constexpr double LandZ = 40.0;

	/** Small, stable per-drop numbers. */
	float Hash(int32 I, int32 Salt)
	{
		uint32 X = uint32(I) * 747796405u + uint32(Salt) * 2891336453u;
		X = ((X >> ((X >> 28u) + 4u)) ^ X) * 277803737u;
		return float((X >> 22u) ^ X) / 4294967295.f;
	}
}

ADNISprinkler::ADNISprinkler()
{
	SetFootprintOf(this, FIntVector(1, 1, 1));
	Plate = MakePart(TEXT("Plate"));
	Post = MakePart(TEXT("Post"));
	Head = CreateDefaultSubobject<USceneComponent>(TEXT("Head"));
	Head->SetupAttachment(Root);
	Head->SetMobility(EComponentMobility::Movable);
	Head->SetRelativeLocation(FVector(0.0, 0.0, HeadZ));
	HeadMesh = MakePart(TEXT("HeadMesh"), Head, false);
	NozzleA = MakePart(TEXT("NozzleA"), Head, false);
	NozzleB = MakePart(TEXT("NozzleB"), Head, false);
	NozzleB->SetRelativeRotation(FRotator(0.0, 180.0, 0.0));
	Drops = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Drops"));
	Drops->SetupAttachment(Root);
	Drops->SetMobility(EComponentMobility::Movable);
	Drops->SetUsingAbsoluteLocation(true);
	Drops->SetUsingAbsoluteRotation(true);
	Drops->SetUsingAbsoluteScale(true);
	Drops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Drops->SetCastShadow(false);
	Drops->SetCanEverAffectNavigation(false);
	Drops->SetVisibility(false);

	Power->Role = EDNIPowerRole::Consumer;
	Power->SetRelativeLocation(FVector(0.0, 0.0, 4.0)); // SM_Mac_SprBase cable
	Power->SetDemand(IdleWatts);
	IconHeight = FVector(0.0, 0.0, 130.0);
}

void ADNISprinkler::BeginPlay()
{
	DNIFactoryArt::Dress(Plate, TEXT("SM_Mac_SprBase"), FVector(56.0, 56.0, 8.0), FVector(0.0, 0.0, 4.0));
	DNIFactoryArt::Dress(Post, TEXT("SM_Mac_SprPost"), FVector(9.0, 9.0, HeadZ - 8.0), FVector(0.0, 0.0, 8.0 + (HeadZ - 8.0) * 0.5), TEXT("Cylinder"));
	DNIFactoryArt::Dress(HeadMesh, TEXT("SM_Mac_SprHead"), FVector(18.0, 18.0, 9.0), FVector(0.0, 0.0, 4.5), TEXT("Cylinder"));
	DNIFactoryArt::Dress(NozzleA, TEXT("SM_Mac_SprNozzle"), FVector(26.0, 3.0, 3.0), FVector(13.0, 0.0, 6.0));
	DNIFactoryArt::Dress(NozzleB, TEXT("SM_Mac_SprNozzle"), FVector(26.0, 3.0, 3.0), FVector(13.0, 0.0, 6.0));
	if (!DNIArt::Mesh(TEXT("SM_Mac_SprBase")))
	{
		DNIMachineArt::Paint(Plate, TEXT("M_MetalPainted"));
		DNIMachineArt::Paint(Post, TEXT("M_Metal"));
		DNIMachineArt::Paint(HeadMesh, TEXT("M_Metal"));
		DNIMachineArt::Paint(NozzleA, TEXT("M_Metal"));
		DNIMachineArt::Paint(NozzleB, TEXT("M_Metal"));
	}
	DNIArt::SetMesh(Drops, DNIArt::Shape(TEXT("Sphere")));
	UMaterialInterface* Water = DNIArt::Material(TEXT("M_Mac_Droplet"));
	if (!Water)
	{
		Water = DNIArt::Material(TEXT("M_Water"));
	}
	if (Water)
	{
		Drops->SetMaterial(0, Water);
	}
	Lamp->SetRelativeLocation(FVector(22.0, 22.0, 10.0));
	Super::BeginPlay();
	if (!IsGhost())
	{
		TArray<FTransform> Start;
		Start.Init(FTransform(FQuat::Identity, GetActorLocation(), FVector(0.001)), DropCount);
		Drops->AddInstances(Start, false, true);
		SurveyClock = FMath::FRand();
	}
}

void ADNISprinkler::EndPlay(const EEndPlayReason::Type Reason)
{
	if (!IsGhost())
	{
		DNIMachineLinks::ClearLoop(TEXT("Sprinkler.Spray"), this);
	}
	Super::EndPlay(Reason);
}

void ADNISprinkler::Survey(float& OutDriest, float& OutWettest)
{
	UWorld* World = GetWorld();
	const FIntVector Grid = GetMachineGrid();
	Beds.Reset();
	OutDriest = 2.f;
	OutWettest = -1.f;
	for (int32 DX = -RangeCells; DX <= RangeCells; ++DX)
	{
		for (int32 DY = -RangeCells; DY <= RangeCells; ++DY)
		{
			if (DX == 0 && DY == 0)
			{
				continue;
			}
			AActor* Bed = DNIMachineLinks::FindBed(World, Grid + FIntVector(DX, DY, 0));
			if (!Bed || Beds.Contains(Bed))
			{
				continue;
			}
			Beds.Add(Bed);
			const float Wet = DNIMachineLinks::GetMoisture(Bed);
			OutDriest = FMath::Min(OutDriest, Wet);
			OutWettest = FMath::Max(OutWettest, Wet);
		}
	}
	BedsInRange = Beds.Num();
	if (BedsInRange == 0)
	{
		OutDriest = -1.f;
	}
}

void ADNISprinkler::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (IsGhost())
	{
		return;
	}
	Power->SetDemand(bSwitchedOff ? 0.f : bSpraying ? SprayWatts : IdleWatts);
	const bool bRun = CanRun();

	SurveyClock -= DeltaTime;
	if (SurveyClock <= 0.f)
	{
		SurveyClock = bSpraying ? 0.5f : 1.f;
		float Wettest = 0.f;
		Survey(Driest, Wettest);
		const bool bKnown = Driest >= 0.f;
		if (!bSpraying && bRun && BedsInRange > 0 && (bForce || (bKnown && Driest < StartBelow)))
		{
			bSpraying = true;
			bForce = false;
			SprayTime = 0.f;
		}
		else if (bSpraying && SprayTime >= MinSpray && (!bKnown || Driest > StopAbove || SprayTime >= MaxSpray))
		{
			bSpraying = false;
		}
	}
	if (bSpraying && (!bRun || BedsInRange == 0))
	{
		// Out of power mid-spray: it stops at once and starts again by itself when power returns and a bed is still dry.
		bSpraying = false;
	}

	if (bSpraying)
	{
		SprayTime += DeltaTime;
		UWorld* World = GetWorld();
		const float Share = FMath::Clamp(Power->GetPowerFactor(), 0.f, 1.f);
		for (const TWeakObjectPtr<AActor>& Bed : Beds)
		{
			if (AActor* Each = Bed.Get())
			{
				DNIMachineLinks::Water(World, Each, WaterPerSecond * Share, DeltaTime);
			}
		}
	}
	Flow = FMath::FInterpTo(Flow, bSpraying ? 1.f : 0.f, DeltaTime, bSpraying ? 4.f : 2.5f);
	Spin += DeltaTime * 200.f * Flow;
	Head->SetRelativeRotation(FRotator(0.0, FMath::Fmod(Spin, 360.f), 0.0));
	DrawSpray(DeltaTime);

	if (Flow > 0.05f)
	{
		DNIMachineLinks::SetLoop(TEXT("Sprinkler.Spray"), this, Flow);
		bHissing = true;
	}
	else if (bHissing)
	{
		DNIMachineLinks::ClearLoop(TEXT("Sprinkler.Spray"), this);
		bHissing = false;
	}
	SetLamp(!bRun ? 0.f : bSpraying ? 1.f : 0.5f, bSpraying ? 0.75f + 0.25f * FMath::Sin(MachineClock * 6.f) : 1.f);
}

void ADNISprinkler::DrawSpray(float DeltaTime)
{
	const bool bShow = Flow > 0.02f;
	if (Drops->IsVisible() != bShow)
	{
		Drops->SetVisibility(bShow);
	}
	if (!bShow || Drops->GetInstanceCount() != DropCount)
	{
		return;
	}
	DropClock += DeltaTime;
	const FVector Nozzle = GetActorLocation() + FVector(0.0, 0.0, HeadZ + 3.0);
	TArray<FTransform> Now;
	Now.Reserve(DropCount);
	for (int32 I = 0; I < DropCount; ++I)
	{
		// Each drop loops: launched from a jet at the angle the head had when it left, flies an arc, lands, goes again.
		const float Offset = Hash(I, 1);
		const float Age01 = FMath::Fmod(DropClock / Flight + Offset, 1.f);
		const float Age = Age01 * Flight;
		const float LaunchSpin = Spin - Age * 200.f * Flow;
		const int32 Jet = I % Jets;
		const float Angle = FMath::DegreesToRadians(LaunchSpin + Jet * (360.f / Jets) + (Hash(I, 2) - 0.5f) * 24.f);
		// Out to between 0.5 and 2.4 cells, so the whole 5 x 5 gets wet.
		const double Radius = FMath::Lerp(50.0, 240.0, FMath::Sqrt(Hash(I, 3))) * FMath::Lerp(0.6, 1.0, double(Flow));
		const double Up = (LandZ - (HeadZ + 3.0) + 0.5 * Gravity * Flight * Flight) / Flight;
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
		const FVector At = Nozzle + Out * (NozzleReach + (Radius - NozzleReach) / Flight * Age) + FVector(0.0, 0.0, Up * Age - 0.5 * Gravity * Age * Age);
		// Stretched along the way it falls; shrinks as it lands and when the spray winds down.
		const FVector Velocity = Out * ((Radius - NozzleReach) / Flight) + FVector(0.0, 0.0, Up - Gravity * Age);
		const double Size = 1.5 * Flow * (Age01 > 0.9f ? (1.f - Age01) * 10.f : 1.f) * FMath::Lerp(0.7, 1.2, double(Hash(I, 4)));
		const FQuat Along = FQuat::FindBetweenNormals(FVector::UpVector, Velocity.GetSafeNormal());
		Now.Add(FTransform(Along, At, FVector(Size / 100.0, Size / 100.0, Size * 2.4 / 100.0)));
	}
	Drops->BatchUpdateInstancesTransforms(0, Now, true, true, true);
}

FText ADNISprinkler::DescribeState() const
{
	if (bSwitchedOff)
	{
		return LOCTEXT("Off", "Sprinkler: switched off");
	}
	if (!Power->HasPower())
	{
		return LOCTEXT("NoPower", "Sprinkler: no power. Needs 5 W while spraying");
	}
	if (BedsInRange == 0)
	{
		return LOCTEXT("NoBeds", "Sprinkler: no beds within 2 cells");
	}
	if (bSpraying)
	{
		return FText::Format(LOCTEXT("Spraying", "Sprinkler: watering {0} {0}|plural(one=bed,other=beds)"), BedsInRange);
	}
	return FText::Format(LOCTEXT("Waiting", "Sprinkler: {0} {0}|plural(one=bed,other=beds) in range, waters them when they dry"), BedsInRange);
}

#undef LOCTEXT_NAMESPACE
