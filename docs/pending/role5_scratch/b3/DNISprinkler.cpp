#include "Crops/DNISprinkler.h"

#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Crops/DNICropPlant.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Player/DNIArt.h"

namespace
{
	// Match SM_Sprinkler_Base and SM_Sprinkler_Head in Art/tools/tools.py.
	constexpr double HeadHeight = 92.0;
	constexpr double NozzleOut = 13.0;
	constexpr int32 Arms = 3;
	constexpr int32 DropsPerArm = 18;
	constexpr float TurnSpeed = 210.f;
	constexpr double Flight = 0.75;
	constexpr double Fall = 560.0;   // cm/s2, lighter than real so the arc reads
}

ADNISprinkler::ADNISprinkler()
{
	PrimaryActorTick.bCanEverTick = true;
	Base = MakePart(TEXT("Base"));
	Head = MakePart(TEXT("Head"), nullptr, false);
	Head->SetRelativeLocation(FVector(0.0, 0.0, HeadHeight));
	Drops = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Drops"));
	Drops->SetupAttachment(Root);
	Drops->SetCollisionProfileName(TEXT("NoCollision"));
	Drops->SetCastShadow(false);
	Drops->SetVisibility(false);
	Hiss = CreateDefaultSubobject<UAudioComponent>(TEXT("Hiss"));
	Hiss->SetupAttachment(Head);
	Hiss->bAutoActivate = false;
}

void ADNISprinkler::BeginPlay()
{
	DNIFactoryArt::Dress(Base, TEXT("SM_Sprinkler_Base"), FVector(16.0, 16.0, HeadHeight), FVector(0.0, 0.0, 0.5 * HeadHeight), TEXT("Cylinder"));
	DNIFactoryArt::Dress(Head, TEXT("SM_Sprinkler_Head"), FVector(26.0, 8.0, 5.0), FVector::ZeroVector);
	Super::BeginPlay();
	if (IsGhost())
	{
		SetActorTickEnabled(false);
		return;
	}
	Drops->SetStaticMesh(DNIArt::Shape(TEXT("Sphere")));
	if (UMaterialInterface* Water = DNIArt::Material(TEXT("M_DNI_Water"), TEXT("Tools/")))
	{
		Drops->SetMaterial(0, Water);
	}
	for (int32 i = 0; i < Arms * DropsPerArm; ++i)
	{
		Drops->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector(0.0001)));
	}
	if (USoundBase* Loop = DNIArt::Sound(TEXT("S_Sprinkler_Loop")))
	{
		Hiss->SetSound(Loop);
	}
}

FIntPoint ADNISprinkler::GetWaterCell() const
{
	return UDNIBuildSubsystem::CellOf(GetActorLocation());
}

void ADNISprinkler::ReceiveWater(float InLitresPerSecond)
{
	Flow = FMath::Clamp(InLitresPerSecond / FMath::Max(LitresPerSecond, 0.01f), 0.f, 1.f);
	SinceWater = 0.f;
}

bool ADNISprinkler::Reaches(const FVector& Spot) const
{
	const FVector Off = GetActorTransform().InverseTransformVectorNoScale(Spot - GetActorLocation());
	return FMath::Abs(Off.X) <= Reach && FMath::Abs(Off.Y) <= Reach && Off.Z > -150.0 && Off.Z < 150.0;
}

void ADNISprinkler::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SinceWater += DeltaSeconds;
	if (SinceWater > 0.5f)
	{
		Flow = 0.f;
	}
	Pressure += (Flow - Pressure) * (1.f - FMath::Exp(-DeltaSeconds / (Flow > Pressure ? 0.25f : 0.4f)));

	float Driest = 1.f;
	for (TActorIterator<ADNICropPlant> It(GetWorld()); It; ++It)
	{
		if (Reaches(It->GetActorLocation()))
		{
			if (Flow > 0.f)
			{
				It->AddWater(Flow * SoakPerSecond * DeltaSeconds);
			}
			Driest = FMath::Min(Driest, It->GetMoisture());
		}
	}
	bThirsty = Driest < (bThirsty ? StopAbove : StartBelow);

	Clock += DeltaSeconds;
	Turn = FMath::Fmod(Turn + TurnSpeed * Pressure * DeltaSeconds, 360.f);
	Head->SetRelativeRotation(FRotator(0.f, Turn, 0.f));
	Draw();
	if (Hiss->Sound && IsSpraying() != Hiss->IsPlaying())
	{
		IsSpraying() ? Hiss->FadeIn(0.2f, 0.6f) : Hiss->Stop();
	}
}

void ADNISprinkler::Draw()
{
	Drops->SetVisibility(IsSpraying());
	if (!IsSpraying())
	{
		return;
	}
	const int32 Total = Drops->GetInstanceCount();
	for (int32 i = 0; i < Total; ++i)
	{
		const int32 Arm = i % Arms;
		const double Age = FMath::Frac(Clock / Flight + (i / Arms) / static_cast<double>(DropsPerArm));
		const double T = Age * Flight;
		// Each drop keeps the heading its nozzle had when it left, which is what bends the stream into a spiral.
		const double Heading = FMath::DegreesToRadians(Turn - TurnSpeed * Pressure * T + Arm * 360.0 / Arms);
		const FVector Out(FMath::Cos(Heading), FMath::Sin(Heading), 0.0);
		const double Spread = 0.55 + 0.45 * FMath::Frac((i / Arms) * 0.618);
		const FVector At = FVector(0.0, 0.0, HeadHeight) + Out * (NozzleOut + (Reach - NozzleOut) * Pressure * Spread * Age)
			+ FVector(0.0, 0.0, 150.0 * T - 0.5 * Fall * T * T);
		const double Size = (0.012 + 0.014 * Age) * FMath::Min(1.0, 4.0 * (1.0 - Age));
		Drops->UpdateInstanceTransform(i, FTransform(FQuat::Identity, At, FVector(Size + 0.0001)), false, i == Total - 1, true);
	}
}
