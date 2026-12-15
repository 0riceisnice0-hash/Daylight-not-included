// A crop bed the player can put down: 1 x 2 m, three planting spots. Everything planted in it goes back in the bag with it.
#pragma once

#include "Factory/DNIBuildable.h"
#include "DNIPlanter.generated.h"

class UDNIPlantRow;

UCLASS()
class ADNIPlanter : public ADNIBuildable
{
	GENERATED_BODY()

public:
	static constexpr int32 SpotCount = 3;

	ADNIPlanter();
	virtual void BeginPlay() override;
	virtual void SaveState(FArchive& Ar) override;
	/** One seed for every plant, and the tomatoes that are ripe. */
	virtual void GetContents(TArray<FDNIStack>& Out) const override;
	virtual void ClearContents() override;

	const UDNIPlantRow* GetRow() const { return Row; }

private:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UDNIPlantRow> Row;
};
