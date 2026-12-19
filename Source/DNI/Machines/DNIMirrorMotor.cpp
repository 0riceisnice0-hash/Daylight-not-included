#include "Machines/DNIMirrorMotor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Machines/DNIMachineLinks.h"
#include "Machines/DNIPowerSubsystem.h"
#include "Machines/DNISolarGenerator.h"
#include "Player/DNIArt.h"

#define LOCTEXT_NAMESPACE "DNIMirrorMotor"

namespace
{
	constexpr double SpindleZ = 30.0;   // SM_Mac_MirrorMotor "spindle" socket
	constexpr double BodyHeight = 40.0;
	constexpr double GeneratorPanelZ = 72.0;
	constexpr float StepPeriod = 0.1f;
}

ADNIMirrorMotor::ADNIMirrorMotor()
{
	SetFootprintOf(this, FIntVector(1, 1, 1));
	Body = MakePart(TEXT("Body"));
	Spindle = CreateDefaultSubobject<USceneComponent>(TEXT("Spindle"));
	Spindle->SetupAttachment(Root);
	Spindle->SetMobility(EComponentMobility::Movable);
	Spindle->SetRelativeLocation(FVector(0.0, 0.0, SpindleZ));
	Gear = MakePart(TEXT("Gear"), Spindle, false);

	Power->Role = EDNIPowerRole::Consumer;
	Power->SetRelativeLocation(FVector(-30.0, 0.0, 12.0)); // SM_Mac_MirrorMotor cable socket
	Power->SetDemand(IdleWatts);
	IconHeight = FVector(0.0, 0.0, 110.0);
}

void ADNIMirrorMotor::BeginPlay()
{
	const bool bArt = DNIArt::Mesh(TEXT("SM_Mac_MirrorMotor")) != nullptr;
	DNIFactoryArt::Dress(Body, TEXT("SM_Mac_MirrorMotor"), FVector(60.0, 60.0, BodyHeight), FVector(0.0, 0.0, BodyHeight * 0.5));
	// The art has the gear in the body; the stand-in gets a spinning drum on top so turning reads from across the cave.
	if (bArt)
	{
		DNIArt::SetMesh(Gear, nullptr);
	}
	else
	{
		DNIArt::SetMesh(Gear, DNIArt::Shape(TEXT("Cylinder")));
		Gear->SetRelativeLocation(FVector(0.0, 0.0, BodyHeight - SpindleZ + 4.0));
		Gear->SetRelativeScale3D(FVector(0.22, 0.22, 0.08));
		DNIMachineArt::Paint(Body, TEXT("M_MetalPainted"));
		DNIMachineArt::Paint(Gear, TEXT("M_Metal"));
	}
	Lamp->SetRelativeLocation(FVector(22.0, 22.0, BodyHeight + 3.0));
	Super::BeginPlay();
	if (!IsGhost())
	{
		FindClock = 0.f;
		StepClock = FMath::FRand() * StepPeriod;
	}
}

void ADNIMirrorMotor::EndPlay(const EEndPlayReason::Type Reason)
{
	if (!IsGhost() && bLooping)
	{
		DNIMachineLinks::ClearLoop(TEXT("MirrorMotor.Turn"), this);
	}
	Super::EndPlay(Reason);
}

void ADNIMirrorMotor::SetLink(AActor* InOptic, AActor* InTarget)
{
	Optic = InOptic;
	Target = InTarget;
	bNoTarget = InTarget == nullptr;
	bHasSavedTarget = false;
	Stuck = 0;
	bAtLimit = false;
	LastError = -1.f;
}

void ADNIMirrorMotor::FindOptic()
{
	TArray<AActor*> Found;
	DNIMachineLinks::FindAimables(GetWorld(), GetActorLocation(), OpticReach, Found);
	Optic = Found.Num() > 0 ? Found[0] : nullptr;
}

FVector ADNIMirrorMotor::AimPoint(const AActor* Actor) const
{
	if (Cast<ADNISolarGenerator>(Actor))
	{
		return Actor->GetActorLocation() + FVector(0.0, 0.0, GeneratorPanelZ);
	}
	return DNIMachineLinks::BedAimPoint(Actor);
}

void ADNIMirrorMotor::GatherTargets(TArray<AActor*>& Out) const
{
	Out.Reset();
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const FVector Here = GetActorLocation();
	TArray<AActor*> Generators;
	for (TActorIterator<ADNISolarGenerator> It(World); It; ++It)
	{
		if (!It->IsGhost() && FVector::Dist2D(It->GetActorLocation(), Here) <= TargetReach)
		{
			Generators.Add(*It);
		}
	}
	TArray<AActor*> Beds;
	DNIMachineLinks::FindBedsNear(World, Here, TargetReach, Beds);
	auto Nearest = [Here](const AActor& A, const AActor& B) { return FVector::DistSquared(A.GetActorLocation(), Here) < FVector::DistSquared(B.GetActorLocation(), Here); };
	Generators.Sort(Nearest);
	Beds.Sort(Nearest);
	Out.Append(Generators);
	Out.Append(Beds);
}

void ADNIMirrorMotor::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	// E steps through the targets, then "off", then the first target again.
	TArray<AActor*> Targets;
	GatherTargets(Targets);
	if (bSwitchedOff || bNoTarget)
	{
		SetSwitchedOff(false);
		bNoTarget = false;
		Target = Targets.Num() > 0 ? Targets[0] : nullptr;
	}
	else
	{
		const int32 At = Targets.IndexOfByKey(Target.Get());
		if (At == INDEX_NONE || At + 1 >= Targets.Num())
		{
			Target = nullptr;
			bNoTarget = true;
			SetSwitchedOff(true);
		}
		else
		{
			Target = Targets[At + 1];
		}
	}
	bHasSavedTarget = false;
	Stuck = 0;
	bAtLimit = false;
	LastError = -1.f;
	DNIMachineLinks::PlaySfx(this, TEXT("UI_Click"), GetActorLocation(), 0.6f);
}

FText ADNIMirrorMotor::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	const UDNIPowerSubsystem* PowerNet = UDNIPowerSubsystem::Get(this);
	const FText Net = PowerNet ? PowerNet->DescribeNetFor(this) : FText::GetEmpty();
	return FText::Format(LOCTEXT("Hint", "Next target. {0}. {1}"), DescribeState(), Net);
}

void ADNIMirrorMotor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (IsGhost())
	{
		return;
	}

	FindClock -= DeltaTime;
	if (FindClock <= 0.f)
	{
		FindClock = 2.f;
		if (!Optic.IsValid())
		{
			FindOptic();
		}
		if (!Target.IsValid() && !bNoTarget)
		{
			TArray<AActor*> Targets;
			GatherTargets(Targets);
			if (bHasSavedTarget)
			{
				// After a load: the generator or bed nearest where the saved target stood.
				AActor* Best = nullptr;
				double BestDist = 150.0 * 150.0;
				for (AActor* Candidate : Targets)
				{
					const double D = FVector::DistSquared(Candidate->GetActorLocation(), SavedTarget);
					if (D < BestDist)
					{
						BestDist = D;
						Best = Candidate;
					}
				}
				Target = Best;
				bHasSavedTarget = Best == nullptr && Targets.Num() == 0;
			}
			else if (Targets.Num() > 0)
			{
				Target = Targets[0];
			}
		}
	}

	StepClock += DeltaTime;
	if (StepClock >= StepPeriod)
	{
		Step(StepClock);
		StepClock = 0.f;
	}

	Power->SetDemand(bSwitchedOff ? 0.f : bTurning ? TurnWatts : IdleWatts);
	const bool bRun = CanRun();
	const bool bLocked = bRun && Error >= 0.f && Error <= Deadband * 4.f && !bDark;
	SetLamp(!bRun ? 0.f : bLocked ? 1.f : 0.5f, bTurning ? 0.6f + 0.4f * FMath::Sin(MachineClock * 9.f) : 1.f);

	GearSpeed = FMath::FInterpTo(GearSpeed, bTurning ? 240.f : 0.f, DeltaTime, 6.f);
	GearAngle = FMath::Fmod(GearAngle + GearSpeed * DeltaTime, 360.f);
	Spindle->SetRelativeRotation(FRotator(0.0, GearAngle, 0.0));

	const bool bWantLoop = bTurning && bRun;
	if (bWantLoop)
	{
		DNIMachineLinks::SetLoop(TEXT("MirrorMotor.Turn"), this, 0.6f);
	}
	else if (bLooping)
	{
		DNIMachineLinks::ClearLoop(TEXT("MirrorMotor.Turn"), this);
	}
	bLooping = bWantLoop;
}

void ADNIMirrorMotor::Step(float DeltaTime)
{
	bTurning = false;
	AActor* OpticActor = Optic.Get();
	AActor* TargetActor = Target.Get();
	FVector Head, Beam;
	if (!OpticActor || !TargetActor || !DNIMachineLinks::GetOpticBeam(OpticActor, Head, Beam))
	{
		Error = -1.f;
		return;
	}
	const FVector Wanted = (AimPoint(TargetActor) - Head).GetSafeNormal();
	Error = static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Beam, Wanted), -1.0, 1.0))));
	bDark = !bAssumeLit && DNIMachineLinks::OpticLight(OpticActor) < 0.01f;
	if (DNIMachineLinks::IsPlayerAiming(OpticActor))
	{
		// The player is aiming it by hand: let go; it turns back to the target once they are done.
		LastError = Error;
		Stuck = 0;
		return;
	}
	if (!CanRun() || bDark || Error <= Deadband)
	{
		LastError = Error;
		Stuck = 0;
		bAtLimit = false;
		return;
	}
	// Not getting closer for a second: the optic's joints cannot reach. Hold and say so; try again now and then.
	if (LastError >= 0.f && Error > LastError - 0.02f)
	{
		++Stuck;
	}
	else
	{
		Stuck = 0;
	}
	LastError = Error;
	bAtLimit = Stuck > 10;
	if (bAtLimit && Stuck % 50 != 0)
	{
		return;
	}
	const float StepDeg = FMath::Min(Error, TurnRate * DeltaTime);
	const FQuat Turn = FQuat::FindBetweenNormals(Beam, Wanted);
	const FQuat Part = FQuat::Slerp(FQuat::Identity, Turn, Error > KINDA_SMALL_NUMBER ? StepDeg / Error : 1.f);
	DNIMachineLinks::AimOptic(OpticActor, Part.RotateVector(Beam));
	bTurning = true;
}

void ADNIMirrorMotor::SaveMachine(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version;
	FVector At = Target.IsValid() ? Target->GetActorLocation() : FVector::ZeroVector;
	bool bHas = Target.IsValid();
	Ar << bNoTarget << bHas << At;
	if (Ar.IsLoading())
	{
		bHasSavedTarget = bHas;
		SavedTarget = At;
		Target = nullptr;
	}
}

FText ADNIMirrorMotor::DescribeState() const
{
	if (bSwitchedOff || bNoTarget)
	{
		return LOCTEXT("Off", "Mirror motor: off");
	}
	if (!Power->HasPower())
	{
		return LOCTEXT("NoPower", "Mirror motor: no power. Needs 4 W while turning");
	}
	if (!Optic.IsValid())
	{
		return LOCTEXT("NoOptic", "Mirror motor: no mirror next to it");
	}
	const AActor* TargetActor = Target.Get();
	if (!TargetActor)
	{
		return LOCTEXT("NoTarget", "Mirror motor: no generator or bed within 30 m");
	}
	const FText What = Cast<ADNISolarGenerator>(TargetActor) ? LOCTEXT("Gen", "the solar generator") : LOCTEXT("Bed", "a crop bed");
	const FText Metres = FText::AsNumber(FMath::RoundToInt32(FVector::Dist(TargetActor->GetActorLocation(), GetActorLocation()) / 100.0));
	if (bDark)
	{
		return FText::Format(LOCTEXT("Dark", "Mirror motor: keeps the beam on {0} ({1} m); the mirror gets no light"), What, Metres);
	}
	if (bAtLimit)
	{
		return FText::Format(LOCTEXT("Limit", "Mirror motor: the mirror cannot turn far enough to reach {0} ({1} m)"), What, Metres);
	}
	if (bTurning)
	{
		return FText::Format(LOCTEXT("Turning", "Mirror motor: turning the beam onto {0} ({1} m)"), What, Metres);
	}
	return FText::Format(LOCTEXT("Locked", "Mirror motor: beam held on {0} ({1} m)"), What, Metres);
}

#undef LOCTEXT_NAMESPACE
