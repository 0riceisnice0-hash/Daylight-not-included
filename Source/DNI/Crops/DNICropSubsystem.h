// Knows every crop bed by its grid cell, so beds can find their neighbours and machines can find a bed.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DNICropSubsystem.generated.h"

class ADNICropBed;

UCLASS()
class UDNICropSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Cell and level of a world position, on BUILDER's grid: 100 cm cells, 100 cm levels. */
	static FIntVector CellOf(const FVector& At);

	void Add(ADNICropBed* Bed);
	void Remove(ADNICropBed* Bed);
	ADNICropBed* Find(const FIntVector& Cell) const;
	int32 Num() const { return Beds.Num(); }

private:
	TMap<FIntVector, TWeakObjectPtr<ADNICropBed>> Beds;
};
