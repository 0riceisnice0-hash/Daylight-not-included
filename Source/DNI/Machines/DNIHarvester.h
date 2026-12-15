// The "grabber": a 1 x 1 arm on a post. It picks ripe fruit from the beds in the 8 cells around it and puts each one on the belt
// in the cell it faces, at belt height. A two-bone arm solved in code: turn, reach, grab, lift, turn, lower, let go.
#pragma once

#include "Machines/DNIMachine.h"
#include "DNIHarvester.generated.h"

UENUM()
enum class EDNIHarvestPhase : uint8 { Idle, ToFruit, Down, Grip, Up, ToBelt, Lower, Release, Home };

UCLASS()
class DNI_API ADNIHarvester : public ADNIMachine
{
	GENERATED_BODY()

public:
	static constexpr float WorkingWatts = 10.f;
	static constexpr float IdleWatts = 1.f;
	/** Arm sizes, cm: shoulder height above the floor, upper arm, forearm, wrist to the middle of the grip. */
	static constexpr double ShoulderZ = 70.0;
	static constexpr double UpperLength = 80.0;
	static constexpr double ForeLength = 72.0;
	static constexpr double ClawLength = 19.0;

	ADNIHarvester();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetContents(TArray<FDNIStack>& Out) const override;
	virtual void ClearContents() override;

	EDNIHarvestPhase GetPhase() const { return Phase; }
	FName GetHeldItem() const { return HeldItem; }
	int32 GetHeldCount() const { return HeldCount; }
	/** Fruit put on belts since it was built (this session). */
	int32 GetDelivered() const { return Delivered; }
	/** Seconds for one pick at full power, with upgrades. */
	float GetCycleSeconds() const;

protected:
	virtual void SaveMachine(FArchive& Ar) override;
	virtual FText DescribeState() const override;

private:
	struct FPose
	{
		double Yaw = 0.0;    // world degrees
		double Reach = 40.0; // wrist distance from the turret axis
		double Height = 30.0; // wrist height above the shoulder
		float Grip = 0.f;    // 0 open .. 1 closed
	};

	void StartPhase(EDNIHarvestPhase Next);
	bool FindWork();
	void FinishPhase();
	FPose PoseAt(const FVector& GripPoint, double Lift, float Grip) const;
	FPose RestPose() const;
	FVector DropPoint() const;
	void ApplyPose(const FPose& Pose);
	void ShowHeld(float Scale);
	float PhaseSeconds(EDNIHarvestPhase Of) const;

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Plinth;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Spout;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> Turret;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> TurretMesh;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Housing;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> Shoulder;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> UpperMesh;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> Elbow;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> ElbowCap;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> ForeMesh;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> Wrist;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Hand;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> FingerPivotA;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> FingerPivotB;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> FingerA;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> FingerB;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> Held;

	EDNIHarvestPhase Phase = EDNIHarvestPhase::Idle;
	float PhaseTime = 0.f;
	float PhaseLength = 0.f;
	FPose From;
	FPose To;
	FPose Now;
	/** Extra lift in the middle of a turn, so the arm swings up and over rather than sweeping through plants. */
	double ArcLift = 0.0;
	TWeakObjectPtr<AActor> TargetBed;
	FVector TargetFruit = FVector::ZeroVector;
	FName HeldItem;
	int32 HeldCount = 0;
	FName ShownItem;
	int32 NextNeighbour = 0;
	float ScanClock = 0.f;
	float WaitClock = 0.f;
	int32 Delivered = 0;
	/** Why it is idle, for the hint: 0 nothing ripe, 1 no belt ahead, 2 belt full. */
	int32 IdleReason = 0;
	bool bWhirring = false;
	float Settle = 0.f;
};
