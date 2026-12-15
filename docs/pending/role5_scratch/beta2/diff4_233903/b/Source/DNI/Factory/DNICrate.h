// Catches what the belt brings, piles it up where you can see it, and backs the belt up when full.
#pragma once

#include "Factory/DNIBuildable.h"
#include "Factory/DNIFactorySubsystem.h"
#include "DNICrate.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class ADNICrate : public ADNIBuildable, public IDNIItemSink
{
	GENERATED_BODY()

public:
	static constexpr int32 Capacity = 50;

	ADNICrate();
	virtual void BeginPlay() override;
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;
	virtual void SaveState(FArchive& Ar) override;
	virtual void GetContents(TArray<FDNIStack>& Out) const override;
	virtual void ClearContents() override;

	virtual bool TakesFrom(const FIntPoint& FromCell, const FIntPoint& ToCell, double Z) const override;
	virtual bool CanTake(FName Item) const override;
	virtual void Take(FName Item, const FVector& At) override;

	int32 GetCount() const { return Held; }

private:
	void ShowPile();

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Pile;
	int32 Held = 0;
};
