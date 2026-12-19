#include "Factory/DNIBeltItems.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Core/DNIGame.h"
#include "Factory/DNIBuildable.h"
#include "Factory/DNIFactorySubsystem.h"
#include "Player/DNIArt.h"

ADNIBeltItems::ADNIBeltItems()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ADNIBeltItems::FKind& ADNIBeltItems::KindOf(FName Item)
{
	if (FKind* Found = Kinds.Find(Item))
	{
		return *Found;
	}
	FKind& Kind = Kinds.Add(Item);
	UInstancedStaticMeshComponent* Mesh = NewObject<UInstancedStaticMeshComponent>(this);
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetUsingAbsoluteLocation(true);
	Mesh->SetUsingAbsoluteRotation(true);
	Mesh->SetUsingAbsoluteScale(true);
	DNIArt::SetMesh(Mesh, DNIFactoryArt::BeltMesh(Item, Kind.bTomatoStyle));
	Mesh->RegisterComponent();
	if (Kind.bTomatoStyle)
	{
		DNIFactoryArt::DressFruit(Mesh);
	}
	Meshes.Add(Mesh);
	Kind.Mesh = Mesh;
	return Kind;
}

void ADNIBeltItems::Hop(const FVector& From, const FVector& To, float Seconds, float Delay, FName Item)
{
	Hops.Add({ From, To, -Delay, FMath::Max(Seconds, 0.05f), Item.IsNone() ? DNIItems::Tomato : Item });
}

void ADNIBeltItems::Begin()
{
	for (TPair<FName, FKind>& Pair : Kinds)
	{
		Pair.Value.Now.Reset();
	}
}

void ADNIBeltItems::Add(FName Item, const FTransform& Where)
{
	KindOf(Item).Now.Add(Where);
}

void ADNIBeltItems::Finish(float DeltaTime)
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
		if (Hop.Time < 0.f)
		{
			continue;      // waiting its turn: not shown yet
		}
		const double T = FMath::Clamp(Hop.Time / Hop.Seconds, 0.f, 1.f);
		const double Rise = 14.0 + FVector::Dist(Hop.From, Hop.To) * 0.12;
		const FVector At = FMath::Lerp(Hop.From, Hop.To, T) + FVector(0.0, 0.0, Rise * 4.0 * T * (1.0 - T));
		const FVector Along = (Hop.To - Hop.From).GetSafeNormal2D();
		const FQuat Tumble(FVector(-Along.Y, Along.X, 0.0).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector), T * 4.0);
		FKind& Kind = KindOf(Hop.Item);
		Kind.Now.Add(Kind.bTomatoStyle ? DNIFactoryArt::FruitAt(At, Tumble) : FTransform(Tumble, At));
	}

	Drawn = 0;
	for (TPair<FName, FKind>& Pair : Kinds)
	{
		UInstancedStaticMeshComponent* Mesh = Pair.Value.Mesh;
		TArray<FTransform>& Now = Pair.Value.Now;
		Drawn += Now.Num();
		const int32 Have = Mesh->GetInstanceCount();
		if (Have == 0 && Now.IsEmpty())
		{
			continue;
		}
		if (Now.Num() > Have)
		{
			const TArray<FTransform> Extra(Now.GetData() + Have, Now.Num() - Have);
			Mesh->AddInstances(Extra, false, true);
		}
		else if (Now.Num() < Have)
		{
			TArray<int32> Gone;
			for (int32 i = Now.Num(); i < Have; ++i)
			{
				Gone.Add(i);
			}
			Mesh->RemoveInstances(Gone);
		}
		if (!Now.IsEmpty())
		{
			Mesh->BatchUpdateInstancesTransforms(0, Now, true, true, false);
		}
	}
}

UInstancedStaticMeshComponent* ADNIBeltItems::PillarPart(int32 Index, UStaticMesh* Mesh)
{
	while (Pillars.Num() <= Index)
	{
		UInstancedStaticMeshComponent* Part = NewObject<UInstancedStaticMeshComponent>(this);
		Part->SetupAttachment(RootComponent);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);     // they straddle; they never block
		Part->SetCanEverAffectNavigation(false);
		Part->SetUsingAbsoluteLocation(true);
		Part->SetUsingAbsoluteRotation(true);
		Part->SetUsingAbsoluteScale(true);
		Part->RegisterComponent();
		Pillars.Add(Part);
	}
	UInstancedStaticMeshComponent* Part = Pillars[Index];
	if (Part->GetStaticMesh() != Mesh)
	{
		DNIArt::SetMesh(Part, Mesh);
	}
	return Part;
}

void ADNIBeltItems::SetSupports(const TArray<FDNISupport>& Supports)
{
	// FACTORYART's support comes in three parts so nothing is stretched: a bar on top (hangs 40), legs (100 a piece, scaled), feet.
	UStaticMesh* Top = DNIFactoryArt::Mesh(TEXT("SM_Belt_SupportTop"));
	UStaticMesh* Leg = DNIFactoryArt::Mesh(TEXT("SM_Belt_SupportLeg"));
	UStaticMesh* Foot = DNIFactoryArt::Mesh(TEXT("SM_Belt_SupportFoot"));
	TArray<FTransform> Tops, Legs, Feet, Grey;
	for (const FDNISupport& Support : Supports)
	{
		const double Height = Support.Top - Support.Base.Z;
		const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(Support.Yaw));
		if (Height < 45.0)
		{
			continue;      // a belt on the floor needs none: its bar would sink into the ground and leave lone foot plates showing
		}
		if (Top && Leg && Foot)
		{
			Tops.Add(FTransform(Turn, FVector(Support.Base.X, Support.Base.Y, Support.Top)));
			if (Height > 40.0)
			{
				Legs.Add(FTransform(Turn, FVector(Support.Base.X, Support.Base.Y, Support.Top - 40.0), FVector(1.0, 1.0, (Height - 40.0) / 100.0)));
			}
			Feet.Add(FTransform(Turn, Support.Base));
			continue;
		}
		// Grey stand-in: two legs at the cell's sides and a bar across under the belt, so a ground belt runs between them.
		for (const double Side : { -47.0, 47.0 })
		{
			const FVector At = FVector(Support.Base.X, Support.Base.Y, (Support.Base.Z + Support.Top) * 0.5) + Turn.RotateVector(FVector(0.0, Side, 0.0));
			Grey.Add(FTransform(Turn, At, FVector(0.07, 0.07, Height / 100.0)));
		}
		Grey.Add(FTransform(Turn, FVector(Support.Base.X, Support.Base.Y, Support.Top - 3.0), FVector(0.1, 1.0, 0.06)));
	}
	const auto Fill = [this](int32 Index, UStaticMesh* Mesh, const TArray<FTransform>& Where)
	{
		if (Where.IsEmpty() && !Pillars.IsValidIndex(Index))
		{
			return;
		}
		UInstancedStaticMeshComponent* Part = PillarPart(Index, Mesh ? Mesh : DNIArt::Shape(TEXT("Cube")));
		Part->ClearInstances();
		if (!Where.IsEmpty())
		{
			Part->AddInstances(Where, false, true);
		}
	};
	Fill(0, Top, Tops);
	Fill(1, Leg, Legs);
	Fill(2, Foot, Feet);
	Fill(3, nullptr, Grey);
}
