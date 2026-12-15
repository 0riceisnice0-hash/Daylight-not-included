#include "Crops/DNICropBed.h"

#include "Components/StaticMeshComponent.h"
#include "Crops/DNICropPlant.h"
#include "Engine/World.h"
#include "Player/DNIArt.h"

ADNICropBed::ADNICropBed()
{
	PrimaryActorTick.bCanEverTick = false;
	Bed = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Bed"));
	RootComponent = Bed;
	// Movable so the mesh can still be found and set when play begins.
	Bed->SetMobility(EComponentMobility::Movable);
	Bed->SetCollisionProfileName(TEXT("BlockAll"));
}

ADNICropPlant* ADNICropBed::GetPlant(int32 Spot) const
{
	return Plants.IsValidIndex(Spot) ? Plants[Spot].Get() : nullptr;
}

void ADNICropBed::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (UStaticMesh* Mesh = DNIArt::Mesh(TEXT("SM_CropBed")))
	{
		Bed->SetStaticMesh(Mesh);
	}
}

void ADNICropBed::BeginPlay()
{
	Super::BeginPlay();
	if (!Bed->GetStaticMesh())
	{
		UStaticMeshComponent* Box = NewObject<UStaticMeshComponent>(this);
		Box->SetMobility(EComponentMobility::Movable);
		Box->SetupAttachment(Bed);
		Box->SetStaticMesh(DNIArt::Shape(TEXT("Cube")));
		Box->SetRelativeLocation(FVector(0.0, 0.0, SoilHeight * 0.5));
		Box->SetRelativeScale3D(FVector(1.1, 3.6, SoilHeight / 100.0));
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->RegisterComponent();
	}
	for (int32 i = 0; i < SpotCount; ++i)
	{
		const FVector Local(0.0, (i - 0.5 * (SpotCount - 1)) * Spacing, SoilHeight);
		const FTransform At(GetActorRotation(), GetActorTransform().TransformPosition(Local));
		ADNICropPlant* Plant = GetWorld()->SpawnActorDeferred<ADNICropPlant>(ADNICropPlant::StaticClass(), At, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		Plant->PlantIndex = i;
		Plant->FinishSpawning(At);
		Plants.Add(Plant);
	}
}

void ADNICropBed::AddWaterAt(const FVector& Where, float Amount)
{
	for (ADNICropPlant* Plant : Plants)
	{
		if (!Plant)
		{
			continue;
		}
		const FVector Spot = Plant->GetActorLocation();
		if (Where.Z < Spot.Z - 12.0 || Where.Z > Spot.Z + 130.0)
		{
			continue;
		}
		// Generous front to back, so water poured at the foot of a plant from the near side counts for it.
		const FVector Local = GetActorTransform().InverseTransformVectorNoScale(Where - Spot);
		const double Off = FVector2D(Local.X / 52.0, Local.Y / 30.0).Size();
		Plant->AddWater(Amount * static_cast<float>(FMath::Clamp(1.6 * (1.0 - Off), 0.0, 1.0)));
	}
}

void ADNICropBed::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	int32 Num = Plants.Num();
	Ar << Version << Num;
	for (int32 i = 0; i < FMath::Min(Num, Plants.Num()) && !Ar.IsError(); ++i)
	{
		Plants[i]->SaveSpot(Ar);
	}
}
