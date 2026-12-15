// The way to the first expansion ledge. Folded up until bought, then it runs itself out across the gap, plank by plank.
#pragma once

#include "Core/DNIGame.h"
#include "GameFramework/Actor.h"
#include "DNIFootbridge.generated.h"

class UStaticMeshComponent;

/** One per level, spawned anywhere: it places itself from DNICavern::BridgeFrom to BridgeTo. */
UCLASS()
class ADNIFootbridge : public AActor, public IDNISaveable
{
	GENERATED_BODY()

public:
	ADNIFootbridge();
	static ADNIFootbridge* Get(const UObject* WorldContext);

	/** Starts running out. Milestone LedgeOpened is reached when the far end lands. */
	void Open();
	bool IsBought() const { return bBought; }
	bool IsOpen() const { return Progress >= 1.f; }

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual FName GetSaveId() const override { return TEXT("Footbridge"); }
	virtual void SaveState(FArchive& Ar) override;

private:
	void Show();

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> Sections;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Barrier;
	bool bBought = false;
	float Progress = 0.f;
	int32 Landed = 0;
};
