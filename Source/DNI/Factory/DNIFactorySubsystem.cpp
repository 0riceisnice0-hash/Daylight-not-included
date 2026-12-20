#include "Factory/DNIFactorySubsystem.h"
#include "Story/DNIValley.h"
#include "Save/DNISaveFormat.h"

#include "Core/DNILayout3.h"
#include "Core/DNITypes.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIBeltItems.h"
#include "Factory/DNIConveyor.h"
#include "Factory/DNIGrid.h"
#include "Factory/DNISellChute.h"
#include "HAL/PlatformTime.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

namespace
{
	constexpr float MaxStep = 0.05f;
	/** Where the first item waits when there is nowhere to go, measured back from the end of a belt. */
	constexpr double StopShort = 9.0;

	int32 PositiveMod(int32 A, int32 B)
	{
		return ((A % B) + B) % B;
	}
}

bool UDNIFactorySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UDNIFactorySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDNIFactorySubsystem, STATGROUP_Tickables);
}

void UDNIFactorySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// The chute belongs on the home zone's edge. If the level does not have one yet, it gets one at WORLD's anchor.
	// VALLEY: UDNIValleyFarm puts it at the market instead.
	if (!DNIValley::IsValley(&InWorld) && !ADNISellChute::Get(&InWorld))
	{
		const FIntPoint Cell = DNIHollow::SellChuteCell + DNIHollow::SellChuteDir;
		const FVector At = DNIGrid::Floor(FIntVector(Cell.X, Cell.Y, 0));
		const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(static_cast<double>(DNIHollow::SellChuteDir.Y), static_cast<double>(DNIHollow::SellChuteDir.X)));
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		InWorld.SpawnActor<ADNISellChute>(ADNISellChute::StaticClass(), FTransform(FRotator(0.0, Yaw, 0.0), At), Params);
	}
}

void UDNIFactorySubsystem::Deinitialize()
{
	Pieces.Reset();
	Supports.Reset();
	Items = nullptr;
	Super::Deinitialize();
}

void UDNIFactorySubsystem::Add(AActor* Machine)
{
	if (ADNIBeltPiece* Piece = Cast<ADNIBeltPiece>(Machine))
	{
		// While a save loads, thousands arrive at once and none twice: skip the linear duplicate check.
		if (DNISaveFormat::IsLoading())
		{
			Pieces.Add(Piece);
		}
		else
		{
			Pieces.AddUnique(Piece);
		}
	}
	MarkDirty();
}

void UDNIFactorySubsystem::Remove(AActor* Machine)
{
	Pieces.RemoveAll([Machine](const TWeakObjectPtr<ADNIBeltPiece>& Entry) { return !Entry.IsValid() || Entry.Get() == Machine; });
	MarkDirty();
}

ADNIBeltPiece* UDNIFactorySubsystem::FindPiece(const FIntVector& Cell) const
{
	const UDNIGridSubsystem* Grid = UDNIGridSubsystem::Get(this);
	ADNIBeltPiece* Piece = Grid ? Grid->FindAt<ADNIBeltPiece>(Cell) : nullptr;
	return Piece && !Piece->IsGhost() ? Piece : nullptr;
}

ADNIConveyor* UDNIFactorySubsystem::FindBelt(const FIntVector& Cell) const
{
	return Cast<ADNIConveyor>(FindPiece(Cell));
}

ADNIConveyor* UDNIFactorySubsystem::FindBelt(const FIntPoint& Cell) const
{
	return FindBelt(FIntVector(Cell.X, Cell.Y, 0));
}

int32 UDNIFactorySubsystem::CountOnBelts(FName Item) const
{
	int32 Total = 0;
	for (const TWeakObjectPtr<ADNIBeltPiece>& Entry : Pieces)
	{
		if (const ADNIBeltPiece* Piece = Entry.Get())
		{
			for (const FDNIBeltItem& On : Piece->Items)
			{
				Total += On.Item == Item;
			}
		}
	}
	return Total;
}

int32 UDNIFactorySubsystem::NumItems() const
{
	int32 Total = 0;
	for (const TWeakObjectPtr<ADNIBeltPiece>& Entry : Pieces)
	{
		Total += Entry.IsValid() ? Entry->Items.Num() : 0;
	}
	return Total;
}

ADNIBeltItems* UDNIFactorySubsystem::GetItems()
{
	if (!IsValid(Items) && GetWorld() && !GetWorld()->bIsTearingDown)
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		Items = GetWorld()->SpawnActor<ADNIBeltItems>(Params);
	}
	return Items;
}

// ---------------------------------------------------------------- who feeds whom

void UDNIFactorySubsystem::Rebuild()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(DNI_FactoryRebuild);
	bDirty = false;
	Pieces.RemoveAll([](const TWeakObjectPtr<ADNIBeltPiece>& Entry) { return !Entry.IsValid() || Entry->IsActorBeingDestroyed(); });
	const UDNIGridSubsystem* Grid = UDNIGridSubsystem::Get(this);
	if (!Grid)
	{
		return;
	}

	TMap<const ADNIBeltPiece*, uint8> Fed;
	TArray<FDNIBeltPort> Ports;
	TArray<FDNIBeltPort> Inputs;
	for (const TWeakObjectPtr<ADNIBeltPiece>& Entry : Pieces)
	{
		ADNIBeltPiece* Piece = Entry.Get();
		Piece->Next.Reset();
		Ports.Reset();
		Piece->GetOutputs(Ports);
		for (int32 PortIndex = 0; PortIndex < Ports.Num(); ++PortIndex)
		{
			const FDNIBeltPort& Out = Ports[PortIndex];
			const FIntVector Target = DNIGrid::Offset(Out.Cell, Out.Dir);
			ADNIBeltPiece* Other = Grid->FindAt<ADNIBeltPiece>(Target);
			if (!Other || Other == Piece || Other->IsGhost())
			{
				continue;
			}
			Inputs.Reset();
			Other->GetInputs(Inputs);
			for (const FDNIBeltPort& In : Inputs)
			{
				if (In.Cell == Target && In.Dir == Out.Dir)
				{
					ADNIBeltPiece::FLink& Link = Piece->Next.AddDefaulted_GetRef();
					Link.Piece = Other;
					Link.From = In.From;
					Link.Overshoot = Piece->ExitInset();
					Link.Port = static_cast<int8>(PortIndex);
					Fed.FindOrAdd(Other) |= In.From == 0 ? 1 : In.From < 0 ? 2 : 4;
					break;
				}
			}
		}
	}

	// Steps from each piece to the end of its line, every piece worked out once. Ends of lines move first,
	// so a queue closes up without gaps opening between pieces.
	TMap<const ADNIBeltPiece*, int32> Depth;
	Depth.Reserve(Pieces.Num());
	TArray<const ADNIBeltPiece*> Chain;
	for (const TWeakObjectPtr<ADNIBeltPiece>& Entry : Pieces)
	{
		ADNIBeltPiece* Piece = Entry.Get();
		Piece->SetFed(Fed.FindRef(Piece));
		Chain.Reset();
		const ADNIBeltPiece* At = Piece;
		while (At && !Depth.Contains(At))
		{
			Depth.Add(At, 0);      // also marks it, so a ring stops where it was entered
			Chain.Add(At);
			At = At->Next.IsEmpty() ? nullptr : At->Next[0].Piece.Get();
		}
		int32 Steps = At ? Depth[At] + 1 : 0;
		for (int32 i = Chain.Num() - 1; i >= 0; --i)
		{
			Depth[Chain[i]] = Steps++;
		}
	}
	Pieces.StableSort([&Depth](const TWeakObjectPtr<ADNIBeltPiece>& A, const TWeakObjectPtr<ADNIBeltPiece>& B) { return Depth.FindRef(A.Get()) < Depth.FindRef(B.Get()); });

	// Supports: every third cell of a raised run, and at every turn, end, ramp, merger and splitter.
	Supports.Reset();
	TArray<TPair<FIntVector, double>> Points;
	for (const TWeakObjectPtr<ADNIBeltPiece>& Entry : Pieces)
	{
		const ADNIBeltPiece* Piece = Entry.Get();
		Points.Reset();
		Piece->GetSupportPoints(Points);
		if (Points.IsEmpty())
		{
			continue;
		}
		if (const ADNIConveyor* Belt = Cast<ADNIConveyor>(Piece))
		{
			const FIntVector Cell = Belt->GetGrid();
			const bool bEnd = Piece->Next.IsEmpty() || !Fed.Contains(Piece);
			const int32 Along = Belt->GetFacing().X != 0 ? Cell.X : Cell.Y;
			if (Belt->GetShape() == 0 && !bEnd && PositiveMod(Along, 3) != 0)
			{
				continue;
			}
		}
		for (const TPair<FIntVector, double>& Point : Points)
		{
			const int32 FloorLevel = Grid->FloorBelow(DNIGrid::Flat(Point.Key), Point.Key.Z);
			const double Base = DNIGrid::LevelZ(FIntVector(Point.Key.X, Point.Key.Y, FloorLevel));
			if (Point.Value - Base < 12.0)
			{
				continue;      // resting on a deck or the floor already
			}
			FDNISupport& Support = Supports.AddDefaulted_GetRef();
			const FVector Centre = DNIGrid::Floor(Point.Key);
			Support.Base = FVector(Centre.X, Centre.Y, Base);
			Support.Top = Point.Value;
			Support.Yaw = Piece->GetActorRotation().Yaw;
		}
	}
	SupportCount = Supports.Num();
	DrawSupports();
}

void UDNIFactorySubsystem::DrawSupports()
{
	if (ADNIBeltItems* Drawer = GetItems())
	{
		Drawer->SetSupports(Supports);
	}
}

// ---------------------------------------------------------------- moving

void UDNIFactorySubsystem::MoveItems(float DeltaTime)
{
	const double Move = ADNIBeltPiece::Speed * ADNIConveyor::SpeedFactor(LastBeltTier) * DeltaTime;
	for (const TWeakObjectPtr<ADNIBeltPiece>& Entry : Pieces)
	{
		if (ADNIBeltPiece* Piece = Entry.Get())
		{
			Piece->NextStep();
			Piece->Travel(Move, DeltaTime);
		}
	}
	UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>();
	for (const TWeakObjectPtr<ADNIBeltPiece>& Entry : Pieces)
	{
		ADNIBeltPiece* Piece = Entry.Get();
		if (!Piece)
		{
			continue;
		}
		// A crate hands its oldest item to a belt leaving its front, one spacing at a time.
		if (const FName Out = Piece->PeekSource(); !Out.IsNone() && !Piece->Next.IsEmpty())
		{
			const ADNIBeltPiece::FLink& Link = Piece->Next[0];
			if (ADNIBeltPiece* Next = Link.Piece.Get())
			{
				Next->Want(Link.From);
				if (Next->Admits(Link.From) && Next->RoomFor(Link.From, Link.Overshoot) >= ADNIBeltPiece::Spacing)
				{
					Next->Enter(Out, Link.From, Next->LengthFor(Link.From) + Link.Overshoot, static_cast<uint16>(FMath::Rand() & 0xFFFF), 0.f);
					Piece->PopSource();
				}
			}
		}

		TArray<FDNIBeltItem>& List = Piece->Items;
		for (int32 i = 0; i < List.Num(); ++i)
		{
			FDNIBeltItem& Item = List[i];
			Item.Hidden = FMath::Max(0.f, Item.Hidden - DeltaTime);
			double Limit = StopShort;
			int32 Chosen = INDEX_NONE;
			if (i > 0)
			{
				Limit = List[i - 1].Left + ADNIBeltPiece::Spacing;
			}
			else if (Piece->Consumes())
			{
				Limit = 0.0;
			}
			else if (!Piece->Next.IsEmpty())
			{
				// Splitters try each way out in turn and take the first with room; belts have only one.
				Limit = Piece->ExitInset() > 0.0 ? 0.0 : StopShort;
				const int32 Ways = Piece->Next.Num();
				for (int32 k = 0; k < Ways; ++k)
				{
					const int32 Index = (Piece->Turn + k) % Ways;
					const ADNIBeltPiece::FLink& Link = Piece->Next[Index];
					ADNIBeltPiece* Next = Link.Piece.Get();
					if (!Next || !Piece->CanLeaveBy(Link.Port, Item.Item))
					{
						continue;
					}
					if (Item.Left < ADNIBeltPiece::Spacing)
					{
						Next->Want(Link.From);
					}
					if (!Next->Admits(Link.From))
					{
						continue;
					}
					const double Room = Next->RoomFor(Link.From, Link.Overshoot);
					if (Ways == 1 || Room >= ADNIBeltPiece::Spacing)
					{
						Limit = ADNIBeltPiece::Spacing - Room;
						Chosen = Index;
						break;
					}
				}
			}
			else if (Piece->ExitInset() > 0.0)
			{
				Limit = 0.0;
			}
			// Never backwards, even if something was put down too close in front.
			const double Left = FMath::Max(Item.Left - Move, FMath::Min(Item.Left, Limit));
			Item.Travelled += static_cast<float>(Item.Left - Left);
			Item.Left = Left;
			if (i > 0 || Left > 0.0)
			{
				continue;
			}

			// Over the edge. The copy below leaves this list before it enters the next owner's.
			const FDNIBeltItem Moved = Item;
			if (Piece->Consumes())
			{
				const FVector At = Piece->GetItemTransform(Moved).GetLocation();
				if (Piece->Consume(Moved.Item, At))
				{
					List.RemoveAt(0);
					--i;
					if (Farm)
					{
						Farm->Reach(DNIMilestones::FirstAutoDelivery);
					}
				}
				else
				{
					Item.Left = 0.0;
				}
				continue;
			}
			if (Chosen == INDEX_NONE)
			{
				Item.Left = FMath::Max(Item.Left, 0.0);
				continue;
			}
			const ADNIBeltPiece::FLink Link = Piece->Next[Chosen];
			ADNIBeltPiece* Next = Link.Piece.Get();
			List.RemoveAt(0);
			--i;
			Next->Enter(Moved.Item, Link.From, Next->LengthFor(Link.From) + Link.Overshoot + Moved.Left, Moved.Look, Moved.Travelled);
			Piece->Turn = (Chosen + 1) % FMath::Max(1, Piece->Next.Num());
		}
	}
}

void UDNIFactorySubsystem::Step(float DeltaTime)
{
	const double Start = FPlatformTime::Seconds();
	if (bDirty)
	{
		Rebuild();
	}
	// Small steps, so a hitch cannot push an item through the one in front. After a long freeze, time is simply lost.
	for (float Left = FMath::Min(DeltaTime, 0.5f); Left > 0.f; Left -= MaxStep)
	{
		MoveItems(FMath::Min(Left, MaxStep));
	}
	LastStepMs = (FPlatformTime::Seconds() - Start) * 1000.0;
}

void UDNIFactorySubsystem::Tick(float DeltaTime)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(DNI_Factory);
	Super::Tick(DeltaTime);
	Step(DeltaTime);
	DrawItems(DeltaTime);
	// The belt upgrade changes the straight belts' art: look once a second, re-dress when the tier changes.
	TierCheck -= DeltaTime;
	if (TierCheck <= 0.f)
	{
		TierCheck = 1.f;
		const int32 Tier = ADNIConveyor::BeltTier(this);
		if (Tier != LastBeltTier)
		{
			LastBeltTier = Tier;
			for (const TWeakObjectPtr<ADNIBeltPiece>& Entry : Pieces)
			{
				if (ADNIConveyor* Belt = Cast<ADNIConveyor>(Entry.Get()))
				{
					Belt->Redress();
				}
			}
		}
	}
}

void UDNIFactorySubsystem::DrawItems(float DeltaTime)
{
	const double Start = FPlatformTime::Seconds();
	if (ADNIBeltItems* Drawer = GetItems())
	{
		Drawer->Begin();
		for (const TWeakObjectPtr<ADNIBeltPiece>& Entry : Pieces)
		{
			if (const ADNIBeltPiece* Piece = Entry.Get())
			{
				for (const FDNIBeltItem& Item : Piece->Items)
				{
					if (Item.Hidden <= 0.f)
					{
						Drawer->Add(Item.Item, Piece->GetItemTransform(Item));
					}
				}
			}
		}
		Drawer->Finish(DeltaTime);
	}
	LastDrawMs = (FPlatformTime::Seconds() - Start) * 1000.0;
}

// ---------------------------------------------------------------- machines drop things on belts

bool UDNIFactorySubsystem::CanAcceptItem(const FIntVector& Cell, const FIntPoint& FromCell) const
{
	ADNIBeltPiece* Piece = FindPiece(Cell);
	if (!Piece)
	{
		return false;
	}
	if (Piece->Consumes())
	{
		// Ask without taking: a crate has room under its cap, the chute buys anything sellable.
		if (const ADNISellChute* Chute = Cast<ADNISellChute>(Piece))
		{
			return true;
		}
		TArray<FDNIStack> Inside;
		Piece->GetContents(Inside);
		int32 Count = 0;
		for (const FDNIStack& Stack : Inside)
		{
			Count += Stack.Count;
		}
		return Count < 50;
	}
	return Piece->CanInsertMiddle();
}

bool UDNIFactorySubsystem::InsertItem(const FIntVector& Cell, FName Item, const FIntPoint& FromCell, const FVector& DropAt)
{
	if (!DNIItems::Find(Item) || !CanAcceptItem(Cell, FromCell))
	{
		return false;
	}
	ADNIBeltPiece* Piece = FindPiece(Cell);
	constexpr float Flight = 0.25f;
	if (Piece->Consumes())
	{
		const FVector Mouth = DNIGrid::Floor(Cell) + FVector(0.0, 0.0, DNIGrid::BeltSurface + 20.0);
		if (!Piece->Consume(Item, Mouth))
		{
			return false;
		}
		if (ADNIBeltItems* Drawer = GetItems())
		{
			Drawer->Hop(DropAt, Mouth, Flight, 0.f, Item);
		}
		return true;
	}
	Piece->InsertMiddle(Item, Flight);
	if (ADNIBeltItems* Drawer = GetItems())
	{
		FDNIBeltItem Probe;
		Probe.Item = Item;
		Probe.Left = Piece->LengthFor(0) * 0.5;
		Drawer->Hop(DropAt, Piece->GetItemTransform(Probe).GetLocation(), Flight, 0.f, Item);
	}
	DNIFactoryArt::Play(this, TEXT("Belt.ItemDrop"), DNIGrid::Floor(Cell));
	return true;
}
