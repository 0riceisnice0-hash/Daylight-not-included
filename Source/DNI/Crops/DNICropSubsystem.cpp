#include "Crops/DNICropSubsystem.h"

#include "Crops/DNICropBed.h"

FIntVector UDNICropSubsystem::CellOf(const FVector& At)
{
	return FIntVector(FMath::FloorToInt(At.X / 100.0), FMath::FloorToInt(At.Y / 100.0), FMath::FloorToInt((At.Z + 5.0) / 100.0));
}

void UDNICropSubsystem::Add(ADNICropBed* Bed)
{
	if (!Bed)
	{
		return;
	}
	const FIntVector Cell = CellOf(Bed->GetActorLocation());
	Beds.Add(Cell, Bed);
	Bed->RefreshWalls();
	for (int32 Side = 0; Side < 4; ++Side)
	{
		if (ADNICropBed* Neighbour = Find(Cell + FIntVector(ADNICropBed::SideStep(Side).X, ADNICropBed::SideStep(Side).Y, 0)))
		{
			Neighbour->RefreshWalls();
		}
	}
}

void UDNICropSubsystem::Remove(ADNICropBed* Bed)
{
	if (!Bed)
	{
		return;
	}
	const FIntVector Cell = CellOf(Bed->GetActorLocation());
	if (Beds.FindRef(Cell).Get() == Bed)
	{
		Beds.Remove(Cell);
	}
	for (int32 Side = 0; Side < 4; ++Side)
	{
		if (ADNICropBed* Neighbour = Find(Cell + FIntVector(ADNICropBed::SideStep(Side).X, ADNICropBed::SideStep(Side).Y, 0)))
		{
			Neighbour->RefreshWalls();
		}
	}
}

ADNICropBed* UDNICropSubsystem::Find(const FIntVector& Cell) const
{
	const TWeakObjectPtr<ADNICropBed>* Found = Beds.Find(Cell);
	return Found ? Found->Get() : nullptr;
}
