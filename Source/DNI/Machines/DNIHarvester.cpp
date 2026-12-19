#include "Machines/DNIHarvester.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Machines/DNIMachineLinks.h"
#include "Machines/DNIPowerSubsystem.h"
#include "Player/DNIArt.h"

#define LOCTEXT_NAMESPACE "DNIHarvester"

namespace
{
	constexpr double TurretZ = 26.0;
	constexpr float OpenAngle = 30.f;
	constexpr float ClosedAngle = 3.f;
	constexpr float ScanEvery = 0.4f;
	constexpr float DropEvery = 0.22f;

	double Smooth(double T)
	{
		T = FMath::Clamp(T, 0.0, 1.0);
		return T * T * (3.0 - 2.0 * T);
	}

	USceneComponent* MakePivot(AActor* Owner, const TCHAR* Name, USceneComponent* Parent, const FVector& At)
	{
		USceneComponent* Pivot = Owner->CreateDefaultSubobject<USceneComponent>(Name);
		Pivot->SetupAttachment(Parent);
		Pivot->SetMobility(EComponentMobility::Movable);
		Pivot->SetRelativeLocation(At);
		return Pivot;
	}

	bool IsMoving(EDNIHarvestPhase Phase)
	{
		return Phase == EDNIHarvestPhase::ToFruit || Phase == EDNIHarvestPhase::Down || Phase == EDNIHarvestPhase::Up
			|| Phase == EDNIHarvestPhase::ToBelt || Phase == EDNIHarvestPhase::Lower || Phase == EDNIHarvestPhase::Home;
	}
}

ADNIHarvester::ADNIHarvester()
{
	SetFootprintOf(this, FIntVector(1, 1, 1));
	Plinth = MakePart(TEXT("Plinth"));
	Spout = MakePart(TEXT("Spout"), nullptr, false);
	Turret = MakePivot(this, TEXT("Turret"), Root, FVector(0.0, 0.0, TurretZ));
	TurretMesh = MakePart(TEXT("TurretMesh"), Turret, false);
	Housing = MakePart(TEXT("Housing"), Turret, false);
	Shoulder = MakePivot(this, TEXT("Shoulder"), Turret, FVector(0.0, 0.0, ShoulderZ - TurretZ));
	UpperMesh = MakePart(TEXT("UpperMesh"), Shoulder, false);
	Elbow = MakePivot(this, TEXT("Elbow"), Shoulder, FVector(UpperLength, 0.0, 0.0));
	ElbowCap = MakePart(TEXT("ElbowCap"), Elbow, false);
	ForeMesh = MakePart(TEXT("ForeMesh"), Elbow, false);
	Wrist = MakePivot(this, TEXT("Wrist"), Elbow, FVector(ForeLength, 0.0, 0.0));
	Hand = MakePart(TEXT("Hand"), Wrist, false);
	FingerPivotA = MakePivot(this, TEXT("FingerPivotA"), Wrist, FVector(5.0, -5.0, 0.0));
	FingerPivotB = MakePivot(this, TEXT("FingerPivotB"), Wrist, FVector(5.0, 5.0, 0.0));
	FingerA = MakePart(TEXT("FingerA"), FingerPivotA, false);
	FingerB = MakePart(TEXT("FingerB"), FingerPivotB, false);
	for (int32 I = 0; I < 3; ++I)
	{
		UStaticMeshComponent* Fruit = MakePart(*FString::Printf(TEXT("Held%d"), I), Root.Get(), false);
		Fruit->SetVisibility(false);
		Fruit->SetUsingAbsoluteLocation(true);
		Fruit->SetUsingAbsoluteRotation(true);
		Held.Add(Fruit);
	}
	for (UStaticMeshComponent* Part : { TurretMesh.Get(), Housing.Get(), UpperMesh.Get(), ElbowCap.Get(), ForeMesh.Get(), Hand.Get(), FingerA.Get(), FingerB.Get() })
	{
		// The arm moves every frame; it must not shove the player or stop light.
		Part->SetCollisionProfileName(TEXT("NoCollision"));
	}
	Power->Role = EDNIPowerRole::Consumer;
	Power->SetRelativeLocation(FVector(-34.0, 0.0, 14.0)); // SM_Mac_HarvBase cable
	Power->SetDemand(IdleWatts);
	IconHeight = FVector(0.0, 0.0, 175.0);
}

void ADNIHarvester::BeginPlay()
{
	// Stand-ins sized like FACTORYART's parts (docs/design/MACHINES.md). Each part's origin is its joint.
	DNIFactoryArt::Dress(Plinth, TEXT("SM_Mac_HarvBase"), FVector(80.0, 80.0, TurretZ), FVector(0.0, 0.0, TurretZ * 0.5));
	if (DNIArt::Mesh(TEXT("SM_Mac_HarvBase")))
	{
		// The base has its own facing lip.
		Spout->SetVisibility(false);
	}
	else
	{
		DNIFactoryArt::Dress(Spout, TEXT("SM_Mac_HarvSpout"), FVector(18.0, 36.0, 6.0), FVector(44.0, 0.0, TurretZ - 6.0));
	}
	DNIFactoryArt::Dress(TurretMesh, TEXT("SM_Mac_HarvTurret"), FVector(46.0, 46.0, 18.0), FVector(0.0, 0.0, 9.0), TEXT("Cylinder"));
	DNIFactoryArt::Dress(Housing, TEXT("SM_Mac_HarvHousing"), FVector(22.0, 30.0, ShoulderZ - TurretZ - 10.0), FVector(0.0, 0.0, 18.0 + (ShoulderZ - TurretZ - 18.0) * 0.5));
	DNIFactoryArt::Dress(UpperMesh, TEXT("SM_Mac_HarvUpper"), FVector(UpperLength + 8.0, 10.0, 11.0), FVector(UpperLength * 0.5, 0.0, 0.0));
	DNIFactoryArt::Dress(ElbowCap, TEXT("SM_Mac_HarvElbow"), FVector(15.0, 15.0, 16.0), FVector::ZeroVector, TEXT("Cylinder"));
	if (!DNIArt::Mesh(TEXT("SM_Mac_HarvElbow")))
	{
		ElbowCap->SetRelativeRotation(FRotator(0.0, 0.0, 90.0));
	}
	DNIFactoryArt::Dress(ForeMesh, TEXT("SM_Mac_HarvFore"), FVector(ForeLength, 7.5, 8.5), FVector(ForeLength * 0.5, 0.0, 0.0));
	DNIFactoryArt::Dress(Hand, TEXT("SM_Mac_HarvHand"), FVector(8.0, 16.0, 12.0), FVector(2.0, 0.0, 0.0));
	DNIFactoryArt::Dress(FingerA, TEXT("SM_Mac_HarvClaw"), FVector(15.0, 2.5, 5.0), FVector(7.5, 0.0, 0.0));
	DNIFactoryArt::Dress(FingerB, TEXT("SM_Mac_HarvClaw"), FVector(15.0, 2.5, 5.0), FVector(7.5, 0.0, 0.0));
	if (DNIArt::Mesh(TEXT("SM_Mac_HarvClaw")))
	{
		// The claw mesh is the +Y finger; the -Y one is its mirror image.
		FingerA->SetRelativeScale3D(FVector(1.0, -1.0, 1.0));
	}
	if (!DNIArt::Mesh(TEXT("SM_Mac_HarvBase")))
	{
		DNIMachineArt::Paint(Plinth, TEXT("M_MetalPainted"));
		DNIMachineArt::Paint(Spout, TEXT("M_Metal"));
		DNIMachineArt::Paint(TurretMesh, TEXT("M_Metal"));
		DNIMachineArt::Paint(Housing, TEXT("M_MetalPainted"));
		DNIMachineArt::Paint(UpperMesh, TEXT("M_MetalPainted"));
		DNIMachineArt::Paint(ElbowCap, TEXT("M_Metal"));
		DNIMachineArt::Paint(ForeMesh, TEXT("M_MetalPainted"));
		DNIMachineArt::Paint(Hand, TEXT("M_Metal"));
		DNIMachineArt::Paint(FingerA, TEXT("M_Metal"));
		DNIMachineArt::Paint(FingerB, TEXT("M_Metal"));
	}
	Lamp->SetRelativeLocation(FVector(-30.0, 26.0, TurretZ + 4.0));
	Super::BeginPlay();
	Now = RestPose();
	ApplyPose(Now);
	if (HeldCount > 0 && !IsGhost())
	{
		// Loaded holding fruit: take it to the belt first.
		ShowHeld(1.f);
		StartPhase(EDNIHarvestPhase::ToBelt);
	}
}

void ADNIHarvester::EndPlay(const EEndPlayReason::Type Reason)
{
	if (!IsGhost())
	{
		DNIMachineLinks::ClearLoop(TEXT("Harvester.Whirr"), this);
	}
	Super::EndPlay(Reason);
}

float ADNIHarvester::GetCycleSeconds() const
{
	float Total = 0.f;
	for (EDNIHarvestPhase Each : { EDNIHarvestPhase::ToFruit, EDNIHarvestPhase::Down, EDNIHarvestPhase::Grip, EDNIHarvestPhase::Up,
		EDNIHarvestPhase::ToBelt, EDNIHarvestPhase::Lower, EDNIHarvestPhase::Release })
	{
		Total += PhaseSeconds(Each);
	}
	return Total;
}

float ADNIHarvester::PhaseSeconds(EDNIHarvestPhase Of) const
{
	float Base = 0.3f;
	switch (Of)
	{
	case EDNIHarvestPhase::ToFruit: Base = 0.6f; break;
	case EDNIHarvestPhase::Down: Base = 0.32f; break;
	case EDNIHarvestPhase::Grip: Base = 0.2f; break;
	case EDNIHarvestPhase::Up: Base = 0.28f; break;
	case EDNIHarvestPhase::ToBelt: Base = 0.62f; break;
	case EDNIHarvestPhase::Lower: Base = 0.26f; break;
	case EDNIHarvestPhase::Release: Base = 0.16f; break;
	case EDNIHarvestPhase::Home: Base = 0.45f; break;
	default: break;
	}
	const int32 Speed = DNIMachineLinks::UpgradeLevel(GetWorld(), TEXT("HarvesterSpeed"));
	return Base / (1.f + 0.25f * Speed);
}

ADNIHarvester::FPose ADNIHarvester::RestPose() const
{
	FPose Rest;
	Rest.Yaw = GetActorRotation().Yaw;
	Rest.Reach = 38.0;
	Rest.Height = 42.0;
	Rest.Grip = 0.f;
	return Rest;
}

ADNIHarvester::FPose ADNIHarvester::PoseAt(const FVector& GripPoint, double Lift, float Grip) const
{
	const FVector ShoulderAt = GetActorLocation() + FVector(0.0, 0.0, ShoulderZ);
	const FVector V = GripPoint - ShoulderAt;
	FPose Pose;
	const double Flat = FVector(V.X, V.Y, 0.0).Size();
	Pose.Yaw = Flat > 5.0 ? FMath::RadiansToDegrees(FMath::Atan2(V.Y, V.X)) : Now.Yaw;
	Pose.Reach = Flat;
	Pose.Height = V.Z + ClawLength + Lift;
	Pose.Grip = Grip;
	return Pose;
}

FVector ADNIHarvester::DropPoint() const
{
	const FIntPoint Ahead = GetForward();
	const FIntVector Grid = GetMachineGrid();
	return DNIMachineLinks::Floor(FIntVector(Ahead.X, Ahead.Y, Grid.Z)) + FVector(0.0, 0.0, DNIMachineLinks::BeltSurface() + 9.0);
}

void ADNIHarvester::ApplyPose(const FPose& Pose)
{
	// A little spring in the turret after each grab and drop: the arm has weight.
	const double Wobble = Settle > 0.01f ? 2.5 * Settle * FMath::Sin(MachineClock * 34.f) : 0.0;
	Turret->SetWorldRotation(FRotator(0.0, Pose.Yaw + Wobble, 0.0));

	// Two-bone arm in the turret's upright plane, elbow up.
	const double L1 = UpperLength;
	const double L2 = ForeLength;
	const double D = FMath::Max(Pose.Reach, 1.0);
	const double H = Pose.Height;
	const double R = FMath::Clamp(FMath::Sqrt(D * D + H * H), FMath::Abs(L1 - L2) + 2.0, L1 + L2 - 0.5);
	const double ToTarget = FMath::Atan2(H, D);
	const double AtShoulder = FMath::Acos(FMath::Clamp((L1 * L1 + R * R - L2 * L2) / (2.0 * L1 * R), -1.0, 1.0));
	const double AtElbow = FMath::Acos(FMath::Clamp((L1 * L1 + L2 * L2 - R * R) / (2.0 * L1 * L2), -1.0, 1.0));
	const double Theta1 = FMath::RadiansToDegrees(ToTarget + AtShoulder);
	const double Theta2 = -(180.0 - FMath::RadiansToDegrees(AtElbow));
	Shoulder->SetRelativeRotation(FRotator(Theta1, 0.0, 0.0));
	Elbow->SetRelativeRotation(FRotator(Theta2, 0.0, 0.0));
	// The hand always points straight down.
	Wrist->SetRelativeRotation(FRotator(-90.0 - Theta1 - Theta2, 0.0, 0.0));

	const float Open = FMath::Lerp(OpenAngle, ClosedAngle, FMath::Clamp(Pose.Grip, 0.f, 1.f));
	FingerPivotA->SetRelativeRotation(FRotator(0.0, -Open, 0.0));
	FingerPivotB->SetRelativeRotation(FRotator(0.0, Open, 0.0));

	// Held fruit hangs between the fingers, upright.
	const FVector GripAt = Wrist->GetComponentLocation() + Wrist->GetForwardVector() * ClawLength;
	static const FVector Spread[3] = { FVector(0.0, 0.0, 0.0), FVector(3.5, 3.0, 5.0), FVector(-3.5, -3.0, 5.0) };
	for (int32 I = 0; I < Held.Num(); ++I)
	{
		if (Held[I]->IsVisible())
		{
			Held[I]->SetWorldLocationAndRotation(GripAt + FRotator(0.0, Pose.Yaw, 0.0).RotateVector(Spread[I]) + FVector(0.0, 0.0, 6.0), FRotator(0.0, Pose.Yaw, 0.0));
		}
	}
}

void ADNIHarvester::ShowHeld(float Scale)
{
	if (ShownItem != HeldItem)
	{
		ShownItem = HeldItem;
		UStaticMesh* Mesh = HeldItem.IsNone() ? nullptr : DNIMachineLinks::FruitMesh(HeldItem);
		for (UStaticMeshComponent* Fruit : Held)
		{
			DNIArt::SetMesh(Fruit, Mesh);
			if (Mesh && Mesh->GetPathName().StartsWith(TEXT("/Engine/")))
			{
				// Stand-in ball: tomato red.
				DNIMachineArt::Paint(Fruit, TEXT("M_Tomato"));
			}
		}
	}
	for (int32 I = 0; I < Held.Num(); ++I)
	{
		const bool bShow = I < FMath::Min(HeldCount, 3) && !HeldItem.IsNone();
		Held[I]->SetVisibility(bShow);
		if (bShow)
		{
			const bool bBall = Held[I]->GetStaticMesh() && Held[I]->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Engine/"));
			Held[I]->SetWorldScale3D(FVector(Scale * (bBall ? 0.1f : 1.15f)));
		}
	}
}

void ADNIHarvester::StartPhase(EDNIHarvestPhase Next)
{
	Phase = Next;
	PhaseTime = 0.f;
	PhaseLength = PhaseSeconds(Next);
	From = Now;
	ArcLift = 0.0;
	switch (Next)
	{
	case EDNIHarvestPhase::Idle:
		To = Now;
		break;
	case EDNIHarvestPhase::ToFruit:
		To = PoseAt(TargetFruit, 30.0, 0.f);
		ArcLift = 18.0;
		DNIMachineLinks::PlaySfx(this, TEXT("Harvester_Servo"), GetActorLocation(), 0.35f, FMath::FRandRange(0.95f, 1.1f));
		break;
	case EDNIHarvestPhase::Down:
		if (AActor* Bed = TargetBed.Get(); Bed && DNIMachineLinks::IsRipe(Bed))
		{
			TargetFruit = DNIMachineLinks::GetFruitLocation(Bed);
		}
		To = PoseAt(TargetFruit, 0.0, 0.f);
		break;
	case EDNIHarvestPhase::Grip:
		To = Now;
		To.Grip = 1.f;
		break;
	case EDNIHarvestPhase::Up:
		To = PoseAt(TargetFruit, 36.0, HeldCount > 0 ? 1.f : 0.f);
		break;
	case EDNIHarvestPhase::ToBelt:
		To = PoseAt(DropPoint(), 30.0, 1.f);
		ArcLift = 22.0;
		DNIMachineLinks::PlaySfx(this, TEXT("Harvester_Servo"), GetActorLocation(), 0.35f, FMath::FRandRange(0.9f, 1.05f));
		break;
	case EDNIHarvestPhase::Lower:
		To = PoseAt(DropPoint(), 0.0, 1.f);
		break;
	case EDNIHarvestPhase::Release:
		To = Now;
		To.Grip = 0.f;
		WaitClock = DropEvery;
		break;
	case EDNIHarvestPhase::Home:
		To = RestPose();
		break;
	}
}

bool ADNIHarvester::FindWork()
{
	UWorld* World = GetWorld();
	const FIntVector Grid = GetMachineGrid();
	const FIntPoint Ahead = GetForward();
	if (!DNIMachineLinks::HasItemTaker(World, FIntVector(Ahead.X, Ahead.Y, Grid.Z)))
	{
		IdleReason = 1;
		return false;
	}
	// The eight neighbours, taking turns so no bed is always last.
	static const FIntPoint Around[8] = { {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1} };
	for (int32 K = 0; K < 8; ++K)
	{
		const int32 Index = (NextNeighbour + K) % 8;
		const FIntPoint Cell = FIntPoint(Grid.X, Grid.Y) + Around[Index];
		if (Cell == Ahead)
		{
			continue;
		}
		AActor* Bed = DNIMachineLinks::FindBed(World, FIntVector(Cell.X, Cell.Y, Grid.Z));
		if (Bed && DNIMachineLinks::IsRipe(Bed))
		{
			NextNeighbour = (Index + 1) % 8;
			TargetBed = Bed;
			TargetFruit = DNIMachineLinks::GetFruitLocation(Bed);
			IdleReason = 0;
			StartPhase(EDNIHarvestPhase::ToFruit);
			return true;
		}
	}
	IdleReason = 0;
	return false;
}

void ADNIHarvester::FinishPhase()
{
	switch (Phase)
	{
	case EDNIHarvestPhase::ToFruit:
		StartPhase(EDNIHarvestPhase::Down);
		break;
	case EDNIHarvestPhase::Down:
		StartPhase(EDNIHarvestPhase::Grip);
		break;
	case EDNIHarvestPhase::Grip:
	{
		// The claw is shut: the fruit leaves the plant now and appears in the claw.
		int32 Count = 0;
		AActor* Bed = TargetBed.Get();
		const FName Item = Bed ? DNIMachineLinks::Harvest(Bed, Count) : NAME_None;
		if (!Item.IsNone() && Count > 0)
		{
			HeldItem = Item;
			HeldCount = Count;
			ShowHeld(1.f);
			Settle = 1.f;
			DNIMachineLinks::PlaySfx(this, TEXT("Harvester_Grab"), TargetFruit, 0.8f, FMath::FRandRange(0.95f, 1.08f));
		}
		StartPhase(EDNIHarvestPhase::Up);
		break;
	}
	case EDNIHarvestPhase::Up:
		StartPhase(HeldCount > 0 ? EDNIHarvestPhase::ToBelt : EDNIHarvestPhase::Home);
		break;
	case EDNIHarvestPhase::ToBelt:
		StartPhase(EDNIHarvestPhase::Lower);
		break;
	case EDNIHarvestPhase::Lower:
		StartPhase(EDNIHarvestPhase::Release);
		break;
	case EDNIHarvestPhase::Release:
		// Straight on to the next ripe fruit from here if there is one; otherwise fold up.
		if (!FindWork())
		{
			StartPhase(EDNIHarvestPhase::Home);
		}
		break;
	case EDNIHarvestPhase::Home:
		StartPhase(EDNIHarvestPhase::Idle);
		break;
	default:
		break;
	}
}

void ADNIHarvester::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (IsGhost())
	{
		return;
	}
	UpdateTier(TEXT("HarvesterSpeed"), DeltaTime, { {Plinth.Get(), TEXT("SM_Mac_HarvBase")}, {Housing.Get(), TEXT("SM_Mac_HarvHousing")} });
	const bool bBusy = Phase != EDNIHarvestPhase::Idle && !(Phase == EDNIHarvestPhase::Release && IdleReason == 2);
	Power->SetDemand(bSwitchedOff ? 0.f : bBusy ? WorkingWatts : IdleWatts);

	if (!CanRun())
	{
		// No power: it stops exactly where it is and carries on from there when power returns.
		SetLamp(0.f, bSwitchedOff ? 0.3f : 1.f);
		if (bWhirring)
		{
			DNIMachineLinks::ClearLoop(TEXT("Harvester.Whirr"), this);
			bWhirring = false;
		}
		return;
	}

	const float Speed = FMath::Clamp(Power->GetPowerFactor(), 0.f, 1.f);
	const float Step = DeltaTime * Speed;
	Settle *= FMath::Exp(-7.f * DeltaTime);
	UWorld* World = GetWorld();

	if (Phase == EDNIHarvestPhase::Idle)
	{
		ScanClock -= DeltaTime;
		if (ScanClock <= 0.f)
		{
			ScanClock = ScanEvery;
			FindWork();
		}
	}
	else if (Phase == EDNIHarvestPhase::Release)
	{
		WaitClock += Step;
		if (HeldCount > 0)
		{
			const FIntVector Grid = GetMachineGrid();
			const FIntPoint Ahead = GetForward();
			const FIntVector Target(Ahead.X, Ahead.Y, Grid.Z);
			const FIntPoint Mine(Grid.X, Grid.Y);
			if (WaitClock >= DropEvery && DNIMachineLinks::CanAcceptItem(World, Target, Mine))
			{
				const FVector At = Wrist->GetComponentLocation() + Wrist->GetForwardVector() * ClawLength;
				if (DNIMachineLinks::InsertItem(World, Target, HeldItem, Mine, At))
				{
					--HeldCount;
					++Delivered;
					Settle = 0.7f;
					WaitClock = 0.f;
					IdleReason = 0;
					DNIMachineLinks::PlaySfx(this, TEXT("Harvester_Drop"), At, 0.7f, FMath::FRandRange(0.95f, 1.1f));
					DNIMachineLinks::Reach(World, TEXT("FirstAutoHarvest"));
					DNIMachineLinks::Count(World, *FString::Printf(TEXT("AutoPicked.%s"), *HeldItem.ToString()));
					if (HeldCount <= 0)
					{
						HeldItem = NAME_None;
					}
					ShowHeld(1.f);
				}
			}
			else if (WaitClock > 1.0f)
			{
				IdleReason = DNIMachineLinks::HasItemTaker(World, Target) ? 2 : 1;
			}
			// The claw stays shut while it still holds something.
			PhaseTime = 0.f;
			Now.Grip = 1.f;
		}
		else
		{
			PhaseTime += Step;
			const double T = Smooth(PhaseLength > 0.f ? PhaseTime / PhaseLength : 1.0);
			Now.Grip = FMath::Lerp(1.f, 0.f, float(T));
			if (PhaseTime >= PhaseLength)
			{
				FinishPhase();
			}
		}
	}
	else
	{
		PhaseTime += Step;
		const double Raw = PhaseLength > 0.f ? FMath::Clamp(PhaseTime / PhaseLength, 0.0, 1.0) : 1.0;
		const double T = Smooth(Raw);
		Now.Yaw = From.Yaw + FMath::FindDeltaAngleDegrees(From.Yaw, To.Yaw) * T;
		Now.Reach = FMath::Lerp(From.Reach, To.Reach, T);
		Now.Height = FMath::Lerp(From.Height, To.Height, T) + ArcLift * FMath::Sin(PI * Raw);
		Now.Grip = FMath::Lerp(From.Grip, To.Grip, float(T));
		if (Raw >= 1.0)
		{
			Now.Height = To.Height;
			FinishPhase();
		}
	}
	ApplyPose(Now);

	// Lamp: green while working, amber idle, amber blinking when it cannot drop its fruit.
	if (IdleReason == 2 && HeldCount > 0)
	{
		SetLamp(0.5f, FMath::Fmod(MachineClock, 0.6f) < 0.3f ? 1.f : 0.2f);
	}
	else if (IdleReason == 1 && Phase == EDNIHarvestPhase::Idle)
	{
		SetLamp(0.5f, FMath::Fmod(MachineClock, 1.4f) < 0.7f ? 1.f : 0.4f);
	}
	else
	{
		SetLamp(Phase == EDNIHarvestPhase::Idle ? 0.5f : 1.f, Speed < 0.99f ? 0.7f : 1.f);
	}

	const bool bWhirr = IsMoving(Phase);
	if (bWhirr)
	{
		DNIMachineLinks::SetLoop(TEXT("Harvester.Whirr"), this, 0.4f + 0.6f * Speed);
		bWhirring = true;
	}
	else if (bWhirring)
	{
		DNIMachineLinks::ClearLoop(TEXT("Harvester.Whirr"), this);
		bWhirring = false;
	}
}

FText ADNIHarvester::DescribeState() const
{
	if (bSwitchedOff)
	{
		return LOCTEXT("Off", "Harvester: switched off");
	}
	if (!Power->HasPower())
	{
		return LOCTEXT("NoPower", "Harvester: no power. Needs 10 W while picking: link it to a lit generator");
	}
	if (IdleReason == 1)
	{
		return LOCTEXT("NoBelt", "Harvester: no belt ahead. It drops fruit on the belt in the cell it faces");
	}
	if (IdleReason == 2 && HeldCount > 0)
	{
		return LOCTEXT("Full", "Harvester: waiting, the belt ahead is full");
	}
	if (Phase == EDNIHarvestPhase::Idle)
	{
		return FText::Format(LOCTEXT("Idle", "Harvester: waiting for ripe fruit in the 8 cells around it ({0} picked)"), Delivered);
	}
	return FText::Format(Power->GetPowerFactor() < 0.99f
		? LOCTEXT("Slow", "Harvester: picking slowly, short of power ({0} picked)")
		: LOCTEXT("Working", "Harvester: picking ({0} picked)"), Delivered);
}

void ADNIHarvester::GetContents(TArray<FDNIStack>& Out) const
{
	if (HeldCount > 0 && !HeldItem.IsNone())
	{
		FDNIStack Stack;
		Stack.Item = HeldItem;
		Stack.Count = HeldCount;
		Out.Add(Stack);
	}
}

void ADNIHarvester::ClearContents()
{
	HeldItem = NAME_None;
	HeldCount = 0;
	ShowHeld(1.f);
}

void ADNIHarvester::SaveMachine(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version;
	Ar << HeldItem;
	Ar << HeldCount;
	Ar << Delivered;
	if (Ar.IsLoading())
	{
		HeldCount = FMath::Clamp(HeldCount, 0, 99);
		if (HeldCount == 0)
		{
			HeldItem = NAME_None;
		}
		if (HasActorBegunPlay() && HeldCount > 0)
		{
			ShowHeld(1.f);
			StartPhase(EDNIHarvestPhase::ToBelt);
		}
	}
}

#undef LOCTEXT_NAMESPACE
