#include "Factory/DNICrate.h"
#include "Player/DNIArt.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Factory/DNIBeltItems.h"
#include "Factory/DNIFactorySubsystem.h"
#include "GameFramework/Pawn.h"
#include "Player/DNIHUD.h"

#define LOCTEXT_NAMESPACE "DNICrate"

namespace
{
	/** Four by four to a layer, every other layer shifted a little, each item slightly off its mark. */
	FTransform PilePlace(int32 Index)
	{
		const int32 Layer = Index / 16;
		const int32 Slot = (Index % 16) * 7 % 16;
		const double Shift = Layer % 2 ? 4.0 : -2.0;
		const FVector At(
			(Slot % 4 - 1.5) * 17.0 + Shift * 0.6 + FMath::Sin(Index * 5.1) * 1.8,
			(Slot / 4 - 1.5) * 17.0 + Shift * 0.4 + FMath::Cos(Index * 3.7) * 1.8,
			12.0 + Layer * 13.0 + FMath::Sin(Index * 1.9) * 1.5);
		return DNIFactoryArt::FruitAt(At, FQuat(FVector(FMath::Cos(Index * 2.1), FMath::Sin(Index * 2.1), 0.0), FMath::Sin(Index * 1.3) * 0.6));
	}
}

ADNICrate::ADNICrate()
{
	Footprint.bFloats = false;
	Box = MakePart(TEXT("Box"));
	Heap = MakePart(TEXT("Heap"), nullptr, false);
	Pile = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Pile"));
	Pile->SetupAttachment(LandingPivot);
	Pile->SetMobility(EComponentMobility::Movable);
	Pile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADNICrate::BeginPlay()
{
	DNIFactoryArt::DressAny(Box, { TEXT("SM_Crate"), TEXT("SM_Fac_Crate") }, FVector(88.0, 88.0, 8.0), FVector(0.0, 0.0, 4.0));
	bool bTomato = true;
	DNIArt::SetMesh(Pile, DNIFactoryArt::BeltMesh(DNIItems::Tomato, bTomato));
	ShowPile();
	Super::BeginPlay();
}

FVector ADNICrate::LocalPoint(int8 From, double Left, double& OutYaw, double& OutPitch) const
{
	// Straight in from the edge it came over, to the middle.
	OutPitch = 0.0;
	if (From == 0)
	{
		OutYaw = 0.0;
		return FVector(-Left, 0.0, DNIGrid::BeltSurface);
	}
	OutYaw = -From * UE_DOUBLE_HALF_PI;
	return FVector(0.0, From * Left, DNIGrid::BeltSurface);
}

int32 ADNICrate::CountOf(FName Item) const
{
	int32 Count = 0;
	for (const FName& Each : Stored)
	{
		Count += Each == Item;
	}
	return Count;
}

int32 ADNICrate::Fill(FName Item, int32 Count)
{
	const int32 Fits = FMath::Clamp(Capacity - GetCount(), 0, Count);
	for (int32 i = 0; i < Fits; ++i)
	{
		Stored.Add(Item);
	}
	ShowPile();
	return Fits;
}

bool ADNICrate::Consume(FName Item, const FVector& At)
{
	if (Stored.Num() >= Capacity)
	{
		return false;
	}
	Stored.Add(Item);
	ShowPile();
	DNIFactoryArt::Play(this, TEXT("Belt.ItemDrop"), GetActorLocation(), 0.6f);
	return true;
}

void ADNICrate::PopSource()
{
	if (!Stored.IsEmpty())
	{
		Stored.RemoveAt(0);
		ShowPile();
	}
}

void ADNICrate::ShowPile()
{
	if (UStaticMesh* Fill = DNIFactoryArt::Mesh(TEXT("SM_Crate_Fill")))
	{
		// Origin at the heap's bottom (z 10 in the crate); 50 items = full height.
		DNIArt::SetMesh(Heap, Fill);
		Heap->SetVisibility(!Stored.IsEmpty());
		Heap->SetRelativeLocation(FVector(0.0, 0.0, 10.0));
		Heap->SetRelativeScale3D(FVector(1.0, 1.0, FMath::Clamp(Stored.Num() / static_cast<double>(Capacity), 0.05, 1.0)));
		Pile->ClearInstances();
		return;
	}
	Heap->SetVisibility(false);
	TArray<FTransform> Places;
	for (int32 i = 0; i < Stored.Num(); ++i)
	{
		Places.Add(PilePlace(i));
	}
	Pile->ClearInstances();
	if (!Places.IsEmpty())
	{
		Pile->AddInstances(Places, false);
	}
}

FText ADNICrate::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	return Stored.Num() > 0 ? FText::Format(LOCTEXT("Take", "Take {0} from the crate"), Stored.Num()) : FText::GetEmpty();
}

void ADNICrate::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	UDNIInventoryComponent* Bag = Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	if (!Bag || Stored.IsEmpty())
	{
		return;
	}
	int32 Took = 0;
	for (int32 i = Stored.Num() - 1; i >= 0; --i)
	{
		if (Bag->Add(Stored[i], 1) == 1)
		{
			Stored.RemoveAt(i);
			++Took;
		}
	}
	if (Took > 0)
	{
		DNIFactoryArt::Play(this, TEXT("Plant.Pick"), GetActorLocation());
		ShowPile();
	}
	else if (ADNIHUD* HUD = ADNIHUD::Get(this))
	{
		HUD->Notify(LOCTEXT("BagFull", "No room in your bag"));
	}
}

void ADNICrate::GetContents(TArray<FDNIStack>& Out) const
{
	Super::GetContents(Out);
	for (const FName& Item : Stored)
	{
		FDNIStack* Stack = Out.FindByPredicate([&Item](const FDNIStack& S) { return S.Item == Item; });
		if (!Stack)
		{
			Stack = &Out.AddDefaulted_GetRef();
			Stack->Item = Item;
		}
		++Stack->Count;
	}
}

void ADNICrate::ClearContents()
{
	Super::ClearContents();
	Stored.Reset();
	ShowPile();
}

void ADNICrate::SaveContents(FArchive& Ar)
{
	Super::SaveContents(Ar);
	int32 Num = Stored.Num();
	Ar << Num;
	if (Ar.IsLoading())
	{
		Stored.Reset();
		Num = FMath::Clamp(Num, 0, Capacity);
	}
	for (int32 i = 0; i < Num && !Ar.IsError(); ++i)
	{
		FName Item = Ar.IsLoading() ? NAME_None : Stored[i];
		Ar << Item;
		if (Ar.IsLoading() && DNIItems::Find(Item))
		{
			Stored.Add(Item);
		}
	}
	if (Ar.IsLoading())
	{
		ShowPile();
	}
}

#undef LOCTEXT_NAMESPACE
