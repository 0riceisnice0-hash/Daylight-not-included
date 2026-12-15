#pragma once

#include "GameFramework/Actor.h"
#include "Story/DNIAppearance.h"
#include "DNIFarmer.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** Shared by the full farmer and the first-person arms. */
namespace DNIPuppet
{
	/** Off while the farmer is being resculpted. Off means no body, no first-person hands, and New game goes straight to the farm. */
	inline constexpr bool bFarmerReady = false;
	/** True when the farmer is switched on and his meshes are in the project. */
	bool HasFarmer();

	/** /Game/Character/SM_F_<Name>, or null before the art is imported. */
	UStaticMesh* Mesh(const FString& Name);
	UStaticMeshComponent* AddPart(AActor& Owner, USceneComponent* Parent, const FString& MeshName);
	void SwapMesh(UStaticMeshComponent* Part, const FString& MeshName);
	/** Tints every clay slot of the part by slot name. */
	void Paint(UStaticMeshComponent* Part, const FDNIAppearance& Look);
}

/** The whole farmer as a jointed clay puppet: rigid sculpted parts on a chain of joints, posed on twos. Feet at the origin, facing +X. */
UCLASS(NotPlaceable)
class ADNIFarmer : public AActor
{
	GENERATED_BODY()

public:
	ADNIFarmer();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	void SetAppearance(const FDNIAppearance& Look);
	/** A reaction to having that thing changed: looks at the boots, touches the hat and so on. */
	void React(EDNILook Changed);
	void Wave();
	/** World position to look at, normally the camera. */
	void SetLookTarget(const FVector& Target) { LookTarget = Target; }

private:
	enum EJoint { Hips, Chest, Neck, ShoulderR, ElbowR, WristR, ShoulderL, ElbowL, WristL, HipR, KneeR, AnkleR, HipL, KneeL, AnkleL, NumJoints };
	enum class EAct : uint8 { Idle, Wave, LookDown, TouchHat, Shrug, Stretch, WeightShift };

	void Build();
	void Pose(float Time);
	void StartAct(EAct NewAct, float Seconds);

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Joints;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Hair;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Whiskers;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Hat;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mouth;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Torso;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Pelvis;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Eyes;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Lids;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Brows;

	FDNIAppearance Appearance;
	FVector Trunk = FVector::OneVector;
	FVector LookTarget = FVector::ZeroVector;
	EAct Act = EAct::Idle;
	float ActTime = 0.f;
	float ActLength = 0.f;
	float Clock = 0.f;
	float NextBlink = 2.f;
	float BlinkTime = -1.f;
	float NextAct = 6.f;
	FVector2D HeadAim = FVector2D::ZeroVector;
};
