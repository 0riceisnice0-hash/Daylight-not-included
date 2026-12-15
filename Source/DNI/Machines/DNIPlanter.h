// 1 x 1 planter: a seed hopper with a swivelling chute. It replants empty beds in the 8 cells around it with the seed last grown
// there (or its own seed for a bed never planted). Load it by pressing E with seed packets in hand. 6 W while planting, 0.5 W waiting.
#pragma once

#include "Machines/DNIMachine.h"
#include "DNIPlanter.generated.h"

UCLASS()
class DNI_API ADNIPlanter : public ADNIMachine
{
	GENERATED_BODY()

public:
	static constexpr float PlantWatts = 6.f;
	static constexpr float IdleWatts = 0.5f;
	static constexpr int32 HopperSize = 40;
	/** Fertiliser sacks it holds; one goes on each bed it plants (CROPS' FertiliseAuto). */
	static constexpr int32 SackSize = 10;

	ADNIPlanter();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;
	virtual void GetContents(TArray<FDNIStack>& Out) const override;
	virtual void ClearContents() override;

	FName GetSeed() const { return Seed; }
	int32 GetSeedCount() const { return SeedCount; }
	/** Self-test: fill the hopper without a player. */
	void Load(FName SeedItem, int32 Count);
	int32 GetSacks() const { return Sacks; }
	void LoadSacks(int32 Count) { Sacks = FMath::Clamp(Sacks + Count, 0, SackSize); }

protected:
	virtual void SaveMachine(FArchive& Ar) override;
	virtual FText DescribeState() const override;

private:
	bool FindWork();

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Hopper;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Fill;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> Swivel;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> Tilt;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Chute;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Falling;

	FName Seed;
	int32 SeedCount = 0;
	int32 Planted = 0;
	int32 Sacks = 0;
	TWeakObjectPtr<AActor> Target;
	FName TargetSeed;
	/** 0 idle; 1 swing to the bed; 2 tip and drop; 3 swing home. */
	int32 Stage = 0;
	float StageTime = 0.f;
	float FromYaw = 0.f;
	float ToYaw = 0.f;
	float ShownYaw = 0.f;
	float ScanClock = 0.f;
	FVector DropFrom = FVector::ZeroVector;
	FVector DropTo = FVector::ZeroVector;
	bool bNoSeed = false;
};
