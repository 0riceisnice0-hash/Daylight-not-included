#pragma once

#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
#include "Story/DNIAppearance.h"
#include "Story/DNIFarmerMotion.h"
#include "DNIFarmerBody.generated.h"

class UStaticMeshComponent;

/**
 * The whole farmer: Astra's rigid sculpts, each placed on its bone of the clip that is playing. Feet at the origin, facing +X.
 * Plays an idle loop, with one-shots on top that blend in and out. Parts carry the tag "FarmerBody".
 */
UCLASS(ClassGroup = DNI)
class DNI_API UDNIFarmerBody : public USceneComponent
{
	GENERATED_BODY()

public:
	UDNIFarmerBody();

	void SetAppearance(const FDNIAppearance& Look);
	/** The loop to return to; Idle unless changed. */
	void SetIdle(FName Clip);
	/** Plays a clip once (a loop for one round), then goes back to the idle loop. False if there is no such clip. */
	bool Play(FName Clip);
	/** Pictures: stops a clip at this many seconds in and keeps it there (None clears). */
	bool Freeze(FName Clip, float AtSeconds);
	/** The one-shot playing, or None. */
	FName GetPlaying() const { return Shot ? Shot->Name : NAME_None; }
	/** Head and eyes turn towards this point in the world. Weight 0 leaves the head to the clip. */
	void SetLookTarget(const FVector& World, float Weight = 1.f);
	/** For the player's own pawn: head, hair, whiskers and hat are not drawn for the owner (still in mirrors and for others). */
	void SetHeadHiddenFromOwner(bool bHide);
	/** For the player's own pawn: the whole body is not drawn for the owner, but still casts its shadow. */
	void SetBodyHiddenFromOwner(bool bHide);
	/** Hide one forearm and hand from the owner while a first-person arm stands in for it (no third hand looking down). */
	void SetArmHiddenFromOwner(bool bRight, bool bHide);
	/** 1 solid, 0 gone, dithered between. */
	void SetFade(float Fade);

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	void Build();
	void Pose(float DeltaTime);
	UStaticMeshComponent* Add(FName Bone, const TCHAR* Mesh);

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Hair;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Whiskers;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Hat;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Pelvis;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Hands[2];
	/** Everything on the head (face, eyes, lids and lashes, brows, mouth, hair, hat, whiskers): what the owner's camera must never see. */
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> HeadParts;
	bool bHeadHiddenFromOwner = false;
	bool bBodyHiddenFromOwner = false;
	// Also held in Parts (a UPROPERTY), so plain pointers are safe here; UHT does not take arrays of containers.
	TArray<UStaticMeshComponent*> ArmParts[2];
	bool bArmHiddenFromOwner[2] = { false, false };
	void ApplyOwnerNoSee();

	/** Bone and mirroring of each part, same order as Parts. */
	TArray<int32> PartBone;
	TArray<bool> PartMirrored;

	const DNIFarmerMotion::FSet* Motion = nullptr;
	const DNIFarmerMotion::FClip* Idle = nullptr;
	const DNIFarmerMotion::FClip* Shot = nullptr;
	float IdleTime = 0.f;
	float ShotTime = 0.f;
	float ShotWeight = 0.f;
	bool bShotFrozen = false;
	TArray<FTransform> Local;
	TArray<FTransform> Other;
	TArray<FTransform> Placed;
	uint8 HandPose[2] = { 255, 255 };

	FDNIAppearance Appearance;
	FVector Trunk = FVector::OneVector;
	FVector LookTarget = FVector::ZeroVector;
	float LookWeight = 0.f;
	float LookBlend = 0.f;
	FVector2D HeadAim = FVector2D::ZeroVector;
	FVector2D EyeAim = FVector2D::ZeroVector;
	float Fade = 1.f;

	int32 BoneNeck = INDEX_NONE;
	int32 BoneChest = INDEX_NONE;
	int32 BoneTorso = INDEX_NONE;
	int32 BoneEye[2] = { INDEX_NONE, INDEX_NONE };
	int32 BoneArm[2] = { INDEX_NONE, INDEX_NONE };
	int32 BoneFore[2] = { INDEX_NONE, INDEX_NONE };
	/** Rigid sculpts: past this the sleeve's top comes out of the shirt's shoulder ("his clothes go all wrong when he puts his hands up"). */
	float MaxArmRaise = 78.f;
	bool LimitArmRaise();
};
