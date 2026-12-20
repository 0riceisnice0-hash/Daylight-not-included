#include "Story/DNIFarmerBody.h"

#include "Components/StaticMeshComponent.h"
#include "Core/DNITypes.h"
#include "Story/DNIFarmer.h"

namespace
{
	const TCHAR* const HandMesh[] = { TEXT("Hand_Relaxed"), TEXT("Hand_Grip"), TEXT("Hand_Flat"), TEXT("Hand_Pinch"), TEXT("Hand_Point") };
	constexpr float BlendSeconds = 0.25f;
	/** Where the eyes are, from the neck joint; what the head turns to point. */
	const FVector EyesFromNeck(11.f, 0.f, 21.f);
	const FName FarmerTag(TEXT("FarmerBody"));
}

UDNIFarmerBody::UDNIFarmerBody()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = true;
}

void UDNIFarmerBody::BeginPlay()
{
	Super::BeginPlay();
	Motion = DNIFarmerMotion::Get();
	if (Motion && DNIPuppet::HasFarmer())
	{
		Idle = Motion->Find(TEXT("Idle"));
		Build();
		ApplyOwnerNoSee();
		SetAppearance(Appearance);
		Pose(0.f);
	}
}

UStaticMeshComponent* UDNIFarmerBody::Add(FName Bone, const TCHAR* Mesh)
{
	UStaticMeshComponent* Part = DNIPuppet::AddPart(*GetOwner(), this, Mesh);
	Part->ComponentTags.Add(FarmerTag);
	Parts.Add(Part);
	PartBone.Add(Motion->Bone(Bone));
	// Left limbs are the right sculpts reflected. Each eye is its own, and so is the mended left thigh.
	const FString Name = Bone.ToString();
	PartMirrored.Add(Name.EndsWith(TEXT("_L")) && !Name.StartsWith(TEXT("Eye")) && !Name.StartsWith(TEXT("Lid")));
	// Beta 2: only head/hair/hat/whiskers were hidden from the player's own camera, so looking down showed both eyes and a stack of lashes.
	if (Name == TEXT("Neck") || Name.StartsWith(TEXT("Eye")) || Name.StartsWith(TEXT("Lid")) || Name.StartsWith(TEXT("Brow")))
	{
		HeadParts.Add(Part);
	}
	if (Name.StartsWith(TEXT("Forearm")) || Name.StartsWith(TEXT("Hand")) || Name.StartsWith(TEXT("Socket")))
	{
		ArmParts[Name.EndsWith(TEXT("_R")) ? 1 : 0].Add(Part);
	}
	// Hidden from the owner still means a shadow on the floor.
	Part->bCastHiddenShadow = true;
	return Part;
}

void UDNIFarmerBody::Build()
{
	Pelvis = Add(TEXT("Hips"), TEXT("Hips"));
	Add(TEXT("TorsoShape"), TEXT("Torso"));
	Head = Add(TEXT("Neck"), TEXT("Head_Round"));
	Hair = Add(TEXT("Neck"), TEXT(""));
	Whiskers = Add(TEXT("Neck"), TEXT(""));
	Hat = Add(TEXT("Neck"), TEXT(""));
	Add(TEXT("Neck"), TEXT("Mouth_Smile"));
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const TCHAR* S = Side == 0 ? TEXT("_R") : TEXT("_L");
		const auto On = [S](const TCHAR* Bone) { return FName(FString(Bone) + S); };
		Add(On(TEXT("Eye")), TEXT("Eye"));
		Add(On(TEXT("Lid")), TEXT("Lid"));
		Add(On(TEXT("Brow")), TEXT("Brow"));
		Add(On(TEXT("UpperArmShape")), TEXT("UpperArm"));
		Add(On(TEXT("ForearmShape")), TEXT("Forearm"));
		Hands[Side] = Add(On(TEXT("Hand")), HandMesh[0]);
		Add(On(TEXT("ThighShape")), Side == 0 ? TEXT("Thigh") : TEXT("ThighPatch"));	// one mended knee
		Add(On(TEXT("ShinShape")), TEXT("Shin"));
		Add(On(TEXT("Boot")), TEXT("Boot"));
		Add(On(TEXT("BootTop")), TEXT("BootTop"));
		BoneEye[Side] = Motion->Bone(On(TEXT("Eye")));
		BoneArm[Side] = Motion->Bone(On(TEXT("UpperArm")));
		BoneFore[Side] = Motion->Bone(On(TEXT("Forearm")));
	}
	HandPose[0] = HandPose[1] = 0;
	BoneNeck = Motion->Bone(TEXT("Neck"));
	BoneChest = Motion->Bone(TEXT("Chest"));
	BoneTorso = Motion->Bone(TEXT("TorsoShape"));
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		if (PartBone[Index] == INDEX_NONE)
		{
			UE_LOG(LogDNI, Error, TEXT("Farmer: %s has no bone in the motion file"), *GetNameSafe(Parts[Index]->GetStaticMesh()));
			Parts[Index]->SetVisibility(false);
		}
	}
}

void UDNIFarmerBody::SetHeadHiddenFromOwner(bool bHide)
{
	bHeadHiddenFromOwner = bHide;
	ApplyOwnerNoSee();
}

void UDNIFarmerBody::SetBodyHiddenFromOwner(bool bHide)
{
	if (bBodyHiddenFromOwner != bHide)
	{
		bBodyHiddenFromOwner = bHide;
		ApplyOwnerNoSee();
	}
}

void UDNIFarmerBody::SetArmHiddenFromOwner(bool bRight, bool bHide)
{
	if (bArmHiddenFromOwner[bRight ? 1 : 0] != bHide)
	{
		bArmHiddenFromOwner[bRight ? 1 : 0] = bHide;
		ApplyOwnerNoSee();
	}
}

void UDNIFarmerBody::ApplyOwnerNoSee()
{
	for (UStaticMeshComponent* Part : Parts)
	{
		if (Part)
		{
			const bool bArm = (bArmHiddenFromOwner[0] && ArmParts[0].Contains(Part)) || (bArmHiddenFromOwner[1] && ArmParts[1].Contains(Part));
			Part->SetOwnerNoSee(bBodyHiddenFromOwner || bArm || (bHeadHiddenFromOwner && HeadParts.Contains(Part)));
		}
	}
}

void UDNIFarmerBody::SetAppearance(const FDNIAppearance& Look)
{
	Appearance = Look;
	if (!Head)
	{
		return;
	}
	const auto Named = [&](const TCHAR* Prefix, EDNILook Which)
	{
		const FName Suffix = DNILooks::Chosen(Look, Which).Mesh;
		return Suffix.IsNone() ? FString() : FString(Prefix) + Suffix.ToString();
	};
	DNIPuppet::SwapMesh(Head, Named(TEXT("Head_"), EDNILook::Face));
	DNIPuppet::SwapMesh(Hat, Named(TEXT("Hat_"), EDNILook::Hat));
	DNIPuppet::SwapMesh(Whiskers, Named(TEXT("Whiskers_"), EDNILook::Whiskers));
	// Hair under a hat is its own flattened sculpt so nothing pokes through.
	FString HairMesh = Named(TEXT("Hair_"), EDNILook::Hair);
	if (!HairMesh.IsEmpty() && Look.Get(EDNILook::Hat) != 0)
	{
		HairMesh += TEXT("_Hat");
	}
	DNIPuppet::SwapMesh(Hair, HairMesh);
	for (UStaticMeshComponent* Part : Parts)
	{
		DNIPuppet::Paint(Part, Look);
	}
	if (Fade < 1.f)
	{
		SetFade(Fade);
	}
	const FName BuildName = DNILooks::Chosen(Look, EDNILook::Build).Mesh;
	Trunk = BuildName == TEXT("Wide") ? FVector(1.16f, 1.12f, 1.f) : BuildName == TEXT("Lean") ? FVector(0.88f, 0.90f, 1.03f) : FVector::OneVector;
}

void UDNIFarmerBody::SetIdle(FName Clip)
{
	if (Motion)
	{
		if (const DNIFarmerMotion::FClip* Found = Motion->Find(Clip))
		{
			Idle = Found;
		}
	}
}

bool UDNIFarmerBody::Play(FName Clip)
{
	const DNIFarmerMotion::FClip* Found = Motion ? Motion->Find(Clip) : nullptr;
	if (!Found)
	{
		return false;
	}
	// Asked again while still in the first half: carry on rather than jump back to the start.
	if (Found != Shot || ShotTime > Motion->Duration(*Shot) * 0.5f)
	{
		Shot = Found;
		ShotTime = 0.f;
	}
	return true;
}

bool UDNIFarmerBody::Freeze(FName Clip, float AtSeconds)
{
	bShotFrozen = false;
	if (Clip.IsNone() || !Play(Clip))
	{
		return false;
	}
	ShotTime = FMath::Clamp(AtSeconds, 0.f, Motion->Duration(*Shot));
	bShotFrozen = true;
	return true;
}

bool UDNIFarmerBody::LimitArmRaise()
{
	// Each upper arm may swing up to MaxArmRaise from hanging straight down; the elbow and hand keep their own bend.
	bool bChanged = false;
	const double CosMax = FMath::Cos(FMath::DegreesToRadians(MaxArmRaise));
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 Arm = BoneArm[Side];
		const int32 Fore = BoneFore[Side];
		if (Arm == INDEX_NONE || Fore == INDEX_NONE || BoneChest == INDEX_NONE)
		{
			continue;
		}
		const FVector Dir = (Placed[Fore].GetLocation() - Placed[Arm].GetLocation()).GetSafeNormal();
		const double Cos = FVector::DotProduct(Dir, -FVector::UpVector);
		if (Dir.IsNearlyZero() || Cos >= CosMax)
		{
			continue;
		}
		const FVector Axis = FVector::CrossProduct(Dir, -FVector::UpVector).GetSafeNormal();
		if (Axis.IsNearlyZero())
		{
			continue;
		}
		const double Over = FMath::Acos(FMath::Clamp(Cos, -1.0, 1.0)) - FMath::DegreesToRadians(MaxArmRaise);
		const FQuat Lower(Axis, Over);
		// The upper arm hangs off the chest: put the lowered component-space turn back into the chest's space.
		const FQuat Chest = Placed[BoneChest].GetRotation();
		Local[Arm].SetRotation(Chest.Inverse() * Lower * Placed[Arm].GetRotation());
		bChanged = true;
	}
	return bChanged;
}

void UDNIFarmerBody::SetLookTarget(const FVector& World, float Weight)
{
	LookTarget = World;
	LookWeight = FMath::Clamp(Weight, 0.f, 1.f);
}

void UDNIFarmerBody::SetFade(float NewFade)
{
	Fade = FMath::Clamp(NewFade, 0.f, 1.f);
	for (UStaticMeshComponent* Part : Parts)
	{
		if (Part && Part->GetStaticMesh())
		{
			Part->SetScalarParameterValueOnMaterials(TEXT("Fade"), Fade);
		}
	}
}

void UDNIFarmerBody::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (Head && Idle && DeltaTime > 0.f)
	{
		Pose(FMath::Min(DeltaTime, 0.1f));
	}
}

void UDNIFarmerBody::Pose(float DeltaTime)
{
	// Walk and jog cycles are made for a slower pace than the game runs at: stretch time by the speed actually travelled so feet do not slide.
	float Rate = 1.f;
	if (const AActor* Owner = GetOwner(); Owner && (Idle->Name == TEXT("Jog") || Idle->Name == TEXT("Crouch_Jog")))
	{
		const float Authored = Idle->Name == TEXT("Jog") ? 290.f : 190.f;
		Rate = FMath::Clamp(static_cast<float>(Owner->GetVelocity().Size2D()) / Authored, 0.6f, 2.2f);
	}
	IdleTime += DeltaTime * Rate;
	DNIFarmerMotion::FSwitches Switches;
	DNIFarmerMotion::Sample(*Motion, *Idle, IdleTime, Local, &Switches);
	if (Shot)
	{
		const float Length = Motion->Duration(*Shot);
		ShotTime += bShotFrozen ? 0.f : DeltaTime;
		// In over the first quarter second, out over the last.
		ShotWeight = bShotFrozen ? 1.f : FMath::Clamp(FMath::Min(ShotTime, Length - ShotTime) / BlendSeconds, 0.f, 1.f);
		DNIFarmerMotion::FSwitches ShotHands;
		DNIFarmerMotion::Sample(*Motion, *Shot, ShotTime, Other, &ShotHands);
		DNIFarmerMotion::Blend(Local, Other, FMath::SmoothStep(0.f, 1.f, ShotWeight));
		if (ShotWeight > 0.5f)
		{
			Switches = ShotHands;
		}
		if (ShotTime >= Length && !bShotFrozen)
		{
			Shot = nullptr;
		}
	}

	// Build: a broader or narrower trunk carries the shoulders and neck with it.
	Local[BoneTorso].SetScale3D(Local[BoneTorso].GetScale3D() * Trunk);
	Local[BoneNeck].SetTranslation(Local[BoneNeck].GetTranslation() * Trunk);
	for (const int32 Arm : BoneArm)
	{
		Local[Arm].SetTranslation(Local[Arm].GetTranslation() * Trunk);
	}

	// The head finds the target and the eyes get there first, both on top of whatever the clip does.
	DNIFarmerMotion::ToComponent(*Motion, Local, Placed);
	if (LimitArmRaise())
	{
		DNIFarmerMotion::ToComponent(*Motion, Local, Placed);
	}
	const bool bLooking = LookWeight > 0.f && !LookTarget.IsZero();
	LookBlend = FMath::FInterpTo(LookBlend, bLooking ? LookWeight : 0.f, DeltaTime, 4.f);
	FVector2D Aim = FVector2D::ZeroVector;
	if (bLooking)
	{
		const FTransform& Neck = Placed[BoneNeck];
		const FVector To = GetComponentTransform().InverseTransformPosition(LookTarget) - Neck.TransformPosition(EyesFromNeck);
		const FRotator Look = To.Rotation();
		if (FMath::Abs(Look.Yaw) < 120.0)
		{
			Aim = FVector2D(FMath::Clamp(Look.Yaw, -58.0, 58.0), FMath::Clamp(Look.Pitch, -35.0, 25.0));
		}
	}
	const float Ease = 1.f - FMath::Exp(-DeltaTime * 5.f);
	HeadAim += (Aim * 0.75 - HeadAim) * Ease;
	EyeAim += ((Aim - HeadAim).ClampAxes(-22.0, 22.0) - EyeAim) * (1.f - FMath::Exp(-DeltaTime * 18.f));
	if (LookBlend > 0.001f)
	{
		// Turn the head about the neck joint in the actor's axes, then put that back into the chest's.
		const FQuat Chest = Placed[BoneChest].GetRotation();
		const FQuat Turn = FRotator(HeadAim.Y * LookBlend, HeadAim.X * LookBlend, 0.f).Quaternion();
		Local[BoneNeck].SetRotation(Chest.Inverse() * Turn * Chest * Local[BoneNeck].GetRotation());
		const FQuat Glance = FRotator(EyeAim.Y * LookBlend, EyeAim.X * LookBlend, 0.f).Quaternion();
		for (const int32 Eye : BoneEye)
		{
			Local[Eye].SetRotation(Glance * Local[Eye].GetRotation());
		}
		DNIFarmerMotion::ToComponent(*Motion, Local, Placed);
	}

	const uint8 Wanted[2] = { Switches.Right, Switches.Left };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Wanted[Side] != HandPose[Side] && Wanted[Side] < static_cast<uint8>(UE_ARRAY_COUNT(HandMesh)))
		{
			HandPose[Side] = Wanted[Side];
			DNIPuppet::SwapMesh(Hands[Side], HandMesh[Wanted[Side]]);
			DNIPuppet::Paint(Hands[Side], Appearance);
			if (Fade < 1.f)
			{
				Hands[Side]->SetScalarParameterValueOnMaterials(TEXT("Fade"), Fade);
			}
		}
	}

	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		if (PartBone[Index] == INDEX_NONE)
		{
			continue;
		}
		FTransform At = Placed[PartBone[Index]];
		if (PartMirrored[Index])
		{
			At.SetScale3D(At.GetScale3D() * FVector(1.f, -1.f, 1.f));
		}
		if (Parts[Index] == Pelvis)
		{
			At.SetScale3D(At.GetScale3D() * FVector(Trunk.X, Trunk.Y, 1.f));
		}
		Parts[Index]->SetRelativeTransform(At);
	}
}
