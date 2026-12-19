#include "Home/DNICaveCat.h"

#include "Audio/DNIAudioSubsystem.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Home/DNIHomeSubsystem.h"
#include "Player/DNICharacter.h"
#include "Player/DNIHUD.h"
#include "Kismet/GameplayStatics.h"
#include "Player/DNIArt.h"
#include "UObject/UObjectIterator.h"

#define LOCTEXT_NAMESPACE "DNICaveCat"

namespace
{
	UStaticMeshComponent* Part(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, const TCHAR* Mesh, bool bCollide = false)
	{
		UStaticMeshComponent* C = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Parent);
		if (!Owner->HasAnyFlags(RF_ClassDefaultObject))
	{
		DNIArt::SetMesh(C, DNIArt::Mesh(Mesh));
	}
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(true);
		C->SetMobility(EComponentMobility::Movable);
		return C;
	}
	const FVector HeadHome(24.f, 0.f, 24.f);
	const FVector TailHome(-24.f, 0.f, 14.f);
	FVector HeadHomeOffset(float Low, float Stretch) { return HeadHome + FVector(Stretch * 20.f, 0.f, -8.f * Low); }
}

ADNICaveCat::ADNICaveCat()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Body = Part(this, Root, TEXT("Body"), TEXT("SM_Home_Cat_Body"));
	Head = Part(this, Root, TEXT("Head"), TEXT("SM_Home_Cat_Head"));
	Eyes = Part(this, Head, TEXT("Eyes"), TEXT("SM_Home_Cat_Eyes"));
	Tail = Part(this, Root, TEXT("Tail"), TEXT("SM_Home_Cat_Tail"));
	Head->SetRelativeLocation(HeadHome);
	Tail->SetRelativeLocation(TailHome);

	Touch = CreateDefaultSubobject<USphereComponent>(TEXT("Touch"));
	Touch->SetupAttachment(Root);
	Touch->InitSphereRadius(34.f);
	Touch->SetRelativeLocation(FVector(6.f, 0.f, 18.f));
	Touch->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Touch->SetCollisionObjectType(ECC_WorldDynamic);
	Touch->SetCollisionResponseToAllChannels(ECR_Ignore);
	Touch->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	SetActorScale3D(FVector(1.35f));
}

void ADNICaveCat::Configure(const TArray<FDNICatSpot>& InSpots, const FBox& InHutBox, const FVector& InDoor)
{
	Spots = InSpots;
	HutBox = InHutBox;
	Door = InDoor;
}

void ADNICaveCat::BeginPlay()
{
	Super::BeginPlay();
	SetActorScale3D(FVector(CatScale));
	if (Spots.Num() > 0)
	{
		Choose(true);
		Current = Target;
		const FDNICatSpot& S = Spots[Current];
		SetActorLocationAndRotation(S.Location, FRotator(0.f, S.Yaw, 0.f));
		Target = INDEX_NONE;
	}
	State = EState::Sleeping;
	if (UDNIHomeSubsystem* Home = UDNIHomeSubsystem::Get(this))
	{
		bFriend = Home->IsCatFriend();
	}
	Eye = 0.f;
	NextThink = FMath::FRandRange(40.f, 90.f);
}

void ADNICaveCat::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UDNIAudioSubsystem* Audio = UDNIAudioSubsystem::Get(this))
	{
		Audio->ClearLoopEmitter(TEXT("Cat.Purr"), this);
	}
	Super::EndPlay(Reason);
}

bool ADNICaveCat::InHut(const FVector& P) const
{
	return HutBox.IsValid && P.X >= HutBox.Min.X && P.X <= HutBox.Max.X && P.Y >= HutBox.Min.Y && P.Y <= HutBox.Max.Y;
}

float ADNICaveCat::ScoreSpot(const FDNICatSpot& Spot) const
{
	float Score = Spot.Base;
	for (TObjectIterator<UPointLightComponent> It; It; ++It)
	{
		const UPointLightComponent* L = *It;
		if (!L || L->GetWorld() != GetWorld() || !L->IsVisible())
		{
			continue;
		}
		const float D = FVector::Dist(L->GetComponentLocation(), Spot.Location);
		const FLinearColor C = L->GetLightColor();
		const float Warm = FMath::Clamp(C.R - 0.5f * C.B, 0.f, 1.f);
		Score += L->Intensity * 0.002f * Warm / (1.f + FMath::Square(D / 160.f));
	}
	return Score;
}

void ADNICaveCat::Choose(bool bForce)
{
	int32 Best = INDEX_NONE;
	float BestScore = -1.f;
	float CurrentScore = Current != INDEX_NONE ? ScoreSpot(Spots[Current]) : -1.f;
	for (int32 i = 0; i < Spots.Num(); ++i)
	{
		const float S = ScoreSpot(Spots[i]) + FMath::FRandRange(0.f, Spots[i].Whim);   // a little whim
		if (S > BestScore)
		{
			BestScore = S;
			Best = i;
		}
	}
	if (Best == INDEX_NONE)
	{
		return;
	}
	if (bForce || (Best != Current && BestScore > CurrentScore * 1.12f))
	{
		Target = Best;
	}
}

void ADNICaveCat::GoTo(int32 SpotIndex)
{
	Path.Reset();
	const FVector From = GetActorLocation();
	const FVector To = Spots[SpotIndex].Location;
	if (InHut(From) != InHut(To))
	{
		Path.Add(Door);
	}
	Path.Add(To);
	State = EState::Waking;
	StateTime = 0.f;
}

float ADNICaveCat::FloorAt(const FVector& P, float Fallback) const
{
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CatFloor), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 90), P - FVector(0, 0, 160), ECC_Visibility, Q))
	{
		return Hit.ImpactPoint.Z;
	}
	return Fallback;
}

FText ADNICaveCat::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	if (const ADNICharacter* C = Cast<ADNICharacter>(Player))
	{
		if (C->GetInventory() && C->GetInventory()->GetHeld().Item == DNIItems::Tomato)
		{
			return LOCTEXT("Feed", "Feed the cat a tomato");
		}
	}
	return State == EState::Sleeping ? LOCTEXT("PetSleep", "Pet the sleepy cat") : LOCTEXT("Pet", "Pet the cat");
}

void ADNICaveCat::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	bool bFeeding = false;
	if (const ADNICharacter* C = Cast<ADNICharacter>(Player))
	{
		UDNIInventoryComponent* Inv = C->GetInventory();
		if (Inv && Inv->GetHeld().Item == DNIItems::Tomato && Inv->Remove(DNIItems::Tomato, 1))
		{
			bFeeding = true;
			bEating = true;
			if (UDNIHomeSubsystem* Home = UDNIHomeSubsystem::Get(this))
			{
				Home->AddFed();
			}
			if (UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>())
			{
				Farm->Count(TEXT("Cat.Fed"));
			}
			if (!bFriend)
			{
				bFriend = true;
				if (ADNIHUD* Hud = ADNIHUD::Get(this))
				{
					Hud->Notify(LOCTEXT("Friend", "The cat loves tomatoes. It will follow you now."), NAME_None);
				}
			}
		}
	}
	if (State != EState::Petted)
	{
		AfterPet = State == EState::Following ? EState::Following : (State == EState::Walking || State == EState::Waking ? EState::Settling : EState::Sleeping);
		if (State == EState::Walking || State == EState::Waking)
		{
			Path.Reset();
			Target = Current;   // stays where it is
		}
	}
	State = EState::Petted;
	PetLeft = bFeeding ? 5.f : 6.f;
	Watcher = Player;
	if (UDNIHomeSubsystem* Home = UDNIHomeSubsystem::Get(this))
	{
		Home->AddPet();
	}
	if (UDNIAudioSubsystem* Audio = UDNIAudioSubsystem::Get(this))
	{
		Audio->SetLoopEmitter(TEXT("Cat.Purr"), this, 1.f);
		bPurring = true;
	}
}

void ADNICaveCat::Tick(float Dt)
{
	Super::Tick(Dt);
	Clock += Dt;
	StateTime += Dt;
	MeowCooldown = FMath::Max(0.f, MeowCooldown - Dt);
	const FVector Me = GetActorLocation();

	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const float PlayerDist = Player ? FVector::Dist(Player->GetActorLocation(), Me) : 1.e9f;
	NearTime = PlayerDist < 260.f ? NearTime + Dt : 0.f;
	if (Player)
	{
		Watcher = Player;
	}

	switch (State)
	{
	case EState::Sleeping:
		NextThink -= Dt;
		if (NextThink <= 0.f && Spots.Num() > 1)
		{
			NextThink = FMath::FRandRange(40.f, 100.f);
			Choose(false);
			if (Target != INDEX_NONE && Target != Current)
			{
				GoTo(Target);
			}
		}
		if (bFriend && PlayerDist > 450.f && PlayerDist < 2600.f)
		{
			State = EState::Following;
			StateTime = 0.f;
			IdleNear = 0.f;
			Path.Reset();
			break;
		}
		if (NearTime > 4.f && MeowCooldown <= 0.f)
		{
			MeowCooldown = 45.f;
			UDNIAudioSubsystem::Sfx(this, TEXT("Cat.Meow"), Me);
		}
		break;
	case EState::Waking:
		if (StateTime > 2.4f)
		{
			State = EState::Walking;
			StateTime = 0.f;
		}
		break;
	case EState::Walking:
		if (Path.Num() == 0)
		{
			State = EState::Settling;
			StateTime = 0.f;
			Current = Target != INDEX_NONE ? Target : Current;
			break;
		}
		{
			FVector Goal = Path[0];
			FVector Flat = Goal - Me;
			Flat.Z = 0.f;
			const float Left = Flat.Size();
			if (Left < 8.f)
			{
				Path.RemoveAt(0);
				break;
			}
			const FVector Step = Flat / Left * FMath::Min(WalkSpeed * Dt, Left);
			FVector Next = Me + Step;
			const float Z = FloorAt(Next, Path.Num() == 1 ? Goal.Z : Me.Z);
			Next.Z = FMath::FInterpTo(Me.Z, Z, Dt, 10.f);
			const float Heading = FMath::RadiansToDegrees(FMath::Atan2(Flat.Y, Flat.X));
			const float Yaw = FMath::FixedTurn(GetActorRotation().Yaw, Heading, 260.f * Dt);
			SetActorLocationAndRotation(Next, FRotator(0.f, Yaw, 0.f));
			WalkPhase += Dt * 11.f;
		}
		break;
	case EState::Following:
	{
		if (!Player || PlayerDist > 2800.f)
		{
			State = EState::Settling;
			StateTime = 0.f;
			Current = INDEX_NONE;
			break;
		}
		FVector Flat = Player->GetActorLocation() - Me;
		Flat.Z = 0.f;
		const float Left = Flat.Size();
		IdleNear = Left < 260.f ? IdleNear + Dt : 0.f;
		if (IdleNear > 14.f)
		{
			State = EState::Settling;
			StateTime = 0.f;
			Current = INDEX_NONE;
			break;
		}
		if (Left > 170.f)
		{
			const float Speed = FMath::Clamp(WalkSpeed * (0.8f + Left / 500.f), WalkSpeed, WalkSpeed * 2.6f);
			FVector Next = Me + Flat / Left * FMath::Min(Speed * Dt, Left - 150.f);
			Next.Z = FMath::FInterpTo(Me.Z, FloorAt(Next, Me.Z), Dt, 10.f);
			const float Heading = FMath::RadiansToDegrees(FMath::Atan2(Flat.Y, Flat.X));
			SetActorLocationAndRotation(Next, FRotator(0.f, FMath::FixedTurn(GetActorRotation().Yaw, Heading, 300.f * Dt), 0.f));
			WalkPhase += Dt * 11.f * Speed / WalkSpeed;
		}
		break;
	}
	case EState::Settling:
		if (StateTime > 2.2f)
		{
			if (Current != INDEX_NONE)
			{
				SetActorRotation(FRotator(0.f, FMath::FixedTurn(GetActorRotation().Yaw, Spots[Current].Yaw, 400.f * Dt), 0.f));
			}
			State = EState::Sleeping;
			Target = INDEX_NONE;
			NextThink = FMath::FRandRange(50.f, 110.f);
		}
		break;
	case EState::Petted:
		PetLeft -= Dt;
		if (PetLeft <= 0.f)
		{
			State = AfterPet;
			StateTime = 0.f;
			bEating = false;
			IdleNear = 0.f;
			if (bPurring)
			{
				if (UDNIAudioSubsystem* Audio = UDNIAudioSubsystem::Get(this))
				{
					Audio->ClearLoopEmitter(TEXT("Cat.Purr"), this);
				}
				bPurring = false;
			}
			NextThink = FMath::FRandRange(40.f, 80.f);
		}
		break;
	}
	Pose(Dt);
}

void ADNICaveCat::Pose(float Dt)
{
	const float T = Clock;
	// Targets for this state.
	float EyeTarget = 1.f, HeadPitch = 0.f, HeadRoll = 0.f, HeadYawTarget = 0.f, BodyLow = 0.f, TailYaw = 0.f, Breath = 0.f, Stretch = 0.f, Shake = 0.f;
	FVector HeadOffset = FVector::ZeroVector;
	switch (State)
	{
	case EState::Sleeping:
	{
		const bool bDrowsy = NearTime > 2.f;
		EyeTarget = bDrowsy ? 0.45f : 0.04f;
		HeadPitch = bDrowsy ? 8.f : 34.f;                 // chin on paws
		HeadYawTarget = bDrowsy ? 0.f : -26.f;
		HeadOffset = bDrowsy ? FVector(2, 0, 3) : FVector(-1, -5, -10);
		BodyLow = 1.f;
		TailYaw = 145.f;                                   // wrapped round the front
		Breath = 0.035f * FMath::Sin(T * 2.0f);
		break;
	}
	case EState::Waking:
	{
		const float A = FMath::Clamp(StateTime / 2.4f, 0.f, 1.f);
		EyeTarget = FMath::Min(1.f, 0.1f + A * 1.4f);
		Stretch = FMath::Sin(A * PI) * 0.32f;              // long, low stretch
		HeadPitch = 24.f * FMath::Sin(A * PI);
		BodyLow = 1.f - A;
		TailYaw = 145.f * (1.f - A);
		break;
	}
	case EState::Following:
	case EState::Walking:
		BodyLow = 0.f;
		HeadPitch = 6.f;
		TailYaw = 6.f + 14.f * FMath::Sin(WalkPhase * 0.5f);
		break;
	case EState::Settling:
	{
		const float A = FMath::Clamp(StateTime / 2.2f, 0.f, 1.f);
		EyeTarget = 1.f - A * 0.92f;
		BodyLow = A;
		HeadPitch = 34.f * A;
		HeadYawTarget = -26.f * A;
		HeadOffset = FVector(-1, -5, -10) * A;
		TailYaw = 145.f * A;
		break;
	}
	case EState::Petted:
	{
		EyeTarget = bEating ? 0.5f : 0.06f;
		BodyLow = 0.6f;
		HeadPitch = bEating ? 30.f + 8.f * FMath::Sin(T * 9.f) : -14.f;                                  // chin up, into the hand
		HeadRoll = 7.f * FMath::Sin(T * 1.3f);
		HeadOffset = FVector(3, 0, 2);
		TailYaw = 40.f + 30.f * FMath::Sin(T * 1.7f);
		Shake = 0.012f * FMath::Sin(T * 42.f);              // the purr
		Breath = 0.03f * FMath::Sin(T * 3.0f);
		break;
	}
	}
	// Watch the player while awake and walking or waiting about.
	if ((State == EState::Walking || State == EState::Following || State == EState::Waking) && Watcher.IsValid())
	{
		FVector To = Watcher->GetActorLocation() - GetActorLocation();
		if (To.Size2D() < 400.f)
		{
			const float Rel = FMath::UnwindDegrees(FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)) - GetActorRotation().Yaw);
			HeadYawTarget = FMath::Clamp(Rel, -55.f, 55.f);
		}
	}
	Eye = FMath::FInterpTo(Eye, EyeTarget, Dt, 6.f);
	HeadYaw = FMath::FInterpTo(HeadYaw, HeadYawTarget, Dt, 5.f);
	// Occasional blink when awake.
	float Blink = 1.f;
	if (State == EState::Walking || State == EState::Following || State == EState::Waking)
	{
		const float P = FMath::Fmod(T, 5.3f);
		Blink = P < 0.14f ? 0.1f : 1.f;
	}
	Eyes->SetRelativeScale3D(FVector(1.f, 1.f, FMath::Max(0.06f, Eye * Blink)));

	const bool bGait = State == EState::Walking || State == EState::Following;
	const float Bob = bGait ? 1.1f * FMath::Abs(FMath::Sin(WalkPhase)) : 0.f;
	const float Squash = 1.f - 0.2f * BodyLow;
	Body->SetRelativeScale3D(FVector(1.f + Stretch + 0.04f * BodyLow, 1.f + 0.06f * BodyLow, Squash + Breath + Shake));
	Body->SetRelativeLocation(FVector(Stretch * -6.f, 0.f, Bob));
	Body->SetRelativeRotation(FRotator(bGait ? 2.f * FMath::Sin(WalkPhase) : 0.f, 0.f, bGait ? 3.f * FMath::Sin(WalkPhase) : 0.f));

	const FVector HeadPos = HeadHomeOffset(BodyLow, Stretch) + HeadOffset + FVector(0, 0, Bob * 0.6f);
	Head->SetRelativeLocation(HeadPos);
	Head->SetRelativeRotation(FRotator(HeadPitch, HeadYaw, HeadRoll));
	Tail->SetRelativeLocation(TailHome + FVector(0, 0, -4.f * BodyLow));
	const float Sway = bGait ? 16.f * FMath::Sin(WalkPhase * 0.5f) : (State == EState::Sleeping ? 2.5f * FMath::Sin(T * 0.7f) : 0.f);
	Tail->SetRelativeRotation(FRotator(bGait ? 18.f : 0.f, TailYaw + Sway, 0.f));
}
