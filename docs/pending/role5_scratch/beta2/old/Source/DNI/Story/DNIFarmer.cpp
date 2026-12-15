#include "Story/DNIFarmer.h"

#include "Components/StaticMeshComponent.h"
#include "Core/DNITypes.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	// Sizes the sculpts were made to, cm. Art/character/farmer.py uses the same numbers.
	const FVector HipsAt(0.f, 0.f, 62.f);
	const FVector ChestAt(0.f, 0.f, 14.f);
	const FVector NeckAt(0.f, 0.f, 30.f);
	const FVector ShoulderAt(0.f, 17.f, 24.f);
	const FVector ElbowAt(0.f, 0.f, -18.f);
	const FVector WristAt(0.f, 0.f, -17.f);
	const FVector HipAt(0.f, 9.f, -2.f);
	const FVector KneeAt(0.f, 0.f, -19.f);
	const FVector AnkleAt(0.f, 0.f, -27.f);
	const FVector EyeAt(9.6f, 4.7f, 21.5f);
	const FVector BrowAt(10.6f, 5.f, 26.f);

	/** Poses change this many times a second, as if shot frame by frame. */
	constexpr float PuppetRate = 15.f;

	float Ease(float T) { return FMath::SmoothStep(0.f, 1.f, FMath::Clamp(T, 0.f, 1.f)); }

	/** 0 -> 1 -> 0 with a hold in the middle. */
	float Hold(float T, float In = 0.25f, float Out = 0.25f)
	{
		return Ease(T / In) * Ease((1.f - T) / Out);
	}
}

UStaticMesh* DNIPuppet::Mesh(const FString& Name)
{
	return Name.IsEmpty() ? nullptr
		: LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Character/SM_F_%s.SM_F_%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

bool DNIPuppet::HasFarmer()
{
	return bFarmerReady && Mesh(TEXT("Torso")) && Mesh(TEXT("Hand_Relaxed"));
}

UStaticMeshComponent* DNIPuppet::AddPart(AActor& Owner, USceneComponent* Parent, const FString& MeshName)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(&Owner);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);
	Part->SetupAttachment(Parent);
	Part->RegisterComponent();
	Part->SetStaticMesh(Mesh(MeshName));
	return Part;
}

void DNIPuppet::SwapMesh(UStaticMeshComponent* Part, const FString& MeshName)
{
	UStaticMesh* New = Mesh(MeshName);
	if (Part && Part->GetStaticMesh() != New)
	{
		// Overrides belong to the old mesh's slots.
		Part->EmptyOverrideMaterials();
		Part->SetStaticMesh(New);
	}
}

void DNIPuppet::Paint(UStaticMeshComponent* Part, const FDNIAppearance& Look)
{
	if (!Part || !Part->GetStaticMesh())
	{
		return;
	}
	const FDNILookOption& Shirt = DNILooks::Chosen(Look, EDNILook::Shirt);
	const FDNILookOption& Overalls = DNILooks::Chosen(Look, EDNILook::Overalls);
	const FDNILookOption& Boots = DNILooks::Chosen(Look, EDNILook::Boots);
	const TPair<const TCHAR*, FLinearColor> Tints[] = {
		{ TEXT("M_Clay_Skin"), DNILooks::Chosen(Look, EDNILook::Skin).Colour },
		{ TEXT("M_Clay_Hair"), DNILooks::Chosen(Look, EDNILook::HairColour).Colour },
		{ TEXT("M_Clay_Shirt"), Shirt.Colour },
		{ TEXT("M_Clay_Patch"), Shirt.Accent },
		{ TEXT("M_Clay_Cloth"), Overalls.Colour },
		{ TEXT("M_Clay_Stitch"), Overalls.Accent },
		{ TEXT("M_Clay_Boot"), Boots.Colour },
		{ TEXT("M_Clay_Lace"), Boots.Accent } };
	const TArray<FName> Slots = Part->GetMaterialSlotNames();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		const FString Slot = Slots[Index].ToString();
		for (const auto& Tint : Tints)
		{
			if (Slot.StartsWith(Tint.Key))
			{
				if (UMaterialInstanceDynamic* Material = Part->CreateAndSetMaterialInstanceDynamic(Index))
				{
					Material->SetVectorParameterValue(TEXT("Tint"), Tint.Value);
				}
			}
		}
	}
}

ADNIFarmer::ADNIFarmer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Root->SetMobility(EComponentMobility::Movable);
}

void ADNIFarmer::BeginPlay()
{
	Super::BeginPlay();
	Build();
	SetAppearance(Appearance);
}

void ADNIFarmer::Build()
{
	const auto Joint = [this](USceneComponent* Parent, const FVector& At)
	{
		USceneComponent* New = NewObject<USceneComponent>(this);
		New->SetMobility(EComponentMobility::Movable);
		New->SetupAttachment(Parent);
		New->RegisterComponent();
		New->SetRelativeLocation(At);
		Joints.Add(New);
		return New;
	};
	const auto Flip = [](const FVector& V, float Side) { return FVector(V.X, V.Y * Side, V.Z); };
	const auto Add = [this](USceneComponent* Parent, const TCHAR* Name, float Side = 1.f)
	{
		UStaticMeshComponent* Part = DNIPuppet::AddPart(*this, Parent, Name);
		Part->SetRelativeScale3D(FVector(1.f, Side, 1.f));
		Parts.Add(Part);
		return Part;
	};

	// Same order as EJoint.
	USceneComponent* HipsJ = Joint(Root, HipsAt);
	USceneComponent* ChestJ = Joint(HipsJ, ChestAt);
	USceneComponent* NeckJ = Joint(ChestJ, NeckAt);
	Pelvis = Add(HipsJ, TEXT("Hips"));
	Torso = Add(ChestJ, TEXT("Torso"));
	for (const float Side : { 1.f, -1.f })
	{
		USceneComponent* Shoulder = Joint(ChestJ, Flip(ShoulderAt, Side));
		USceneComponent* Elbow = Joint(Shoulder, ElbowAt);
		USceneComponent* Wrist = Joint(Elbow, WristAt);
		Add(Shoulder, TEXT("UpperArm"), Side);
		Add(Elbow, TEXT("Forearm"), Side);
		// Sculpted with the fingers along +X and the back of the hand up; hang it palm inwards.
		Add(Wrist, TEXT("Hand_Relaxed"), Side)->SetRelativeRotation(FRotationMatrix::MakeFromXZ(FVector(0.f, 0.f, -1.f), FVector(0.f, Side, 0.f)).Rotator());
	}
	for (const float Side : { 1.f, -1.f })
	{
		USceneComponent* Hip = Joint(HipsJ, Flip(HipAt, Side));
		USceneComponent* Knee = Joint(Hip, KneeAt);
		USceneComponent* Ankle = Joint(Knee, AnkleAt);
		Add(Hip, Side > 0.f ? TEXT("Thigh") : TEXT("ThighPatch"), Side);	// one mended knee
		Add(Knee, TEXT("Shin"), Side);
		Add(Ankle, TEXT("Boot"), Side);
	}

	Head = Add(NeckJ, TEXT("Head_Round"));
	Hair = Add(NeckJ, TEXT(""));
	Whiskers = Add(NeckJ, TEXT(""));
	Hat = Add(NeckJ, TEXT(""));
	Mouth = Add(NeckJ, TEXT("Mouth_Smile"));
	for (const float Side : { 1.f, -1.f })
	{
		UStaticMeshComponent* Eye = Add(NeckJ, TEXT("Eye"));
		UStaticMeshComponent* Lid = Add(NeckJ, TEXT("Lid"));
		UStaticMeshComponent* Brow = Add(NeckJ, TEXT("Brow"), Side);
		Eye->SetRelativeLocation(Flip(EyeAt, Side));
		Lid->SetRelativeLocation(Flip(EyeAt, Side));
		Brow->SetRelativeLocation(Flip(BrowAt, Side));
		Eyes.Add(Eye);
		Lids.Add(Lid);
		Brows.Add(Brow);
	}
}

void ADNIFarmer::SetAppearance(const FDNIAppearance& Look)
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
	// Hair under a hat is a separate, flattened sculpt so nothing pokes through.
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

	const FName BuildName = DNILooks::Chosen(Look, EDNILook::Build).Mesh;
	Trunk = BuildName == TEXT("Wide") ? FVector(1.16f, 1.12f, 1.f) : BuildName == TEXT("Lean") ? FVector(0.88f, 0.90f, 1.03f) : FVector::OneVector;
	Torso->SetRelativeScale3D(Trunk);
	Pelvis->SetRelativeScale3D(FVector(Trunk.X, Trunk.Y, 1.f));
	Joints[ShoulderR]->SetRelativeLocation(ShoulderAt * Trunk);
	Joints[ShoulderL]->SetRelativeLocation(ShoulderAt * Trunk * FVector(1.f, -1.f, 1.f));
	Joints[Neck]->SetRelativeLocation(NeckAt * Trunk);
}

void ADNIFarmer::StartAct(EAct NewAct, float Seconds)
{
	Act = NewAct;
	ActTime = 0.f;
	ActLength = Seconds;
	NextAct = Clock + Seconds + FMath::FRandRange(4.f, 8.f);
}

void ADNIFarmer::Wave() { StartAct(EAct::Wave, 2.2f); }

void ADNIFarmer::React(EDNILook Changed)
{
	switch (Changed)
	{
	case EDNILook::Hair:
	case EDNILook::HairColour:
	case EDNILook::Hat:
		StartAct(EAct::TouchHat, 1.7f);
		break;
	case EDNILook::Shirt:
	case EDNILook::Overalls:
	case EDNILook::Boots:
		StartAct(EAct::LookDown, 1.5f);
		break;
	case EDNILook::Build:
		StartAct(EAct::Stretch, 1.8f);
		break;
	default:
		StartAct(EAct::Shrug, 1.2f);
		break;
	}
}

void ADNIFarmer::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Joints.Num() < NumJoints)
	{
		return;
	}
	const float Before = FMath::FloorToFloat(Clock * PuppetRate);
	Clock += DeltaTime;
	if (Act != EAct::Idle)
	{
		ActTime += DeltaTime;
		if (ActTime >= ActLength)
		{
			Act = EAct::Idle;
		}
	}
	else if (Clock >= NextAct)
	{
		constexpr EAct Fidgets[] = { EAct::WeightShift, EAct::Stretch, EAct::LookDown, EAct::TouchHat, EAct::WeightShift };
		StartAct(Fidgets[FMath::RandHelper(UE_ARRAY_COUNT(Fidgets))], 2.f);
	}
	if (FMath::FloorToFloat(Clock * PuppetRate) != Before)
	{
		Pose(Clock);
	}
}

void ADNIFarmer::Pose(float Time)
{
	const float Breath = FMath::Sin(Time * 1.9f);
	const float Sway = FMath::Sin(Time * 0.7f);
	const float T = ActLength > 0.f ? ActTime / ActLength : 0.f;

	// Resting pose: arms a little out from a sturdy body, feet planted apart.
	// On a limb hanging along -Z, positive pitch swings it forward; the right arm goes out with negative roll.
	FRotator Spine(0.f, Sway * 2.f, Sway * 0.8f);
	FRotator R1(6.f + Breath * 1.2f, 0.f, -19.f - Breath);
	FRotator R2(16.f, 0.f, 0.f);
	FRotator L1(6.f - Breath * 1.2f, 0.f, 19.f + Breath);
	FRotator L2(16.f, 0.f, 0.f);
	FVector HipShift(0.f, Sway * 0.7f, Breath * 0.25f);
	float HeadPitch = 0.f;
	float HeadRoll = Sway * 1.5f;
	float BrowLift = 0.f;
	bool bGrin = false;
	bool bFollowCamera = true;

	switch (Act)
	{
	case EAct::Wave:
	{
		const float H = Hold(T);
		R1 = FMath::Lerp(R1, FRotator(0.f, 0.f, -112.f), H);
		R2 = FMath::Lerp(R2, FRotator(0.f, 0.f, -48.f + 20.f * FMath::Sin(ActTime * 11.f)), H);
		HeadRoll += 6.f * H;
		BrowLift = H;
		bGrin = true;
		break;
	}
	case EAct::LookDown:
	{
		const float H = Hold(T);
		HeadPitch = -24.f * H;
		Spine.Pitch -= 7.f * H;
		L1.Roll += 16.f * H;
		R1.Roll -= 16.f * H;
		bFollowCamera = false;
		break;
	}
	case EAct::TouchHat:
	{
		const float H = Hold(T);
		R1 = FMath::Lerp(R1, FRotator(66.f, 0.f, -62.f), H);
		R2 = FMath::Lerp(R2, FRotator(98.f, 0.f, 28.f), H);
		HeadRoll -= 5.f * H;
		HeadPitch = 2.f * H * FMath::Sin(ActTime * 9.f);
		BrowLift = H;
		bGrin = true;
		break;
	}
	case EAct::Shrug:
	{
		const float H = Hold(T, 0.3f, 0.3f);
		R1 = FMath::Lerp(R1, FRotator(14.f, 0.f, -34.f), H);
		L1 = FMath::Lerp(L1, FRotator(14.f, 0.f, 34.f), H);
		R2 = FMath::Lerp(R2, FRotator(62.f, 0.f, -24.f), H);
		L2 = FMath::Lerp(L2, FRotator(62.f, 0.f, 24.f), H);
		HeadRoll += 7.f * H;
		BrowLift = H;
		break;
	}
	case EAct::Stretch:
	{
		const float H = Hold(T, 0.35f, 0.3f);
		R1 = FMath::Lerp(R1, FRotator(-26.f, 0.f, -36.f), H);
		L1 = FMath::Lerp(L1, FRotator(-26.f, 0.f, 36.f), H);
		R2 = FMath::Lerp(R2, FRotator(74.f, 0.f, 36.f), H);
		L2 = FMath::Lerp(L2, FRotator(74.f, 0.f, -36.f), H);
		Spine.Pitch += 9.f * H;
		HeadPitch = 6.f * H;
		BrowLift = H * 0.6f;
		break;
	}
	case EAct::WeightShift:
	{
		const float H = Hold(T, 0.3f, 0.3f);
		HipShift.Y += 3.2f * H;
		Spine.Roll += 5.f * H;
		HeadRoll -= 5.f * H;
		break;
	}
	default:
		break;
	}

	Joints[Hips]->SetRelativeLocation(HipsAt + HipShift);
	Joints[Chest]->SetRelativeRotation(Spine);
	Joints[ShoulderR]->SetRelativeRotation(R1);
	Joints[ElbowR]->SetRelativeRotation(R2);
	Joints[ShoulderL]->SetRelativeRotation(L1);
	Joints[ElbowL]->SetRelativeRotation(L2);
	Torso->SetRelativeScale3D(Trunk * FVector(1.f + Breath * 0.008f, 1.f, 1.f + Breath * 0.006f));

	// Boots stay where they are: each leg leans just enough to cancel the hip's movement.
	const float LegLength = static_cast<float>(-(KneeAt.Z + AnkleAt.Z));
	const float Lean = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(HipShift.Y), LegLength));
	for (const int32 Base : { static_cast<int32>(HipR), static_cast<int32>(HipL) })
	{
		const float Side = Base == HipR ? 1.f : -1.f;
		const float Stance = -3.f * Side;
		Joints[Base]->SetRelativeRotation(FRotator(0.f, 9.f * Side, Stance + Lean));
		Joints[Base + 2]->SetRelativeRotation(FRotator(0.f, 0.f, -Stance - Lean));
	}

	// The head finds the camera, the eyes get there first.
	FVector2D Aim = FVector2D::ZeroVector;
	if (bFollowCamera && !LookTarget.IsZero())
	{
		const FVector To = GetActorTransform().InverseTransformPosition(LookTarget) - FVector(0.f, 0.f, 128.f);
		const FRotator Look = To.Rotation();
		if (FMath::Abs(Look.Yaw) < 120.0)
		{
			Aim = FVector2D(FMath::Clamp(Look.Yaw, -58.0, 58.0), FMath::Clamp(Look.Pitch, -25.0, 25.0));
		}
	}
	HeadAim += (Aim - HeadAim) * 0.22;
	Joints[Neck]->SetRelativeRotation(FRotator(HeadAim.Y * 0.7 + HeadPitch, HeadAim.X * 0.75, HeadRoll));
	const FVector2D EyeAim = (Aim - HeadAim * 0.7).ClampAxes(-24.0, 24.0);

	if (BlinkTime >= 0.f)
	{
		BlinkTime += 1.f / PuppetRate;
		if (BlinkTime > 0.2f)
		{
			BlinkTime = -1.f;
			NextBlink = Time + FMath::FRandRange(1.8f, 4.5f);
		}
	}
	else if (Time >= NextBlink)
	{
		BlinkTime = 0.f;
	}
	// The lid is a half shell that swings down over the eye.
	const float LidDown = BlinkTime >= 0.f ? 78.f : 14.f - 10.f * BrowLift + (bFollowCamera ? 0.f : 22.f);
	for (int32 i = 0; i < 2; ++i)
	{
		const float Side = i == 0 ? 1.f : -1.f;
		Eyes[i]->SetRelativeRotation(FRotator(EyeAim.Y, EyeAim.X, 0.f));
		Lids[i]->SetRelativeRotation(FRotator(-LidDown, 0.f, 0.f));
		Brows[i]->SetRelativeLocation(FVector(BrowAt.X, BrowAt.Y * Side, BrowAt.Z + 1.5f * BrowLift));
	}
	DNIPuppet::SwapMesh(Mouth, bGrin ? TEXT("Mouth_Grin") : TEXT("Mouth_Smile"));
}
