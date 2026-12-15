#include "Crops/DNIPlanter.h"

#include "Components/StaticMeshComponent.h"
#include "Crops/DNICropPlant.h"
#include "Crops/DNIPlantRow.h"

namespace
{
	// Match SM_Planter in Art/tools/tools.py.
	constexpr float SoilTop = 45.f;
	constexpr float SpotSpacing = 60.f;
}

ADNIPlanter::ADNIPlanter()
{
	Body = MakePart(TEXT("Body"));
	Row = CreateDefaultSubobject<UDNIPlantRow>(TEXT("Row"));
}

void ADNIPlanter::BeginPlay()
{
	DNIFactoryArt::Dress(Body, TEXT("SM_Planter"), FVector(96.0, 196.0, SoilTop), FVector(0.0, 0.0, 0.5 * SoilTop));
	Super::BeginPlay();
	if (!IsGhost())
	{
		Row->Spawn(SpotCount, SpotSpacing, SoilTop);
	}
}

void ADNIPlanter::SaveState(FArchive& Ar)
{
	Super::SaveState(Ar);
	Row->SaveSpots(Ar);
}

void ADNIPlanter::GetContents(TArray<FDNIStack>& Out) const
{
	FDNIStack Seeds;
	Seeds.Item = DNIItems::TomatoSeed;
	FDNIStack Fruit;
	Fruit.Item = DNIItems::Tomato;
	for (int32 i = 0; i < Row->Num(); ++i)
	{
		const ADNICropPlant* Plant = Row->Get(i);
		Seeds.Count += Plant && Plant->IsPlanted() ? 1 : 0;
		Fruit.Count += Plant ? Plant->GetRipeFruitCount() : 0;
	}
	for (const FDNIStack& Stack : { Seeds, Fruit })
	{
		if (!Stack.IsEmpty())
		{
			Out.Add(Stack);
		}
	}
}

void ADNIPlanter::ClearContents()
{
	for (int32 i = 0; i < Row->Num(); ++i)
	{
		if (ADNICropPlant* Plant = Row->Get(i))
		{
			Plant->Uproot();
		}
	}
}
