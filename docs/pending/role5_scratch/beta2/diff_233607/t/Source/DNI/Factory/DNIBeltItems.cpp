#include "Factory/DNIBeltItems.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Factory/DNIBuildable.h"

ADNIBeltItems::ADNIBeltItems()
{
	PrimaryActorTick.bCanEverTick = false;
	Fruit = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Fruit"));
	RootComponent = Fruit;
	Fruit->SetMobility(EComponentMobility::Movable);
	Fruit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fruit->SetCanEverAffectNavigation(false);
}

void ADNIBeltItems::BeginPlay()
{
	Super::BeginPlay();
	DNIFactoryArt::DressFruit(Fruit);
}

void ADNIBeltItems::Hop(const FVector& From, const FVector& To, float Seconds, float Delay)
{
	Hops.Add({ From, To, -Delay, FMath::Max(Seconds, 0.05f) });
}

void ADNIBeltItems::Draw(TArray<FTransform>&& OnBelts, float DeltaTime)
{
	for (int32 i = Hops.Num() - 1; i >= 0; --i)
	{
		FHop& Hop = Hops[i];
		Hop.Time += DeltaTime;
		if (Hop.Time >= Hop.Seconds)
		{
			Hops.RemoveAtSwap(i);
			continue;
		}
		const double T = FMath::Clamp(Hop.Time / Hop.Seconds, 0.f, 1.f);
		const double Rise = 14.0 + FVector::Dist(Hop.From, Hop.To) * 0.12;
		const FVector At = FMath::Lerp(Hop.From, Hop.To, T) + FVector(0.0, 0.0, Rise * 4.0 * T * (1.0 - T));
		const FVector Along = (Hop.To - Hop.From).GetSafeNormal2D();
		const FQuat Tumble(FVector(-Along.Y, Along.X, 0.0).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector), T * 4.0);
		// Waiting its turn: not shown yet.
		OnBelts.Add(Hop.Time < 0.f ? FTransform(FQuat::Identity, Hop.From, FVector::ZeroVector) : DNIFactoryArt::FruitAt(At, Tumble));
	}

	const int32 Have = Fruit->GetInstanceCount();
	if (Have == 0 && OnBelts.IsEmpty())
	{
		return;
	}
	if (OnBelts.Num() > Have)
	{
		const TArray<FTransform> Extra(OnBelts.GetData() + Have, OnBelts.Num() - Have);
		Fruit->AddInstances(Extra, false, true);
	}
	else if (OnBelts.Num() < Have)
	{
		TArray<int32> Gone;
		for (int32 i = OnBelts.Num(); i < Have; ++i)
		{
			Gone.Add(i);
		}
		Fruit->RemoveInstances(Gone);
	}
	if (!OnBelts.IsEmpty())
	{
		Fruit->BatchUpdateInstancesTransforms(0, OnBelts, true, true, false);
	}
}
