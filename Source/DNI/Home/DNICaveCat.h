// The cave cat: naps in the warmest lit spot of the home, wakes to wander to a warmer one, purrs when petted (E). All motion is code.
#pragma once

#include "Core/DNIGame.h"
#include "GameFramework/Actor.h"
#include "DNICaveCat.generated.h"

class USphereComponent;
class UStaticMeshComponent;

/** One place the cat likes. Base is its comfort before any light is counted (stove, rug, bed...). */
USTRUCT()
struct FDNICatSpot
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere) FVector Location = FVector::ZeroVector;
	UPROPERTY(EditAnywhere) float Base = 5.f;
	UPROPERTY(EditAnywhere) float Yaw = 0.f;
	/** Random lift added when choosing: a spot with a big Whim (the sun beam) is picked now and then even if cosier ones exist. */
	UPROPERTY(EditAnywhere) float Whim = 0.6f;
};

UCLASS()
class DNI_API ADNICaveCat : public AActor, public IDNIInteractable
{
	GENERATED_BODY()

public:
	ADNICaveCat();

	/** ADNIHome calls this after spawning. HutBox is the hut floor in world XY (Z ignored), Door a point just outside its door. */
	void Configure(const TArray<FDNICatSpot>& InSpots, const FBox& InHutBox, const FVector& InDoor);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaTime) override;

	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;

	/** Fed a tomato once: it trots after the player (to the sell chute and back) and naps where you stop. */
	bool IsFriend() const { return bFriend; }

	/** Warmth of a spot now: its base plus the warm point lights near it. Public for tests and tuning. */
	float ScoreSpot(const FDNICatSpot& Spot) const;
	bool IsAsleep() const { return State == EState::Sleeping; }

private:
	enum class EState : uint8 { Sleeping, Waking, Walking, Settling, Petted, Following };

	void Choose(bool bForce);
	void GoTo(int32 SpotIndex);
	void Pose(float Dt);
	float FloorAt(const FVector& P, float Fallback) const;
	bool InHut(const FVector& P) const;

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Eyes;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Tail;
	UPROPERTY() TObjectPtr<USphereComponent> Touch;

	UPROPERTY(EditAnywhere, Category = "DNI") TArray<FDNICatSpot> Spots;
	UPROPERTY(EditAnywhere, Category = "DNI") float WalkSpeed = 80.f;
	UPROPERTY(EditAnywhere, Category = "DNI") float CatScale = 1.35f;

	FBox HutBox = FBox(ForceInit);
	FVector Door = FVector::ZeroVector;
	TArray<FVector> Path;
	int32 Current = INDEX_NONE;
	int32 Target = INDEX_NONE;
	EState State = EState::Sleeping;
	EState AfterPet = EState::Sleeping;
	float Clock = 0.f;
	float StateTime = 0.f;
	float NextThink = 30.f;
	float PetLeft = 0.f;
	float MeowCooldown = 0.f;
	float NearTime = 0.f;
	float Eye = 0.f;          // 0 shut, 1 open
	float HeadYaw = 0.f;
	float WalkPhase = 0.f;
	bool bPurring = false;
	bool bFriend = false;
	bool bEating = false;
	float IdleNear = 0.f;     // seconds the player has stood close while following
	TWeakObjectPtr<APawn> Watcher;
};
