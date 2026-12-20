#include "Factory/DNIBuildSubsystem.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Core/DNITypes.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIBuildable.h"
#include "Factory/DNIConveyor.h"
#include "Factory/DNIFactorySubsystem.h"
#include "GameFramework/Character.h"
#include "Misc/PackageName.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Player/DNIHUD.h"

#define LOCTEXT_NAMESPACE "DNIBuild"

namespace
{
	constexpr int32 MaxHistory = 100;
	constexpr int32 MaxPathCells = 400;

	/** The build menu, in display order. Items DNIItems does not know (yet) are left out. */
	const FDNIBuildRule Rules[] = {
		{ TEXT("CropBed"), TEXT("Beds"), TEXT("Wood"), true, false },
		{ TEXT("Mirror"), TEXT("Light"), TEXT("Glass"), false, false },
		{ TEXT("MirrorMount"), TEXT("Light"), TEXT("Glass"), false, false },
		{ TEXT("BeamSplitter"), TEXT("Light"), TEXT("Glass"), false, false },
		{ TEXT("Relay"), TEXT("Light"), TEXT("Glass"), false, false },
		{ TEXT("Splitter"), TEXT("Light"), TEXT("Glass"), false, false },
		{ TEXT("Prism"), TEXT("Light"), TEXT("Glass"), false, false },
		{ TEXT("Diffuser"), TEXT("Light"), TEXT("Glass"), false, false },
		{ TEXT("Lens"), TEXT("Light"), TEXT("Glass"), false, false },
		{ TEXT("Conveyor"), TEXT("Belts"), TEXT("Belt"), true, true },
		{ TEXT("BeltMerger"), TEXT("Belts"), TEXT("Belt"), false, false },
		{ TEXT("BeltSplitter"), TEXT("Belts"), TEXT("Belt"), false, false },
		{ TEXT("BeltSorter"), TEXT("Belts"), TEXT("Belt"), false, false },
		{ TEXT("BeltCounter"), TEXT("Belts"), TEXT("Belt"), false, false },
		{ TEXT("BeltTunnelIn"), TEXT("Belts"), TEXT("Belt"), false, false },
		{ TEXT("BeltTunnelOut"), TEXT("Belts"), TEXT("Belt"), false, false },
		{ TEXT("Crate"), TEXT("Belts"), TEXT("Wood"), false, false },
		{ TEXT("SolarGenerator"), TEXT("Power"), TEXT("Machine"), false, false },
		{ TEXT("PowerPylon"), TEXT("Power"), TEXT("Metal"), false, false },
		{ TEXT("Battery"), TEXT("Power"), TEXT("Machine"), false, false },
		{ TEXT("Harvester"), TEXT("Power"), TEXT("Machine"), false, false },
		{ TEXT("Sprinkler"), TEXT("Power"), TEXT("Machine"), false, false },
		{ TEXT("Planter"), TEXT("Power"), TEXT("Machine"), false, false },
		{ TEXT("Scaffold"), TEXT("Structure"), TEXT("Wood"), true, false },
		{ TEXT("Platform"), TEXT("Structure"), TEXT("Wood"), false, false },
		{ TEXT("Stairs"), TEXT("Structure"), TEXT("Wood"), false, false },
		{ TEXT("PathTile"), TEXT("Decor"), TEXT("Stone"), true, false },
		{ TEXT("Rug"), TEXT("Decor"), TEXT("Wood"), true, false },
		{ TEXT("CompostBin"), TEXT("Decor"), TEXT("Wood"), false, false },
		{ TEXT("RainBarrel"), TEXT("Decor"), TEXT("Wood"), false, false },
		{ TEXT("Trellis"), TEXT("Decor"), TEXT("Wood"), true, false },
		{ TEXT("HangingLantern"), TEXT("Decor"), TEXT("Metal"), false, false },
		{ TEXT("BeltLamp"), TEXT("Decor"), TEXT("Metal"), false, false },
		{ TEXT("Signpost"), TEXT("Decor"), TEXT("Wood"), false, false },
		{ TEXT("FarmSign"), TEXT("Decor"), TEXT("Wood"), false, false },
		{ TEXT("CatBed"), TEXT("Decor"), TEXT("Wood"), false, false },
		{ TEXT("SeedRack"), TEXT("Decor"), TEXT("Wood"), false, false },
		{ TEXT("ToolBoard"), TEXT("Decor"), TEXT("Wood"), false, false },
		{ TEXT("Radio"), TEXT("Decor"), TEXT("Metal"), false, false },
		{ TEXT("Kettle"), TEXT("Decor"), TEXT("Metal"), false, false },
		{ TEXT("Armchair"), TEXT("Decor"), TEXT("Wood"), false, false },
		{ TEXT("WallClock"), TEXT("Decor"), TEXT("Wood"), false, false },
		{ TEXT("HerbBundle"), TEXT("Decor"), TEXT("Wood"), false, false },
		{ TEXT("WindowBox"), TEXT("Decor"), TEXT("Wood"), true, false },
		{ TEXT("Bunting"), TEXT("Decor"), TEXT("Wood"), true, false },
		{ TEXT("FestivalTable"), TEXT("Decor"), TEXT("Wood"), false, false },
		{ TEXT("Scarecrow"), TEXT("Decor"), TEXT("Wood"), false, false },
		{ TEXT("WindChimes"), TEXT("Decor"), TEXT("Metal"), false, false },
		{ TEXT("TownBench"), TEXT("Decor"), TEXT("Wood"), false, false },
		{ TEXT("TownPlanter"), TEXT("Decor"), TEXT("Wood"), true, false },
		{ TEXT("TownLampPost"), TEXT("Decor"), TEXT("Metal"), false, false },
		{ TEXT("PicketFence"), TEXT("Decor"), TEXT("Wood"), true, false },
		{ TEXT("VillageMailbox"), TEXT("Decor"), TEXT("Metal"), false, false },
		{ TEXT("Fence"), TEXT("Decor"), TEXT("Wood"), true, false },
		{ TEXT("Lantern"), TEXT("Decor"), TEXT("Metal"), false, false },
		{ TEXT("FlowerPot"), TEXT("Decor"), TEXT("Soil"), false, false },
		{ TEXT("Bench"), TEXT("Decor"), TEXT("Wood"), false, false },
		{ TEXT("Sign"), TEXT("Decor"), TEXT("Wood"), false, false },
	};

	UDNIInventoryComponent* BagOf(const APawn* Player)
	{
		return Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	}

	FName SoundFor(FName Item, const TCHAR* Verb)
	{
		const FDNIBuildRule* Rule = UDNIBuildSubsystem::FindRule(Item);
		return FName(*FString::Printf(TEXT("%s.%s"), Verb, Rule ? *Rule->Sound.ToString() : TEXT("Machine")));
	}
}

UDNIBuildSubsystem* UDNIBuildSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDNIBuildSubsystem>() : nullptr;
}

const FDNIBuildRule* UDNIBuildSubsystem::FindRule(FName Item)
{
	for (const FDNIBuildRule& Rule : Rules)
	{
		if (Rule.Item == Item)
		{
			return &Rule;
		}
	}
	return nullptr;
}

UClass* UDNIBuildSubsystem::ClassFor(FName Item)
{
	static TMap<FName, TWeakObjectPtr<UClass>> Cache;
	if (const TWeakObjectPtr<UClass>* Found = Cache.Find(Item); Found && Found->IsValid())
	{
		return Found->Get();
	}
	const FDNIItemDef* Def = DNIItems::Find(Item);
	UClass* Class = Def && Def->ActorClass ? LoadClass<AActor>(nullptr, Def->ActorClass, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	if (!Class)
	{
		// Decor whose plain name is taken elsewhere in the game (DNILantern is the lighting rig's) lives under DNIDecor<Id>.
		Class = FindObject<UClass>(nullptr, *FString::Printf(TEXT("/Script/DNI.DNIDecor%s"), *Item.ToString()));
	}
	if (!Class && FindRule(Item))
	{
		// New belt pieces before their item lands in DNIItems: /Script/DNI.DNI<Id>.
		Class = FindObject<UClass>(nullptr, *FString::Printf(TEXT("/Script/DNI.DNI%s"), *Item.ToString()));
	}
	if (Class)
	{
		Cache.Add(Item, Class);
	}
	return Class;
}

FDNIFootprint UDNIBuildSubsystem::FootprintOf(UClass* Class)
{
	const ADNIBuildable* Default = Class ? Cast<ADNIBuildable>(Class->GetDefaultObject()) : nullptr;
	if (Default)
	{
		return Default->GetFootprint();
	}
	FDNIFootprint Other;
	Other.Size = FIntVector(1, 1, 2);      // optics before they move to the base: a stand two levels tall
	return Other;
}

FName UDNIBuildSubsystem::ItemFor(const AActor* Actor)
{
	if (!Actor || Actor->ActorHasTag(TEXT("DNIGhost")))
	{
		return NAME_None;
	}
	if (Actor->IsA<ADNIBeltRamp>())
	{
		return DNIItems::Conveyor;
	}
	static const TMap<FName, FName> ByClass = []
	{
		TMap<FName, FName> Map;
		for (const FDNIItemDef& Def : DNIItems::All())
		{
			if (Def.Kind == EDNIItemKind::Buildable && Def.ActorClass)
			{
				Map.Add(FName(*FPackageName::ObjectPathToObjectName(FString(Def.ActorClass))), Def.Id);
				Map.Add(FName(*(TEXT("DNIDecor") + Def.Id.ToString())), Def.Id);
			}
		}
		return Map;
	}();
	for (const UClass* Class = Actor->GetClass(); Class; Class = Class->GetSuperClass())
	{
		if (const FName* Item = ByClass.Find(Class->GetFName()))
		{
			return *Item;
		}
	}
	return NAME_None;
}

// ---------------------------------------------------------------- where

bool UDNIBuildSubsystem::IsSomeoneThere(const TArray<FIntVector>& Cells, FText& Why) const
{
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		const UCapsuleComponent* Capsule = It->GetCapsuleComponent();
		const double Radius = Capsule->GetScaledCapsuleRadius() - 4.0;
		const double Half = Capsule->GetScaledCapsuleHalfHeight();
		const FVector At = It->GetActorLocation();
		for (const FIntVector& Spot : Cells)
		{
			const FVector Low = DNIGrid::Floor(Spot) - FVector(DNIGrid::Cell * 0.5, DNIGrid::Cell * 0.5, 0.0);
			const bool bX = At.X + Radius > Low.X && At.X - Radius < Low.X + DNIGrid::Cell;
			const bool bY = At.Y + Radius > Low.Y && At.Y - Radius < Low.Y + DNIGrid::Cell;
			const bool bZ = At.Z + Half > Low.Z + 2.0 && At.Z - Half < Low.Z + DNIGrid::Level - 2.0;
			if (bX && bY && bZ)
			{
				Why = It->IsPlayerControlled() ? LOCTEXT("You", "You are standing there") : LOCTEXT("Someone", "Somebody is standing there");
				return true;
			}
		}
	}
	return false;
}

bool UDNIBuildSubsystem::IsRockThere(const TArray<FIntVector>& Cells) const
{
	// The mask is the truth; this only catches rock or fixtures that poke into the buildable floor.
	FBox Space(ForceInit);
	for (const FIntVector& At : Cells)
	{
		const FVector Floor = DNIGrid::Floor(At);
		Space += Floor + FVector(-DNIGrid::Cell * 0.5 + 6.0, -DNIGrid::Cell * 0.5 + 6.0, 8.0);
		Space += Floor + FVector(DNIGrid::Cell * 0.5 - 6.0, DNIGrid::Cell * 0.5 - 6.0, DNIGrid::Level - 4.0);
	}
	if (!Space.IsValid)
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIBuildRock), false);
	return GetWorld()->OverlapAnyTestByObjectType(Space.GetCenter(), FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeBox(Space.GetExtent()), Params);
}

FDNIPlacement UDNIBuildSubsystem::Evaluate(FName Item, UClass* Class, const FIntVector& Anchor, int32 Rot, const APawn* Player) const
{
	FDNIPlacement Result;
	Result.Item = Item;
	Result.Class = Class ? Class : ClassFor(Item);
	Result.Anchor = Anchor;
	Result.Rot = ((Rot % 4) + 4) % 4;
	Result.Units = Result.Class && Result.Class->IsChildOf(ADNIBeltRamp::StaticClass()) ? 2 : 1;
	if (!Result.Class)
	{
		Result.Note = LOCTEXT("NoClass", "Not built yet");
		return Result;
	}
	const FDNIFootprint Footprint = FootprintOf(Result.Class);
	const FVector Origin = UDNIGridSubsystem::OriginFor(Footprint, Anchor, Result.Rot);
	Result.Transform = FTransform(FRotator(0.0, DNIGrid::YawOf(Result.Rot), 0.0), Origin);
	Result.bVisible = true;

	const UDNIGridSubsystem* Grid = UDNIGridSubsystem::Get(this);
	if (!Grid || !Grid->Fits(Footprint, Origin, Result.Rot, nullptr, Result.Note))
	{
		return Result;
	}
	const TArray<FIntVector> Cells = UDNIGridSubsystem::CellsOf(Footprint, Origin, Result.Rot);
	if (IsSomeoneThere(Cells, Result.Note))
	{
		return Result;
	}
	if (IsRockThere(Cells))
	{
		Result.Note = LOCTEXT("Rock", "Rock in the way");
		return Result;
	}
	Result.bValid = true;
	return Result;
}

void UDNIBuildSubsystem::Price(FDNIBuildPlan& Plan, const APawn* Player) const
{
	const UDNIInventoryComponent* Bag = BagOf(Player);
	const UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>();
	int32 Money = Farm ? Farm->GetMoney() : 0;
	TMap<FName, int32> Stock;
	Plan.Cost = 0;
	Plan.CostAll = 0;
	Plan.NumValid = 0;
	Plan.NumAffordable = 0;
	for (FDNIPlacement& Piece : Plan.Pieces)
	{
		const FDNIBuildOffer Offer = GetOffer(Piece.Item, Player);
		int32& Have = Stock.FindOrAdd(Piece.Item, Bag ? Bag->CountOf(Piece.Item) : 0);
		Piece.bFromBag = Have >= Piece.Units;
		Piece.Cost = Piece.bFromBag ? 0 : Offer.Price * Piece.Units;
		Piece.bAffordable = Offer.State != EDNIOffer::Locked && (Piece.bFromBag || Piece.Cost <= Money);
		if (!Piece.bValid)
		{
			continue;
		}
		++Plan.NumValid;
		Plan.CostAll += Piece.Cost;
		if (!Piece.bAffordable)
		{
			if (Piece.Note.IsEmpty())
			{
				Piece.Note = Offer.State == EDNIOffer::Locked ? Offer.Why : LOCTEXT("Money", "Not enough coins");
			}
			continue;
		}
		++Plan.NumAffordable;
		Plan.Cost += Piece.Cost;
		if (Piece.bFromBag)
		{
			Have -= Piece.Units;
		}
		else
		{
			Money -= Piece.Cost;
		}
	}
	// The plan's note is the first thing worth saying.
	Plan.Note = FText::GetEmpty();
	for (const FDNIPlacement& Piece : Plan.Pieces)
	{
		if (!Piece.Note.IsEmpty() && (!Piece.bValid || !Piece.bAffordable))
		{
			Plan.Note = Piece.Note;
			break;
		}
	}
}

FDNIBuildPlan UDNIBuildSubsystem::PlanLine(FName Item, const FIntVector& Start, const FIntVector& End, int32 Rot, const APawn* Player) const
{
	FDNIBuildPlan Plan;
	UClass* Class = ClassFor(Item);
	const FIntPoint Delta(End.X - Start.X, End.Y - Start.Y);
	const bool bAlongX = FMath::Abs(Delta.X) >= FMath::Abs(Delta.Y);
	const int32 Length = FMath::Min(bAlongX ? FMath::Abs(Delta.X) : FMath::Abs(Delta.Y), MaxPathCells - 1);
	const FIntPoint Step = bAlongX ? FIntPoint(FMath::Sign(Delta.X), 0) : FIntPoint(0, FMath::Sign(Delta.Y));
	// Multi-cell things step by their own size, so a row of platforms lies edge to edge.
	const FDNIFootprint Footprint = FootprintOf(Class);
	const FIntPoint Size = (Rot % 2 == 0) ? FIntPoint(Footprint.Size.X, Footprint.Size.Y) : FIntPoint(Footprint.Size.Y, Footprint.Size.X);
	const int32 Stride = FMath::Max(1, bAlongX ? Size.X : Size.Y);
	for (int32 i = 0; i <= Length; i += Stride)
	{
		Plan.Pieces.Add(Evaluate(Item, Class, FIntVector(Start.X + Step.X * i, Start.Y + Step.Y * i, Start.Z), Rot, Player));
	}
	Price(Plan, Player);
	return Plan;
}

FDNIBuildPlan UDNIBuildSubsystem::PlanBelt(const FIntVector& Start, const FIntPoint& End, int32 TargetLevel, int32 FirstAxis, int32 Rot, const APawn* Player) const
{
	FDNIBuildPlan Plan;
	TargetLevel = FMath::Clamp(TargetLevel, 0, DNIGrid::MaxLevel - 1);

	// The cells in order and the way each one runs.
	TArray<FIntPoint> Cells;
	TArray<int32> Dirs;
	const FIntPoint From(Start.X, Start.Y);
	const FIntPoint Corner = FirstAxis == 1 ? FIntPoint(From.X, End.Y) : FIntPoint(End.X, From.Y);
	const auto Walk = [&](const FIntPoint& A, const FIntPoint& B)
	{
		const FIntPoint D(FMath::Sign(B.X - A.X), FMath::Sign(B.Y - A.Y));
		const int32 Dir = D.X > 0 ? 0 : D.Y > 0 ? 1 : D.X < 0 ? 2 : 3;
		for (FIntPoint P = A; P != B && Cells.Num() < MaxPathCells; P += D)
		{
			if (!Dirs.IsEmpty() && Cells.Last() == P)
			{
				Dirs.Last() = Dir;      // the corner cell turns towards the second leg
				continue;
			}
			Cells.Add(P);
			Dirs.Add(Dir);
		}
	};
	Walk(From, Corner);
	if (Cells.IsEmpty())
	{
		Cells.Add(From);
		Dirs.Add(Rot);
	}
	Walk(Cells.Last() == Corner ? Corner : Corner, End);
	if (Cells.Last() != End)
	{
		Cells.Add(End);
		const int32 LastDir = Dirs.Last();
		Dirs.Add(LastDir);
	}
	if (Cells.Num() == 1)
	{
		Dirs[0] = Rot;
	}

	// Ramps: climbing at the start, coming down at the end. A ramp takes two cells running the same way.
	const int32 Climb = TargetLevel - Start.Z;
	TArray<int32> Kind;      // 0 belt, 1 first cell of a ramp up, -1 first cell of a ramp down, 2 second cell of a ramp
	Kind.Init(0, Cells.Num());
	int32 Needed = FMath::Abs(Climb);
	if (Climb > 0)
	{
		for (int32 i = 0; i + 1 < Cells.Num() && Needed > 0;)
		{
			// A ramp only takes fruit straight from behind: never on a corner cell (VALLEY self-test, 20 Dec: a ramp on the turn jammed
			// every tomato at its foot).
			if (Dirs[i] == Dirs[i + 1] && (i == 0 || Dirs[i - 1] == Dirs[i]))
			{
				Kind[i] = 1;
				Kind[i + 1] = 2;
				--Needed;
				i += 2;
			}
			else
			{
				++i;
			}
		}
	}
	else if (Climb < 0)
	{
		for (int32 i = Cells.Num() - 2; i >= 0 && Needed > 0;)
		{
			if (Dirs[i] == Dirs[i + 1] && Kind[i + 1] == 0 && (i == 0 || Dirs[i - 1] == Dirs[i]))
			{
				Kind[i] = -1;
				Kind[i + 1] = 2;
				--Needed;
				i -= 2;
			}
			else
			{
				--i;
			}
		}
	}

	int32 Level = Start.Z;
	for (int32 i = 0; i < Cells.Num(); ++i)
	{
		if (Kind[i] == 2)
		{
			continue;
		}
		const FIntPoint& At = Cells[i];
		if (Kind[i] == 1)
		{
			Plan.Pieces.Add(Evaluate(DNIItems::Conveyor, ADNIBeltRamp::StaticClass(), FIntVector(At.X, At.Y, Level), Dirs[i], Player));
			++Level;
		}
		else if (Kind[i] == -1)
		{
			--Level;
			Plan.Pieces.Add(Evaluate(DNIItems::Conveyor, ADNIBeltRampDown::StaticClass(), FIntVector(At.X, At.Y, Level), Dirs[i], Player));
		}
		else
		{
			Plan.Pieces.Add(Evaluate(DNIItems::Conveyor, ADNIConveyor::StaticClass(), FIntVector(At.X, At.Y, Level), Dirs[i], Player));
		}
	}
	Price(Plan, Player);
	if (Needed > 0 && Plan.Note.IsEmpty())
	{
		Plan.Note = LOCTEXT("Short", "Too short to change level: a ramp needs 2 straight cells per level");
	}
	return Plan;
}

// ---------------------------------------------------------------- blueprints

namespace
{
	/** The footprint as a whole box, so its first cell is the anchor Evaluate wants (a ramp's Only list starts elsewhere). */
	FDNIFootprint WholeBox(FDNIFootprint Footprint)
	{
		Footprint.Only.Reset();
		return Footprint;
	}
}

FDNIBlueprint UDNIBuildSubsystem::CopyArea(const FIntPoint& A, const FIntPoint& B, TArray<AActor*>* OutActors) const
{
	FDNIBlueprint Blueprint;
	const UDNIGridSubsystem* Grid = UDNIGridSubsystem::Get(this);
	if (!Grid)
	{
		return Blueprint;
	}
	const FIntPoint Low(FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y));
	const FIntPoint High(FMath::Min(FMath::Max(A.X, B.X), Low.X + MaxBlueprintSide - 1), FMath::Min(FMath::Max(A.Y, B.Y), Low.Y + MaxBlueprintSide - 1));
	Blueprint.Size = FIntPoint(High.X - Low.X + 1, High.Y - Low.Y + 1);
	const auto Inside = [&](const FIntVector& At) { return At.X >= Low.X && At.X <= High.X && At.Y >= Low.Y && At.Y <= High.Y; };

	TSet<const AActor*> Seen;
	TArray<const ADNIBuildable*> Found;
	int32 BaseLevel = DNIGrid::MaxLevel;
	for (int32 Z = 0; Z <= DNIGrid::MaxLevel; ++Z)
	{
		for (int32 X = Low.X; X <= High.X; ++X)
		{
			for (int32 Y = Low.Y; Y <= High.Y; ++Y)
			{
				const ADNIBuildable* Buildable = Cast<ADNIBuildable>(Grid->GetAt(FIntVector(X, Y, Z)));
				if (!Buildable || Seen.Contains(Buildable))
				{
					continue;
				}
				Seen.Add(Buildable);
				const FName Item = ItemFor(Buildable);
				if (Buildable->IsGhost() || Item.IsNone() || !FindRule(Item))
				{
					continue;      // the sell chute, the lift, beds' own pieces: not the player's to copy
				}
				bool bWhole = true;
				for (const FIntVector& At : Buildable->GetCells())
				{
					bWhole &= Inside(At);
				}
				if (bWhole && Found.Num() < MaxBlueprintPieces)
				{
					Found.Add(Buildable);
					BaseLevel = FMath::Min(BaseLevel, Buildable->GetLevel());
				}
			}
		}
	}
	// Pivot: the cell corner nearest the middle, on the lowest level used.
	const FVector Pivot((Low.X + Blueprint.Size.X / 2) * DNIGrid::Cell, (Low.Y + Blueprint.Size.Y / 2) * DNIGrid::Cell, DNIGrid::LevelZ(FIntVector(Low.X + Blueprint.Size.X / 2, Low.Y + Blueprint.Size.Y / 2, BaseLevel)));
	for (const ADNIBuildable* Buildable : Found)
	{
		FDNIBlueprintPiece& Piece = Blueprint.Pieces.AddDefaulted_GetRef();
		Piece.Item = ItemFor(Buildable);
		Piece.Class = Buildable->GetClass();
		Piece.Offset = Buildable->GetActorLocation() - Pivot;
		Piece.Rot = Buildable->GetRot();
		if (OutActors)
		{
			OutActors->Add(const_cast<ADNIBuildable*>(Buildable));
		}
	}
	// Lowest first, so decks go in before what stands on them.
	Blueprint.Pieces.StableSort([](const FDNIBlueprintPiece& L, const FDNIBlueprintPiece& R) { return L.Offset.Z < R.Offset.Z; });
	return Blueprint;
}

FDNIBuildPlan UDNIBuildSubsystem::PlanBlueprint(const FDNIBlueprint& Blueprint, const FIntVector& At, int32 Turn, const APawn* Player) const
{
	FDNIBuildPlan Plan;
	Turn = ((Turn % 4) + 4) % 4;
	const FVector Pivot(At.X * DNIGrid::Cell, At.Y * DNIGrid::Cell, DNIGrid::LevelZ(At));
	for (const FDNIBlueprintPiece& Piece : Blueprint.Pieces)
	{
		// A quarter turn takes +X to +Y, like Rot.
		FVector Offset = Piece.Offset;
		for (int32 i = 0; i < Turn; ++i)
		{
			Offset = FVector(-Offset.Y, Offset.X, Offset.Z);
		}
		const int32 Rot = (Piece.Rot + Turn) % 4;
		const FVector Origin = Pivot + Offset;
		const TArray<FIntVector> Cells = UDNIGridSubsystem::CellsOf(WholeBox(FootprintOf(Piece.Class)), Origin, Rot);
		if (Cells.IsEmpty())
		{
			continue;
		}
		Plan.Pieces.Add(Evaluate(Piece.Item, Piece.Class, Cells[0], Rot, Player));
	}
	Price(Plan, Player);
	if (Plan.Note.IsEmpty() && Plan.NumAffordable < Plan.Pieces.Num())
	{
		Plan.Note = LOCTEXT("BlueprintPart", "Not all of it fits here");
	}
	return Plan;
}


// ---------------------------------------------------------------- what it costs

FDNIBuildOffer UDNIBuildSubsystem::GetOffer(FName Item, const APawn* Player) const
{
	FDNIBuildOffer Offer;
	Offer.Item = Item;
	Offer.State = EDNIOffer::Locked;
	Offer.Icon = FName(*FString::Printf(TEXT("T_Icon_%s"), *Item.ToString()));
	if (Item.ToString().StartsWith(TEXT("BeltTunnel")))
	{
		Offer.Icon = TEXT("T_Icon_BeltTunnel");      // FACTORYART drew the pair as one icon
	}
	if (const FDNIBuildRule* Rule = FindRule(Item))
	{
		Offer.Category = Rule->Category;
	}
	const FDNIItemDef* Def = DNIItems::Find(Item);
	const UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>();
	const UDNIInventoryComponent* Bag = BagOf(Player);
	if (!Def || !Farm)
	{
		return Offer;
	}
	Offer.Name = Def->Name;
	Offer.Blurb = Def->Blurb;
	Offer.InBag = Bag ? Bag->CountOf(Item) : 0;
	Offer.Price = Def->Price;
	if (Offer.InBag > 0)
	{
		Offer.State = EDNIOffer::Ready;      // what is already owned can always be put down
	}
	else if (!ClassFor(Item))
	{
		Offer.Why = LOCTEXT("Soon", "Coming soon");
	}
	else if (!Farm->IsForSale(*Def))
	{
		Offer.Why = LOCTEXT("NotYet", "Not unlocked yet");
	}
	else if (Farm->GetMoney() < Def->Price)
	{
		Offer.State = EDNIOffer::TooExpensive;
		Offer.Why = FText::Format(LOCTEXT("ShortBy", "{0} short"), Def->Price - Farm->GetMoney());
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
	TArray<FName> Order;
	for (const FDNIBuildRule& Rule : Rules)
	{
		Order.AddUnique(Rule.Category);
	}
	for (const FName& Category : Order)
	{
		for (const FDNIBuildRule& Rule : Rules)
		{
			if (Rule.Category == Category && DNIItems::Find(Rule.Item) && DNIItems::IsReleased(Rule.Item))
			{
				Offers.Add(GetOffer(Rule.Item, Player));
			}
		}
	}
	return Offers;
}

// ---------------------------------------------------------------- building

TArray<AActor*> UDNIBuildSubsystem::Build(const FDNIBuildPlan& InPlan, APawn* Player)
{
	TArray<AActor*> Made;
	UDNIInventoryComponent* Bag = BagOf(Player);
	UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>();
	if (!Bag || !Farm)
	{
		return Made;
	}
	// The world may have moved since the ghost was drawn: check each piece again, in order.
	FDNIBuildPlan Plan = InPlan;
	for (FDNIPlacement& Piece : Plan.Pieces)
	{
		if (Piece.bValid)
		{
			const FDNIPlacement Again = Evaluate(Piece.Item, Piece.Class, Piece.Anchor, Piece.Rot, Player);
			Piece.bValid = Again.bValid;
		}
	}
	Price(Plan, Player);

	FStep Step;
	int32 Index = 0;
	for (const FDNIPlacement& Piece : Plan.Pieces)
	{
		++Index;
		if (!Piece.bValid || !Piece.bAffordable || !Piece.Class)
		{
			continue;
		}
		// A piece earlier in this plan may have taken the cells.
		FText Why;
		const FDNIFootprint Footprint = FootprintOf(Piece.Class);
		const UDNIGridSubsystem* Grid = UDNIGridSubsystem::Get(this);
		if (!Grid || !Grid->Fits(Footprint, Piece.Transform.GetLocation(), Piece.Rot, nullptr, Why))
		{
			continue;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Actor = GetWorld()->SpawnActor<AActor>(Piece.Class, Piece.Transform, Params);
		if (!Actor)
		{
			continue;
		}
		// Taken only now that it stands, and exactly once: from the bag or from the purse, never both and never neither.
		if (Piece.bFromBag ? !Bag->Remove(Piece.Item, Piece.Units) : !Farm->Spend(Piece.Cost))
		{
			Actor->Destroy();
			continue;
		}
		if (ADNIBuildable* Buildable = Cast<ADNIBuildable>(Actor))
		{
			Buildable->SetPaid(Piece.bFromBag ? 0 : Piece.Cost, Piece.bFromBag ? Piece.Units : 0);
			Buildable->OnPlaced(Player);
		}
		Step.Actors.Add(Actor);
		Made.Add(Actor);
		Farm->Count(FName(*FString::Printf(TEXT("Placed.%s"), *Piece.Item.ToString())));
		if (Piece.Item == DNIItems::MirrorMount || Piece.Item == FName(TEXT("Mirror")))
		{
			Farm->Reach(DNIMilestones::MountPlaced);
		}
		// One sound for a lone piece; a drag ticks along its length.
		const FVector At = Piece.Transform.GetLocation();
		if (Plan.Pieces.Num() == 1)
		{
			DNIFactoryArt::Play(this, SoundFor(Piece.Item, TEXT("Place")), At);
		}
		else
		{
			DNIFactoryArt::Play(this, Index == Plan.Pieces.Num() ? SoundFor(Piece.Item, TEXT("Place")) : FName(TEXT("Build.Tick")), At, 1.f, 1.f + 0.02f * FMath::Min(Index, 20));
		}
		OnBuilt.Broadcast(Piece.Item, Actor);
	}
	if (!Step.Actors.IsEmpty())
	{
		History.Add(MoveTemp(Step));
		if (History.Num() > MaxHistory)
		{
			History.RemoveAt(0);
		}
		if (UDNIFactorySubsystem* Factory = GetWorld()->GetSubsystem<UDNIFactorySubsystem>())
		{
			Factory->MarkDirty();
		}
	}
	return Made;
}

AActor* UDNIBuildSubsystem::Place(const FDNIPlacement& Where, APawn* Player)
{
	FDNIBuildPlan Plan;
	Plan.Pieces.Add(Where);
	Price(Plan, Player);
	const TArray<AActor*> Made = Build(Plan, Player);
	return Made.IsEmpty() ? nullptr : Made[0];
}

// ---------------------------------------------------------------- taking back

bool UDNIBuildSubsystem::FitsInventory(const AActor* Actor, const APawn* Player, bool bWithItem, TArray<FDNIStack>& Out, FText& Why) const
{
	const UDNIInventoryComponent* Bag = BagOf(Player);
	if (!Bag || !Actor)
	{
		return false;
	}
	const ADNIBuildable* Buildable = Cast<ADNIBuildable>(Actor);
	if (Buildable && !Buildable->CanPickUp(Why))
	{
		return false;
	}
	if (bWithItem && Buildable && Buildable->GetBagUnits() > 0)
	{
		FDNIStack Self;
		Self.Item = ItemFor(Actor);
		Self.Count = Buildable->GetBagUnits();
		Out.Add(Self);
	}
	else if (bWithItem && !Buildable)
	{
		FDNIStack Self;
		Self.Item = ItemFor(Actor);
		Self.Count = 1;
		Out.Add(Self);
	}
	if (Buildable)
	{
		Buildable->GetContents(Out);
	}
	// Everything has to fit together, not one kind at a time.
	TMap<FName, int32> Need;
	for (const FDNIStack& Stack : Out)
	{
		if (!Stack.IsEmpty())
		{
			Need.FindOrAdd(Stack.Item) += Stack.Count;
		}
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
	if (!FitsInventory(Actor, Player, true, Stacks, Why))
	{
		return Why;
	}
	const ADNIBuildable* Buildable = Cast<ADNIBuildable>(Actor);
	return Buildable && Buildable->GetPaid() > 0 ? FText::Format(LOCTEXT("PickUpPaid", "Pick up (+{0} coins)"), Buildable->GetPaid()) : LOCTEXT("PickUp", "Pick up");
}

bool UDNIBuildSubsystem::PickUp(AActor* Actor, APawn* Player)
{
	if (!TakeBack(Actor, Player))
	{
		return false;
	}
	// Picked up by hand: it leaves the undo list, so Z never refunds it twice.
	for (FStep& Step : History)
	{
		Step.Actors.RemoveAll([](const TWeakObjectPtr<AActor>& Entry) { return !Entry.IsValid() || Entry->IsActorBeingDestroyed(); });
	}
	History.RemoveAll([](const FStep& Step) { return Step.Actors.IsEmpty(); });
	return true;
}

bool UDNIBuildSubsystem::TakeBack(AActor* Actor, APawn* Player)
{
	if (!IsValid(Actor) || Actor->IsActorBeingDestroyed())
	{
		return false;
	}
	TArray<FDNIStack> Stacks;
	FText Why;
	const FName Item = ItemFor(Actor);
	if (!FitsInventory(Actor, Player, true, Stacks, Why))
	{
		DNIFactoryArt::Play(this, TEXT("Build.Deny"), Actor->GetActorLocation());
		if (ADNIHUD* HUD = ADNIHUD::Get(this))
		{
			HUD->Notify(Why);
		}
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
		if (Buildable->GetPaid() > 0)
		{
			if (UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>())
			{
				Farm->AddMoney(Buildable->GetPaid());
			}
		}
		Buildable->ClearContents();
	}
	DNIFactoryArt::Play(this, SoundFor(Item, TEXT("PickUp")), Actor->GetActorLocation());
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
	return History.ContainsByPredicate([](const FStep& Step)
	{
		return Step.Actors.ContainsByPredicate([](const TWeakObjectPtr<AActor>& Entry) { return Entry.IsValid(); });
	});
}

bool UDNIBuildSubsystem::UndoLast(APawn* Player)
{
	while (!History.IsEmpty())
	{
		FStep& Step = History.Last();
		Step.Actors.RemoveAll([](const TWeakObjectPtr<AActor>& Entry) { return !Entry.IsValid() || Entry->IsActorBeingDestroyed(); });
		if (Step.Actors.IsEmpty())
		{
			History.Pop();
			continue;
		}
		// Newest first, so a deck comes back after what stands on it.
		bool bAny = false;
		for (int32 i = Step.Actors.Num() - 1; i >= 0; --i)
		{
			if (TakeBack(Step.Actors[i].Get(), Player))
			{
				bAny = true;
				Step.Actors.RemoveAt(i);
			}
		}
		if (Step.Actors.IsEmpty())
		{
			History.Pop();
		}
		if (bAny)
		{
			DNIFactoryArt::Play(this, TEXT("Build.Undo"), Player ? Player->GetActorLocation() : FVector::ZeroVector);
		}
		return bAny;
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
