#include "Terrain/DNICableCar.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "DNICableCar"

namespace
{
	constexpr int32 RopeSegments = 24;
	constexpr float TrackHalfGap = 350.f;   // the two tracks sit 7 m apart
	constexpr float CabinHang = 450.f;      // rope to cabin floor
	const FVector CabinSize(320.f, 240.f, 250.f);

	FAutoConsoleCommandWithWorld CmdRide(TEXT("dni.CableCar.Ride"), TEXT("Ride the valley cable car from the nearer station (tests, shots)."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			ADNICableCar* Car = ADNICableCar::Find(World);
			APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0);
			if (Car && Pawn)
			{
				Car->Ride(Pawn);
			}
		}));

	float Ease(float A) { return A * A * (3.f - 2.f * A); }
}

ADNICableCar::ADNICableCar()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	const auto Make = [&](FName Name, USceneComponent* Parent, UStaticMesh* Mesh, bool bCollide)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision"));
		Part->SetMobility(EComponentMobility::Movable);
		return Part;
	};
	BottomDeck = Make(TEXT("BottomDeck"), Root, Cube.Object, true);
	TopDeck = Make(TEXT("TopDeck"), Root, Cube.Object, true);
	for (int32 i = 0; i < 4; ++i)
	{
		Towers.Add(Make(FName(TEXT("Tower"), i + 1), Root, Cube.Object, true));
	}
	for (int32 Track = 0; Track < 2; ++Track)
	{
		for (int32 i = 0; i < RopeSegments; ++i)
		{
			Ropes.Add(Make(FName(*FString::Printf(TEXT("Rope%d_%02d"), Track, i)), Root, Cylinder.Object, false));
		}
	}
	for (int32 c = 0; c < 2; ++c)
	{
		USceneComponent* Cabin = CreateDefaultSubobject<USceneComponent>(FName(TEXT("Cabin"), c + 1));
		Cabin->SetupAttachment(Root);
		Cabin->SetMobility(EComponentMobility::Movable);
		Cabins.Add(Cabin);
		// floor, roof, four corner posts, waist rails on the long sides, hanger arm: an open gondola you can see out of
		const FVector H = CabinSize * 0.5f;
		struct FPiece { FVector Loc, Size; bool bCollide; };
		const FPiece Pieces[] = {
			{ FVector(0, 0, 5), FVector(CabinSize.X, CabinSize.Y, 10), true },
			{ FVector(0, 0, CabinSize.Z), FVector(CabinSize.X + 20, CabinSize.Y + 20, 12), true },
			{ FVector(H.X - 6, H.Y - 6, H.Z), FVector(10, 10, CabinSize.Z), true },
			{ FVector(-H.X + 6, H.Y - 6, H.Z), FVector(10, 10, CabinSize.Z), true },
			{ FVector(H.X - 6, -H.Y + 6, H.Z), FVector(10, 10, CabinSize.Z), true },
			{ FVector(-H.X + 6, -H.Y + 6, H.Z), FVector(10, 10, CabinSize.Z), true },
			{ FVector(0, H.Y - 5, 105), FVector(CabinSize.X, 6, 6), true },
			{ FVector(0, -H.Y + 5, 105), FVector(CabinSize.X, 6, 6), true },
			{ FVector(H.X - 5, 0, 105), FVector(6, CabinSize.Y, 6), true },
			{ FVector(-H.X + 5, 0, 105), FVector(6, CabinSize.Y, 6), true },
			{ FVector(0, 0, CabinSize.Z + (CabinHang - CabinSize.Z) * 0.5f), FVector(12, 12, CabinHang - CabinSize.Z), false },
		};
		int32 Index = 0;
		for (const FPiece& Piece : Pieces)
		{
			UStaticMeshComponent* Part = Make(FName(*FString::Printf(TEXT("Cabin%d_Part%02d"), c + 1, Index++)), Cabin, Cube.Object, Piece.bCollide);
			Part->SetRelativeLocation(Piece.Loc);
			Part->SetRelativeScale3D(Piece.Size / 100.f);
			CabinParts.Add(Part);
		}
	}
}

ADNICableCar* ADNICableCar::Find(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (World)
	{
		for (TActorIterator<ADNICableCar> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void ADNICableCar::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Layout();
}

void ADNICableCar::BeginPlay()
{
	Super::BeginPlay();
	Layout();
}

FVector ADNICableCar::RopePoint(int32 Track, float S) const
{
	const FVector Bottom = GetActorLocation() + FVector(0, 0, TowerHeight);
	const FVector Top = TopStation + FVector(0, 0, TowerHeight);
	FVector Side = FVector::CrossProduct((Top - Bottom).GetSafeNormal2D(), FVector::UpVector);
	const float Span = FVector::Dist(Bottom, Top);
	return FMath::Lerp(Bottom, Top, S) + Side * (Track == 0 ? -TrackHalfGap : TrackHalfGap) - FVector(0, 0, 4.f * Sag * Span * S * (1.f - S));
}

FVector ADNICableCar::CabinFloor(int32 Cabin) const
{
	const float S = Cabin == 0 ? T : 1.f - T;
	return RopePoint(Cabin, S) - FVector(0, 0, CabinHang);
}

void ADNICableCar::Layout()
{
	const FVector Bottom = GetActorLocation();
	const FVector Dir = (TopStation - Bottom).GetSafeNormal2D();
	const FRotator Yaw = Dir.Rotation();
	// Decks: 12 x 10 m, the cabins stop flush with their edge; 1 m thick so they also cover the terrain's skirt.
	const FVector DeckSize(1200.f, 1000.f, 100.f);
	BottomDeck->SetWorldLocationAndRotation(Bottom + FVector(0, 0, -DeckSize.Z * 0.5f), Yaw);
	BottomDeck->SetWorldScale3D(DeckSize / 100.f);
	TopDeck->SetWorldLocationAndRotation(TopStation + FVector(0, 0, -DeckSize.Z * 0.5f), Yaw);
	TopDeck->SetWorldScale3D(DeckSize / 100.f);
	// Tower legs: one each side of the tracks at both stations (the rope's anchor frames), 0.6 m square.
	for (int32 i = 0; i < 4; ++i)
	{
		const bool bTop = i >= 2;
		const FVector Base = bTop ? TopStation : Bottom;
		const FVector Side = FVector::CrossProduct(Dir, FVector::UpVector) * ((i % 2) ? 1.f : -1.f) * (TrackHalfGap + 220.f);
		const FVector Back = Dir * (bTop ? 420.f : -420.f);
		Towers[i]->SetWorldLocationAndRotation(Base + Side + Back + FVector(0, 0, (TowerHeight + 150.f) * 0.5f), Yaw);
		Towers[i]->SetWorldScale3D(FVector(60.f, 60.f, TowerHeight + 150.f) / 100.f);
	}
	for (int32 Track = 0; Track < 2; ++Track)
	{
		for (int32 i = 0; i < RopeSegments; ++i)
		{
			const FVector A = RopePoint(Track, float(i) / RopeSegments);
			const FVector B = RopePoint(Track, float(i + 1) / RopeSegments);
			UStaticMeshComponent* Seg = Ropes[Track * RopeSegments + i];
			// The engine cylinder is 100 cm tall along Z, 100 cm across.
			Seg->SetWorldLocationAndRotation((A + B) * 0.5f, FRotationMatrix::MakeFromZ(B - A).Rotator());
			Seg->SetWorldScale3D(FVector(0.05f, 0.05f, FVector::Dist(A, B) / 100.f));
		}
	}
	PlaceCabins();
}

void ADNICableCar::PlaceCabins()
{
	const FRotator Yaw = (TopStation - GetActorLocation()).GetSafeNormal2D().Rotation();
	for (int32 c = 0; c < Cabins.Num(); ++c)
	{
		Cabins[c]->SetWorldLocationAndRotation(CabinFloor(c), Yaw);
	}
}

bool ADNICableCar::PlayerAtTop(const APawn* Player) const
{
	return Player && FVector::DistSquared(Player->GetActorLocation(), TopStation) < FVector::DistSquared(Player->GetActorLocation(), GetActorLocation());
}

FText ADNICableCar::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	if (bMoving)
	{
		return FText::GetEmpty();
	}
	const int32 Seconds = FMath::RoundToInt(TravelSeconds);
	return PlayerAtTop(Player)
		? FText::Format(LOCTEXT("Down", "Ride the cable car down to town ({0} s)"), Seconds)
		: FText::Format(LOCTEXT("Up", "Ride the cable car up to the ridge ({0} s)"), Seconds);
}

void ADNICableCar::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	Ride(Player);
}

void ADNICableCar::Ride(APawn* Player)
{
	if (bMoving || !Player)
	{
		return;
	}
	const bool bUp = !PlayerAtTop(Player);
	// The cabin waiting at the player's end: cabin 0 is at the bottom when T = 0.
	RiderCabin = bUp ? (T < 0.5f ? 0 : 1) : (T < 0.5f ? 1 : 0);
	From = T;
	To = T < 0.5f ? 1.f : 0.f;
	Elapsed = 0.f;
	bMoving = true;
	Rider = Player;
	// Stand the rider in the middle of the cabin, facing along the ride; it carries them (no physics at 20 m/s).
	if (ACharacter* Character = Cast<ACharacter>(Player))
	{
		Character->GetCharacterMovement()->StopMovementImmediately();
		Character->GetCharacterMovement()->DisableMovement();
	}
	const float HalfHeight = Player->GetRootComponent() ? Player->GetRootComponent()->Bounds.BoxExtent.Z : 90.f;
	Player->SetActorLocation(Cabins[RiderCabin]->GetComponentLocation() + FVector(0, 0, 12.f + HalfHeight), false, nullptr, ETeleportType::TeleportPhysics);
	Player->AttachToComponent(Cabins[RiderCabin], FAttachmentTransformRules::KeepWorldTransform);
	SetActorTickEnabled(true);
}

void ADNICableCar::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bMoving)
	{
		SetActorTickEnabled(false);
		return;
	}
	Elapsed += DeltaTime;
	const float A = FMath::Clamp(Elapsed / FMath::Max(TravelSeconds, 1.f), 0.f, 1.f);
	T = FMath::Lerp(From, To, Ease(A));
	PlaceCabins();
	if (A >= 1.f)
	{
		bMoving = false;
		if (APawn* Player = Rider.Get())
		{
			Player->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
			// Step out onto the deck, 3 m off the cabin's town-facing or ridge-facing end.
			const bool bAtTop = (RiderCabin == 0) == (T > 0.5f);
			const FVector Deck = bAtTop ? TopStation : GetActorLocation();
			const FVector Dir = (TopStation - GetActorLocation()).GetSafeNormal2D();
			const float HalfHeight = Player->GetRootComponent() ? Player->GetRootComponent()->Bounds.BoxExtent.Z : 90.f;
			Player->SetActorLocation(Deck + Dir * (bAtTop ? 380.f : -380.f) + FVector(0, 0, HalfHeight + 5.f), false, nullptr, ETeleportType::TeleportPhysics);
			if (ACharacter* Character = Cast<ACharacter>(Player))
			{
				Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			}
		}
		Rider.Reset();
		SetActorTickEnabled(false);
	}
}

#undef LOCTEXT_NAMESPACE
