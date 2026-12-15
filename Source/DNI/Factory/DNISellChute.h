// The Sell Chute: a hopper mouth on the edge of the home zone. Belts feed it from the farm side; whatever goes in is sold, with a coin pop.
// E sells by hand too. One per level; the factory puts it at WORLD's anchor if the level has none.
#pragma once

#include "Factory/DNIConveyor.h"
#include "DNISellChute.generated.h"

class UBoxComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

DECLARE_MULTICAST_DELEGATE_FourParams(FDNIOnChuteSold, FName /*Item*/, int32 /*Count*/, int32 /*Coins*/, bool /*bByBelt*/);

UCLASS()
class DNI_API ADNISellChute : public ADNIBeltPiece
{
	GENERATED_BODY()

public:
	ADNISellChute();
	static ADNISellChute* Get(const UObject* WorldContext);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	// Belt side: in from behind only, sold at the end of a short lane inside the mouth.
	virtual void GetInputs(TArray<FDNIBeltPort>& Out) const override;
	virtual void GetOutputs(TArray<FDNIBeltPort>& Out) const override {}
	virtual double LengthFor(int8 From) const override { return 70.0; }
	virtual double ExitInset() const override { return 30.0; }
	virtual bool Consumes() const override { return true; }
	virtual bool Consume(FName Item, const FVector& At) override;
	virtual void GetSupportPoints(TArray<TPair<FIntVector, double>>& Out) const override {}

	// Hand side.
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;
	virtual FText GetAltHint(const APawn* Player, const UPrimitiveComponent* Part) const override { return FText::GetEmpty(); }
	virtual void AltInteract(APawn* Player, UPrimitiveComponent* Part) override {}
	virtual FName GetSaveId() const override { return TEXT("SellChute"); }

	/** Sells everything sellable from the player's bag. Returns the coins made. */
	int32 SellAll(APawn* Player);
	/** What the bag would fetch here. */
	int32 ValueOf(const APawn* Player) const;

	FDNIOnChuteSold OnSold;

private:
	void Sell(FName Item, int32 Count, bool bByBelt, const FVector& From);
	void PopCoins(int32 Count);

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Hopper;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Lip;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Coins;
	/** What E looks for: the whole chute, whether or not its mesh has collision. Blocks only the Visibility channel. */
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UBoxComponent> Aim;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Gold;

	struct FCoin { FVector Velocity; FVector At; float Age; float Spin; };
	TArray<FCoin> Flying;
	float Gulp = 0.f;
};
