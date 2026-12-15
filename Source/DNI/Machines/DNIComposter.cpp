#include "Machines/DNIComposter.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DNIGame.h"
#include "Core/DNITypes.h"
#include "Crops/DNICropDefs.h"
#include "Engine/World.h"
#include "Factory/DNIGrid.h"
#include "GameFramework/Pawn.h"
#include "Machines/DNIMachine.h"
#include "Machines/DNIMachineLinks.h"
#include "Player/DNIArt.h"
#include "Player/DNIHUD.h"

#define LOCTEXT_NAMESPACE "DNIComposter"

namespace
{
	const FName FertiliserItem(TEXT("Fertiliser"));
	constexpr double BinHeight = 90.0; // SM_Mac_Composter
}

ADNIComposter::ADNIComposter()
{
	Footprint.bFloats = false;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickInterval = 0.25f;
	Bin = MakePart(TEXT("Bin"));
	Fill = MakePart(TEXT("Fill"), nullptr, false);
	SackPile = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SackPile"));
	SackPile->SetupAttachment(Root);
	SackPile->SetMobility(EComponentMobility::Movable);
	SackPile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADNIComposter::BeginPlay()
{
	DNIFactoryArt::Dress(Bin, TEXT("SM_Mac_Composter"), FVector(88.0, 88.0, BinHeight), FVector(0.0, 0.0, BinHeight * 0.5));
	if (!DNIArt::Mesh(TEXT("SM_Mac_Composter")))
	{
		DNIMachineArt::Paint(Bin, TEXT("M_Wood"));
	}
	if (UStaticMesh* Heap = DNIArt::Mesh(TEXT("SM_Mac_CompostFill")))
	{
		Fill->SetStaticMesh(Heap);
	}
	else
	{
		Fill->SetStaticMesh(DNIArt::Shape(TEXT("Cube")));
		DNIMachineArt::Paint(Fill, TEXT("M_Soil"));
	}
	UStaticMesh* Sack = DNIArt::Mesh(TEXT("SM_Item_Fertiliser"));
	if (!Sack)
	{
		bool bTomato = false;
		Sack = DNIFactoryArt::BeltMesh(FertiliserItem, bTomato);
	}
	SackPile->SetStaticMesh(Sack);
	Show();
	Super::BeginPlay();
	SetActorTickEnabled(!IsGhost());
}

FVector ADNIComposter::LocalPoint(int8 From, double Left, double& OutYaw, double& OutPitch) const
{
	// Straight in from the edge it came over, to the middle, where it drops into the bin.
	OutPitch = 0.0;
	if (From == 0)
	{
		OutYaw = 0.0;
		return FVector(-Left, 0.0, DNIGrid::BeltSurface);
	}
	OutYaw = -From * UE_DOUBLE_HALF_PI;
	return FVector(0.0, From * Left, DNIGrid::BeltSurface);
}

bool ADNIComposter::Consume(FName Item, const FVector& At)
{
	// Produce only (seeds and fertiliser wait on the belt), and only while there is room.
	if (!DNICrops::FromProduce(Item) || Produce >= MaxProduce)
	{
		return false;
	}
	++Produce;
	Show();
	DNIMachineLinks::PlaySfx(this, TEXT("Place.Soil"), GetActorLocation(), 0.5f);
	return true;
}

FName ADNIComposter::PeekSource() const
{
	return Sacks > 0 ? FertiliserItem : NAME_None;
}

void ADNIComposter::PopSource()
{
	if (Sacks > 0)
	{
		--Sacks;
		Show();
	}
}

void ADNIComposter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!IsGhost() && !IsActorTickEnabled())
	{
		SetActorTickEnabled(true); // BUILDER's base turns ticking off after the landing bounce
	}
	if (IsGhost())
	{
		return;
	}
	if (Produce >= ProducePerSack && Sacks < MaxSacks)
	{
		Rot += DeltaTime;
		if (Rot >= RotSeconds)
		{
			Rot = 0.f;
			Produce -= ProducePerSack;
			++Sacks;
			++Made;
			DNIMachineLinks::Count(GetWorld(), TEXT("Composted"));
			DNIMachineLinks::PlaySfx(this, TEXT("Composter_Done"), GetActorLocation(), 0.8f);
			Show();
		}
	}
	else
	{
		Rot = 0.f;
	}
	// The heap breathes a little while it works.
	Steam = FMath::FInterpTo(Steam, Rot > 0.f ? 1.f : 0.f, DeltaTime, 2.f);
	if (Steam > 0.01f)
	{
		Show();
	}
}

void ADNIComposter::Show()
{
	const double Full = FMath::Clamp(Produce / static_cast<double>(MaxProduce), 0.0, 1.0);
	const double Breath = 1.0 + 0.03 * Steam * FMath::Sin(GetGameTimeSinceCreation() * 2.0);
	Fill->SetVisibility(Produce > 0);
	if (DNIArt::Mesh(TEXT("SM_Mac_CompostFill")))
	{
		// FACTORYART's heap: top at its origin, hanging 60 down. Origin at the fill level, z 52 when full.
		Fill->SetRelativeLocation(FVector(0.0, 0.0, FMath::Lerp(10.0, 52.0, Full) * Breath));
		Fill->SetRelativeScale3D(FVector(1.0, 1.0, FMath::Max(0.05, Full)));
	}
	else
	{
		const double Height = FMath::Max(2.0, Full * (BinHeight - 16.0));
		Fill->SetRelativeLocation(FVector(0.0, 0.0, 8.0 + Height * 0.5));
		Fill->SetRelativeScale3D(FVector(0.78, 0.78, Height / 100.0 * Breath));
	}
	// Finished sacks stack by the front hatch.
	SackPile->ClearInstances();
	for (int32 i = 0; i < Sacks; ++i)
	{
		const FVector At(32.0 + (i % 2) * 8.0, (i % 3 - 1) * 20.0, BinHeight + (i / 3) * 14.0);
		SackPile->AddInstance(FTransform(FRotator(0.0, i * 37.0, 0.0), At, FVector(0.9)));
	}
}

FText ADNIComposter::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	if (Sacks > 0)
	{
		return FText::Format(LOCTEXT("Take", "Take {0} fertiliser. Compost: {1} of {2} produce"), Sacks, Produce, MaxProduce);
	}
	if (Produce >= ProducePerSack)
	{
		return FText::Format(LOCTEXT("Working", "Composting: {0} produce, next fertiliser in {1} s"), Produce, FMath::CeilToInt32(RotSeconds - Rot));
	}
	return FText::Format(LOCTEXT("Waiting", "Composter: {0} of {1} produce. Every {1} make a fertiliser sack (belt it in)"), Produce, ProducePerSack);
}

void ADNIComposter::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	UDNIInventoryComponent* Bag = Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	if (!Bag || Sacks <= 0)
	{
		return;
	}
	const int32 Took = Bag->Add(FertiliserItem, Sacks);
	if (Took > 0)
	{
		Sacks -= Took;
		Show();
		DNIMachineLinks::PlaySfx(this, TEXT("Plant.Pick"), GetActorLocation());
	}
	else if (ADNIHUD* HUD = ADNIHUD::Get(this))
	{
		HUD->Notify(LOCTEXT("BagFull", "No room in your bag"));
	}
}

void ADNIComposter::GetContents(TArray<FDNIStack>& Out) const
{
	Super::GetContents(Out);
	if (Sacks > 0)
	{
		FDNIStack& Stack = Out.AddDefaulted_GetRef();
		Stack.Item = FertiliserItem;
		Stack.Count = Sacks;
	}
}

void ADNIComposter::ClearContents()
{
	Super::ClearContents();
	Produce = 0;
	Sacks = 0;
	Rot = 0.f;
	Show();
}

void ADNIComposter::SaveContents(FArchive& Ar)
{
	Super::SaveContents(Ar);
	int32 Version = 1;
	Ar << Version << Produce << Sacks << Rot << Made;
	if (Ar.IsLoading())
	{
		Produce = FMath::Clamp(Produce, 0, MaxProduce);
		Sacks = FMath::Clamp(Sacks, 0, MaxSacks);
		Show();
	}
}

#undef LOCTEXT_NAMESPACE
