#include "Crops/DNIPlantRow.h"

#include "Crops/DNICropPlant.h"
#include "Engine/World.h"
#include "EngineUtils.h"

void UDNIPlantRow::Spawn(int32 Count, float InSpacing, float SoilHeight)
{
	AActor* Bed = GetOwner();
	if (!Bed || Plants.Num() > 0)
	{
		return;
	}
	Spacing = InSpacing;
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector Local(0.0, (i - 0.5 * (Count - 1)) * Spacing, SoilHeight);
		const FTransform At(Bed->GetActorRotation(), Bed->GetActorTransform().TransformPosition(Local));
		ADNICropPlant* Plant = GetWorld()->SpawnActorDeferred<ADNICropPlant>(ADNICropPlant::StaticClass(), At, Bed, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		Plant->PlantIndex = i;
		Plant->FinishSpawning(At);
		Plants.Add(Plant);
	}
}

void UDNIPlantRow::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Reason == EEndPlayReason::Destroyed)
	{
		for (ADNICropPlant* Plant : Plants)
		{
			if (IsValid(Plant))
			{
				Plant->Destroy();
			}
		}
	}
	Plants.Reset();
	Super::EndPlay(Reason);
}

ADNICropPlant* UDNIPlantRow::Get(int32 Spot) const
{
	return Plants.IsValidIndex(Spot) ? Plants[Spot].Get() : nullptr;
}

void UDNIPlantRow::SaveSpots(FArchive& Ar)
{
	int32 Count = Plants.Num();
	Ar << Count;
	for (int32 i = 0; i < FMath::Min(Count, Plants.Num()) && !Ar.IsError(); ++i)
	{
		Plants[i]->SaveSpot(Ar);
	}
}

void UDNIPlantRow::WaterAt(const UWorld* World, const FVector& Where, float Amount)
{
	for (TActorIterator<ADNICropPlant> It(World); It; ++It)
	{
		const FVector Spot = It->GetActorLocation();
		if (Where.Z < Spot.Z - 12.0 || Where.Z > Spot.Z + 130.0)
		{
			continue;
		}
		// Generous front to back, so water poured at the foot of a plant from the near side counts for it.
		const FVector Local = It->GetActorTransform().InverseTransformVectorNoScale(Where - Spot);
		const double Off = FVector2D(Local.X / 52.0, Local.Y / 30.0).Size();
		It->AddWater(Amount * static_cast<float>(FMath::Clamp(1.6 * (1.0 - Off), 0.0, 1.0)));
	}
}
