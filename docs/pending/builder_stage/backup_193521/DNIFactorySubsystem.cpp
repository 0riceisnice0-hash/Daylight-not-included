#include "Factory/DNIFactorySubsystem.h"

#include "Components/AudioComponent.h"
#include "Core/DNITypes.h"
#include "Engine/World.h"
#include "Factory/DNIBeltItems.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Factory/DNIConveyor.h"
#include "Factory/DNIFoundation.h"
#include "Factory/DNIHopper.h"
#include "Factory/DNISolarPanel.h"
#include "GameFramework/PlayerController.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float DeadBelow = 0.10f;
	constexpr float FullFrom = 0.30f;
	constexpr float SlowestRun = 0.25f;
	constexpr float SpinUpSeconds = 0.8f;
	constexpr float MaxStep = 0.05f;
	/** Where the first item waits when there is nowhere to go, measured from the end of the belt. */
	constexpr double StopShort = 9.0;
	constexpr double SameLevel = 3.0;
	/** Rollers turn only this close to the eye, cm. Further off nobody can tell, and every moving part costs. */
	constexpr double RollersSeen = 1800.0;

	template <typename T>
	void Prune(TArray<TWeakObjectPtr<T>>& List)
	{
		List.RemoveAll([](const TWeakObjectPtr<T>& Entry) { return !Entry.IsValid(); });
	}
}

float UDNIFactorySubsystem::SpeedForLight(float Light)
{
	if (Light < DeadBelow)
	{
		return 0.f;
	}
	return FMath::Lerp(SlowestRun, 1.f, FMath::Clamp((Light - DeadBelow) / (FullFrom - DeadBelow), 0.f, 1.f));
}

bool UDNIFactorySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UDNIFactorySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDNIFactorySubsystem, STATGROUP_Tickables);
}

void UDNIFactorySubsystem::Deinitialize()
{
	Belts.Reset();
	Decks.Reset();
	Panels.Reset();
	Hoppers.Reset();
	Sinks.Reset();
	BeltAt.Reset();
	Items = nullptr;
	Hum = nullptr;
	Super::Deinitialize();
}

void UDNIFactorySubsystem::Add(AActor* Machine)
{
	if (ADNIConveyor* Belt = Cast<ADNIConveyor>(Machine))
	{
		Belts.AddUnique(Belt);
	}
	else if (ADNIFoundation* Deck = Cast<ADNIFoundation>(Machine))
	{
		Decks.AddUnique(Deck);
	}
	else if (ADNISolarPanel* Panel = Cast<ADNISolarPanel>(Machine))
	{
		Panels.AddUnique(Panel);
	}
	else if (ADNIHopper* Hopper = Cast<ADNIHopper>(Machine))
	{
		Hoppers.AddUnique(Hopper);
	}
	if (Cast<IDNIItemSink>(Machine))
	{
		Sinks.AddUnique(Machine);
	}
	MarkDirty();
}

void UDNIFactorySubsystem::Remove(AActor* Machine)
{
	Belts.RemoveAll([Machine](const auto& Entry) { return Entry.Get() == Machine; });
	Decks.RemoveAll([Machine](const auto& Entry) { return Entry.Get() == Machine; });
	Panels.RemoveAll([Machine](const auto& Entry) { return Entry.Get() == Machine; });
	Hoppers.RemoveAll([Machine](const auto& Entry) { return Entry.Get() == Machine; });
	Sinks.RemoveAll([Machine](const auto& Entry) { return Entry.Get() == Machine; });
	MarkDirty();
}

ADNIConveyor* UDNIFactorySubsystem::FindBelt(const FIntPoint& Cell) const
{
	for (const TWeakObjectPtr<ADNIConveyor>& Entry : Belts)
	{
		if (ADNIConveyor* Belt = Entry.Get(); Belt && Belt->GetCell() == Cell)
		{
			return Belt;
		}
	}
	return nullptr;
}

int32 UDNIFactorySubsystem::CountOnBelts(FName Item) const
{
	int32 Total = 0;
	for (const TWeakObjectPtr<ADNIConveyor>& Entry : Belts)
	{
		if (const ADNIConveyor* Belt = Entry.Get())
		{
			for (const FDNIBeltItem& On : Belt->Items)
			{
				Total += On.Item == Item;
			}
		}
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

void UDNIFactorySubsystem::Rebuild()
{
	bDirty = false;
	Prune(Belts);
	Prune(Decks);
	Prune(Panels);
	Prune(Hoppers);
	Prune(Sinks);

	BeltAt.Reset();
	for (const TWeakObjectPtr<ADNIConveyor>& Belt : Belts)
	{
		BeltAt.Add(Belt->GetCell(), Belt);
	}
	const auto BeltIn = [this](const FIntPoint& Cell, double Z) -> ADNIConveyor*
	{
		ADNIConveyor* Belt = BeltAt.FindRef(Cell).Get();
		return Belt && FMath::Abs(Belt->GetActorLocation().Z - Z) < SameLevel ? Belt : nullptr;
	};

	// Who feeds whom. Bits: 1 = from behind, 2 = from the left, 4 = from the right.
	TMap<ADNIConveyor*, uint8> Fed;
	const auto Note = [&Fed](ADNIConveyor* Belt, int8 From) { Fed.FindOrAdd(Belt) |= From == 0 ? 1 : From < 0 ? 2 : 4; };
	for (const TWeakObjectPtr<ADNIConveyor>& Entry : Belts)
	{
		ADNIConveyor* Belt = Entry.Get();
		const double Z = Belt->GetActorLocation().Z;
		Belt->Next.Reset();
		Belt->Sink.Reset();
		if (ADNIConveyor* Ahead = BeltIn(Belt->GetNextCell(), Z))
		{
			const int8 From = Ahead->SideOf(Belt->GetCell());
			if (From != 2)
			{
				Belt->Next = Ahead;
				Belt->NextFrom = From;
				Note(Ahead, From);
			}
			continue;
		}
		for (const TWeakObjectPtr<AActor>& SinkEntry : Sinks)
		{
			const IDNIItemSink* End = Cast<IDNIItemSink>(SinkEntry.Get());
			if (End && End->TakesFrom(Belt->GetCell(), Belt->GetNextCell(), Z))
			{
				Belt->Sink = SinkEntry;
				break;
			}
		}
	}
	for (const TWeakObjectPtr<ADNIHopper>& Entry : Hoppers)
	{
		ADNIHopper* Hopper = Entry.Get();
		Hopper->Next.Reset();
		if (ADNIConveyor* Ahead = BeltIn(Hopper->GetNextCell(), Hopper->GetActorLocation().Z))
		{
			const int8 From = Ahead->SideOf(UDNIBuildSubsystem::CellOf(Hopper->GetActorLocation()));
			if (From != 2)
			{
				Hopper->Next = Ahead;
				Hopper->NextFrom = From;
				Note(Ahead, From);
			}
		}
	}

	// Steps from each belt to the end of its line, every belt worked out once.
	TMap<const ADNIConveyor*, int32> Depth;
	Depth.Reserve(Belts.Num());
	TArray<const ADNIConveyor*> Chain;
	for (const TWeakObjectPtr<ADNIConveyor>& Entry : Belts)
	{
		ADNIConveyor* Belt = Entry.Get();
		const uint8 Sides = Fed.FindRef(Belt);
		Belt->SetShape(Sides == 2 ? -1 : Sides == 4 ? 1 : 0);

		Chain.Reset();
		const ADNIConveyor* At = Belt;
		while (At && !Depth.Contains(At))
		{
			Depth.Add(At, 0);      // also marks it, so a ring stops where it was entered
			Chain.Add(At);
			At = At->Next.Get();
		}
		int32 Steps = At ? Depth[At] + 1 : 0;
		for (int32 i = Chain.Num() - 1; i >= 0; --i)
		{
			Depth[Chain[i]] = Steps++;
		}
	}
	// Ends of lines move first, so a queue closes up without gaps opening between belts.
	Belts.StableSort([&Depth](const TWeakObjectPtr<ADNIConveyor>& A, const TWeakObjectPtr<ADNIConveyor>& B) { return Depth[A.Get()] < Depth[B.Get()]; });

	const UDNIBuildSubsystem* Build = GetWorld()->GetSubsystem<UDNIBuildSubsystem>();
	for (const TWeakObjectPtr<ADNIFoundation>& Entry : Decks)
	{
		ADNIFoundation* Deck = Entry.Get();
		Deck->Joined.Reset();
		const FIntPoint Cell = UDNIBuildSubsystem::CellOf(Deck->GetActorLocation());
		// The deck's origin is a grid corner, which belongs to its far cell; two cells on is the neighbour's.
		for (const FIntPoint& Side : { FIntPoint(2, 0), FIntPoint(-2, 0), FIntPoint(0, 2), FIntPoint(0, -2) })
		{
			ADNIFoundation* Other = Build ? Build->FindDeck(Cell + Side) : nullptr;
			if (Other && FMath::Abs(Other->GetDeckZ() - Deck->GetDeckZ()) < SameLevel)
			{
				Deck->Joined.Add(Other);
			}
		}
	}
	BeltsOn.Reset();
	for (const TWeakObjectPtr<ADNIConveyor>& Belt : Belts)
	{
		if (const ADNIFoundation* Deck = Build ? Build->FindDeck(Belt->GetCell()) : nullptr)
		{
			BeltsOn.FindOrAdd(Deck).Add(Belt);
		}
	}
	SharePower();
}

void UDNIFactorySubsystem::BeltsOutwards(ADNIFoundation* Start, const FVector& From, TArray<FWay>& Way, TFunctionRef<bool(ADNIConveyor*, int32)> Visit) const
{
	Way.Reset();
	if (!Start)
	{
		return;
	}
	TSet<const ADNIFoundation*> Seen;
	Way.Add({ Start, INDEX_NONE });
	Seen.Add(Start);
	TArray<TPair<ADNIConveyor*, int32>> Ring;
	// One ring of foundations at a time.
	for (int32 First = 0; First < Way.Num();)
	{
		const int32 End = Way.Num();
		Ring.Reset();
		for (int32 i = First; i < End; ++i)
		{
			if (const auto* Here = BeltsOn.Find(Way[i].Deck))
			{
				for (const TWeakObjectPtr<ADNIConveyor>& Entry : *Here)
				{
					if (ADNIConveyor* Belt = Entry.Get())
					{
						Ring.Emplace(Belt, i);
					}
				}
			}
		}
		Ring.Sort([&From](const TPair<ADNIConveyor*, int32>& A, const TPair<ADNIConveyor*, int32>& B)
		{
			// Whole centimetres: belts the same way off must compare equal, whatever the rounding.
			const int64 DistanceA = FMath::RoundToInt64(FVector::Dist2D(A.Key->GetActorLocation(), From));
			const int64 DistanceB = FMath::RoundToInt64(FVector::Dist2D(B.Key->GetActorLocation(), From));
			if (DistanceA != DistanceB)
			{
				return DistanceA < DistanceB;
			}
			// Any fixed order will do, as long as it is the same one every time.
			const FIntPoint CellA = A.Key->GetCell();
			const FIntPoint CellB = B.Key->GetCell();
			return CellA.X != CellB.X ? CellA.X < CellB.X : CellA.Y < CellB.Y;
		});
		for (const TPair<ADNIConveyor*, int32>& Belt : Ring)
		{
			if (!Visit(Belt.Key, Belt.Value))
			{
				return;
			}
		}
		for (int32 i = First; i < End; ++i)
		{
			const ADNIFoundation* Deck = Way[i].Deck;
			for (const TWeakObjectPtr<ADNIFoundation>& Entry : Deck->Joined)
			{
				ADNIFoundation* Next = Entry.Get();
				if (Next && !Seen.Contains(Next))
				{
					Seen.Add(Next);
					Way.Add({ Next, i });
				}
			}
		}
		First = End;
	}
}

int32 UDNIFactorySubsystem::CountBeltsFor(const FIntPoint& PanelCell, const ADNISolarPanel* Panel) const
{
	const UDNIBuildSubsystem* Build = GetWorld()->GetSubsystem<UDNIBuildSubsystem>();
	const FVector At((PanelCell.X + 0.5) * UDNIBuildSubsystem::Cell, (PanelCell.Y + 0.5) * UDNIBuildSubsystem::Cell, 0.0);
	TArray<FWay> Way;
	int32 Free = 0;
	BeltsOutwards(Build ? Build->FindDeck(PanelCell) : nullptr, At, Way, [&Free, Panel](const ADNIConveyor* Belt, int32)
	{
		Free += !Belt->PoweredBy.IsValid() || Belt->PoweredBy == Panel;
		return Free < BeltsPerPanel;
	});
	return Free;
}

bool UDNIFactorySubsystem::HasPowerChanged() const
{
	for (const TWeakObjectPtr<ADNISolarPanel>& Entry : Panels)
	{
		const ADNISolarPanel* Panel = Entry.Get();
		if (!Panel)
		{
			continue;
		}
		const float Output = Panel->GetOutput();
		const float Shared = Panel->SharedOutput;
		// Reaching nothing or full always counts, however small the last step was.
		if (FMath::Abs(Output - Shared) > 0.01f || (Output > 0.f) != (Shared > 0.f) || (Output >= 1.f) != (Shared >= 1.f))
		{
			return true;
		}
	}
	return false;
}

void UDNIFactorySubsystem::SharePower()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(DNI_SharePower);
	const UDNIBuildSubsystem* Build = GetWorld()->GetSubsystem<UDNIBuildSubsystem>();

	// The brightest panels choose first, in coarse steps so that a flickering beam does not shuffle belts between panels.
	TArray<ADNISolarPanel*> Lit;
	for (const TWeakObjectPtr<ADNISolarPanel>& Entry : Panels)
	{
		if (ADNISolarPanel* Panel = Entry.Get())
		{
			Panel->BeltsRun = 0;
			Panel->SharedOutput = Panel->GetOutput();
			if (Panel->GetOutput() > 0.f)
			{
				Lit.Add(Panel);
			}
		}
	}
	Lit.StableSort([](const ADNISolarPanel& A, const ADNISolarPanel& B)
	{
		return FMath::RoundToInt32(A.GetOutput() * 4.f) > FMath::RoundToInt32(B.GetOutput() * 4.f);
	});

	for (const TWeakObjectPtr<ADNIConveyor>& Entry : Belts)
	{
		if (ADNIConveyor* Belt = Entry.Get())
		{
			Belt->PoweredBy.Reset();
			Belt->TargetSpeed = 0.f;
		}
	}
	TMap<ADNIFoundation*, float> Glow;
	TArray<FWay> Way;
	for (ADNISolarPanel* Panel : Lit)
	{
		ADNIFoundation* Start = Build ? Build->FindDeck(UDNIBuildSubsystem::CellOf(Panel->GetActorLocation())) : nullptr;
		if (!Start)
		{
			continue;
		}
		const float Output = Panel->GetOutput();
		float& Under = Glow.FindOrAdd(Start);
		Under = FMath::Max(Under, Output);
		BeltsOutwards(Start, Panel->GetActorLocation(), Way, [&](ADNIConveyor* Belt, int32 Via)
		{
			if (!Belt->PoweredBy.IsValid())
			{
				Belt->PoweredBy = Panel;
				Belt->TargetSpeed = FullSpeed * Output;
				++Panel->BeltsRun;
				for (int32 At = Via; At != INDEX_NONE; At = Way[At].Back)
				{
					float& Shown = Glow.FindOrAdd(Way[At].Deck);
					Shown = FMath::Max(Shown, Output);
				}
			}
			return Panel->BeltsRun < BeltsPerPanel;
		});
	}
	for (const TWeakObjectPtr<ADNIFoundation>& Entry : Decks)
	{
		if (ADNIFoundation* Deck = Entry.Get())
		{
			Deck->SetPower(Glow.FindRef(Deck));
		}
	}
}

void UDNIFactorySubsystem::MoveItems(float DeltaTime)
{
	for (const TWeakObjectPtr<ADNIConveyor>& Entry : Belts)
	{
		ADNIConveyor* Belt = Entry.Get();
		if (!Belt)
		{
			continue;
		}
		Belt->Speed = FMath::FInterpConstantTo(Belt->Speed, Belt->TargetSpeed, DeltaTime, FullSpeed / SpinUpSeconds);
		const double Move = Belt->Speed * DeltaTime;
		if (Move <= 0.0)
		{
			continue;
		}
		ADNIConveyor* Next = Belt->Next.Get();
		IDNIItemSink* Sink = Cast<IDNIItemSink>(Belt->Sink.Get());
		for (int32 i = 0; i < Belt->Items.Num(); ++i)
		{
			FDNIBeltItem& Item = Belt->Items[i];
			double Limit = StopShort;
			if (i > 0)
			{
				Limit = Belt->Items[i - 1].Left + Spacing;
			}
			else if (Next)
			{
				Limit = Spacing - Next->RoomFor(Belt->NextFrom);
			}
			else if (Sink && Sink->CanTake(Item.Item))
			{
				Limit = -UE_BIG_NUMBER;
			}
			// Never backwards, even if something was put down too close in front.
			const double Left = FMath::Max(Item.Left - Move, FMath::Min(Item.Left, Limit));
			Item.Travelled += static_cast<float>(Item.Left - Left);
			Item.Left = Left;
			if (i > 0 || Left > 0.0 || (!Next && !Sink))
			{
				continue;
			}

			// Over the edge. The copy below leaves this list before it enters the next owner's.
			const FDNIBeltItem Moved = Item;
			const FVector At = Belt->GetItemTransform(Moved).GetLocation();
			Belt->Items.RemoveAt(0);
			--i;
			if (Next)
			{
				Next->Enter(Moved.Item, Belt->NextFrom, ADNIConveyor::LengthFor(Belt->NextFrom) + Moved.Left, Moved.Look, Moved.Travelled);
			}
			else
			{
				Sink->Take(Moved.Item, At);
				if (UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>())
				{
					Farm->Reach(DNIMilestones::FirstAutoDelivery);
				}
			}
		}
	}
	for (const TWeakObjectPtr<ADNIHopper>& Entry : Hoppers)
	{
		if (ADNIHopper* Hopper = Entry.Get())
		{
			Hopper->Feed(DeltaTime);
		}
	}
}

void UDNIFactorySubsystem::Step(float DeltaTime)
{
	if (bDirty)
	{
		Rebuild();
	}
	PowerClock += DeltaTime;
	if (PowerClock > 0.1f)
	{
		PowerClock = 0.f;
		if (HasPowerChanged())
		{
			SharePower();
		}
	}
	// Small steps, so a hitch cannot push an item through the one in front. After a long freeze, time is simply lost.
	for (float Left = FMath::Min(DeltaTime, 0.5f); Left > 0.f; Left -= MaxStep)
	{
		MoveItems(FMath::Min(Left, MaxStep));
	}
}

void UDNIFactorySubsystem::Tick(float DeltaTime)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(DNI_Factory);
	Super::Tick(DeltaTime);
	Step(DeltaTime);

	FVector Eye = FVector::ZeroVector;
	FRotator View;
	if (const APlayerController* Controller = GetWorld()->GetFirstPlayerController())
	{
		Controller->GetPlayerViewPoint(Eye, View);
	}
	TArray<FTransform> OnBelts;
	bool bRunning = false;
	for (const TWeakObjectPtr<ADNIConveyor>& Entry : Belts)
	{
		if (ADNIConveyor* Belt = Entry.Get())
		{
			Belt->Animate(DeltaTime, FVector::DistSquared(Belt->GetActorLocation(), Eye) < FMath::Square(RollersSeen));
			bRunning |= Belt->Speed > 5.f;
			for (const FDNIBeltItem& Item : Belt->Items)
			{
				OnBelts.Add(Belt->GetItemTransform(Item));
			}
		}
	}
	if (ADNIBeltItems* Drawer = GetItems())
	{
		Drawer->Draw(MoveTemp(OnBelts), DeltaTime);
	}
	UpdateSound(DeltaTime);

	MilestoneRun = bRunning ? MilestoneRun + DeltaTime : 0.f;
	if (MilestoneRun > 0.7f)
	{
		if (UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>(); Farm && !Farm->Has(DNIMilestones::LinePowered))
		{
			Farm->Reach(DNIMilestones::LinePowered);
		}
	}
}

void UDNIFactorySubsystem::UpdateSound(float DeltaTime)
{
	// One motor for the whole line, heard from whichever moving belt is nearest.
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	AActor* Drawer = GetItems();
	if (!Controller || !Drawer)
	{
		return;
	}
	FVector Ear;
	FRotator View;
	Controller->GetPlayerViewPoint(Ear, View);
	const ADNIConveyor* Nearest = nullptr;
	double Best = FMath::Square(1800.0);
	for (const TWeakObjectPtr<ADNIConveyor>& Entry : Belts)
	{
		const ADNIConveyor* Belt = Entry.Get();
		const double Distance = Belt && Belt->Speed > 1.f ? FVector::DistSquared(Belt->GetActorLocation(), Ear) : UE_BIG_NUMBER;
		if (Distance < Best)
		{
			Best = Distance;
			Nearest = Belt;
		}
	}
	if (!Hum && Nearest)
	{
		USoundBase* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sounds/S_Fac_BeltLoop.S_Fac_BeltLoop"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Sound)
		{
			return;
		}
		Hum = NewObject<UAudioComponent>(Drawer);
		Hum->SetSound(Sound);
		Hum->bAutoActivate = false;
		Hum->bOverrideAttenuation = true;
		Hum->AttenuationOverrides.FalloffDistance = 1200.f;
		Hum->AttenuationOverrides.AttenuationShapeExtents = FVector(120.0);
		Hum->RegisterComponent();
	}
	if (!Hum)
	{
		return;
	}
	if (Nearest)
	{
		Hum->SetWorldLocation(FMath::VInterpTo(Hum->IsPlaying() ? Hum->GetComponentLocation() : Nearest->GetActorLocation(), Nearest->GetActorLocation(), DeltaTime, 5.f));
		const float Share = Nearest->Speed / FullSpeed;
		Hum->SetVolumeMultiplier(0.25f + 0.35f * Share);
		Hum->SetPitchMultiplier(0.65f + 0.35f * Share);
		if (!Hum->IsPlaying())
		{
			Hum->Play();
		}
	}
	else if (Hum->IsPlaying())
	{
		Hum->Stop();
	}
}
