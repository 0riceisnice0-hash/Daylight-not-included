#include "Core/DNIGame.h"

#define LOCTEXT_NAMESPACE "DNIItems"

namespace DNIItems
{
	bool IsReleased(FName Id)
	{
		// Beta 1 stops at the mounted mirror. Take an item off this list once the playtest has passed with it.
		static const TSet<FName> Waiting = { Splitter, Foundation, SolarPanel, Conveyor, Hopper, Crate, Footbridge };
		return !Waiting.Contains(Id);
	}

	static TArray<FDNIItemDef> MakeDefs()
	{
		using K = EDNIItemKind;
		TArray<FDNIItemDef> Defs = {
			{ HandMirror, LOCTEXT("HandMirror", "Hand mirror"), LOCTEXT("HandMirrorB", "Stand in the light. Point it at something."), K::Tool, 0, 0, 1 },
			{ WateringCan, LOCTEXT("WateringCan", "Watering can"), LOCTEXT("WateringCanB", "Fills at the drip pool."), K::Tool, 0, 0, 1 },
			{ TomatoSeed, LOCTEXT("TomatoSeed", "Tomato seeds"), LOCTEXT("TomatoSeedB", "One seed, one plant."), K::Seed, 3, 0, 50 },
			{ Tomato, LOCTEXT("Tomato", "Tomato"), LOCTEXT("TomatoB", "Grown on second-hand sunshine."), K::Produce, 0, 5, 50 },
			{ MirrorMount, LOCTEXT("MirrorMount", "Mounted mirror"), LOCTEXT("MirrorMountB", "A big mirror that stays where you point it."), K::Buildable, 60, 0, 10, DNIMilestones::FirstSale, TEXT("/Script/DNI.DNIMirror") },
			{ Splitter, LOCTEXT("Splitter", "Beam splitter"), LOCTEXT("SplitterB", "Two beams, half the light in each."), K::Buildable, 90, 0, 10, DNIMilestones::MountPlaced, TEXT("/Script/DNI.DNISplitter") },
			{ Foundation, LOCTEXT("Foundation", "Foundation"), LOCTEXT("FoundationB", "Flat ground, sold by the square."), K::Buildable, 4, 0, 99, DNIMilestones::MountPlaced, TEXT("/Script/DNI.DNIFoundation") },
			{ SolarPanel, LOCTEXT("SolarPanel", "Small solar panel"), LOCTEXT("SolarPanelB", "Runs a short belt while it is lit."), K::Buildable, 80, 0, 10, DNIMilestones::MountPlaced, TEXT("/Script/DNI.DNISolarPanel") },
			{ Conveyor, LOCTEXT("Conveyor", "Conveyor"), LOCTEXT("ConveyorB", "Moves things. Needs power."), K::Buildable, 6, 0, 99, DNIMilestones::MountPlaced, TEXT("/Script/DNI.DNIConveyor") },
			{ Hopper, LOCTEXT("Hopper", "Hopper"), LOCTEXT("HopperB", "Tip tomatoes in, they come out in single file."), K::Buildable, 25, 0, 10, DNIMilestones::MountPlaced, TEXT("/Script/DNI.DNIHopper") },
			{ Crate, LOCTEXT("Crate", "Collection crate"), LOCTEXT("CrateB", "Catches what the belt brings."), K::Buildable, 20, 0, 10, DNIMilestones::MountPlaced, TEXT("/Script/DNI.DNICrate") },
			{ Footbridge, LOCTEXT("Footbridge", "Footbridge to the ledge"), LOCTEXT("FootbridgeB", "The village council calls it an extension."), K::Upgrade, 200, 0, 1, DNIMilestones::LinePowered },
		};
		for (FDNIItemDef& Def : Defs)
		{
			Def.Price = IsReleased(Def.Id) ? Def.Price : 0;
		}
		return Defs;
	}

	TConstArrayView<FDNIItemDef> All()
	{
		static const TArray<FDNIItemDef> Defs = MakeDefs();
		return Defs;
	}

	const FDNIItemDef* Find(FName Id)
	{
		return All().FindByPredicate([Id](const FDNIItemDef& Def) { return Def.Id == Id; });
	}
}

#undef LOCTEXT_NAMESPACE

// ---------------------------------------------------------------- inventory

UDNIInventoryComponent::UDNIInventoryComponent()
{
	Slots.SetNum(TotalSlots);
}

int32 UDNIInventoryComponent::Add(FName Item, int32 Count)
{
	const FDNIItemDef* Def = DNIItems::Find(Item);
	if (!Def || Count <= 0)
	{
		return 0;
	}
	int32 Left = Count;
	for (const bool bFillStacks : { true, false })
	{
		for (FDNIStack& Slot : Slots)
		{
			if (Left > 0 && (bFillStacks ? (!Slot.IsEmpty() && Slot.Item == Item) : Slot.IsEmpty()))
			{
				const int32 Have = Slot.IsEmpty() ? 0 : Slot.Count;
				const int32 Put = FMath::Clamp(Def->MaxStack - Have, 0, Left);
				Slot.Item = Item;
				Slot.Count = Have + Put;
				Left -= Put;
			}
		}
	}
	if (Left != Count)
	{
		OnChanged.Broadcast();
	}
	return Count - Left;
}

bool UDNIInventoryComponent::Remove(FName Item, int32 Count)
{
	if (Count <= 0 || CountOf(Item) < Count)
	{
		return false;
	}
	// The held stack first, then from the back, so the hotbar keeps its shape.
	const auto Take = [&](FDNIStack& Slot)
	{
		if (Count > 0 && !Slot.IsEmpty() && Slot.Item == Item)
		{
			const int32 Taken = FMath::Min(Count, Slot.Count);
			Slot.Count -= Taken;
			Count -= Taken;
			if (Slot.Count <= 0)
			{
				Slot = FDNIStack();
			}
		}
	};
	Take(Slots[Selected]);
	for (int32 i = Slots.Num() - 1; i >= 0; --i)
	{
		Take(Slots[i]);
	}
	OnChanged.Broadcast();
	return true;
}

int32 UDNIInventoryComponent::CountOf(FName Item) const
{
	int32 Total = 0;
	for (const FDNIStack& Slot : Slots)
	{
		Total += !Slot.IsEmpty() && Slot.Item == Item ? Slot.Count : 0;
	}
	return Total;
}

bool UDNIInventoryComponent::HasRoomFor(FName Item, int32 Count) const
{
	const FDNIItemDef* Def = DNIItems::Find(Item);
	int32 Room = 0;
	for (const FDNIStack& Slot : Slots)
	{
		if (Def && (Slot.IsEmpty() || Slot.Item == Item))
		{
			Room += FMath::Max(0, Def->MaxStack - (Slot.IsEmpty() ? 0 : Slot.Count));
		}
	}
	return Room >= Count;
}

void UDNIInventoryComponent::MoveSlot(int32 From, int32 To)
{
	if (From == To || !Slots.IsValidIndex(From) || !Slots.IsValidIndex(To) || Slots[From].IsEmpty())
	{
		return;
	}
	FDNIStack& A = Slots[From];
	FDNIStack& B = Slots[To];
	const FDNIItemDef* Def = DNIItems::Find(A.Item);
	if (Def && !B.IsEmpty() && A.Item == B.Item && B.Count < Def->MaxStack)
	{
		const int32 Moved = FMath::Min(A.Count, Def->MaxStack - B.Count);
		A.Count -= Moved;
		B.Count += Moved;
		if (A.Count <= 0)
		{
			A = FDNIStack();
		}
	}
	else
	{
		Swap(A, B);
	}
	OnChanged.Broadcast();
}

void UDNIInventoryComponent::Select(int32 HotbarIndex)
{
	const int32 Wanted = FMath::Clamp(HotbarIndex, 0, HotbarSlots - 1);
	if (Wanted != Selected)
	{
		Selected = Wanted;
		OnChanged.Broadcast();
	}
}

void UDNIInventoryComponent::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	int32 Num = Slots.Num();
	Ar << Version << Num;
	if (Ar.IsLoading())
	{
		Slots.Init(FDNIStack(), TotalSlots);
	}
	for (int32 i = 0; i < Num && !Ar.IsError(); ++i)
	{
		FDNIStack Stack = Ar.IsLoading() ? FDNIStack() : Slots[i];
		Ar << Stack.Item << Stack.Count;
		// Items that no longer exist are dropped rather than left unusable.
		if (Ar.IsLoading() && Slots.IsValidIndex(i) && DNIItems::Find(Stack.Item))
		{
			Slots[i] = Stack;
		}
	}
	Ar << Selected;
	if (Ar.IsLoading())
	{
		Selected = FMath::Clamp(Selected, 0, HotbarSlots - 1);
		OnChanged.Broadcast();
	}
}

// ---------------------------------------------------------------- farm state

void UDNIFarmState::AddMoney(int32 Amount)
{
	Money = FMath::Max(0, Money + FMath::Max(0, Amount));
	OnChanged.Broadcast();
}

bool UDNIFarmState::Spend(int32 Amount)
{
	if (Amount < 0 || Money < Amount)
	{
		return false;
	}
	Money -= Amount;
	OnChanged.Broadcast();
	return true;
}

void UDNIFarmState::Reach(FName Milestone)
{
	bool bAlready = false;
	Milestones.Add(Milestone, &bAlready);
	if (!bAlready)
	{
		OnMilestone.Broadcast(Milestone);
		OnChanged.Broadcast();
	}
}

void UDNIFarmState::Count(FName Counter, int32 Amount)
{
	Counters.FindOrAdd(Counter) += Amount;
	OnChanged.Broadcast();
}

void UDNIFarmState::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version << Money << Milestones << Counters;
	if (Ar.IsLoading())
	{
		OnChanged.Broadcast();
	}
}
