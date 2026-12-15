#include "Factory/DNIHopper.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Factory/DNIBeltItems.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Factory/DNIConveyor.h"
#include "Factory/DNIFactorySubsystem.h"
#include "GameFramework/Pawn.h"

#define LOCTEXT_NAMESPACE "DNIHopper"

namespace
{
	constexpr float FeedSeconds = 1.1f;
	constexpr float MinBeltSpeed = 4.f;
	constexpr double FunnelFloor = 62.0;
	/** The spout lets go this far onto the belt, so nothing is ever seen halfway through the steel. */
	constexpr double SpoutReach = 0.0;

	/** Layers of a ring and a middle, wider towards the rim, as tomatoes settle in a funnel. */
	FTransform PilePlace(int32 Index)
	{
		const int32 Rings[] = { 3, 6, 10, 12, 12 };
		int32 Layer = 0;
		int32 Left = Index;
		while (Layer < 4 && Left >= Rings[Layer])
		{
			Left -= Rings[Layer++];
		}
		const double Radius = 7.0 + Layer * 6.4;
		const double Inner = Layer >= 2 && Left % 3 == 0 ? 0.42 : 1.0;
		const double Angle = (Left + Layer * 0.5) * UE_DOUBLE_TWO_PI / Rings[Layer];
		const FVector At(FMath::Cos(Angle) * Radius * Inner, FMath::Sin(Angle) * Radius * Inner, FunnelFloor + Layer * 8.5 + (Inner < 1.0 ? 3.0 : 0.0));
		return DNIFactoryArt::FruitAt(At, FQuat(FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0), FMath::Sin(Index * 2.4) * 0.5));
	}
}

ADNIHopper::ADNIHopper()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = MakePart(TEXT("Body"));
	Pile = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Pile"));
	Pile->SetupAttachment(Body);
	Pile->SetMobility(EComponentMobility::Movable);
	Pile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADNIHopper::BeginPlay()
{
	DNIFactoryArt::Dress(Body, TEXT("SM_Fac_Hopper"), FVector(80.0, 80.0, 60.0), FVector(0.0, 0.0, 30.0));
	if (!DNIFactoryArt::Mesh(TEXT("SM_Fac_Hopper")))
	{
		Pile->SetAbsolute(false, false, true);      // the stand-in box is stretched, its contents are not
	}
	DNIFactoryArt::DressFruit(Pile);
	ShowPile();
	Super::BeginPlay();
}

FIntPoint ADNIHopper::GetNextCell() const
{
	return UDNIBuildSubsystem::CellOf(GetActorLocation() + GetActorForwardVector() * UDNIBuildSubsystem::Cell);
}

int32 ADNIHopper::Fill(int32 InCount)
{
	const int32 Put = FMath::Clamp(InCount, 0, Capacity - Held);
	if (Put > 0)
	{
		Held += Put;
		Shake = 1.f;
		ShowPile();
	}
	return Put;
}

void ADNIHopper::Feed(float DeltaTime)
{
	Wait = FMath::Max(0.f, Wait - DeltaTime);
	ADNIConveyor* Belt = Next.Get();
	if (Held <= 0 || Wait > 0.f || !Belt || Belt->Speed < MinBeltSpeed || Belt->RoomFor(NextFrom) < UDNIFactorySubsystem::Spacing)
	{
		return;
	}
	--Held;
	Wait = FeedSeconds;
	Shake = FMath::Max(Shake, 0.45f);
	Belt->Enter(DNIItems::Tomato, NextFrom, ADNIConveyor::LengthFor(NextFrom) - SpoutReach, static_cast<uint16>(FMath::Rand()), 0.f);
	DNIFactoryArt::Play(this, TEXT("S_Fac_PopOut"), GetActorLocation() + GetActorForwardVector() * 50.0, 0.45f, FMath::FRandRange(0.9f, 1.15f));
	ShowPile();
}

void ADNIHopper::ShowPile()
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

void ADNIHopper::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Shake > 0.f)
	{
		Shake = FMath::Max(0.f, Shake - DeltaTime * 2.6f);
		const double Time = GetWorld()->GetTimeSeconds();
		Body->SetRelativeRotation(FRotator(FMath::Sin(Time * 47.0) * Shake * 1.1, 0.0, FMath::Cos(Time * 39.0) * Shake * 1.1));
	}
}

FText ADNIHopper::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	const UDNIInventoryComponent* Bag = Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	const int32 Have = Bag ? Bag->CountOf(DNIItems::Tomato) : 0;
	if (Have > 0)
	{
		return Held >= Capacity ? LOCTEXT("Full", "The hopper is full")
			: FText::Format(LOCTEXT("Tip", "Tip in {0} {0}|plural(one=tomato,other=tomatoes)"), FMath::Min(Have, Capacity - Held));
	}
	return Held > 0 ? FText::Format(LOCTEXT("Take", "Take {0} {0}|plural(one=tomato,other=tomatoes) back"), Held) : LOCTEXT("Empty", "Bring tomatoes to tip in");
}

void ADNIHopper::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	UDNIInventoryComponent* Bag = Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	if (!Bag)
	{
		return;
	}
	const int32 Have = Bag->CountOf(DNIItems::Tomato);
	if (Have > 0)
	{
		const int32 Put = FMath::Min(Have, Capacity - Held);
		if (Put > 0 && Bag->Remove(DNIItems::Tomato, Put))
		{
			Fill(Put);
			if (ADNIBeltItems* Items = GetWorld()->GetSubsystem<UDNIFactorySubsystem>()->GetItems())
			{
				const FVector Hands = Player->GetPawnViewLocation() + Player->GetActorForwardVector() * 35.0 - FVector(0.0, 0.0, 30.0);
				for (int32 i = 0; i < FMath::Min(Put, 12); ++i)
				{
					Items->Hop(Hands + FMath::VRand() * 8.0, GetActorLocation() + FVector(FMath::RandRange(-18, 18), FMath::RandRange(-18, 18), 88.0), 0.38f, i * 0.045f);
				}
			}
			DNIFactoryArt::Play(this, TEXT("S_Fac_Tumble"), GetActorLocation(), 0.8f);
		}
	}
	else if (Held > 0)
	{
		const int32 Took = Bag->Add(DNIItems::Tomato, Held);
		Held -= Took;
		if (Took > 0)
		{
			DNIFactoryArt::Play(this, TEXT("S_Fac_PopOut"), GetActorLocation(), 0.6f);
			ShowPile();
		}
	}
}

void ADNIHopper::GetContents(TArray<FDNIStack>& Out) const
{
	if (Held > 0)
	{
		FDNIStack& Stack = Out.AddDefaulted_GetRef();
		Stack.Item = DNIItems::Tomato;
		Stack.Count = Held;
	}
}

void ADNIHopper::ClearContents()
{
	Held = 0;
}

void ADNIHopper::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version << Held << Wait;
	if (Ar.IsLoading())
	{
		Held = FMath::Clamp(Held, 0, Capacity);
		ShowPile();
	}
}

#undef LOCTEXT_NAMESPACE
