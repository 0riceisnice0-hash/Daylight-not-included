#include "Story/DNIStorySubsystem.h"

#include "Core/DNILayout2.h"
#include "Core/DNITypes.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Story/DNIMarble.h"

#define LOCTEXT_NAMESPACE "DNIStory"

namespace
{
	UDNIInventoryComponent* PlayerInventory(const UWorld* World)
	{
		const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		return PC && PC->GetPawn() ? PC->GetPawn()->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	}

	FName SoldCounter(const FDNIStoryOrder& Order) { return FName(*(TEXT("Sold.") + Order.Item.ToString())); }
}

UDNIStorySubsystem* UDNIStorySubsystem::Get(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDNIStorySubsystem>() : nullptr;
}

UDNIFarmState* UDNIStorySubsystem::Farm() const
{
	return GetWorld() ? GetWorld()->GetSubsystem<UDNIFarmState>() : nullptr;
}

void UDNIStorySubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (UDNIFarmState* State = Farm())
	{
		FarmHandle = State->OnChanged.AddWeakLambda(this, [this] { bDirty = true; });
	}
}

void UDNIStorySubsystem::Deinitialize()
{
	if (UDNIFarmState* State = Farm())
	{
		State->OnChanged.Remove(FarmHandle);
	}
	Super::Deinitialize();
}

TStatId UDNIStorySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDNIStorySubsystem, STATGROUP_Tickables);
}

void UDNIStorySubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bRunning)
	{
		return;
	}
	if (bDirty)
	{
		Refresh();
	}
	for (auto It = Waiting.CreateIterator(); It; ++It)
	{
		It.Value() -= DeltaTime;
		if (It.Value() <= 0.f)
		{
			const FName Id = It.Key();
			It.RemoveCurrent();
			Arrived.Add(Id);
			if (const FDNIStoryNote* Note = FDNIStoryData::Get().FindNote(Id))
			{
				OnNoteArrived.Broadcast(*Note);
			}
			OnChanged.Broadcast();
			bDirty = true;
		}
	}
}

int32 UDNIStorySubsystem::TestValue(const FDNIStoryTest& Test) const
{
	const UDNIFarmState* State = Farm();
	if (!State)
	{
		return 0;
	}
	if (Test.Kind == TEXT("milestone"))
	{
		return State->Has(Test.Name) ? 1 : 0;
	}
	if (Test.Kind == TEXT("count"))
	{
		return State->GetCounter(Test.Name);
	}
	if (Test.Kind == TEXT("money"))
	{
		return State->GetMoney();
	}
	if (Test.Kind == TEXT("read"))
	{
		return Read.Contains(Test.Name) ? 1 : 0;
	}
	if (Test.Kind == TEXT("has"))
	{
		const UDNIInventoryComponent* Bag = PlayerInventory(GetWorld());
		return Bag ? Bag->CountOf(Test.Name) : 0;
	}
	if (Test.Kind == TEXT("order"))
	{
		const int32 Index = FDNIStoryData::Get().Orders.IndexOfByPredicate([&](const FDNIStoryOrder& O) { return O.Id == Test.Name; });
		return Index != INDEX_NONE && Index < OrdersDone ? 1 : 0;
	}
	return 0;
}

bool UDNIStorySubsystem::Passes(const FDNIStoryTest& Test) const
{
	return Test.Kind.IsEmpty() || TestValue(Test) >= Test.AtLeast;
}

void UDNIStorySubsystem::Refresh()
{
	bDirty = false;
	if (const FDNIStoryOrder* Order = GetOrder(); Order && GetOrderProgress() >= Order->Count)
	{
		FinishOrder();
	}

	const FDNIStoryData& Data = FDNIStoryData::Get();
	for (const FDNIStoryNote& Note : Data.Notes)
	{
		if (!Arrived.Contains(Note.Id) && !Waiting.Contains(Note.Id) && Passes(Note.When))
		{
			if (Note.bOnBoard)
			{
				Arrived.Add(Note.Id);
			}
			else
			{
				Waiting.Add(Note.Id, FMath::Max(0.f, Note.Delay));
			}
		}
	}

	DropMarble();

	Goal = nullptr;
	for (const FDNIStoryGoal& Candidate : Data.Goals)
	{
		const bool bPast = !Candidate.Until.Kind.IsEmpty() && Passes(Candidate.Until);
		if (Passes(Candidate.When) && !Passes(Candidate.Done) && !bPast)
		{
			Goal = &Candidate;
			break;
		}
	}
	OnChanged.Broadcast();
}

void UDNIStorySubsystem::DropMarble()
{
	if (!Arrived.Contains(TEXT("pim1")) || Marble.IsValid() || !Farm() || Farm()->GetCounter(TEXT("Found.Marble")) > 0)
	{
		return;
	}
	// It came down the crack, so it lies beside the pool of light.
	const FVector At = DNICavern::LightPool + FVector(-78.f, 64.f, 0.f);
	FHitResult Floor;
	if (GetWorld()->LineTraceSingleByObjectType(Floor, At + FVector(0.f, 0.f, 60.f), At - FVector(0.f, 0.f, 200.f), FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		Marble = GetWorld()->SpawnActor<ADNIMarble>(Floor.ImpactPoint + FVector(0.f, 0.f, 2.4f), FRotator::ZeroRotator);
	}
}

const FDNIStoryOrder* UDNIStorySubsystem::GetOrder() const
{
	const TArray<FDNIStoryOrder>& Orders = FDNIStoryData::Get().Orders;
	return Orders.IsValidIndex(OrdersDone) && Passes(Orders[OrdersDone].When) ? &Orders[OrdersDone] : nullptr;
}

const FDNIStoryOrder* UDNIStorySubsystem::GetNextOrderRaw() const
{
	const TArray<FDNIStoryOrder>& Orders = FDNIStoryData::Get().Orders;
	return Orders.IsValidIndex(OrdersDone) ? &Orders[OrdersDone] : nullptr;
}

const FDNIStoryOrder* UDNIStorySubsystem::GetNextOrder() const
{
	const TArray<FDNIStoryOrder>& Orders = FDNIStoryData::Get().Orders;
	const int32 Index = OrdersDone + (GetOrder() ? 1 : 0);
	return Orders.IsValidIndex(Index) ? &Orders[Index] : nullptr;
}

int32 UDNIStorySubsystem::GetOrderProgress() const
{
	const FDNIStoryOrder* Order = GetOrder();
	const UDNIFarmState* State = Farm();
	return Order && State ? FMath::Clamp(State->GetCounter(SoldCounter(*Order)) - OrderBase, 0, Order->Count) : 0;
}

void UDNIStorySubsystem::FinishOrder()
{
	const FDNIStoryOrder* Order = GetOrder();
	UDNIFarmState* State = Farm();
	if (!Order || !State)
	{
		return;
	}
	// Anything sold beyond the order counts towards the next one if it wants the same thing.
	const int32 Filled = OrderBase + Order->Count;
	++OrdersDone;
	if (const FDNIStoryOrder* Next = GetNextOrderRaw())
	{
		OrderBase = Next->Item == Order->Item ? Filled : State->GetCounter(SoldCounter(*Next));
	}

	State->Count(TEXT("Orders.Done"));
	State->AddMoney(Order->Money);
	if (Order->GiftCount > 0)
	{
		UDNIInventoryComponent* Bag = PlayerInventory(GetWorld());
		const int32 Given = Bag ? Bag->Add(Order->GiftItem, Order->GiftCount) : 0;
		// A full bag must not eat the reward: pay for what did not fit.
		const FDNIItemDef* Def = DNIItems::Find(Order->GiftItem);
		if (Def && Given < Order->GiftCount)
		{
			State->AddMoney((Order->GiftCount - Given) * Def->Price);
		}
	}
	if (!Order->Milestone.IsNone())
	{
		State->Reach(Order->Milestone);
	}
	bDirty = true;
	OnOrderDone.Broadcast(*Order);
}

FText UDNIStorySubsystem::GetGoalProgress() const
{
	if (!Goal || Goal->Done.AtLeast <= 1)
	{
		return FText::GetEmpty();
	}
	return FText::Format(LOCTEXT("Progress", "{0} / {1}"), FMath::Min(TestValue(Goal->Done), Goal->Done.AtLeast), Goal->Done.AtLeast);
}

void UDNIStorySubsystem::MarkRead(FName Note)
{
	if (!Read.Contains(Note))
	{
		Read.Add(Note);
		bDirty = true;
		OnChanged.Broadcast();
	}
}

int32 UDNIStorySubsystem::NumUnread() const
{
	int32 Num = 0;
	for (const FName Id : Arrived)
	{
		Num += Read.Contains(Id) ? 0 : 1;
	}
	return Num;
}

void UDNIStorySubsystem::SetAppearance(const FDNIAppearance& NewLook)
{
	Appearance = NewLook;
	OnAppearance.Broadcast();
}

void UDNIStorySubsystem::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version << Arrived << Read << Waiting << OrdersDone << OrderBase;
	Appearance.SaveState(Ar);
	if (Ar.IsLoading())
	{
		// Notes renamed or cut since the save are dropped.
		const auto Gone = [](FName Id) { return !FDNIStoryData::Get().FindNote(Id); };
		Arrived.RemoveAll(Gone);
		for (auto It = Waiting.CreateIterator(); It; ++It)
		{
			if (Gone(It.Key()))
			{
				It.RemoveCurrent();
			}
		}
		OrdersDone = FMath::Clamp(OrdersDone, 0, FDNIStoryData::Get().Orders.Num());
		bDirty = true;
		OnAppearance.Broadcast();
		OnChanged.Broadcast();
	}
}

#undef LOCTEXT_NAMESPACE
