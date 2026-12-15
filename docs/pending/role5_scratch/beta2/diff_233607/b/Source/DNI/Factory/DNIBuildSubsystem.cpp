#include "Factory/DNIBuildSubsystem.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Core/DNILayout2.h"
#include "Core/DNITypes.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIBuildable.h"
#include "Factory/DNIFactorySubsystem.h"
#include "Factory/DNIFoundation.h"
#include "Factory/DNIProduceLift.h"
#include "GameFramework/Character.h"
#include "Misc/PackageName.h"
#include "Optics/DNIOpticStand.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Player/DNIHUD.h"

#define LOCTEXT_NAMESPACE "DNIBuild"

namespace
{
	constexpr double MaxLeg = 150.0;
	constexpr double MaxRough = 95.0;
	constexpr int32 MaxHistory = 100;       // a long drag is many placements
	/** PLAN_BETA2: along the -Y wall, the length of the hall. Moves to DNILayout2.h. */
	const FBox2D River(FVector2D(-1600.0, -2050.0), FVector2D(7200.0, -1550.0));

	const struct { FName Item; FName Category; } Menu[] = {
		{ DNIItems::MirrorMount, TEXT("Light") },
		{ DNIItems::Splitter, TEXT("Light") },
		{ DNIItems::Foundation, TEXT("Floor") },
		{ DNIItems::Conveyor, TEXT("Belts") },
		{ DNIItems::Hopper, TEXT("Belts") },
		{ DNIItems::Crate, TEXT("Belts") },
		{ DNIItems::SolarPanel, TEXT("Power") },
	};

	UDNIInventoryComponent* BagOf(const APawn* Player)
	{
		return Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	}

	bool InsideXY(const FVector& Centre, double Half, const FVector& Point)
	{
		return FMath::Abs(Point.X - Centre.X) <= Half && FMath::Abs(Point.Y - Centre.Y) <= Half;
	}
}

const FDNIBuildSpec* UDNIBuildSubsystem::FindSpec(FName Item)
{
	using S = EDNIStand;
	static const TArray<FDNIBuildSpec> Specs = {
		{ DNIItems::Foundation, S::Ground, FVector(100.0, 100.0, 70.0), 200.f, 100.f, 90.f, true },
		{ DNIItems::Conveyor, S::Deck, FVector(50.0, 50.0, 44.0), 100.f, 50.f, 90.f, true },
		{ DNIItems::Hopper, S::Deck, FVector(50.0, 50.0, 105.0), 100.f, 50.f, 90.f, false },
		{ DNIItems::Crate, S::Deck, FVector(50.0, 50.0, 60.0), 100.f, 50.f, 90.f, false },
		{ DNIItems::SolarPanel, S::Deck, FVector(50.0, 50.0, 60.0), 100.f, 50.f, 45.f, false },
		{ DNIItems::MirrorMount, S::Either, FVector(38.0, 38.0, 225.0), 25.f, 0.f, 45.f, false },
		{ DNIItems::Splitter, S::Either, FVector(38.0, 38.0, 225.0), 25.f, 0.f, 45.f, false },
	};
	return Specs.FindByPredicate([Item](const FDNIBuildSpec& Spec) { return Spec.Item == Item; });
}

FName UDNIBuildSubsystem::ItemFor(const AActor* Actor)
{
	if (!Actor || Actor->ActorHasTag(TEXT("DNIGhost")))
	{
		return NAME_None;
	}
	static const TMap<FName, FName> ByClass = []
	{
		TMap<FName, FName> Map;
		for (const FDNIItemDef& Def : DNIItems::All())
		{
			if (Def.Kind == EDNIItemKind::Buildable && Def.ActorClass)
			{
				Map.Add(FName(*FPackageName::ObjectPathToObjectName(FString(Def.ActorClass))), Def.Id);
			}
		}
		return Map;
	}();
	return ByClass.FindRef(Actor->GetClass()->GetFName());
}

FIntPoint UDNIBuildSubsystem::CellOf(const FVector& At)
{
	return FIntPoint(FMath::FloorToInt32(At.X / Cell), FMath::FloorToInt32(At.Y / Cell));
}

void UDNIBuildSubsystem::AddDeck(ADNIFoundation* Deck)
{
	const FIntPoint Low = CellOf(Deck->GetActorLocation() - FVector(Cell * 0.5, Cell * 0.5, 0.0));
	for (int32 X = 0; X < 2; ++X)
	{
		for (int32 Y = 0; Y < 2; ++Y)
		{
			DeckAt.Add(Low + FIntPoint(X, Y), Deck);
		}
	}
}

void UDNIBuildSubsystem::RemoveDeck(ADNIFoundation* Deck)
{
	for (auto It = DeckAt.CreateIterator(); It; ++It)
	{
		if (!It->Value.IsValid() || It->Value.Get() == Deck)
		{
			It.RemoveCurrent();
		}
	}
}

ADNIFoundation* UDNIBuildSubsystem::FindDeck(const FIntPoint& InCell) const
{
	return DeckAt.FindRef(InCell).Get();
}

bool UDNIBuildSubsystem::FindGround(const FVector& At, double& OutZ, FVector& OutNormal) const
{
	// The cave and its fixtures are static; everything the player built is not.
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIGround), true);
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0.0, 0.0, 120.0), At - FVector(0.0, 0.0, 320.0),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params)
		|| Hit.bStartPenetrating)
	{
		return false;
	}
	OutZ = Hit.ImpactPoint.Z;
	OutNormal = Hit.ImpactNormal;
	return true;
}

bool UDNIBuildSubsystem::IsFree(const FDNIBuildSpec& Spec, const FVector& Feet, double YawDeg, const APawn* Player, FText& Why) const
{
	const bool bDeck = Spec.Item == DNIItems::Foundation;
	const FBox Space = FBox::BuildAABB(Feet + FVector(0.0, 0.0, Spec.Size.Z * 0.5), FVector(Spec.Size.X - 2.0, Spec.Size.Y - 2.0, Spec.Size.Z * 0.5));

	// Places to keep clear.
	for (TActorIterator<ADNIProduceLift> It(GetWorld()); It; ++It)
	{
		// Floor may come right up to the lift; machines must leave its front walkable.
		FBox Keep = It->GetKeepOut().ExpandBy(-1.0);
		Keep.Max.Y += bDeck ? 0.0 : 110.0;
		if (Keep.Intersect(Space))
		{
			Why = LOCTEXT("Lift", "The lift needs this space");
			return false;
		}
	}
	const struct { FVector At; double Radius; FText Why; bool bDecksToo; } Clear[] = {
		{ DNICavern::PlayerStart, 60.0, LOCTEXT("Start", "Leave a way in"), true },
		{ DNICavern::DripPool, 130.0, LOCTEXT("Pool", "Keep the pool clear"), true },
	};
	for (const auto& Place : Clear)
	{
		const double X = FMath::Max(FMath::Abs(Place.At.X - Feet.X) - Spec.Size.X, 0.0);
		const double Y = FMath::Max(FMath::Abs(Place.At.Y - Feet.Y) - Spec.Size.Y, 0.0);
		if ((Place.bDecksToo || !bDeck) && FMath::Abs(Place.At.Z - Feet.Z) < 200.0 && X * X + Y * Y < FMath::Square(Place.Radius))
		{
			Why = Place.Why;
			return false;
		}
	}

	if (River.Intersect(FBox2D(FVector2D(Space.Min), FVector2D(Space.Max))))
	{
		Why = LOCTEXT("River", "That is the river");
		return false;
	}

	// Rock, machines and people. The bottom is lifted so that the floor it stands on does not count.
	const double Lift = bDeck ? 4.0 : Spec.Stand == EDNIStand::Either ? 16.0 : 5.0;
	const FVector Half(Spec.Size.X - 4.0, Spec.Size.Y - 4.0, (Spec.Size.Z - Lift) * 0.5);
	const FVector Middle = Feet + FVector(0.0, 0.0, Lift + Half.Z);
	const double TurnDeg = Spec.Size.X >= 45.0 ? 0.0 : YawDeg;    // full-cell things always fill their cell
	const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(TurnDeg));
	FCollisionObjectQueryParams Kinds;
	Kinds.AddObjectTypesToQuery(ECC_WorldStatic);
	Kinds.AddObjectTypesToQuery(ECC_WorldDynamic);
	Kinds.AddObjectTypesToQuery(ECC_Pawn);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIBuildSpace), false);
	TArray<FOverlapResult> Hits;
	GetWorld()->OverlapMultiByObjectType(Hits, Middle, Turn, Kinds, FCollisionShape::MakeBox(Half), Params);
	if (Spec.Item == DNIItems::SolarPanel)
	{
		// The face is wider than its cell and turns with it. Belts run underneath; another panel or a hopper would poke through.
		TArray<FOverlapResult> FaceHits;
		GetWorld()->OverlapMultiByObjectType(FaceHits, Feet + FVector(0.0, 0.0, 117.0), FQuat(FVector::UpVector, FMath::DegreesToRadians(YawDeg)), Kinds,
			FCollisionShape::MakeBox(FVector(28.0, 64.0, 48.0)), Params);
		Hits.Append(FaceHits);
	}
	for (const FOverlapResult& Hit : Hits)
	{
		const UPrimitiveComponent* Part = Hit.GetComponent();
		const AActor* Other = Hit.GetActor();
		if (!Part || !Other)
		{
			continue;
		}
		if (Other->IsA<APawn>())
		{
			if (!bDeck)      // a deck lifts whoever stands there, see Place
			{
				Why = Other == Player ? LOCTEXT("You", "You are standing there") : LOCTEXT("Someone", "Somebody is standing there");
				return false;
			}
			continue;
		}
		// Triggers and light-only shapes take no room.
		if (Part->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block && Part->GetCollisionResponseToChannel(ECC_Visibility) != ECR_Block)
		{
			continue;
		}
		// A spout or a panel's face may hang over the edge of the floor it stands on; more floor fits underneath.
		if (bDeck && Other->IsA<ADNIBuildable>() && !Other->IsA<ADNIFoundation>())
		{
			continue;
		}
		if (!bDeck && Other->IsA<ADNIFoundation>() && Other->GetActorLocation().Z <= Feet.Z + 1.0)
		{
			continue;
		}
		Why = ItemFor(Other).IsNone() ? LOCTEXT("Rock", "Something is in the way") : LOCTEXT("Taken", "Something is already there");
		return false;
	}
	return true;
}

FDNIPlacement UDNIBuildSubsystem::EvaluateFoundation(const FHitResult& Aim, const APawn* Player) const
{
	const FDNIBuildSpec& Spec = *FindSpec(DNIItems::Foundation);
	FDNIPlacement Result;
	Result.Item = Spec.Item;
	Result.bVisible = true;

	const auto Centre = [](double V) { return FMath::FloorToDouble(V / DeckSize) * DeckSize + DeckSize * 0.5; };
	FVector At(Centre(Aim.ImpactPoint.X), Centre(Aim.ImpactPoint.Y), Aim.ImpactPoint.Z);
	if (const ADNIFoundation* Under = FindDeck(CellOf(Aim.ImpactPoint)); Under && FMath::Abs(Under->GetDeckZ() - Aim.ImpactPoint.Z) < 120.0)
	{
		// Pointing at an existing deck extends it on the side pointed at.
		const FVector Off = FVector(Aim.ImpactPoint) - Under->GetActorLocation();
		if (FMath::Abs(Off.X) > FMath::Abs(Off.Y))
		{
			At.X += Off.X < 0.0 ? -DeckSize : DeckSize;
		}
		else
		{
			At.Y += Off.Y < 0.0 ? -DeckSize : DeckSize;
		}
		At.Z = Under->GetDeckZ();
	}
	Result.Transform.SetLocation(At);

	double High = -UE_BIG_NUMBER;
	double Low = UE_BIG_NUMBER;
	for (int32 X = -2; X <= 2; ++X)
	{
		for (int32 Y = -2; Y <= 2; ++Y)
		{
			double Z;
			FVector Normal;
			if (!FindGround(At + FVector(X * 48.0, Y * 48.0, 0.0), Z, Normal))
			{
				Result.Note = LOCTEXT("NoFloor", "Nothing here for the legs to stand on");
				return Result;
			}
			High = FMath::Max(High, Z);
			Low = FMath::Min(Low, Z);
		}
	}

	// Level with the neighbours wherever the floor allows it, so belts run on.
	const auto Suits = [&](double Z) { return Z >= High + 2.0 && Z - Low <= MaxLeg; };
	double DeckZ = FMath::CeilToDouble((High + 8.0) / 10.0) * 10.0;
	TArray<const ADNIFoundation*, TInlineAllocator<4>> Beside;
	for (const FIntPoint& Side : { FIntPoint(2, 0), FIntPoint(-2, 0), FIntPoint(0, 2), FIntPoint(0, -2) })
	{
		if (const ADNIFoundation* Next = FindDeck(CellOf(At) + Side))
		{
			Beside.Add(Next);
		}
	}
	if (const ADNIFoundation* const* Level = Beside.FindByPredicate([&](const ADNIFoundation* Next) { return Suits(Next->GetDeckZ()); }))
	{
		DeckZ = (*Level)->GetDeckZ();
	}
	else
	{
		double Nearest = FMath::Square(900.0);
		for (const auto& Pair : DeckAt)
		{
			const ADNIFoundation* Other = Pair.Value.Get();
			const double Distance = Other ? FVector::DistSquared2D(Other->GetActorLocation(), At) : UE_BIG_NUMBER;
			if (Distance < Nearest && Suits(Other->GetDeckZ()))
			{
				Nearest = Distance;
				DeckZ = Other->GetDeckZ();
			}
		}
	}
	At.Z = DeckZ;
	Result.Transform.SetLocation(At);

	if (FindDeck(CellOf(At)))
	{
		Result.Note = LOCTEXT("TakenDeck", "There is a foundation here already");
		return Result;
	}
	if (High - Low > MaxRough || DeckZ - Low > MaxLeg)
	{
		Result.Note = LOCTEXT("Rough", "Too uneven, even for the legs");
		return Result;
	}
	if (!IsFree(Spec, At, 0.0, Player, Result.Note))
	{
		return Result;
	}
	if (const ACharacter* Body = Cast<ACharacter>(Player))
	{
		// Never press anyone into the ceiling or jerk them up by half their height.
		const double HalfHeight = Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const double FeetZ = Body->GetActorLocation().Z - HalfHeight;
		const FVector Raised(Body->GetActorLocation().X, Body->GetActorLocation().Y, At.Z + HalfHeight + 3.0);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIHeadroom), false, Body);
		if (InsideXY(At, DeckSize * 0.5 + 36.0, Raised) && FeetZ < At.Z && FeetZ > At.Z - MaxLeg
			&& (At.Z - FeetZ > 60.0 || GetWorld()->OverlapBlockingTestByChannel(Raised, FQuat::Identity, ECC_Pawn, Body->GetCapsuleComponent()->GetCollisionShape(-1.f), Params)))
		{
			Result.Note = LOCTEXT("StepOff", "Step off this spot first");
			return Result;
		}
	}
	Result.bValid = true;
	if (Beside.ContainsByPredicate([&](const ADNIFoundation* Next) { return FMath::Abs(Next->GetDeckZ() - DeckZ) > 3.0; }))
	{
		Result.Note = LOCTEXT("Step", "A step: belts will not cross it");
	}
	return Result;
}

FDNIPlacement UDNIBuildSubsystem::Evaluate(FName Item, const FHitResult& Aim, float Yaw, const APawn* Player) const
{
	FDNIPlacement Result;
	Result.Item = Item;
	const FDNIBuildSpec* Spec = FindSpec(Item);
	if (!Spec || !Aim.bBlockingHit)
	{
		return Result;
	}
	if (Spec->Stand == EDNIStand::Ground)
	{
		return EvaluateFoundation(Aim, Player);
	}

	Result.bVisible = true;
	const double Turn = FMath::GridSnap(static_cast<double>(Yaw), static_cast<double>(Spec->YawStep));
	FVector At = Aim.ImpactPoint;
	const ADNIFoundation* Deck = FindDeck(CellOf(At));
	if (Deck && (At.Z < Deck->GetDeckZ() - 30.0 || At.Z > Deck->GetDeckZ() + 260.0))
	{
		Deck = nullptr;
	}
	const bool bGrid = Deck || Spec->Stand == EDNIStand::Deck;
	if (bGrid)
	{
		const auto Snap = [Spec](double V) { return FMath::GridSnap(V - Spec->SnapOffset, static_cast<double>(Spec->Snap)) + Spec->SnapOffset; };
		At = FVector(Snap(At.X), Snap(At.Y), Deck ? Deck->GetDeckZ() : At.Z);
	}
	Result.Transform = FTransform(FRotator(0.0, Turn, 0.0), At);

	if (!Deck && Spec->Stand == EDNIStand::Deck)
	{
		Result.Note = LOCTEXT("NeedsDeck", "Needs a foundation under it");
		return Result;
	}
	if (!Deck)
	{
		double High = -UE_BIG_NUMBER;
		double Low = UE_BIG_NUMBER;
		for (int32 i = 0; i < 9; ++i)
		{
			const double Angle = i * UE_DOUBLE_PI / 4.0;
			const double Radius = i == 8 ? 0.0 : 34.0;
			double Z;
			FVector Normal;
			if (!FindGround(At + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.0), Z, Normal))
			{
				High = UE_BIG_NUMBER;
				break;
			}
			High = FMath::Max(High, Z);
			Low = FMath::Min(Low, Z);
		}
		if (High - Low > 16.0)
		{
			Result.Note = LOCTEXT("Slope", "Too uneven. A foundation would do it");
			return Result;
		}
		At.Z = High - 1.0;
		Result.Transform.SetLocation(At);
	}
	Result.bValid = IsFree(*Spec, At, Turn, Player, Result.Note);
	if (!Result.bValid)
	{
		return Result;
	}

	const UDNIFactorySubsystem* Factory = GetWorld()->GetSubsystem<UDNIFactorySubsystem>();
	if (Factory && Item == DNIItems::SolarPanel)
	{
		const int32 Belts = Factory->CountBeltsFor(CellOf(At), nullptr);
		Result.Note = Belts > 0
			? FText::Format(LOCTEXT("WouldRun", "Would run {0} {0}|plural(one=belt,other=belts) on this floor"), Belts)
			: LOCTEXT("RunsFloor", "Runs the 12 nearest belts on the floor it stands on");
	}
	else if (Factory && Item == DNIItems::Hopper && !Factory->FindBelt(CellOf(At + Result.Transform.GetUnitAxis(EAxis::X) * Cell)))
	{
		Result.Note = LOCTEXT("HopperFront", "The spout goes over a belt");
	}
	return Result;
}

// ---------------------------------------------------------------- what it costs

FDNIBuildOffer UDNIBuildSubsystem::GetOffer(FName Item, const APawn* Player) const
{
	FDNIBuildOffer Offer;
	Offer.Item = Item;
	Offer.State = EDNIOffer::Locked;
	for (const auto& Line : Menu)
	{
		Offer.Category = Line.Item == Item ? Line.Category : Offer.Category;
	}
	const FDNIItemDef* Def = DNIItems::Find(Item);
	const UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>();
	const UDNIInventoryComponent* Bag = BagOf(Player);
	if (!Def || !Farm || !Bag || !FindSpec(Item))
	{
		return Offer;
	}
	Offer.InBag = Bag->CountOf(Item);
	Offer.Price = Def->Price;
	if (Offer.InBag > 0)
	{
		Offer.State = EDNIOffer::Ready;      // what is already owned can always be put down
	}
	else if (Item == DNIItems::MirrorMount && !Farm->Has(DNIMilestones::MountPlaced))
	{
		Offer.Why = LOCTEXT("FirstMount", "Buy the first one at the lift");
	}
	else if (!Farm->IsForSale(*Def))
	{
		Offer.Why = LOCTEXT("NotYet", "Not yet");
	}
	else if (Farm->GetMoney() < Def->Price)
	{
		Offer.State = EDNIOffer::TooExpensive;
		Offer.Why = FText::Format(LOCTEXT("Short", "{0} short"), Def->Price - Farm->GetMoney());
	}
	else
	{
		Offer.State = EDNIOffer::Ready;
	}
	return Offer;
}

TArray<FDNIBuildOffer> UDNIBuildSubsystem::GetOffers(const APawn* Player) const
{
	TArray<FDNIBuildOffer> Offers;
	for (const auto& Line : Menu)
	{
		if (DNIItems::IsReleased(Line.Item))
		{
			Offers.Add(GetOffer(Line.Item, Player));
		}
	}
	return Offers;
}

AActor* UDNIBuildSubsystem::Place(const FDNIPlacement& Where, APawn* Player)
{
	const FDNIBuildSpec* Spec = FindSpec(Where.Item);
	const FDNIItemDef* Def = DNIItems::Find(Where.Item);
	UDNIInventoryComponent* Bag = BagOf(Player);
	if (!Spec || !Def || !Def->ActorClass || !Bag || !Where.bVisible || !Where.bValid)
	{
		return nullptr;
	}
	const FDNIBuildOffer Offer = GetOffer(Where.Item, Player);
	UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>();
	if (Offer.State != EDNIOffer::Ready || !Farm)
	{
		return nullptr;
	}
	// The world may have moved since the ghost was drawn.
	FText Why;
	const FVector At = Where.Transform.GetLocation();
	if (!IsFree(*Spec, At, Where.Transform.Rotator().Yaw, Player, Why) || (Spec->Stand == EDNIStand::Ground && FindDeck(CellOf(At))))
	{
		return nullptr;
	}
	UClass* Class = LoadClass<AActor>(nullptr, Def->ActorClass);
	if (!Class)
	{
		UE_LOG(LogDNI, Error, TEXT("Build: no class %s"), Def->ActorClass);
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* Actor = GetWorld()->SpawnActor<AActor>(Class, Where.Transform, Params);
	if (!Actor)
	{
		return nullptr;
	}
	// Taken only now that it stands, and exactly once: from the bag or from the purse, never both and never neither.
	const int32 Paid = Offer.InBag > 0 ? 0 : Offer.Price;
	if (Offer.InBag > 0 ? !Bag->Remove(Where.Item, 1) : !Farm->Spend(Paid))
	{
		Actor->Destroy();
		return nullptr;
	}

	if (Where.Item == DNIItems::Foundation)
	{
		// Whoever stood on the bare floor now stands on the deck.
		for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
		{
			const double Half = It->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			const double Radius = It->GetCapsuleComponent()->GetScaledCapsuleRadius();
			const FVector Body = It->GetActorLocation();
			if (InsideXY(At, DeckSize * 0.5 + Radius, Body) && Body.Z - Half < At.Z + 2.0 && Body.Z - Half > At.Z - MaxLeg)
			{
				It->SetActorLocation(FVector(Body.X, Body.Y, At.Z + Half + 3.0), false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
	}
	if (ADNIOpticStand* Stand = Cast<ADNIOpticStand>(Actor))
	{
		Stand->OnPlaced(Player);
	}

	History.Add({ Actor, Paid });
	if (History.Num() > MaxHistory)
	{
		History.RemoveAt(0);
	}
	if (UDNIFactorySubsystem* Factory = GetWorld()->GetSubsystem<UDNIFactorySubsystem>())
	{
		Factory->MarkDirty();
	}
	Farm->Count(FName(*FString::Printf(TEXT("Placed.%s"), *Where.Item.ToString())));
	if (Where.Item == DNIItems::MirrorMount)
	{
		Farm->Reach(DNIMilestones::MountPlaced);
	}
	DNIFactoryArt::Play(this, Where.Item == DNIItems::Conveyor ? TEXT("S_Fac_PlaceBelt") : TEXT("S_Fac_Place"), At, 0.8f, FMath::FRandRange(0.94f, 1.06f));
	OnBuilt.Broadcast(Where.Item, Actor);
	return Actor;
}

bool UDNIBuildSubsystem::FitsInventory(const AActor* Actor, const APawn* Player, bool bWithItem, TArray<FDNIStack>& Out, FText& Why) const
{
	const FName Item = ItemFor(Actor);
	const UDNIInventoryComponent* Bag = BagOf(Player);
	if (Item.IsNone() || !Bag)
	{
		return false;
	}
	if (const ADNIFoundation* Deck = Cast<ADNIFoundation>(Actor))
	{
		const FVector Top = Deck->GetActorLocation();
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (*It != Actor && !ItemFor(*It).IsNone() && !It->IsA<ADNIFoundation>()
				&& InsideXY(Top, DeckSize * 0.5, It->GetActorLocation()) && FMath::Abs(It->GetActorLocation().Z - Top.Z) < 20.0)
			{
				Why = LOCTEXT("ClearFirst", "Clear the foundation first");
				return false;
			}
		}
	}

	if (bWithItem)
	{
		FDNIStack Self;
		Self.Item = Item;
		Self.Count = 1;
		Out.Add(Self);
	}
	if (const ADNIBuildable* Buildable = Cast<ADNIBuildable>(Actor))
	{
		Buildable->GetContents(Out);
	}
	// Everything has to fit together, not one kind at a time.
	TMap<FName, int32> Need;
	for (const FDNIStack& Stack : Out)
	{
		Need.FindOrAdd(Stack.Item) += Stack.Count;
	}
	int32 Empty = 0;
	TMap<FName, int32> Gaps;
	for (int32 i = 0; i < UDNIInventoryComponent::TotalSlots; ++i)
	{
		const FDNIStack& Slot = Bag->GetSlot(i);
		if (Slot.IsEmpty())
		{
			++Empty;
		}
		else if (const FDNIItemDef* Def = DNIItems::Find(Slot.Item))
		{
			Gaps.FindOrAdd(Slot.Item) += FMath::Max(0, Def->MaxStack - Slot.Count);
		}
	}
	for (const TPair<FName, int32>& Pair : Need)
	{
		const FDNIItemDef* Def = DNIItems::Find(Pair.Key);
		const int32 Over = FMath::Max(0, Pair.Value - Gaps.FindRef(Pair.Key));
		Empty -= Def ? FMath::DivideAndRoundUp(Over, FMath::Max(1, Def->MaxStack)) : 99;
	}
	if (Empty < 0)
	{
		Why = LOCTEXT("BagFull", "No room in your bag");
		return false;
	}
	return true;
}

FText UDNIBuildSubsystem::GetPickUpHint(const AActor* Actor, const APawn* Player) const
{
	TArray<FDNIStack> Stacks;
	FText Why;
	return FitsInventory(Actor, Player, true, Stacks, Why) ? LOCTEXT("PickUp", "Pick up") : Why;
}

bool UDNIBuildSubsystem::PickUp(AActor* Actor, APawn* Player)
{
	return TakeBack(Actor, Player, true);
}

bool UDNIBuildSubsystem::TakeBack(AActor* Actor, APawn* Player, bool bWithItem)
{
	if (!IsValid(Actor) || Actor->IsActorBeingDestroyed())
	{
		return false;
	}
	TArray<FDNIStack> Stacks;
	FText Why;
	const FName Item = ItemFor(Actor);
	if (!FitsInventory(Actor, Player, bWithItem, Stacks, Why))
	{
		DNIFactoryArt::Play(this, TEXT("S_Fac_No"), Actor->GetActorLocation(), 0.5f);
		return false;
	}
	UDNIInventoryComponent* Bag = BagOf(Player);
	for (const FDNIStack& Stack : Stacks)
	{
		const int32 Added = Bag->Add(Stack.Item, Stack.Count);
		ensureMsgf(Added == Stack.Count, TEXT("Pick-up lost %d of %s"), Stack.Count - Added, *Stack.Item.ToString());
	}
	if (ADNIBuildable* Buildable = Cast<ADNIBuildable>(Actor))
	{
		Buildable->ClearContents();
	}
	DNIFactoryArt::Play(this, TEXT("S_Fac_PickUp"), Actor->GetActorLocation(), 0.8f, FMath::FRandRange(0.95f, 1.05f));
	OnPickedUp.Broadcast(Item, Actor);
	Actor->Destroy();
	if (UDNIFactorySubsystem* Factory = GetWorld()->GetSubsystem<UDNIFactorySubsystem>())
	{
		Factory->MarkDirty();
	}
	if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
	{
		Optics->RequestSolve();
	}
	return true;
}

bool UDNIBuildSubsystem::CanUndo() const
{
	return History.ContainsByPredicate([](const FStep& Step) { return Step.Actor.IsValid(); });
}

bool UDNIBuildSubsystem::UndoLast(APawn* Player)
{
	while (!History.IsEmpty())
	{
		const FStep Step = History.Last();
		AActor* Last = Step.Actor.Get();
		if (!Last)
		{
			History.Pop();      // picked up by hand since: the item went to the bag and the coins stay spent
			continue;
		}
		if (!TakeBack(Last, Player, Step.Paid == 0))
		{
			// Nothing need be in view here, so the reason has to be said.
			TArray<FDNIStack> Stacks;
			FText Why;
			FitsInventory(Last, Player, Step.Paid == 0, Stacks, Why);
			if (ADNIHUD* HUD = ADNIHUD::Get(this))
			{
				HUD->Notify(Why);
			}
			return false;
		}
		History.Pop();
		if (UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>(); Farm && Step.Paid > 0)
		{
			Farm->AddMoney(Step.Paid);
		}
		return true;
	}
	return false;
}

// ---------------------------------------------------------------- an old farm in a new cave

bool UDNIBuildSubsystem::StillStands(AActor* Actor) const
{
	const FDNIBuildSpec& Spec = *FindSpec(ItemFor(Actor));
	const bool bDeck = Spec.Item == DNIItems::Foundation;
	const FVector At = Actor->GetActorLocation();
	if (River.Intersect(FBox2D(FVector2D(At.X - Spec.Size.X, At.Y - Spec.Size.Y), FVector2D(At.X + Spec.Size.X, At.Y + Spec.Size.Y))))
	{
		return false;
	}
	double High = -UE_BIG_NUMBER;
	double Low = UE_BIG_NUMBER;
	const auto Probe = [&](double Reach)
	{
		for (int32 X = -2; X <= 2; ++X)
		{
			for (int32 Y = -2; Y <= 2; ++Y)
			{
				double Z;
				FVector Normal;
				if (!FindGround(At + FVector(X * Reach, Y * Reach, 0.0), Z, Normal))
				{
					return false;
				}
				High = FMath::Max(High, Z);
				Low = FMath::Min(Low, Z);
			}
		}
		return true;
	};
	double Lift = 5.0;
	if (bDeck)
	{
		Lift = 4.0;
		if (!Probe(48.0) || High > At.Z - 1.0 || At.Z - Low > MaxLeg)
		{
			return false;
		}
	}
	else if (const ADNIFoundation* Deck = FindDeck(CellOf(At)); !Deck || FMath::Abs(Deck->GetDeckZ() - At.Z) > 3.0)
	{
		if (Spec.Stand == EDNIStand::Deck || !Probe(17.0) || High - Low > 16.0 || FMath::Abs(High - 1.0 - At.Z) > 60.0)
		{
			return false;
		}
		// The floor is a little higher or lower than it was: stand on it, aim unchanged.
		Actor->SetActorLocation(FVector(At.X, At.Y, High - 1.0), false, nullptr, ETeleportType::TeleportPhysics);
		Lift = 16.0;
	}
	// A mirror was checked at its own angle when it was placed, so only the middle of its foot counts here.
	const double Slack = Spec.Size.X >= 45.0 ? 4.0 : 12.0;
	const FVector Half(Spec.Size.X - Slack, Spec.Size.Y - Slack, (Spec.Size.Z - Lift) * 0.5);
	return !GetWorld()->OverlapAnyTestByObjectType(Actor->GetActorLocation() + FVector(0.0, 0.0, Lift + Half.Z), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeBox(Half), FCollisionQueryParams(SCENE_QUERY_STAT(DNISettle), false, Actor));
}

void UDNIBuildSubsystem::SettleAfterLoad(APawn* Player)
{
	int32 Moved = 0;
	// Floors first, so that whatever stood on a lost one is found without its floor in the second round.
	for (const bool bDecks : { true, false })
	{
		TArray<AActor*> Lost;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (!It->HasAnyFlags(RF_Transient) && FindSpec(ItemFor(*It)) && It->IsA<ADNIFoundation>() == bDecks && !StillStands(*It))
			{
				Lost.Add(*It);
			}
		}
		for (AActor* Actor : Lost)
		{
			TArray<FDNIStack> Stacks;
			FDNIStack& Self = Stacks.AddDefaulted_GetRef();
			Self.Item = ItemFor(Actor);
			Self.Count = 1;
			ADNIBuildable* Buildable = Cast<ADNIBuildable>(Actor);
			if (Buildable)
			{
				Buildable->GetContents(Stacks);
			}
			UDNIInventoryComponent* Bag = BagOf(Player);
			ADNIProduceLift* Lift = ADNIProduceLift::Get(this);
			if (!Bag && !Lift)
			{
				UE_LOG(LogDNI, Error, TEXT("Build: %s does not fit any more, but there is nowhere to put it; left standing"), *Actor->GetName());
				continue;
			}
			for (const FDNIStack& Stack : Stacks)
			{
				const int32 Left = Stack.Count - (Bag ? Bag->Add(Stack.Item, Stack.Count) : 0);
				if (Left > 0 && Lift)
				{
					Lift->Deliver(Stack.Item, Left);
				}
				else if (Left > 0)
				{
					UE_LOG(LogDNI, Error, TEXT("Build: no room for %d %s"), Left, *Stack.Item.ToString());
				}
			}
			if (Buildable)
			{
				Buildable->ClearContents();
			}
			Actor->Destroy();
			++Moved;
		}
	}
	if (Moved > 0)
	{
		UE_LOG(LogDNI, Display, TEXT("Build: %d things no longer fit the cave and were handed back"), Moved);
		if (ADNIHUD* HUD = ADNIHUD::Get(this))
		{
			HUD->Notify(FText::Format(LOCTEXT("Settled", "The cave has changed. {0} {0}|plural(one=thing,other=things) went back to your bag or the lift"), Moved));
		}
	}
}

#undef LOCTEXT_NAMESPACE
