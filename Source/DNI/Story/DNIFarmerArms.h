#pragma once

#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
#include "Story/DNIAppearance.h"
#include "DNIFarmerArms.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/** Hand shapes are separate sculpts swapped in, the way a clay puppet's are. */
UENUM()
enum class EDNIHandPose : uint8 { Relaxed, Grip, Flat, Pinch, Point, Count };

/** One-shot motions, played on top of whatever the hands are holding. */
UENUM()
enum class EDNIHandMotion : uint8 { None, Plant, Place, Pick, Press, Pull };

/**
 * First-person arms with the farmer's own sleeves and skin. Attach to the camera. The tool leads and the hands follow:
 * give a scene component on the tool and the hand is put there every frame, with shoulder and elbow solved behind it.
 * A grip's +X points out along the fingers, +Z out of the back of the hand.
 */
UCLASS(ClassGroup = DNI, meta = (BlueprintSpawnableComponent))
class DNI_API UDNIFarmerArms : public USceneComponent
{
	GENERATED_BODY()

public:
	UDNIFarmerArms();

	/** Null grips fall back to a resting place in view; bShow false lowers the arm out of sight. */
	void SetRight(bool bShow, EDNIHandPose Pose = EDNIHandPose::Relaxed, USceneComponent* Grip = nullptr);
	void SetLeft(bool bShow, EDNIHandPose Pose = EDNIHandPose::Relaxed, USceneComponent* Grip = nullptr);
	void PlayMotion(EDNIHandMotion Motion);
	/** True while that first-person arm is at all in view (raised or on its way). */
	bool IsArmInView(bool bRight) const { return (bRight ? Right : Left).Raise > 0.f; }

	/** Attach small hand-carried things here (a seed packet, a blueprint); +X along the fingers. */
	USceneComponent* GetPalm(bool bRight) const { return bRight ? RightPalm : LeftPalm; }

	void SetAppearance(const FDNIAppearance& Look);
	/** Paints without taking the look over (the customised farmer's look, which can change). */
	void PaintAll(const FDNIAppearance& Look);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	struct FArm
	{
		UStaticMeshComponent* Upper = nullptr;
		UStaticMeshComponent* Fore = nullptr;
		UStaticMeshComponent* Hand = nullptr;
		TWeakObjectPtr<USceneComponent> Grip;
		EDNIHandPose Pose = EDNIHandPose::Relaxed;
		bool bShown = false;
		float Raise = 0.f;      // 0 out of sight, 1 up
		FTransform Now;         // smoothed hand transform in our space
	};

	void BuildArm(FArm& Arm, bool bRight);
	void PoseArm(FArm& Arm, bool bRight, float DeltaTime);
	void SetPoseMesh(FArm& Arm, EDNIHandPose Pose);
	bool bOwnLook = false;
	FDNIAppearance OwnLook;

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMesh>> Kept;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> RightPalm;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> LeftPalm;
	FArm Right;
	FArm Left;
	EDNIHandMotion Motion = EDNIHandMotion::None;
	float MotionTime = 0.f;
	float Clock = 0.f;
	FRotator LastView = FRotator::ZeroRotator;
	FVector2D Sway = FVector2D::ZeroVector;
	FDelegateHandle LookHandle;
};
