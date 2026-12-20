#include "Crops/DNICropBed.h"

#include "Audio/DNIAudioSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Crops/DNICropDefs.h"
#include "Crops/DNICropPlant.h"
#include "Crops/DNICropSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Player/DNIArt.h"

#define LOCTEXT_NAMESPACE "DNICropBed"

ADNICropBed::ADNICropBed()
{
	PrimaryActorTick.bCanEverTick = true;
	Soil = MakePart(TEXT("Soil"), nullptr, false);
	for (int32 i = 0; i < 4; ++i)
	{
		Walls.Add(MakePart(*FString::Printf(TEXT("Wall%d"), i), nullptr, false));
		Posts.Add(MakePart(*FString::Printf(TEXT("Post%d"), i), nullptr, false));
	}
	// One simple box does the blocking: the player cannot walk over a bed, light stops on it, and looks go through to the plant.
	Block = CreateDefaultSubobject<UBoxComponent>(TEXT("Block"));
	Block->SetupAttachment(Root);
	Block->InitBoxExtent(FVector(49.0, 49.0, SoilTop * 0.5));
	Block->SetRelativeLocation(FVector(0.0, 0.0, SoilTop * 0.5));
	Block->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Block->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Block->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Block->SetCanEverAffectNavigation(false);
	InitFootprint(this);
}

FIntPoint ADNICropBed::SideStep(int32 Side)
{
	static const FIntPoint Steps[4] = { FIntPoint(1, 0), FIntPoint(0, 1), FIntPoint(-1, 0), FIntPoint(0, -1) };
	return Steps[((Side % 4) + 4) % 4];
}

FIntVector ADNICropBed::GetCell() const
{
	return UDNICropSubsystem::CellOf(GetActorLocation());
}

bool ADNICropBed::CanPickUp(FText& Why) const
{
	if (Plant && Plant->IsPlanted())
	{
		Why = NSLOCTEXT("DNICropBed", "GrowingHere", "Something is growing here. Pick it (E), or hold E to dig it up, then pick up the bed.");
		return false;
	}
	return Super::CanPickUp(Why);
}

FVector ADNICropBed::GetRowLightTarget(const ADNICropBed* Bed)
{
	if (!Bed)
	{
		return FVector::ZeroVector;
	}
	const UWorld* World = Bed->GetWorld();
	const FIntVector Cell = Bed->GetCell();
	TArray<const ADNICropBed*> Best = { Bed };
	int32 BestAt = 0;
	for (const FIntVector Step : { FIntVector(1, 0, 0), FIntVector(0, 1, 0) })
	{
		// The straight run of beds through this one along Step, up to 4 each way.
		TArray<const ADNICropBed*> Run;
		for (int32 i = -4; i <= 4; ++i)
		{
			const ADNICropBed* Other = i == 0 ? Bed : FindAt(World, Cell + Step * i);
			if (Other)
			{
				Run.Add(Other);
			}
			else if (i < 0)
			{
				Run.Reset();
			}
			else
			{
				break;
			}
		}
		if (Run.Num() > Best.Num())
		{
			Best = Run;
			BestAt = Run.IndexOfByKey(Bed);
		}
	}
	// Three at most, centred on the bed looked at, kept inside the run.
	const int32 Count = FMath::Min(3, Best.Num());
	const int32 First = FMath::Clamp(BestAt - Count / 2, 0, Best.Num() - Count);
	FVector Sum = FVector::ZeroVector;
	for (int32 i = First; i < First + Count; ++i)
	{
		Sum += Best[i]->GetActorLocation();
	}
	return Sum / Count + FVector(0.0, 0.0, SoilTop);
}

void ADNICropBed::DressPart(UStaticMeshComponent* Part, const TCHAR* MeshName, const FVector& GreySize, const FVector& GreyCentre, double Yaw)
{
	// Everything is set in world axes, so a bed turned by the placement still shows its walls on the right sides.
	if (UStaticMesh* Art = DNICrops::CachedMesh(MeshName))
	{
		DNIArt::SetMesh(Part, Art);
		Part->SetWorldRotation(FRotator(0.0, Yaw, 0.0));
		Part->SetRelativeLocation(FVector::ZeroVector);
		Part->SetRelativeScale3D(FVector::OneVector);
	}
	else
	{
		DNIArt::SetMesh(Part, DNIArt::Shape(TEXT("Cube")));
		Part->SetWorldRotation(FRotator::ZeroRotator);
		Part->SetRelativeLocation(GreyCentre);
		Part->SetRelativeScale3D(GreySize / 100.0);
	}
}

void ADNICropBed::RefreshWalls()
{
	if (!Soil || !GetWorld())
	{
		return;
	}
	const UDNICropSubsystem* Beds = GetWorld()->GetSubsystem<UDNICropSubsystem>();
	const FIntVector Cell = GetCell();
	const auto HasBed = [&](int32 DX, int32 DY)
	{
		const ADNICropBed* Other = Beds ? Beds->Find(FIntVector(Cell.X + DX, Cell.Y + DY, Cell.Z)) : nullptr;
		return Other && Other != this;
	};
	bool bWall[4];
	for (int32 Side = 0; Side < 4; ++Side)
	{
		bWall[Side] = !HasBed(SideStep(Side).X, SideStep(Side).Y);
	}
	DressPart(Soil, TEXT("SM_Bed_Soil"), FVector(98.0, 98.0, SoilTop), FVector(0.0, 0.0, SoilTop * 0.5), 0.0);
	for (int32 Side = 0; Side < 4; ++Side)
	{
		const FIntPoint Step = SideStep(Side);
		const FVector Centre(Step.X * 46.0, Step.Y * 46.0, 19.0);
		const FVector Size(Step.X != 0 ? 8.0 : 100.0, Step.Y != 0 ? 8.0 : 100.0, 38.0);
		DressPart(Walls[Side], TEXT("SM_Bed_Wall"), Size, Centre, Side * 90.0);
		Walls[Side]->SetVisibility(bWall[Side]);

		// The post at the corner between this side and the next one.
		const FIntPoint Next = SideStep(Side + 1);
		const bool bDiagonal = HasBed(Step.X + Next.X, Step.Y + Next.Y);
		const bool bPost = bWall[Side] || bWall[(Side + 1) % 4] || !bDiagonal;
		DressPart(Posts[Side], TEXT("SM_Bed_Post"), FVector(10.0, 10.0, 44.0), FVector((Step.X + Next.X) * 45.0, (Step.Y + Next.Y) * 45.0, 22.0), Side * 90.0);
		Posts[Side]->SetVisibility(bPost);
	}
}

void ADNICropBed::BeginPlay()
{
	Super::BeginPlay();
	LastCell = GetCell();
	if (IsGhost())
	{
		// A ghost follows the cursor: walls must follow what is next to it.
		RefreshWalls();
		return;
	}
	SetActorTickEnabled(false);
	// Placed by the player, not loaded from a save: the tutorial counts it.
	if (GetWorld()->GetTimeSeconds() > 3.0)
	{
		if (UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>())
		{
			Farm->Count(TEXT("BedPlaced"));
		}
	}
	const FVector At = GetActorLocation() + FVector(0.0, 0.0, SoilTop);
	Plant = GetWorld()->SpawnActorDeferred<ADNICropPlant>(ADNICropPlant::StaticClass(), FTransform(FRotator::ZeroRotator, At), this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Plant)
	{
		Plant->FinishSpawning(FTransform(FRotator::ZeroRotator, At));
	}
	if (UDNICropSubsystem* Beds = GetWorld()->GetSubsystem<UDNICropSubsystem>())
	{
		Beds->Add(this);
		bRegistered = true;
	}
}

void ADNICropBed::EndPlay(const EEndPlayReason::Type Reason)
{
	if (bRegistered)
	{
		if (UDNICropSubsystem* Beds = GetWorld() ? GetWorld()->GetSubsystem<UDNICropSubsystem>() : nullptr)
		{
			Beds->Remove(this);
		}
		bRegistered = false;
	}
	if (Plant)
	{
		Plant->Destroy();
		Plant = nullptr;
	}
	Super::EndPlay(Reason);
}

void ADNICropBed::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsGhost() && GetCell() != LastCell)
	{
		LastCell = GetCell();
		RefreshWalls();
	}
}

ADNICropBed* ADNICropBed::FindAt(const UWorld* World, const FIntVector& Cell)
{
	const UDNICropSubsystem* Beds = World ? World->GetSubsystem<UDNICropSubsystem>() : nullptr;
	return Beds ? Beds->Find(Cell) : nullptr;
}

ADNICropBed* ADNICropBed::FindAt(const UWorld* World, const FVector& At)
{
	if (ADNICropBed* Bed = FindAt(World, UDNICropSubsystem::CellOf(At)))
	{
		return Bed;
	}
	// A point inside the plant or on the soil is higher than the floor of its level: try the level below too.
	FIntVector Below = UDNICropSubsystem::CellOf(At - FVector(0.0, 0.0, 100.0));
	return FindAt(World, Below);
}

void ADNICropBed::WaterAt(const UWorld* World, const FVector& Where, float Amount)
{
	if (ADNICropBed* Bed = FindAt(World, Where))
	{
		if (Bed->Plant)
		{
			Bed->Plant->AddWater(Amount);
		}
	}
}

void ADNICropBed::AddWaterAt(const FVector& Where, float Amount)
{
	const FVector Local = Where - GetActorLocation();
	if (Plant && FMath::Abs(Local.X) < 58.0 && FMath::Abs(Local.Y) < 58.0 && Local.Z > -12.0 && Local.Z < 160.0)
	{
		Plant->AddWater(Amount);
	}
}

bool ADNICropBed::IsRipe() const
{
	return Plant && Plant->HasRipeFruit();
}

bool ADNICropBed::IsEmpty() const
{
	return !Plant || !Plant->IsPlanted();
}

bool ADNICropBed::PlantSeedItem(FName SeedItem)
{
	const FDNICropDef* Def = DNICrops::FromSeed(SeedItem);
	return Def && Plant && Plant->PlantCrop(Def->Id);
}

float ADNICropBed::GetMoisture() const
{
	return Plant ? Plant->GetMoisture() : 1.f;
}

FName ADNICropBed::Harvest(int32& OutCount, APawn* PickerOrNull)
{
	OutCount = 0;
	return Plant ? Plant->Harvest(OutCount, PickerOrNull) : NAME_None;
}

FVector ADNICropBed::GetFruitWorldLocation() const
{
	return Plant ? Plant->GetFruitWorldLocation() : GetActorLocation() + FVector(0.0, 0.0, SoilTop);
}

bool ADNICropBed::Fertilise(APawn* Player)
{
	UDNIInventoryComponent* Inventory = Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	if (!Inventory || IsFertilised() || !Inventory->Remove(DNICrops::Fertiliser))
	{
		return false;
	}
	return FertiliseAuto();
}

bool ADNICropBed::FertiliseAuto()
{
	if (IsFertilised())
	{
		return false;
	}
	FertiliserLeft = DNICrops::FertiliserHarvests;
	UDNIAudioSubsystem::Sfx(this, TEXT("Place.Soil"), GetActorLocation());
	if (UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>())
	{
		Farm->Count(TEXT("Fertilise"));
	}
	return true;
}

void ADNICropBed::ConsumeFertiliser()
{
	FertiliserLeft = FMath::Max(0, FertiliserLeft - 1);
}

FText ADNICropBed::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	return Plant ? Plant->GetInteractHint(Player, Part) : FText::GetEmpty();
}

void ADNICropBed::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	if (Plant)
	{
		Plant->Interact(Player, Part);
	}
}

void ADNICropBed::GetContents(TArray<FDNIStack>& Out) const
{
	// Picking the bed up gives the seed back (money spent is never lost).
	if (Plant && Plant->IsPlanted() && Plant->GetDef())
	{
		FDNIStack Seed;
		Seed.Item = Plant->GetDef()->SeedItem;
		Seed.Count = 1;
		Out.Add(Seed);
	}
}

void ADNICropBed::ClearContents()
{
	if (Plant && Plant->IsPlanted())
	{
		Plant->DigUp(nullptr);
	}
}

#if !DNI_CROPS_SAVECONTENTS
void ADNICropBed::SaveState(FArchive& Ar)
{
	Super::SaveState(Ar);
	SaveBed(Ar);
}
#endif

void ADNICropBed::SaveBed(FArchive& Ar)
{
	int32 Version = 2;
	Ar << Version << FertiliserLeft << LastSeed;
	if (Plant)
	{
		Plant->SaveSpot(Ar);
	}
}

#undef LOCTEXT_NAMESPACE
