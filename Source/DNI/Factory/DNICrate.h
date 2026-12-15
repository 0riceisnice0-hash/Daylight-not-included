// Catches what the belts bring (from behind or either side), piles it up where you can see it, and passes it on to a belt leaving its front.
#pragma once

#include "Factory/DNIConveyor.h"
#include "DNICrate.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class DNI_API ADNICrate : public ADNIBeltPiece
{
	GENERATED_BODY()

public:
	static constexpr int32 Capacity = 50;

	ADNICrate();
	virtual void BeginPlay() override;
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;
	virtual void SaveContents(FArchive& Ar) override;
	virtual void GetContents(TArray<FDNIStack>& Out) const override;
	virtual void ClearContents() override;

	virtual double LengthFor(int8 From) const override { return 50.0; }
	virtual FVector LocalPoint(int8 From, double Left, double& OutYaw, double& OutPitch) const override;
	virtual double ExitInset() const override { return 50.0; }
	virtual bool Consumes() const override { return true; }
	virtual bool Consume(FName Item, const FVector& At) override;
	virtual FName PeekSource() const override { return Stored.IsEmpty() ? NAME_None : Stored[0]; }
	virtual void PopSource() override;

	int32 GetCount() const { return Stored.Num() + Items.Num(); }
	int32 CountOf(FName Item) const;
	/** Kept for older tests: puts Count of Item straight in. Returns how many fitted. */
	int32 Fill(FName Item, int32 Count);

private:
	void ShowPile();

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Box;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Pile;
	/** FACTORYART's heap (SM_Crate_Fill), scaled in Z by how full the crate is; the fruit pile is the stand-in. */
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Heap;
	/** Oldest first: that one leaves first. */
	TArray<FName> Stored;
};
