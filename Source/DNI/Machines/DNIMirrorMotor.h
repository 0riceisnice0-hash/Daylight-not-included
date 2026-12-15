// 1 x 1 mirror motor: a worm-gear box placed under or next to a mirror (or splitter or prism). When powered it slowly turns that
// optic so its beam stays on a chosen target: a solar generator or a crop bed. E picks the next target (the last choice is "off").
// 4 W while turning, 0.5 W holding. It uses OPTICS' IDNIAimable (GetBeamDirection / AimBeam) through DNIMachineLinks.
#pragma once

#include "Machines/DNIMachine.h"
#include "DNIMirrorMotor.generated.h"

UCLASS()
class DNI_API ADNIMirrorMotor : public ADNIMachine
{
	GENERATED_BODY()

public:
	static constexpr float TurnWatts = 4.f;
	static constexpr float IdleWatts = 0.5f;
	/** How far away the optic it drives may stand (its head, flat distance), cm: its own cell or a neighbour. */
	static constexpr double OpticReach = 160.0;
	/** How far away a target may be, cm. */
	static constexpr double TargetReach = 3000.0;
	/** Degrees per second it turns the beam. */
	static constexpr float TurnRate = 12.f;
	/** Close enough, degrees. */
	static constexpr float Deadband = 0.3f;

	ADNIMirrorMotor();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaTime) override;
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;

	AActor* GetOptic() const { return Optic.Get(); }
	AActor* GetTarget() const { return Target.Get(); }
	/** Angle between the beam and the target now, degrees (negative when there is no optic or target). */
	float GetError() const { return Error; }
	bool IsTurning() const { return bTurning; }
	/** Self-test and demo: drive this optic towards this target. */
	void SetLink(AActor* InOptic, AActor* InTarget);
	/** Self-test: act as if the optic were lit (a headless run has no beam). */
	void SetAssumeLit(bool bLit) { bAssumeLit = bLit; }

protected:
	virtual void SaveMachine(FArchive& Ar) override;
	virtual FText DescribeState() const override;

private:
	void FindOptic();
	/** Generators nearest first, then beds nearest first. */
	void GatherTargets(TArray<AActor*>& Out) const;
	FVector AimPoint(const AActor* Actor) const;
	void Step(float DeltaTime);

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> Spindle;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Gear;

	TWeakObjectPtr<AActor> Optic;
	TWeakObjectPtr<AActor> Target;
	/** Saved target position, resolved to the nearest generator or bed after a load. */
	FVector SavedTarget = FVector::ZeroVector;
	bool bHasSavedTarget = false;
	/** The player chose "off" for the target (the motor holds). */
	bool bNoTarget = false;
	float Error = -1.f;
	float LastError = -1.f;
	int32 Stuck = 0;
	bool bAtLimit = false;
	bool bTurning = false;
	bool bDark = false;
	float StepClock = 0.f;
	float FindClock = 0.f;
	float GearAngle = 0.f;
	float GearSpeed = 0.f;
	bool bLooping = false;
	bool bAssumeLit = false;
};
