#include "Factory/DNICrate.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Factory/DNIBeltItems.h"
#include "Factory/DNIBuildSubsystem.h"
#include "GameFramework/Pawn.h"
#include "Player/DNIHUD.h"

#define LOCTEXT_NAMESPACE "DNICrate"

namespace
{
	/** Four by four to a layer, every other layer turned a little, each fruit slightly off its mark. */
	FTransform PilePlace(int32 Index)
	{
		const int32 Layer = Index / 16;
		const int32 Slot = (Index % 16) * 7 % 16;      // fills here and there instead of row by row
		const double Shift = Layer % 2 ? 4.0 : -2.0;
		const FVector At(
			(Slot % 4 - 1.5) * 17.0 + Shift * 0.6 + FMath::Sin(Index * 5.1) * 1.8,
			(Slot / 4 - 1.5) * 17.0 + Shift * 0.4 + FMath::Cos(Index * 3.7) * 1.8,
			7.0 + Layer * 13.0 + FMath::Sin(Index * 1.9) * 1.5);
		return DNIFactoryArt::FruitAt(At, FQuat(FVector(FMath::Cos(Index * 2.1), FMath::Sin(Index * 2.1), 0.0), FMath::Sin(Index * 1.3) * 0.6));
	}
}

ADNICrate::ADNICrate()
{
	Body = MakePart(TEXT("Body"));
	Pile = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Pile"));
	Pile->SetupAttachment(Root);
	Pile->SetMobility(EComponentMobility::Movable);
	Pile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADNICrate::BeginPlay()
{
	DNIFactoryArt::Dress(Body, TEXT("SM_Fac_Crate"), FVector(88.0, 88.0, 8.0), FVector(0.0, 0.0, 4.0));
	DNIFactoryArt::DressFruit(Pile);
	ShowPile();
	Super::BeginPlay();
}

void ADNICrate::ShowPile()
{
	TArray<FTransform> Places;
	for (int32 i = 0; i < Held; ++i)
	{
		Places.Add(PilePlace(i));
	}
	Pile->ClearInstances();
	if (!Places.IsEmpty())
	{
		Pile->AddInstances(Places, false);
	}
}

bool ADNICrate::TakesFrom(const FIntPoint& FromCell, const FIntPoint& ToCell, double Z) const
{
	return ToCell == UDNIBuildSubsystem::CellOf(GetActorLocation()) && FMath::Abs(GetActorLocation().Z - Z) < 3.0;
}

bool ADNICrate::CanTake(FName Item) const
{
	return Item == DNIItems::Tomato && Held < Capacity;
}

void ADNICrate::Take(FName Item, const FVector& At)
{
	const FVector To = GetActorTransform().TransformPosition(PilePlace(Held).GetLocation()) - FVector(0.0, 0.0, 14.0);
	++Held;
	ShowPile();
	if (ADNIBeltItems* Items = GetWorld()->GetSubsystem<UDNIFactorySubsystem>()->GetItems())
	{
		// The pile grows as the tumbling one lands.
		Pile->RemoveInstance(Held - 1);
		Items->Hop(At - FVector(0.0, 0.0, 16.0), To, 0.35f);
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, this, &ADNICrate::ShowPile, 0.35f, false);
	}
	DNIFactoryArt::Play(this, TEXT("S_Fac_Thud"), GetActorLocation(), 0.5f, FMath::FRandRange(0.9f, 1.1f));
}

FText ADNICrate::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	return Held > 0 ? FText::Format(LOCTEXT("Take", "Take {0} {0}|plural(one=tomato,other=tomatoes)"), Held) : FText::GetEmpty();
}

void ADNICrate::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	UDNIInventoryComponent* Bag = Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	if (!Bag || Held <= 0)
	{
		return;
	}
	const int32 Took = Bag->Add(DNIItems::Tomato, Held);
	Held -= Took;
	if (Took > 0)
	{
		DNIFactoryArt::Play(this, TEXT("S_Fac_Tumble"), GetActorLocation(), 0.7f, 1.1f);
		ShowPile();
	}
	else if (ADNIHUD* HUD = ADNIHUD::Get(this))
	{
		HUD->Notify(LOCTEXT("BagFull", "No room in your bag"));
	}
}

void ADNICrate::GetContents(TArray<FDNIStack>& Out) const
{
	if (Held > 0)
	{
		FDNIStack& Stack = Out.AddDefaulted_GetRef();
		Stack.Item = DNIItems::Tomato;
		Stack.Count = Held;
	}
}

void ADNICrate::ClearContents()
{
	Held = 0;
}

void ADNICrate::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version << Held;
	if (Ar.IsLoading())
	{
		Held = FMath::Clamp(Held, 0, Capacity);
		ShowPile();
	}
}

#undef LOCTEXT_NAMESPACE
