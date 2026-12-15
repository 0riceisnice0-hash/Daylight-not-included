// 1 x 1 composter, unpowered: the end of a belt, like BUILDER's crate. Produce that rides in (from behind or either side) is composted:
// every 4 produce make 1 Fertiliser (CROPS' item, +25% growth for 5 harvests) after RotSeconds. Fertiliser leaves by its front onto a
// belt if there is one, else waits inside; E hands it to the player. Seeds and anything that is not produce are refused (the belt waits).
#pragma once

#include "Factory/DNIConveyor.h"
#include "DNIComposter.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class DNI_API ADNIComposter : public ADNIBeltPiece
{
	GENERATED_BODY()

public:
	static constexpr int32 ProducePerSack = 4;
	static constexpr int32 MaxProduce = 16;
	static constexpr int32 MaxSacks = 10;
	/** Seconds to turn one batch of 4 into a sack. */
	static constexpr float RotSeconds = 20.f;

	ADNIComposter();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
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
	virtual FName PeekSource() const override;
	virtual void PopSource() override;

	int32 GetProduce() const { return Produce; }
	int32 GetSacks() const { return Sacks; }
	/** Self-test: compost for this long right now. */
	void Simulate(float DeltaTime) { Tick(DeltaTime); }

private:
	void Show();

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Bin;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Fill;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> SackPile;

	int32 Produce = 0;
	int32 Sacks = 0;
	float Rot = 0.f;
	int32 Made = 0;
	float Steam = 0.f;
};
