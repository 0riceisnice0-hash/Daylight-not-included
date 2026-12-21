#include "Story/DNIFarmerArms.h"

#include "HAL/IConsoleManager.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Story/DNIFarmer.h"
#include "Story/DNIStorySubsystem.h"

namespace
{
	const TCHAR* const PoseMesh[] = { TEXT("Hand_Relaxed"), TEXT("Hand_Grip"), TEXT("Hand_Flat"), TEXT("Hand_Pinch"), TEXT("Hand_Point") };
	static_assert(UE_ARRAY_COUNT(PoseMesh) == static_cast<int32>(EDNIHandPose::Count));

	/** Where a held thing sits in each sculpt, from the wrist, before scaling. */
	const FVector HoldPoint[] = { FVector(7.f, 0.f, -2.4f), FVector(7.4f, 0.f, -3.6f), FVector(7.5f, 0.f, -2.3f), FVector(12.2f, -2.8f, -4.6f), FVector(16.f, -2.6f, -0.4f) };

	// The sculpts are the farmer's own, a little bigger because the camera sits where the head is.
	constexpr float ArmScale = 1.0f;
	constexpr float UpperLength = 26.f;
	constexpr float ForeLength = 17.4f * ArmScale;
	/** Shoulder to elbow on the sculpt. */
	constexpr float SleeveLength = 18.4f;
	/** A viewmodel shoulder: forward, out and well below the lens, so the upper arm and elbow are always under the bottom edge
	 *  of the screen and the forearm comes up from the corner to the tool (Beta 3: the real shoulder spot could not reach a tool
	 *  58 cm out, got dragged forward and put a giant sleeve in front of the camera). Only the owner sees these arms. */
	const FVector ShoulderRestDefault(18.f, 30.f, -46.f);
	TAutoConsoleVariable<FString> CVarShoulder(TEXT("dni.Hands.Shoulder"), TEXT(""),
		TEXT("Look-dev: \"x y z\" cm, the unseen first-person shoulder (right side; the left is mirrored). Empty = 18 30 -46."), ECVF_Default);
	FVector ShoulderRest()
	{
		TArray<FString> V;
		CVarShoulder.GetValueOnGameThread().ParseIntoArrayWS(V);
		return V.Num() == 3 ? FVector(FCString::Atod(*V[0]), FCString::Atod(*V[1]), FCString::Atod(*V[2])) : ShoulderRestDefault;
	}
	const FRotator RestTurn(8.f, -14.f, 12.f);
	const FVector RestAt(40.f, 18.f, -20.f);
	constexpr float HiddenDrop = 34.f;
	constexpr float MotionSeconds = 0.45f;

	FVector Mirrored(const FVector& V, float Side) { return FVector(V.X, V.Y * Side, V.Z); }
}

UDNIFarmerArms::UDNIFarmerArms()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the tools have moved this frame, so hands never trail behind a handle.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UDNIFarmerArms::BeginPlay()
{
	Super::BeginPlay();
	// Every hand sculpt in memory now, so the first change of grip does not wait on the disk.
	for (const TCHAR* Name : PoseMesh)
	{
		if (UStaticMesh* Loaded = DNIPuppet::HasFarmer() ? DNIPuppet::Mesh(Name) : nullptr)
		{
			Kept.Add(Loaded);
		}
	}
	BuildArm(Right, true);
	BuildArm(Left, false);
	if (UDNIStorySubsystem* Story = UDNIStorySubsystem::Get(this))
	{
		LookHandle = Story->OnAppearance.AddWeakLambda(this, [this, Story] { if (!bOwnLook) { PaintAll(Story->GetAppearance()); } });
		if (!bOwnLook)
		{
			PaintAll(Story->GetAppearance());
		}
	}
}

void UDNIFarmerArms::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UDNIStorySubsystem* Story = UDNIStorySubsystem::Get(this))
	{
		Story->OnAppearance.Remove(LookHandle);
	}
	Super::EndPlay(Reason);
}

void UDNIFarmerArms::BuildArm(FArm& Arm, bool bRight)
{
	const float Side = bRight ? 1.f : -1.f;
	// Without hands the palms still move, so whatever is carried sits where it would be held.
	const bool bHands = DNIPuppet::HasFarmer();
	const auto Add = [&](const TCHAR* Name)
	{
		UStaticMeshComponent* Part = DNIPuppet::AddPart(*GetOwner(), this, bHands ? Name : TEXT(""));
		Part->SetRelativeScale3D(FVector(1.f, Side, 1.f) * ArmScale);
		// Lit by the cave like everything else, but the shadow of two loose arms would give the trick away.
		Part->SetCastShadow(false);
		// First-person arms float by the camera: any other camera (photo mode, a test view) would see a loose arm by the head.
		Part->SetOnlyOwnerSee(true);
		Part->SetVisibility(false);
		Parts.Add(Part);
		return Part;
	};
	Arm.Upper = Add(TEXT("UpperArm"));
	Arm.Fore = Add(TEXT("Forearm"));
	Arm.Hand = Add(PoseMesh[static_cast<int32>(Arm.Pose)]);
	Arm.Now = FTransform(RestTurn, Mirrored(RestAt, Side) - FVector(0.f, 0.f, HiddenDrop));

	USceneComponent* Palm = NewObject<USceneComponent>(GetOwner());
	Palm->SetMobility(EComponentMobility::Movable);
	Palm->SetupAttachment(this);
	Palm->RegisterComponent();
	(bRight ? RightPalm : LeftPalm) = Palm;
}

void UDNIFarmerArms::SetPoseMesh(FArm& Arm, EDNIHandPose Pose)
{
	if (Arm.Pose == Pose)
	{
		return;
	}
	Arm.Pose = Pose;
	if (Arm.Hand && DNIPuppet::HasFarmer())
	{
		DNIPuppet::SwapMesh(Arm.Hand, PoseMesh[static_cast<int32>(Pose)]);
		if (bOwnLook)
		{
			DNIPuppet::Paint(Arm.Hand, OwnLook);
		}
		else if (const UDNIStorySubsystem* Story = UDNIStorySubsystem::Get(this))
		{
			DNIPuppet::Paint(Arm.Hand, Story->GetAppearance());
		}
	}
}

void UDNIFarmerArms::SetRight(bool bShow, EDNIHandPose Pose, USceneComponent* Grip)
{
	Right.bShown = bShow;
	Right.Grip = Grip;
	if (bShow)
	{
		SetPoseMesh(Right, Pose);
	}
}

void UDNIFarmerArms::SetLeft(bool bShow, EDNIHandPose Pose, USceneComponent* Grip)
{
	Left.bShown = bShow;
	Left.Grip = Grip;
	if (bShow)
	{
		SetPoseMesh(Left, Pose);
	}
}

void UDNIFarmerArms::PlayMotion(EDNIHandMotion NewMotion)
{
	Motion = NewMotion;
	MotionTime = 0.f;
}

void UDNIFarmerArms::SetAppearance(const FDNIAppearance& Look)
{
	// Someone's own look (SIBLINGS: Ingrid, Tor) from now on, whatever the customise screen says.
	bOwnLook = true;
	OwnLook = Look;
	PaintAll(Look);
}

void UDNIFarmerArms::PaintAll(const FDNIAppearance& Look)
{
	for (UStaticMeshComponent* Part : Parts)
	{
		DNIPuppet::Paint(Part, Look);
	}
}

void UDNIFarmerArms::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (!Right.Hand || !Left.Hand || DeltaTime <= 0.f)
	{
		return;
	}
	Clock += DeltaTime;
	if (Motion != EDNIHandMotion::None)
	{
		MotionTime += DeltaTime;
		if (MotionTime > MotionSeconds)
		{
			Motion = EDNIHandMotion::None;
		}
	}
	// Free hands lag a touch behind the view; held ones follow their tool exactly.
	const FRotator View = GetComponentRotation();
	const FRotator Turn = (View - LastView).GetNormalized();
	LastView = View;
	const FVector2D Wanted(FMath::Clamp(-Turn.Yaw / DeltaTime * 0.012, -3.0, 3.0), FMath::Clamp(-Turn.Pitch / DeltaTime * 0.012, -3.0, 3.0));
	Sway += (Wanted - Sway) * (1.f - FMath::Exp(-DeltaTime * 9.f));

	PoseArm(Right, true, DeltaTime);
	PoseArm(Left, false, DeltaTime);
}

void UDNIFarmerArms::PoseArm(FArm& Arm, bool bRight, float DeltaTime)
{
	const float Side = bRight ? 1.f : -1.f;
	// A pick or a press uses the right hand even when nothing is held.
	const bool bBorrowed = bRight && Motion != EDNIHandMotion::None && !Arm.bShown;
	if (bBorrowed)
	{
		SetPoseMesh(Arm, Motion == EDNIHandMotion::Press ? EDNIHandPose::Point : EDNIHandPose::Pinch);
	}
	Arm.Raise = FMath::FInterpConstantTo(Arm.Raise, Arm.bShown || bBorrowed ? 1.f : 0.f, DeltaTime, bBorrowed ? 9.f : 5.f);
	const bool bInView = Arm.Raise > 0.f;
	// The shoulder rides with the camera, so looking down it swings up beside the lens and the sleeve fills half the screen
	// (CRITIC 028, j9). The forearm and hand still read; the body's own shoulder is there below.
	const bool bUpperInView = bInView && GetComponentRotation().Pitch > -38.f;
	for (UStaticMeshComponent* Part : { Arm.Upper, Arm.Fore, Arm.Hand })
	{
		const bool bWant = Part == Arm.Upper ? bUpperInView : bInView;
		if (Part->GetVisibleFlag() != bWant)
		{
			Part->SetVisibility(bWant);
		}
	}
	if (!bInView)
	{
		return;
	}

	const FVector Held = Mirrored(HoldPoint[static_cast<int32>(Arm.Pose)], Side) * ArmScale;
	FVector At;
	FQuat Facing;
	const USceneComponent* Grip = Arm.Grip.Get();
	// An open hand with nothing to hold on to is turned palm up, to carry something.
	const FQuat Offer = !Grip && Arm.Pose == EDNIHandPose::Flat ? FQuat(FVector::ForwardVector, UE_PI) : FQuat::Identity;
	if (Grip)
	{
		const FTransform Local = Grip->GetComponentTransform().GetRelativeTransform(GetComponentTransform());
		Facing = Local.GetRotation();
		At = Local.GetLocation() - Facing.RotateVector(Held);
	}
	else
	{
		Facing = FRotator(RestTurn.Pitch + Sway.Y, RestTurn.Yaw * Side + Sway.X, RestTurn.Roll * Side).Quaternion() * Offer;
		At = Mirrored(RestAt, Side) + FVector(0.0, Sway.X, Sway.Y * 0.8 + 0.5 * FMath::Sin(Clock * 1.7f + Side));
	}

	if (Motion != EDNIHandMotion::None && bRight && !Grip)
	{
		// A hand on a grip stays on it; there the tool itself does the moving.
		const float T = FMath::Clamp(MotionTime / MotionSeconds, 0.f, 1.f);
		const float Out = FMath::Sin(T * UE_PI);
		FVector Reach = FVector::ZeroVector;
		float Tip = 0.f;
		switch (Motion)
		{
		case EDNIHandMotion::Plant: Reach = FVector(9.f, -5.f, -9.f); Tip = -32.f; break;
		case EDNIHandMotion::Place: Reach = FVector(12.f, -4.f, -5.f); Tip = -16.f; break;
		case EDNIHandMotion::Pick: Reach = FVector(15.f, -9.f, 5.f); Tip = 8.f; break;
		case EDNIHandMotion::Press: Reach = FVector(14.f, -10.f, 7.f); Tip = -6.f; break;
		case EDNIHandMotion::Pull: Reach = FVector(8.f - 14.f * T, -6.f, 4.f); Tip = 10.f; break;
		default: break;
		}
		At += Reach * Out;
		Facing = Facing * FRotator(Tip * Out, 0.f, 0.f).Quaternion();
	}

	const float Up = FMath::SmoothStep(0.f, 1.f, Arm.Raise);
	At.Z -= HiddenDrop * (1.f - Up);
	// Moving between tools is eased, but once on a grip the hand is locked to it.
	const float Follow = Grip && Arm.Raise >= 1.f ? 1.f : 1.f - FMath::Exp(-DeltaTime * 22.f);
	Arm.Now.SetLocation(FMath::Lerp(Arm.Now.GetLocation(), At, Follow));
	Arm.Now.SetRotation(FQuat::Slerp(Arm.Now.GetRotation(), Facing, Follow));

	const FVector Wrist = Arm.Now.GetLocation();
	const FQuat HandTurn = Arm.Now.GetRotation();
	Arm.Hand->SetRelativeLocationAndRotation(Wrist, HandTurn);
	USceneComponent* Palm = bRight ? RightPalm : LeftPalm;
	Palm->SetRelativeLocationAndRotation(Wrist + HandTurn.RotateVector(Held), HandTurn * Offer);

	// Two bones from an unseen shoulder. If the handle is out of reach the shoulder comes along; nobody sees it.
	FVector Shoulder = Mirrored(ShoulderRest(), Side);
	FVector Span = Wrist - Shoulder;
	const double Max = (UpperLength + ForeLength) * 0.97;
	if (Span.Size() > Max)
	{
		Shoulder = Wrist - Span.GetSafeNormal() * Max;
		Span = Wrist - Shoulder;
	}
	const double Length = FMath::Max(Span.Size(), 8.0);
	const FVector Along = Span / Length;
	const FVector Hang(-0.2, 0.75 * Side, -1.0);
	const FVector Pole = (Hang - Along * FVector::DotProduct(Hang, Along)).GetSafeNormal();
	const double Share = (UpperLength * UpperLength - ForeLength * ForeLength + Length * Length) / (2.0 * Length);
	const double Bow = FMath::Sqrt(FMath::Max(0.0, UpperLength * UpperLength - Share * Share));
	const FVector Elbow = Shoulder + Along * Share + Pole * Bow;

	// Limb sculpts hang along -Z from their joint, with +X to the front and the outside of the arm along +Y.
	const FVector ForeDir = (Wrist - Elbow).GetSafeNormal();
	const FVector HandBack = HandTurn.GetAxisZ();
	Arm.Fore->SetRelativeLocationAndRotation(Wrist - ForeDir * ForeLength, FRotationMatrix::MakeFromZY(-ForeDir, HandBack * Side).ToQuat());
	const FVector UpperDir = (Elbow - Shoulder).GetSafeNormal();
	Arm.Upper->SetRelativeLocationAndRotation(Elbow - UpperDir * SleeveLength * ArmScale, FRotationMatrix::MakeFromZX(-UpperDir, FVector::ForwardVector).ToQuat());
}
