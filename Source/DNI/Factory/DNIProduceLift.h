// The produce lift: the farm's only link with the village. Sells up, buys down. Role 4's shop screen calls the functions
// marked SHOP; everything else here is machinery.
#pragma once

#include "Core/DNIGame.h"
#include "Factory/DNIFactorySubsystem.h"
#include "GameFramework/Actor.h"
#include "DNIProduceLift.generated.h"

class UBoxComponent;
class UInstancedStaticMeshComponent;
class UAudioComponent;
class UStaticMeshComponent;

UENUM()
enum class EDNILiftPhase : uint8 { Waiting, GoingUp, AtTop, ComingDown };

DECLARE_MULTICAST_DELEGATE_FourParams(FDNIOnSold, FName /*Item*/, int32 /*Count*/, int32 /*Money*/, bool /*bByBelt*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FDNIOnBought, FName /*Item*/, int32 /*Count*/);

UCLASS()
class ADNIProduceLift : public AActor, public IDNIInteractable, public IDNISaveable
{
	GENERATED_BODY()

public:
	ADNIProduceLift();

	/** The level's one lift. */
	static ADNIProduceLift* Get(const UObject* WorldContext);

	// ------------------------------------------------------------ SHOP
	/** Sells up to Count of Item from the player's pockets. Returns how many were sold. */
	int32 Sell(APawn* Player, FName Item, int32 Count);
	/** Everything the lift buys. Returns how many were sold. */
	int32 SellAll(APawn* Player);

	bool CanBuy(const APawn* Player, FName Item, int32 Count, FText& OutWhyNot) const;
	/** Pays at once. Goods come down with the lift. */
	bool Buy(APawn* Player, FName Item, int32 Count, FText& OutWhyNot);

	/** Paid for and not yet in the player's hands: waiting above, riding down or standing in the cage. */
	TArray<FDNIStack> GetOnTheWay() const;
	/** Something the player already owns arrives with the next trip, free. */
	void Deliver(FName Item, int32 Count);
	EDNILiftPhase GetPhase() const { return Phase; }
	/** Takes what fits out of the cage. Returns how many items were handed over. */
	int32 Collect(APawn* Player);

	/** Where a note can lie: on the counter beside the bell, facing up. */
	FVector GetNotePoint() const;

	/** Any sale, by hand or belt. */
	FDNIOnSold OnSold;
	FDNIOnBought OnBought;
	/** The cage has touched down with goods in it. */
	FDNIOnChanged OnArrived;
	/** Three free seeds are on their way because the farm had nothing left. */
	FDNIOnChanged OnCharity;
	// ------------------------------------------------------------

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;

	virtual FName GetSaveId() const override { return TEXT("Lift"); }
	virtual void SaveState(FArchive& Ar) override;

	/** The sell chute sold this by belt: coins, counters, OnSold, and now and then a trip up with the load. */
	void CreditBeltSale(FName Item, int32 Count);
	/** The sell chute sold this from someone's hands. */
	void CreditHandSale(FName Item, int32 Count) { Credit(Item, Count, false); }

	/** Room nobody may build in, world space, doorway included. */
	FBox GetKeepOut() const;

private:
	void Credit(FName Item, int32 Count, bool bByBelt);
	void SetPhase(EDNILiftPhase NewPhase);
	void ShowGoods();
	/** Tomatoes tumbling into the cage, for show. */
	void AddLoad(int32 Count, const FVector& From);
	void CheckCharity();
	static void Put(TArray<FDNIStack>& List, FName Item, int32 Count);

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Tower;
	/** Guide rails repeated up to the roof. */
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Rails;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Load;
	/** Stops people, nothing else: nobody rides up, nobody gets squashed. */
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UBoxComponent> Guard;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Cage;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Gate;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Wheel;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Tray;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Bell;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> ChuteLeft;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> ChuteRight;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> Goods;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UAudioComponent> Rattle;

	/** Paid for, still in the village. */
	TArray<FDNIStack> Ordered;
	/** In the cage. */
	TArray<FDNIStack> InCage;
	EDNILiftPhase Phase = EDNILiftPhase::Waiting;
	float PhaseTime = 0.f;
	/** 0 = on the ground, 1 = out of sight. */
	float Height = 0.f;
	float WantTrip = -1.f;
	float CharityCheck = 0.f;
	float CharityDry = 0.f;
	float BellSwing = 0.f;
	float Landing = 0.f;
	float GateOpen = 0.f;
	float ChuteKick[2] = {};
	float TopZ = 2400.f;
	int32 BeltSoldSinceTrip = 0;
	float WheelAngle = 0.f;
};
