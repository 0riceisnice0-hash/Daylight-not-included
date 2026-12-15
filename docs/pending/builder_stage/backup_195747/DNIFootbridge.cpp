#include "Factory/DNIFootbridge.h"

#include "Components/StaticMeshComponent.h"
#include "Core/DNILayout2.h"
#include "Core/DNITypes.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIBuildable.h"

namespace
{
	constexpr int32 SectionCount = 7;
	constexpr double MeshLength = 100.0;      // SM_Fac_BridgeSection runs from its origin along +X, walkway at z = 0
	constexpr float OpenSeconds = 6.5f;
	constexpr float SwingShare = 0.16f;       // the first section swings down, then the rest run out
	constexpr double RaisedPitch = 78.0;

	/** 0..1 through section i's own move. */
	float SectionTime(float Progress, int32 i)
	{
		if (i == 0)
		{
			return FMath::Clamp(Progress / SwingShare, 0.f, 1.f);
		}
		const float Each = (1.f - SwingShare) / (SectionCount - 1);
		return FMath::Clamp((Progress - SwingShare - Each * (i - 1)) / Each, 0.f, 1.f);
	}
}

ADNIFootbridge::ADNIFootbridge()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Root->SetMobility(EComponentMobility::Movable);
	const auto Part = [this](const FString& Name)
	{
		UStaticMeshComponent* Made = CreateDefaultSubobject<UStaticMeshComponent>(*Name);
		Made->SetupAttachment(Root);
		Made->SetMobility(EComponentMobility::Movable);
		Made->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Made->SetCanEverAffectNavigation(false);
		return Made;
	};
	for (int32 i = 0; i < SectionCount; ++i)
	{
		Sections.Add(Part(FString::Printf(TEXT("Section%d"), i)));
	}
	Barrier = Part(TEXT("Barrier"));
}

ADNIFootbridge* ADNIFootbridge::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (World)
	{
		for (TActorIterator<ADNIFootbridge> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void ADNIFootbridge::BeginPlay()
{
	const FVector Across = DNICavern::BridgeTo - DNICavern::BridgeFrom;
	SetActorLocationAndRotation(DNICavern::BridgeFrom + FVector(0.0, 0.0, 3.0), Across.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
	for (UStaticMeshComponent* Section : Sections)
	{
		DNIFactoryArt::Dress(Section, TEXT("SM_Fac_BridgeSection"), FVector(100.0, 160.0, 10.0), FVector(50.0, 0.0, -5.0));
	}
	DNIFactoryArt::Dress(Barrier, TEXT("SM_Fac_BridgeBarrier"), FVector(10.0, 200.0, 100.0), FVector(0.0, 0.0, 50.0));
	Show();
	Super::BeginPlay();
}

void ADNIFootbridge::Open()
{
	if (!bBought)
	{
		bBought = true;
		DNIFactoryArt::Play(this, TEXT("S_Fac_LiftLoop"), GetActorLocation(), 0.6f, 0.8f);
	}
}

void ADNIFootbridge::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bBought || Progress >= 1.f)
	{
		return;
	}
	Progress = FMath::Min(1.f, Progress + DeltaTime / OpenSeconds);
	Show();
	for (int32 i = Landed; i < SectionCount && SectionTime(Progress, i) >= 1.f; ++i)
	{
		Landed = i + 1;
		DNIFactoryArt::Play(this, TEXT("S_Fac_Clank"), Sections[i]->GetComponentLocation(), 1.f, 0.8f + 0.06f * i);
	}
	if (Progress >= 1.f)
	{
		if (UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>())
		{
			Farm->Reach(DNIMilestones::LedgeOpened);
		}
	}
}

void ADNIFootbridge::Show()
{
	const double Length = FVector::Dist(DNICavern::BridgeFrom, DNICavern::BridgeTo) / SectionCount;
	const bool bArt = DNIFactoryArt::Mesh(TEXT("SM_Fac_BridgeSection")) != nullptr;
	for (int32 i = 0; i < SectionCount; ++i)
	{
		const float Time = SectionTime(Progress, i);
		const double Eased = Time * Time * (3.0 - 2.0 * Time);
		const bool bDown = Time >= 1.f;
		FVector At(Length * i, 0.0, 0.0);
		FRotator Turn = FRotator::ZeroRotator;
		if (i == 0)
		{
			// A drawbridge, with a small bounce where it meets the stop.
			const double Fall = FMath::Square(static_cast<double>(Time));
			Turn.Pitch = (1.0 - Fall) * RaisedPitch;
		}
		else
		{
			// Slides out from under the section before it and comes up level.
			At.X = Length * (i - 1 + Eased);
			At.Z = -7.0 * (1.0 - FMath::Max(0.0, Eased * 4.0 - 3.0));
		}
		const FVector Centre = bArt ? FVector::ZeroVector : FVector(50.0, 0.0, -5.0);
		Sections[i]->SetRelativeLocationAndRotation(At + Turn.RotateVector(Centre), Turn);
		Sections[i]->SetRelativeScale3D(bArt ? FVector(Length / MeshLength, 1.0, 1.0) : FVector(Length / 100.0, 1.6, 0.1));
		Sections[i]->SetVisibility(i == 0 || Time > 0.f);
		// Walkable as soon as it has landed, never while it moves.
		const bool bSolid = bDown || (i == 0 && Progress <= 0.f);
		Sections[i]->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	// The barrier stays upright on its own feet and sinks away once there is something to walk on.
	const double Sink = FMath::Clamp(Progress / SwingShare, 0.f, 1.f);
	Barrier->SetWorldRotation(FRotator(0.0, GetActorRotation().Yaw, 0.0));
	Barrier->SetRelativeLocation(FVector(-14.0, 0.0, (bArt ? 0.0 : 50.0) - Sink * 130.0));
	Barrier->SetVisibility(Sink < 1.0);
	Barrier->SetCollisionEnabled(Sink <= 0.0 ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}

void ADNIFootbridge::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version << bBought << Progress;
	if (Ar.IsLoading())
	{
		Progress = bBought ? FMath::Clamp(Progress, 0.f, 1.f) : 0.f;
		Landed = 0;
		while (Landed < SectionCount && SectionTime(Progress, Landed) >= 1.f)
		{
			++Landed;
		}
		Show();
	}
}
