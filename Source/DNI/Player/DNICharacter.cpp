#include "Player/DNICharacter.h"

#include "Audio/DNIAudioSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DNILayout2.h"
#include "Core/DNILayout3.h"
#include "Home/DNIHomeSubsystem.h"
#include "Core/DNITypes.h"
#include "Crops/DNICropBed.h"
#include "Player/DNIPlayerController.h"
#include "Player/DNIHUD.h"
#include "Crops/DNICropDefs.h"
#include "Crops/DNICropPlant.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIPlacementComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Optics/DNIHandMirrorComponent.h"
#include "Story/DNIFarmerBody.h"
#include "Story/DNIStorySubsystem.h"
#if __has_include("Optics/DNIAimModeComponent.h")
#include "Optics/DNIAimModeComponent.h"
#define DNI_HAS_AIMMODE 1
#else
#define DNI_HAS_AIMMODE 0
#endif
#include "Player/DNIArt.h"
#include "Save/DNISaveSubsystem.h"
#include "Settings/DNIGameUserSettings.h"
#include "Sound/SoundBase.h"
#include "HAL/IConsoleManager.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerStart.h"
#include "Optics/DNIRidgeCollector.h"
#include "Story/DNIValley.h"

// The user (valley brief): "no weird dirty first-person hands. If the grip doesn't look believable, hide the hand for now."
// 1 = the first-person arms (default again from 21 Dec, SIBLINGS: the siblings brief wants to see the hands); 0 = tools with no arm.
static TAutoConsoleVariable<FString> CVarCanShift(TEXT("dni.Hands.CanShift"), TEXT(""),
	TEXT("Look-dev: \"x y z\" cm added to where the watering can (and the hand on it) is held, camera space."), ECVF_Default);
static TAutoConsoleVariable<int32> CVarShowHands(TEXT("dni.Hands"), 1,
	TEXT("1 = show the first-person arms holding tools. 0 = hide them (tools float in view where the hand would hold them)."), ECVF_Default);

namespace DNIMoveDebug
{
	int32 LogEvery = 0;
	static FAutoConsoleVariableRef CVar(TEXT("dni.MoveLog"), LogEvery,
		TEXT("Movement log for the jump-glide repro: 0 off, N = a line every N/10 s with position, velocity and mode (Jump/Land lines are always logged)."));
#if !UE_BUILD_SHIPPING
	// Repro on a real farm: copy a player's FarmN.dni into Saved/SaveGames/Valley/Test and run with -DNITestSaves, then "DNI.LoadFarm 0".
	static FAutoConsoleCommandWithWorldAndArgs CmdLoadFarm(TEXT("DNI.LoadFarm"), TEXT("DNI.LoadFarm <slot 0..>: loads that farm (tests)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDNISaveSubsystem* Save = World ? UDNISaveSubsystem::Get(World) : nullptr;
			const int32 Slot = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 0;
			UE_LOG(LogDNI, Display, TEXT("[Move] DNI.LoadFarm %d: %s"), Slot, Save && Save->LoadGame(Slot) ? TEXT("loading") : TEXT("failed"));
		}));
#endif
}

namespace DNIBody
{
	constexpr float CapsuleRadius = 26.f;
	constexpr float CapsuleHalfHeight = 84.f;
	constexpr float CrouchedHalfHeight = 54.f;
	constexpr float StepSmoothTime = 0.08f;
	constexpr float MaxStepLag = 35.f;

	/** In camera space. The mirror stays right of the crosshair so its own back never hides where the light goes. */
	const FVector MirrorAt(60.0, 40.0, -25.0);
	const FVector MirrorAtSteady(58.0, 44.0, -25.0);
	/** Away from the light it hangs lower, out of the way of the view. It still catches light there, and comes up when it does. */
	const FVector MirrorIdleShift(0.0, -2.0, -4.0);
	const FVector MirrorGripAt(-6.0, -13.0, -2.0);
	const FVector CanAt(58.0, 28.0, -17.0);
	const FVector CanAtPouring(58.0, 20.0, -9.0);
	constexpr double CanHandleHeight = 35.0;
	const FVector CanRoseAt(34.0, 0.0, 31.0);
	constexpr double LoweredBy = 46.0;
	/** Hammer: pivot is the middle of the head; the hand holds the handle this far below it. */
	const FVector HammerAt(54.0, 22.0, -5.0);
	constexpr double HammerGripDown = 24.0;
	constexpr double HammerHandleLength = 32.0;

	constexpr int32 StreamDrops = 30;
	constexpr int32 SplashDrops = 8;
	constexpr double PourReach = 260.0;
}

ADNICharacter::ADNICharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(DNIBody::CapsuleRadius, DNIBody::CapsuleHalfHeight);
	// Light passes through the player: standing in the shaft is the job, not an obstacle to it.
	GetCapsuleComponent()->SetCollisionResponseToChannel(DNI_LightBeam, ECR_Ignore);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	BaseEyeHeight = EyeHeight - DNIBody::CapsuleHalfHeight;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, BaseEyeHeight));
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(85.f);

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = JogSpeed;
	Move->MaxWalkSpeedCrouched = CrouchSpeed;
	Move->SetCrouchedHalfHeight(DNIBody::CrouchedHalfHeight);
	Move->NavAgentProps.bCanCrouch = true;
	Move->bCanWalkOffLedgesWhenCrouching = true;
	Move->MaxAcceleration = 2600.f;
	Move->BrakingDecelerationWalking = 2200.f;
	Move->GroundFriction = 6.f;
	Move->BrakingFrictionFactor = 1.f;
	Move->MaxStepHeight = 38.f;
	Move->SetWalkableFloorAngle(52.f);
	// A hop of about 75 cm, a little quicker to land than to rise.
	Move->JumpZVelocity = 430.f;
	Move->GravityScale = 1.25f;
	Move->AirControl = 0.35f;
	// Beta 2 bug (the user's log: 46 s "in the air" drifting 15 m): the capsule sank a few cm into the floor, every landing was then
	// refused as "penetrating", and with nothing slowing you in the air you kept your speed forever. Now letting go in the air stops
	// you within ~0.4 s, and GuardAgainstGlide ends the stuck state itself (lifts you onto the floor).
	Move->BrakingDecelerationFalling = 1200.f;
	Move->FallingLateralFriction = 0.f;
	// (Flat-base floor checks were tried and dropped: they made the capsule flicker walking/falling on rubble edges.)

	Inventory = CreateDefaultSubobject<UDNIInventoryComponent>(TEXT("Inventory"));
	Placement = CreateDefaultSubobject<UDNIPlacementComponent>(TEXT("Placement"));
	Arms = CreateDefaultSubobject<UDNIFarmerArms>(TEXT("Arms"));
	Arms->SetupAttachment(Camera);

	const auto MakeMesh = [this](const TCHAR* Name, USceneComponent* Parent)
	{
		UStaticMeshComponent* Made = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Made->SetupAttachment(Parent);
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCastShadow(false);
		// Held in first person, by the camera: other cameras see the body instead.
		Made->SetOnlyOwnerSee(true);
		Made->SetVisibility(false);
		return Made;
	};
	const auto MakeGrip = [this](const TCHAR* Name, USceneComponent* Parent, const FVector& At, const FVector& Fingers, const FVector& BackOfHand)
	{
		USceneComponent* Grip = CreateDefaultSubobject<USceneComponent>(Name);
		Grip->SetupAttachment(Parent);
		Grip->SetRelativeLocationAndRotation(At, FRotationMatrix::MakeFromXZ(Fingers, BackOfHand).Rotator());
		return Grip;
	};

	HandMirror = CreateDefaultSubobject<UDNIHandMirrorComponent>(TEXT("HandMirror"));
	HandMirror->SetupAttachment(GetCapsuleComponent());
	MirrorMesh = MakeMesh(TEXT("MirrorMesh"), HandMirror);
	// An upright bar across the back, held like the strap of a shield.
	MirrorGrip = MakeGrip(TEXT("MirrorGrip"), HandMirror, DNIBody::MirrorGripAt, FVector::ForwardVector, FVector::RightVector);

	CanPivot = CreateDefaultSubobject<USceneComponent>(TEXT("CanPivot"));
	CanPivot->SetupAttachment(Camera);
	CanMesh = MakeMesh(TEXT("CanMesh"), CanPivot);
	CanMesh->SetRelativeLocation(FVector(0.0, 0.0, -DNIBody::CanHandleHeight));
	CanGrip = MakeGrip(TEXT("CanGrip"), CanPivot, FVector::ZeroVector, -FVector::RightVector, FVector::UpVector);
	CanRose = CreateDefaultSubobject<USceneComponent>(TEXT("CanRose"));
	CanRose->SetupAttachment(CanMesh);
	CanRose->SetRelativeLocation(DNIBody::CanRoseAt);

	CanWater = MakeMesh(TEXT("CanWater"), CanMesh);

	Stream = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Stream"));
	Stream->SetupAttachment(GetCapsuleComponent());
	Stream->SetUsingAbsoluteLocation(true);
	Stream->SetUsingAbsoluteRotation(true);
	Stream->SetUsingAbsoluteScale(true);
	Stream->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Stream->SetCastShadow(false);
	Stream->SetVisibility(false);

	PalmMesh = MakeMesh(TEXT("PalmMesh"), Camera);

	HammerPivot = CreateDefaultSubobject<USceneComponent>(TEXT("HammerPivot"));
	HammerPivot->SetupAttachment(Camera);
	HammerHandle = MakeMesh(TEXT("HammerHandle"), HammerPivot);
	HammerHead = MakeMesh(TEXT("HammerHead"), HammerPivot);
	HammerClaw = MakeMesh(TEXT("HammerClaw"), HammerPivot);
	// Fingers wrap forward round the handle, back of the hand to the right: the handle runs up through the fist.
	HammerGrip = MakeGrip(TEXT("HammerGrip"), HammerPivot, FVector(0.0, 0.0, -DNIBody::HammerGripDown), FVector::ForwardVector, FVector::RightVector);
}

void ADNICharacter::BeginPlay()
{
	Super::BeginPlay();
	GetCharacterMovement()->MaxWalkSpeed = JogSpeed;
	EyeNow = EyeHeight;
	SmoothedBodyZ = static_cast<float>(GetActorLocation().Z) - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	// The view offset must see this frame's step, not last frame's.
	AddTickPrerequisiteComponent(GetCharacterMovement());

	if (UStaticMesh* Art = DNIArt::Mesh(TEXT("SM_Tool_HandMirror")))
	{
		DNIArt::SetMesh(MirrorMesh, Art);
		if (UMaterialInterface* Glass = DNIArt::Material(TEXT("M_DNI_Mirror"), TEXT("Light/")))
		{
			const int32 Slot = MirrorMesh->GetMaterialIndex(TEXT("M_Glass_Mirror"));
			if (Slot != INDEX_NONE)
			{
				MirrorMesh->SetMaterial(Slot, Glass);
			}
		}
	}
	else
	{
		DNIArt::SetMesh(MirrorMesh, DNIArt::Shape(TEXT("Cylinder")));
		MirrorMesh->SetRelativeRotation(FRotator(90.0, 0.0, 0.0));
		MirrorMesh->SetRelativeLocation(FVector(-1.5, 0.0, 0.0));
		MirrorMesh->SetRelativeScale3D(FVector(HandMirror->GlassHalfSize.Y / 50.0, HandMirror->GlassHalfSize.X / 50.0, 0.02));
	}
	if (UStaticMesh* Art = DNIArt::Mesh(TEXT("SM_Tool_WateringCan")))
	{
		DNIArt::SetMesh(CanMesh, Art);
	}
	else if (UStaticMesh* Old = DNIArt::Mesh(TEXT("SM_Prop_WateringCan")))
	{
		DNIArt::SetMesh(CanMesh, Old);
	}
	else
	{
		DNIArt::SetMesh(CanMesh, DNIArt::Shape(TEXT("Cone")));
		CanMesh->SetRelativeScale3D(FVector(0.24));
		CanMesh->SetRelativeLocation(FVector(0.0, 0.0, -22.0));
	}
	if (UStaticMesh* Art = DNIArt::Mesh(TEXT("SM_Tool_Hammer")))
	{
		// The real mesh (Art/tools): origin at the middle of the head, handle down -Z.
		DNIArt::SetMesh(HammerHead, Art);
	}
	else
	{
		// Stand-in until SM_Tool_Hammer is imported: an ash handle, a steel head with a flat face forward and a split claw behind.
		DNIArt::SetMesh(HammerHandle, DNIArt::Shape(TEXT("Cylinder")));
		HammerHandle->SetRelativeScale3D(FVector(0.026, 0.032, DNIBody::HammerHandleLength / 100.0));
		HammerHandle->SetRelativeLocation(FVector(0.0, 0.0, -DNIBody::HammerHandleLength * 0.5 + 1.5));
		DNIArt::SetMesh(HammerHead, DNIArt::Shape(TEXT("Cylinder")));
		HammerHead->SetRelativeRotation(FRotator(90.0, 0.0, 0.0));
		HammerHead->SetRelativeScale3D(FVector(0.045, 0.045, 0.09));
		HammerHead->SetRelativeLocation(FVector(3.0, 0.0, 0.0));
		DNIArt::SetMesh(HammerClaw, DNIArt::Shape(TEXT("Cube")));
		HammerClaw->SetRelativeRotation(FRotator(-28.0, 0.0, 0.0));
		HammerClaw->SetRelativeScale3D(FVector(0.10, 0.034, 0.025));
		HammerClaw->SetRelativeLocation(FVector(-5.5, 0.0, -1.6));
		if (UMaterialInterface* Wood = DNIArt::Material(TEXT("M_Wood")))
		{
			HammerHandle->SetMaterial(0, Wood);
		}
		if (UMaterialInterface* Steel = DNIArt::Material(TEXT("M_Metal")))
		{
			HammerHead->SetMaterial(0, Steel);
			HammerClaw->SetMaterial(0, Steel);
		}
	}
	DNIArt::SetMesh(CanWater, DNIArt::Shape(TEXT("Cylinder")));
	if (UMaterialInterface* WaterMat = DNIArt::Material(TEXT("M_DNI_Water"), TEXT("Tools/")))
	{
		CanWater->SetMaterial(0, WaterMat);
	}
	// The body stands at the feet; its head is hidden from the player's own eyes.
	Body = NewObject<UDNIFarmerBody>(this, TEXT("FarmerBody"));
	Body->SetupAttachment(GetCapsuleComponent());
	Body->RegisterComponent();
	if (const UDNIStorySubsystem* Story = GetWorld() ? GetWorld()->GetSubsystem<UDNIStorySubsystem>() : nullptr)
	{
		Body->SetAppearance(Story->GetAppearance());
	}
	if (bOwnLook)
	{
		Body->SetAppearance(OwnLook);
		Arms->SetAppearance(OwnLook);
	}
	Body->SetHeadHiddenFromOwner(true);
	Body->SetBodyHiddenFromOwner(true);
	DNIArt::SetMesh(Stream, DNIArt::Shape(TEXT("Sphere")));
	if (UMaterialInterface* Drop = DNIArt::Material(TEXT("M_DNI_Water"), TEXT("Tools/")))
	{
		Stream->SetMaterial(0, Drop);
	}
	for (int32 i = 0; i < DNIBody::StreamDrops + DNIBody::SplashDrops; ++i)
	{
		Stream->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector(0.0001)), true);
	}
	if (!RefillSound)
	{
		RefillSound = DNIArt::Sound(TEXT("S_Water_Fill"));
	}
#if DNI_HAS_AIMMODE
	if (!AimMode)
	{
		UDNIAimModeComponent* Made = NewObject<UDNIAimModeComponent>(this, TEXT("AimMode"));
		Made->RegisterComponent();
		AimMode = Made;
	}
#endif
	bValley = DNIValley::IsValley(this);
	if (bGiveStartingKit)
	{
		GiveStartingKit();
	}
}

void ADNICharacter::SetLook(const FDNIAppearance& Look)
{
	bOwnLook = true;
	OwnLook = Look;
	if (Body)
	{
		Body->SetAppearance(Look);
	}
	if (Arms && HasActorBegunPlay())
	{
		Arms->SetAppearance(Look);
	}
}

void ADNICharacter::GiveStartingKit()
{
	// A loaded farm replaces the whole bag afterwards.
	Inventory->Add(DNIItems::HandMirror);
	Inventory->Add(DNIItems::WateringCan);
	Inventory->Add(DNIItems::TomatoSeed, 3);
	Water = 1.f;
}

void ADNICharacter::SaveState(FArchive& Ar)
{
	int32 Version = 2;
	Ar << Version << Water;
	if (Version >= 2)
	{
		Ar << bHasBed << BedFeet << BedYaw;
	}
	Water = FMath::Clamp(Water, 0.f, 1.f);
}

// ---------------------------------------------------------------- walking

void ADNICharacter::SetHandsBusy(bool bBusy)
{
	bHandsBusy = bBusy;
	if (bBusy)
	{
		ReleaseUse();
		PourLeft = 0.f;
	}
	Placement->SetAllowed(!bBusy);
}

void ADNICharacter::GetRespawn(FVector& OutFeet, FRotator& OutFacing) const
{
	// The hut bed once slept in (HOME's subsystem), else the start by the Sunspot looking up the slope.
	float Yaw = 0.f;
	// A second character (Tor) always goes back to his own place: the hut bed is the farmer's.
	if (bHasHome && SaveId != TEXT("PlayerTools"))
	{
		OutFeet = HomeFeet;
		OutFacing = HomeFacing;
		return;
	}
	if (const UDNIHomeSubsystem* Home = UDNIHomeSubsystem::Get(this); Home && Home->GetRespawn(OutFeet, Yaw))
	{
		OutFacing = FRotator(0.0, Yaw, 0.0);
		return;
	}
	if (bHasHome)
	{
		OutFeet = HomeFeet;
		OutFacing = HomeFacing;
		return;
	}
	if (DNIValley::IsValley(this))
	{
		// The valley: the map's PlayerStart (TERRAIN puts it in the square), looking up at the ridge collector with the ridge in the top
		// of the frame and the street in the bottom: pitch = the collector's elevation less ~14 degrees, at most 25 (CRITIC 002a).
		const APlayerStart* Start = nullptr;
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			Start = *It;
			break;
		}
		if (Start)
		{
			OutFeet = Start->GetActorLocation() - FVector(0.0, 0.0, Start->GetCapsuleComponent() ? Start->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 92.0);
			OutFacing = FRotator(0.0, Start->GetActorRotation().Yaw, 0.0);
			if (const ADNIRidgeCollector* Ridge = ADNIRidgeCollector::FindNearest(GetWorld(), OutFeet))
			{
				const FVector Eye = OutFeet + FVector(0.0, 0.0, 165.0);
				const FRotator Look = (Ridge->GetPivotLocation() - Eye).Rotation();
				OutFacing = FRotator(FMath::Clamp(Look.Pitch - 14.0, 0.0, 25.0), Look.Yaw, 0.0);
			}
			return;
		}
	}
	OutFeet = DNIHollow::PlayerStart;
	OutFacing = FRotator(DNIHollow::PlayerStartPitch, DNIHollow::PlayerStartYaw, 0.0);
}

void ADNICharacter::ReturnToTerrace(bool bFade)
{
	ReleaseUse();
	GetCharacterMovement()->StopMovementImmediately();
	FVector Feet;
	FRotator Facing;
	GetRespawn(Feet, Facing);
	SetActorLocationAndRotation(Feet + FVector(0.0, 0.0, DNIBody::CapsuleHalfHeight + 8.0), Facing, false, nullptr, ETeleportType::TeleportPhysics);
	SmoothedBodyZ = static_cast<float>(GetActorLocation().Z) - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetControlRotation(Facing);
		if (bFade && PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.9f, FLinearColor::Black);
		}
	}
}

void ADNICharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	// A new game starts at the foot of the slope looking up it, with the control rotation (the camera) set too, not only the actor.
	// A loaded farm moves the player afterwards, so this never fights a save.
	if (!bStartPlaced)
	{
		bStartPlaced = true;
		ReturnToTerrace(false);
	}
}

void ADNICharacter::RestAtBed(const FVector& InBedFeet, float InBedYaw)
{
	bHasBed = true;
	BedFeet = InBedFeet;
	BedYaw = InBedYaw;
	RefillCan();
	if (UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(this))
	{
		Save->Rest();
	}
}

void ADNICharacter::FellOutOfWorld(const UDamageType& DamageType)
{
	ReturnToTerrace();
}

void ADNICharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const double Feet = GetActorLocation().Z - DNIBody::CapsuleHalfHeight;
	if (!bValley && (Feet < LowestFeet || GetActorLocation().X > FurthestX))
	{
		ReturnToTerrace();
	}

	GuardAgainstGlide(DeltaSeconds);
	LogMovement(DeltaSeconds);

	// SmoothedBodyZ follows the feet: steps are eased, and crouching drops the eye by its own smooth dip.
	const float FeetZ = static_cast<float>(GetActorLocation().Z) - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float BodyZ = static_cast<float>(GetActorLocation().Z);
	const bool bOnGround = GetCharacterMovement()->IsMovingOnGround();
	SmoothedBodyZ += (FeetZ - SmoothedBodyZ) * (1.f - FMath::Exp(-DeltaSeconds / (bOnGround ? DNIBody::StepSmoothTime : 0.015f)));
	SmoothedBodyZ = FMath::Clamp(SmoothedBodyZ, FeetZ - DNIBody::MaxStepLag, FeetZ + DNIBody::MaxStepLag);
	Camera->SetFieldOfView(UDNIGameUserSettings::GetFieldOfView());
	const float WantedEye = bIsCrouched ? CrouchEyeHeight : EyeHeight;
	EyeNow += (WantedEye - EyeNow) * (1.f - FMath::Exp(-DeltaSeconds / 0.07f));
	// Landing: the knees take it. A few cm down and back up in ~0.25 s; nothing on a step or a hop.
	LandDip = FMath::Max(0.f, LandDip - DeltaSeconds * 28.f);
	const float Dip = LandDip * FMath::Sin(FMath::Min(LandDip / 7.f, 1.f) * UE_HALF_PI);
	Camera->SetRelativeLocation(FVector(0.f, 0.f, SmoothedBodyZ + EyeNow - BodyZ - Dip));

	if (bOnGround)
	{
		const float Moved = static_cast<float>(GetVelocity().Size2D()) * DeltaSeconds;
		DistanceSinceStep += Moved;
		BobClock += Moved / StrideLength;
		if (DistanceSinceStep >= StrideLength * (bIsCrouched ? 0.7f : 1.f))
		{
			DistanceSinceStep = 0.f;
			// Alternating pitch so two feet do not sound like one.
			bLeftFoot = !bLeftFoot;
			UDNIAudioSubsystem::Sfx(this, SurfaceSound(GetCharacterMovement()->CurrentFloor.HitResult), GetActorLocation() - FVector(0.f, 0.f, DNIBody::CapsuleHalfHeight), bIsCrouched ? 0.45f : 1.f, bLeftFoot ? 0.97f : 1.03f);
		}
	}
	UpdateTool(DeltaSeconds);
	UpdateBody();
}

// ---------------------------------------------------------------- tools

EDNIHeldTool ADNICharacter::ToolFor(const FDNIStack& Stack) const
{
	const FDNIItemDef* Def = Stack.IsEmpty() ? nullptr : DNIItems::Find(Stack.Item);
	if (!Def)
	{
		return EDNIHeldTool::Nothing;
	}
	switch (Def->Kind)
	{
	case EDNIItemKind::Tool: return Def->Id == DNIItems::HandMirror ? EDNIHeldTool::HandMirror : EDNIHeldTool::WateringCan;
	case EDNIItemKind::Seed: return EDNIHeldTool::Seed;
	case EDNIItemKind::Produce: return EDNIHeldTool::Produce;
	case EDNIItemKind::Buildable: return EDNIHeldTool::Buildable;
	default: return EDNIHeldTool::Nothing;
	}
}

float ADNICharacter::GetHandMirrorLight() const
{
	return HandMirror->GetReceivedPower();
}

bool ADNICharacter::PressUse()
{
	if (bHandsBusy)
	{
		return false;
	}
	bUsing = true;
	PourLeft = Tool == EDNIHeldTool::WateringCan ? ShortestPour : 0.f;
	if (Tool == EDNIHeldTool::Buildable || Placement->IsPlacing())
	{
		const bool bPlaced = Placement->PressPlace();
		if (bPlaced)
		{
			HammerSwing = 1.f;
		}
		return bPlaced;
	}
	return false;
}

void ADNICharacter::ReleaseUse()
{
	bUsing = false;
	Placement->ReleasePlace();
}

FVector ADNICharacter::HeldBob(double Amount) const
{
	// Held things dip with each footfall and drift a little side to side; standing still they are calm.
	const double Speed = FMath::Min(GetVelocity().Size2D() / JogSpeed, 1.2);
	const double Phase = BobClock * UE_DOUBLE_PI;
	return FVector(0.0, FMath::Sin(Phase) * 0.7, -FMath::Abs(FMath::Sin(Phase))) * Speed * Amount;
}

float ADNICharacter::GetWaterings() const
{
	return Water * CanSeconds / FMath::Max(ShortestPour, 0.1f);
}

void ADNICharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	UDNIAudioSubsystem::Sfx(this, TEXT("Player.Jump"), GetActorLocation());
	UE_LOG(LogDNI, Display, TEXT("[Move] Jump at %s"), *GetActorLocation().ToCompactString());
}

void ADNICharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	// Measured before the landing zeroes it: a normal jump lands at ~-430 cm/s (3 cm), a ledge drop at ~-900 (7 cm, the cap).
	LandDip = FMath::Clamp((-static_cast<float>(GetCharacterMovement()->Velocity.Z) - 250.f) / 90.f, 0.f, 7.f);
	const double Now = GetWorld()->GetTimeSeconds();
	UE_LOG(LogDNI, Display, TEXT("[Move] Land at %s after %.2f s in the air (from %s) on %s"), *GetActorLocation().ToCompactString(),
		AirSince >= 0.0 ? Now - AirSince : 0.0, *AirFrom.ToCompactString(), *GetNameSafe(Hit.GetActor()));
	AirSince = -1.0;
	UDNIAudioSubsystem::Sfx(this, TEXT("Player.Land"), GetActorLocation() - FVector(0.f, 0.f, DNIBody::CapsuleHalfHeight));
	// The landing foot sounds the ground too, so a jump onto planks is not a thud on stone.
	UDNIAudioSubsystem::Sfx(this, SurfaceSound(Hit), GetActorLocation() - FVector(0.f, 0.f, DNIBody::CapsuleHalfHeight), 0.8f, 0.92f);
}

FName ADNICharacter::SurfaceSound(const FHitResult& Floor) const
{
	// Names are all we need: the level meshes and their materials say what they are (SM_Hollow_Plaza, M_HutWood, SM_Bed_*...).
	FString Names = GetNameSafe(Floor.GetActor());
	if (const AActor* Actor = Floor.GetActor())
	{
		Names += Actor->GetClass()->GetName();
	}
	if (const UPrimitiveComponent* Comp = Floor.GetComponent())
	{
		Names += Comp->GetName();
		if (const UStaticMeshComponent* FloorMesh = Cast<UStaticMeshComponent>(Comp))
		{
			Names += GetNameSafe(FloorMesh->GetStaticMesh());
		}
		if (Comp->GetNumMaterials() > 0)
		{
			Names += GetNameSafe(Comp->GetMaterial(0));
		}
	}
	auto Has = [&Names](std::initializer_list<const TCHAR*> Words)
	{
		for (const TCHAR* Word : Words)
		{
			if (Names.Contains(Word, ESearchCase::IgnoreCase)) { return true; }
		}
		return false;
	};
	if (Has({ TEXT("Wood"), TEXT("Plank"), TEXT("Timber"), TEXT("Deck"), TEXT("Hut"), TEXT("Crate"), TEXT("Bridge"), TEXT("Stair"), TEXT("Porch") }))
	{
		return TEXT("Step.Wood");
	}
	if (Has({ TEXT("Grass"), TEXT("Moss"), TEXT("Lawn") }))
	{
		return TEXT("Step.Grass");
	}
	if (Has({ TEXT("Bed"), TEXT("Soil"), TEXT("Dirt"), TEXT("Mud"), TEXT("Earth"), TEXT("Field"), TEXT("Garden"), TEXT("Yard") }))
	{
		return TEXT("Step.Soil");
	}
	return TEXT("Step.Stone");
}

void ADNICharacter::GuardAgainstGlide(float DeltaSeconds)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const double NowZ = GetActorLocation().Z;
	const double MovedZ = DeltaSeconds > 0.f ? FMath::Abs(NowZ - GuardLastZ) / DeltaSeconds : 0.0;
	GuardLastZ = NowZ;
	if (!Move->IsFalling())
	{
		StuckFalling = 0.f;
		StuckTotal = 0.f;
		AirSince = -1.0;
		return;
	}
	if (AirSince < 0.0)
	{
		AirSince = GetWorld()->GetTimeSeconds();
		AirFrom = GetActorLocation();
	}
	// A real fall or jump changes height quickly except for a moment at the top of the arc. Resting on something while "falling" does not.
	// Measured from where the capsule really went, not its velocity: pinned in geometry the velocity says -2000 cm/s while it never moves
	// (Beta 3 headless run, the slope parapet: 7 s "falling" in one spot).
	if (FMath::Abs(Move->Velocity.Z) > 60.0 && MovedZ > 30.0)
	{
		StuckFalling = 0.f;
		StuckTotal = 0.f;
		return;
	}
	StuckFalling += DeltaSeconds;
	StuckTotal += DeltaSeconds;
	if (StuckFalling < 0.25f)
	{
		return;
	}
	StuckFalling = 0.f;
	if (StuckTotal > 0.9f)
	{
		// Nothing below helped: the capsule is wedged. Let the engine find the nearest free spot and stand there.
		FVector Free = GetActorLocation() + FVector(0.0, 0.0, 10.0);
		const bool bFound = GetWorld()->FindTeleportSpot(this, Free, GetActorRotation());
		UE_LOG(LogDNI, Display, TEXT("[Move] Guard: wedged %.1f s at %s, %s %s"), StuckTotal, *GetActorLocation().ToCompactString(),
			bFound ? TEXT("moved to") : TEXT("no free spot, back to the terrace from"), *Free.ToCompactString());
		StuckTotal = 0.f;
		Move->Velocity = FVector::ZeroVector;
		if (bFound)
		{
			SetActorLocation(Free, false, nullptr, ETeleportType::TeleportPhysics);
			Move->SetMovementMode(MOVE_Falling);
		}
		else
		{
			ReturnToTerrace();
		}
		return;
	}
	// The Beta 2 glide itself (seen in the user's log and reproduced headless): the capsule ends up a few cm INSIDE the floor
	// (feet at z -6 on a z 0 floor), every landing check then "starts penetrating" and is refused, so it stays falling and slides
	// forever at whatever speed it had. Find the top of what is under us and stand on it.
	{
		const UCapsuleComponent* Capsule = GetCapsuleComponent();
		const double Half = Capsule->GetScaledCapsuleHalfHeight();
		const FVector Centre = Capsule->GetComponentLocation();
		FCollisionQueryParams Query(SCENE_QUERY_STAT(DNIGlideGuard), false, this);
		FCollisionResponseParams Response;
		Capsule->InitSweepCollisionParams(Query, Response);
		FHitResult Top;
		if (GetWorld()->LineTraceSingleByChannel(Top, Centre + FVector(0.0, 0.0, Half * 0.5), Centre - FVector(0.0, 0.0, Half + 45.0),
			Capsule->GetCollisionObjectType(), Query, Response) && !Top.bStartPenetrating)
		{
			const double Sunk = Top.ImpactPoint.Z - (Centre.Z - Half);
			if (Sunk > 0.5 && Sunk < Half * 0.5 && Move->IsWalkable(Top))
			{
				UE_LOG(LogDNI, Display, TEXT("[Move] Guard: %.1f cm inside %s at %s, lifted onto it"), Sunk, *GetNameSafe(Top.GetActor()), *GetActorLocation().ToCompactString());
				SetActorLocation(Centre + FVector(0.0, 0.0, Sunk + 1.0), false, nullptr, ETeleportType::TeleportPhysics);
				Move->Velocity = FVector::ZeroVector;
				Move->SetMovementMode(MOVE_Walking);
				return;
			}
		}
	}
	FFindFloorResult Floor;
	Move->FindFloor(GetCapsuleComponent()->GetComponentLocation(), Floor, false);
	if (!Floor.bBlockingHit)
	{
		return;
	}
	if (Floor.IsWalkableFloor())
	{
		UE_LOG(LogDNI, Display, TEXT("[Move] Guard: stuck falling on walkable %s at %s, now walking"), *GetNameSafe(Floor.HitResult.GetActor()), *GetActorLocation().ToCompactString());
		Move->SetMovementMode(MOVE_Walking);
		return;
	}
	// On something too steep or too thin to stand on: step off it, downhill, instead of hovering there.
	FVector Away = Floor.HitResult.ImpactNormal.GetSafeNormal2D();
	if (Away.IsNearlyZero())
	{
		Away = (GetActorLocation() - Floor.HitResult.ImpactPoint).GetSafeNormal2D();
	}
	UE_LOG(LogDNI, Display, TEXT("[Move] Guard: resting on unwalkable %s at %s, stepping off"), *GetNameSafe(Floor.HitResult.GetActor()), *GetActorLocation().ToCompactString());
	Move->Velocity = Away * 220.0 + FVector(0.0, 0.0, -120.0);
}

void ADNICharacter::LogMovement(float DeltaSeconds)
{
	if (DNIMoveDebug::LogEvery <= 0)
	{
		return;
	}
	MoveLogClock += DeltaSeconds;
	if (MoveLogClock < DNIMoveDebug::LogEvery * 0.1f)
	{
		return;
	}
	MoveLogClock = 0.f;
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	UE_LOG(LogDNI, Display, TEXT("[Move] t=%.2f pos=%s vel=%s speed2d=%.1f mode=%s input=%s"), GetWorld()->GetTimeSeconds(), *GetActorLocation().ToCompactString(),
		*Move->Velocity.ToCompactString(), Move->Velocity.Size2D(), *Move->GetMovementName(), *Move->GetCurrentAcceleration().ToCompactString());
}

void ADNICharacter::SetCrouchHeld(bool bHeld)
{
	if (bHeld)
	{
		Crouch();
	}
	else
	{
		UnCrouch();
	}
}

void ADNICharacter::RefillCan()
{
	if (Inventory->CountOf(DNIItems::WateringCan) > 0 && Water < 1.f)
	{
		Water = 1.f;
		PlayHandMotion(EDNIHandMotion::Press);
		UDNIAudioSubsystem::Sfx(this, TEXT("Water.Fill"), GetActorLocation());
	}
}

void ADNICharacter::PlayHandMotion(EDNIHandMotion Motion)
{
	Arms->PlayMotion(Motion);
}

void ADNICharacter::ShowTool(EDNIHeldTool NewTool)
{
	if (Tool == EDNIHeldTool::HandMirror)
	{
		HandMirror->SetRaised(false);
	}
	Tool = NewTool;
	Raised = 0.f;
	Tip = 0.f;
	TargetDistance = 600.0;
	MirrorMesh->SetVisibility(Tool == EDNIHeldTool::HandMirror);
	CanMesh->SetVisibility(Tool == EDNIHeldTool::WateringCan);
	HammerPivot->SetVisibility(Tool == EDNIHeldTool::Buildable, true);
	HammerSwing = 0.f;

	const bool bInPalm = Tool == EDNIHeldTool::Seed || Tool == EDNIHeldTool::Produce;
	PalmMesh->SetVisibility(bInPalm);
	if (bInPalm)
	{
		const bool bSeed = Tool == EDNIHeldTool::Seed;
		// The fruit in hand is the real fruit of whichever crop it is.
		UStaticMesh* Art = bSeed ? DNIArt::Mesh(TEXT("SM_Tool_SeedPacket")) : DNICrops::GetFruitMesh(Inventory->GetHeld().Item);
		if (!Art && !bSeed)
		{
			Art = DNIArt::Mesh(TEXT("SM_Tomato_Fruit"));
		}
		DNIArt::SetMesh(PalmMesh, Art ? Art : DNIArt::Shape(bSeed ? TEXT("Cube") : TEXT("Sphere")));
		// A packet's tinted material must not carry over onto the next item held in the same hand.
		PalmMesh->EmptyOverrideMaterials();
		PalmMesh->SetRelativeScale3D(Art ? FVector::OneVector : bSeed ? FVector(0.01, 0.07, 0.10) : FVector(0.08));
		if (Art && !bSeed)
		{
			// Same skin handling as the plant's own fruit: the M_Crop (or M_Tomato) slot becomes a ripe, dynamic material.
			// Any slot with nothing bound would draw as the rainbow checker, so it borrows the tomato material.
			UMaterialInterface* Fallback = DNIArt::Material(TEXT("M_Tomato"));
			for (int32 Slot = 0; Slot < PalmMesh->GetNumMaterials(); ++Slot)
			{
				UMaterialInterface* Bound = PalmMesh->GetMaterial(Slot);
				if ((!Bound || Bound->GetName().Contains(TEXT("WorldGrid")) || Bound->GetName().Contains(TEXT("Default"))) && Fallback)
				{
					UE_LOG(LogDNI, Warning, TEXT("Held fruit %s has no usable material in slot %d"), *Art->GetName(), Slot);
					PalmMesh->SetMaterial(Slot, Fallback);
				}
			}
			int32 Skin = PalmMesh->GetMaterialIndex(TEXT("M_Crop"));
			if (Skin == INDEX_NONE)
			{
				Skin = PalmMesh->GetMaterialIndex(TEXT("M_Tomato"));
			}
			if (UMaterialInstanceDynamic* Ripe = PalmMesh->CreateDynamicMaterialInstance(FMath::Max(0, Skin)))
			{
				Ripe->SetScalarParameterValue(TEXT("Ripeness"), 1.f);
			}
		}
		if (bSeed)
		{
			// Each crop's packet has its own colour.
			const FDNICropDef* Def = DNICrops::FromSeed(Inventory->GetHeld().Item);
			const FName Crop = Def ? Def->Id : NAME_None;
			FLinearColor Tint(0.85f, 0.2f, 0.15f);
			if (Crop == TEXT("Carrot")) { Tint = FLinearColor(0.95f, 0.45f, 0.08f); }
			else if (Crop == TEXT("Strawberry")) { Tint = FLinearColor(0.9f, 0.25f, 0.4f); }
			else if (Crop == TEXT("Chili")) { Tint = FLinearColor(0.6f, 0.05f, 0.05f); }
			else if (Crop == TEXT("Pumpkin")) { Tint = FLinearColor(0.95f, 0.65f, 0.1f); }
			else if (Crop == TEXT("Glowcap")) { Tint = FLinearColor(0.2f, 0.75f, 0.7f); }
			for (const TCHAR* Name : { TEXT("Tint"), TEXT("Color"), TEXT("BaseColor"), TEXT("PacketColor") })
			{
				PalmMesh->SetVectorParameterValueOnMaterials(Name, FVector(Tint.R, Tint.G, Tint.B));
			}
		}
		if (CVarShowHands.GetValueOnGameThread() == 0)
		{
			// No hand: the packet or fruit sits low on the right of the view, where the palm would hold it.
			PalmMesh->AttachToComponent(Camera, FAttachmentTransformRules::KeepRelativeTransform);
			PalmMesh->SetRelativeRotation(FRotator(-10.0, 200.0, 0.0));
		}
		else if (USceneComponent* Palm = Arms->GetPalm(true))
		{
			PalmMesh->AttachToComponent(Palm, FAttachmentTransformRules::KeepRelativeTransform);
		}
		// Fruit meshes hang from the stem tip: hold them by their middle.
		PalmMesh->SetRelativeLocation(bSeed ? FVector::ZeroVector : FVector(0.0, 0.0, 3.0) - (Art ? Art->GetBounds().Origin : FVector::ZeroVector));
		if (CVarShowHands.GetValueOnGameThread() == 0)
		{
			PalmMesh->AddRelativeLocation(FVector(34.0, 15.0, -17.0));
		}
	}

	if (CVarShowHands.GetValueOnGameThread() == 0)
	{
		Arms->SetRight(false);
		Arms->SetLeft(false);
		return;
	}
	switch (Tool)
	{
	case EDNIHeldTool::HandMirror: Arms->SetRight(true, EDNIHandPose::Grip, MirrorGrip); break;
	case EDNIHeldTool::WateringCan: Arms->SetRight(true, EDNIHandPose::Grip, CanGrip); break;
	case EDNIHeldTool::Buildable: Arms->SetRight(true, EDNIHandPose::Grip, HammerGrip); break;
	case EDNIHeldTool::Seed: Arms->SetRight(true, EDNIHandPose::Pinch); break;
	case EDNIHeldTool::Produce: Arms->SetRight(true, EDNIHandPose::Flat); break;
	default: Arms->SetRight(false); break;
	}
	Arms->SetLeft(false);
}

void ADNICharacter::UpdateTool(float DeltaSeconds)
{
	// Something chosen in the build menu is in the hands whatever the hotbar holds.
	const EDNIHeldTool Wanted = bHandsBusy ? EDNIHeldTool::Nothing : IsInBuildMode() ? EDNIHeldTool::Buildable : ToolFor(Inventory->GetHeld());
	const FName HeldItem = Inventory->GetHeld().Item;
	if (Wanted != Tool || ((Wanted == EDNIHeldTool::Produce || Wanted == EDNIHeldTool::Seed) && HeldItem != ShownItem))
	{
		ShownItem = HeldItem;
		ShowTool(Wanted);
	}
	Raised = FMath::Min(1.f, Raised + DeltaSeconds / 0.22f);
	Steady += ((bSteady ? 1.f : 0.f) - Steady) * (1.f - FMath::Exp(-DeltaSeconds / 0.08f));

	if (Tool == EDNIHeldTool::HandMirror)
	{
		UpdateHandMirror();
	}
	UpdatePouring(DeltaSeconds);
	UpdateCanWater();
	UpdateHammer(DeltaSeconds);
}

bool ADNICharacter::IsInBuildMode() const
{
	// The user: "I click B. Why don't I have a hammer in my hand?" The menu open counts, not only an item chosen from it.
	const ADNIHUD* HUD = ADNIHUD::Get(this);
	return Placement->IsPlacing() || (HUD && HUD->IsBuildMenuOpen());
}

void ADNICharacter::UpdateHammer(float DeltaSeconds)
{
	if (Tool != EDNIHeldTool::Buildable)
	{
		return;
	}
	HammerSwing = FMath::Max(0.f, HammerSwing - DeltaSeconds / 0.42f);
	// A strike with weight: a short lift back (wind-up), a fast drop onto the nail, a beat on impact, then an easy return.
	// Strike < 0 = lifted back, 1 = head down at the impact.
	double Strike = 0.0;
	if (HammerSwing > 0.f)
	{
		const double T = 1.0 - HammerSwing;
		if (T < 0.22) { Strike = -0.35 * FMath::Sin(T / 0.22 * UE_DOUBLE_HALF_PI); }
		else if (T < 0.34) { const double U = (T - 0.22) / 0.12; Strike = -0.35 + 1.35 * U * U; }
		else if (T < 0.44) { Strike = 1.0; }
		else { const double U = (T - 0.44) / 0.56; Strike = 1.0 - U * U * (3.0 - 2.0 * U); }
	}
	const double Ease = Raised * Raised * (3.0 - 2.0 * Raised);
	FVector At = DNIBody::HammerAt + HeldBob(1.0);
	At.Z -= DNIBody::LoweredBy * (1.0 - Ease);
	At += FVector(6.0, -2.0, -7.0) * Strike;
	// Held up and a little forward, head tipped towards the crosshair; a strike tips it right over.
	HammerPivot->SetRelativeLocationAndRotation(At, FRotator(-18.0 - 55.0 * Strike, -14.0, -8.0));
}

void ADNICharacter::UpdateBody()
{
	if (!Body)
	{
		return;
	}
	const float Pitch = FRotator::NormalizeAxis(GetControlRotation().Pitch);
	// Drawn for the player's eye only when looking down; always there for its shadow (and for other cameras: photo mode, mirrors).
	const bool bShow = Pitch < BodyShowPitch;
	const bool bThere = !bHandsBusy;
	// The farmer's own clips follow what the player does: jog, crouch, crouch-walk. Unknown clips leave the idle as it was.
	const bool bMoving = GetVelocity().Size2D() > 40.0;
	const FName Clip = bIsCrouched ? (bMoving ? FName(TEXT("Crouch_Jog")) : FName(TEXT("Crouch_Idle"))) : (bMoving ? FName(TEXT("Jog")) : FName(TEXT("Idle")));
	if (Clip != BodyClip)
	{
		const bool bCrouchChanged = BodyClip != NAME_None && (BodyClip.ToString().StartsWith(TEXT("Crouch"))) != bIsCrouched;
		BodyClip = Clip;
		Body->SetIdle(Clip);
		if (bCrouchChanged && !bMoving)
		{
			// One-shot lowering or rising; it then returns to the idle loop just set.
			Body->Play(bIsCrouched ? TEXT("Crouch_Down") : TEXT("Crouch_Up"));
		}
	}
	if (Body->IsVisible() != bThere)
	{
		Body->SetVisibility(bThere, true);
	}
	Body->SetBodyHiddenFromOwner(!bShow);
	Body->SetArmHiddenFromOwner(true, Arms && Arms->IsArmInView(true));
	Body->SetArmHiddenFromOwner(false, Arms && Arms->IsArmInView(false));
	// Feet at the bottom of the capsule, a little behind the eye so the chest does not fill the view.
	// Looking further down, the body slides back under the eye so the chest stops filling the view and the boots show.
	const double Down = FMath::GetMappedRangeValueClamped(FVector2D(BodyShowPitch, -85.0), FVector2D(0.0, 1.0), Pitch);
	Body->SetRelativeLocation(FVector(-BodyBack - 14.0 * Down, 0.0, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
}

void ADNICharacter::UpdateCanWater()
{
	const UStaticMesh* Can = CanMesh->GetStaticMesh();
	const bool bShow = Tool == EDNIHeldTool::WateringCan && Can && Water > 0.01f;
	if (CanWater->IsVisible() != bShow)
	{
		CanWater->SetVisibility(bShow);
	}
	if (!bShow)
	{
		return;
	}
	// A cylinder (100 cm across, 100 high, centred) fitted to the can's body: slightly narrower, as tall as the water.
	const FBoxSphereBounds Box = Can->GetBounds();
	const double Radius = FMath::Min(Box.BoxExtent.X, Box.BoxExtent.Y) * 0.78;
	const double Full = Box.BoxExtent.Z * 2.0 * 0.62;
	const double Height = FMath::Max(0.5, Full * Water);
	const FVector Base = Box.Origin - FVector(0.0, 0.0, Box.BoxExtent.Z * 0.9);
	const FVector Scale = CanMesh->GetRelativeScale3D();
	CanWater->SetRelativeScale3D(FVector(Radius * 2.0 / 100.0, Radius * 2.0 / 100.0, Height / 100.0));
	CanWater->SetRelativeLocation(Base + FVector(0.0, 0.0, Height * 0.5));
	(void)Scale;
}

void ADNICharacter::UpdateHandMirror()
{
	const FVector Eye = Camera->GetComponentLocation();
	const FQuat View = GetControlRotation().Quaternion();
	const FVector Forward = View.GetForwardVector();

	// The light goes to whatever is under the crosshair: looking is aiming.
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIHandMirrorAim), true, this);
	const double MaxRange = 13000.0;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Forward * MaxRange, DNI_LightBeam, Params);
	double HitDistance = bHit ? static_cast<double>(Hit.Distance) : MaxRange;
	FVector AimDirection = Forward;
	// Plants ignore the light channel, so the trace would sail past them. Looking at a crop or its bed aims at that cell's soil.
	if (const ADNIPlayerController* PC = Cast<ADNIPlayerController>(GetController()))
	{
		const AActor* Looked = PC->GetFocusActor();
		const ADNICropBed* Bed = Cast<ADNICropBed>(Looked);
		if (const ADNICropPlant* Plant = Cast<ADNICropPlant>(Looked))
		{
			Bed = Plant->GetBed();
			if (!Bed)
			{
				Looked = Plant;
			}
		}
		if (Bed || Cast<ADNICropPlant>(Looked))
		{
			const FVector Soil = Bed ? Bed->GetActorLocation() + FVector(0.0, 0.0, ADNICropBed::SoilTop) : Looked->GetActorLocation();
			const FVector ToSoil = Soil - Eye;
			if (ToSoil.Size() > 100.0 && FVector::DotProduct(ToSoil.GetSafeNormal(), Forward) > 0.9)
			{
				AimDirection = ToSoil.GetSafeNormal();
				HitDistance = ToSoil.Size();
			}
		}
	}
	// Never nearer than arm's length plus a bit, or the wrist would have to fold back on itself.
	const double Distance = FMath::Max(HitDistance, 160.0);
	// Only the depth is eased, so crossing an edge slides the light instead of jerking it; direction is never delayed.
	TargetDistance = FMath::Exp(FMath::Lerp(FMath::Loge(TargetDistance), FMath::Loge(Distance), 1.0 - FMath::Exp(-GetWorld()->GetDeltaSeconds() / 0.05)));

	const double Ease = Raised * Raised * (3.0 - 2.0 * Raised);
	FVector At = FMath::Lerp(DNIBody::MirrorAt, DNIBody::MirrorAtSteady, static_cast<double>(Steady));
	// Quick up, slow down, so skimming the edge of the shaft does not make it bob.
	const float WantReady = HandMirror->IsLit() ? 1.f : 0.f;
	Ready += (WantReady - Ready) * (1.f - FMath::Exp(-GetWorld()->GetDeltaSeconds() / (WantReady > Ready ? 0.14f : 1.1f)));
	At += DNIBody::MirrorIdleShift * static_cast<double>(1.f - Ready);
	At.Z -= DNIBody::LoweredBy * (1.0 - Ease);
	At += HeldBob(0.5);

	// Small while idle (it must not fill the screen), bigger once it has caught light. Art mesh only.
	if (MirrorMesh->GetStaticMesh() && MirrorMesh->GetStaticMesh()->GetName().StartsWith(TEXT("SM_")))
	{
		MirrorMesh->SetRelativeScale3D(FVector(FMath::Lerp(0.4, 0.75, static_cast<double>(Ready))));
	}
	HandMirror->SetRaised(Raised > 0.5f);
	const FVector Location = Eye + View.RotateVector(At);
	if (HandMirror->IsRaised())
	{
		HandMirror->Hold(Location, Eye + AimDirection * TargetDistance, View.GetUpVector());
	}
	else
	{
		HandMirror->SetWorldLocationAndRotation(Location, View);
	}
}

void ADNICharacter::UpdatePouring(float DeltaSeconds)
{
	const bool bHoldingCan = Tool == EDNIHeldTool::WateringCan;
	PourLeft = bHoldingCan ? FMath::Max(0.f, PourLeft - DeltaSeconds) : 0.f;
	const bool bWants = bHoldingCan && (bUsing || PourLeft > 0.f) && Water > 0.f;
	Tip += ((bWants ? 1.f : 0.f) - Tip) * (1.f - FMath::Exp(-DeltaSeconds / 0.09f));
	bPouring = bWants && Tip > 0.7f;
	if (UDNIAudioSubsystem* Audio = UDNIAudioSubsystem::Get(this))
	{
		Audio->SetLoop2D(TEXT("Water.Pour"), bPouring && StreamHead >= 1.f);
	}

	if (bHoldingCan)
	{
		const double Ease = Raised * Raised * (3.0 - 2.0 * Raised);
		FVector At = FMath::Lerp(DNIBody::CanAt, DNIBody::CanAtPouring, static_cast<double>(Tip));
		{
			TArray<FString> Shift;
			CVarCanShift.GetValueOnGameThread().ParseIntoArrayWS(Shift);
			if (Shift.Num() == 3)
			{
				At += FVector(FCString::Atod(*Shift[0]), FCString::Atod(*Shift[1]), FCString::Atod(*Shift[2]));
			}
		}
		At.Z -= DNIBody::LoweredBy * (1.0 - Ease);
		At += HeldBob(1.0);
		// A full can swings a little as you walk.
		const double Swing = FMath::Min(GetVelocity().Size2D() / JogSpeed, 1.5) * FMath::Sin(BobClock * UE_DOUBLE_PI);
		At += FVector(0.0, 0.5, 0.0) * Swing;
		CanPivot->SetRelativeLocationAndRotation(At, FRotator(-38.0 * Tip + 2.5 * Swing * (1.0 - Tip), -10.0 * (1.0 - Tip), 0.0));
	}
	if (!bPouring && StreamTail >= 1.f)
	{
		if (Stream->IsVisible())
		{
			Stream->SetVisibility(false);
		}
		return;
	}

	const FVector From = CanRose->GetComponentLocation();
	if (bPouring)
	{
		Water = FMath::Max(0.f, Water - DeltaSeconds / FMath::Max(CanSeconds, 0.1f));

		const FVector Eye = Camera->GetComponentLocation();
		const FVector Forward = GetControlRotation().Vector();
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIPour), false, this);
		FVector To = Eye + Forward * DNIBody::PourReach;
		ADNICropPlant* Plant = nullptr;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, To, ECC_Visibility, Params))
		{
			To = Hit.ImpactPoint;
			Plant = Cast<ADNICropPlant>(Hit.GetActor());
		}
		else if (GetWorld()->LineTraceSingleByChannel(Hit, To, To - FVector(0.0, 0.0, 400.0), ECC_Visibility, Params))
		{
			To = Hit.ImpactPoint;
			Plant = Cast<ADNICropPlant>(Hit.GetActor());
		}
		if (Plant)
		{
			// Looking anywhere at a plant or its spot waters its roots. Judging the soil behind the leaves is no fun.
			const FVector Foot = Plant->GetActorLocation();
			To = Foot + FVector(Hit.ImpactPoint.X - Foot.X, Hit.ImpactPoint.Y - Foot.Y, 0.0) * 0.4;
		}
		StreamTo = StreamHead > 0.f ? FMath::Lerp(StreamTo, To, 1.0 - FMath::Exp(-DeltaSeconds / 0.07)) : To;

		// Soil gets wet when the water gets there, not when the can tips.
		const float Soak = SoakPerSecond * DeltaSeconds;
		if (StreamHead >= 1.f && Plant)
		{
			Plant->AddWater(Soak);
		}
		else if (StreamHead >= 1.f)
		{
			for (TActorIterator<ADNICropBed> It(GetWorld()); It; ++It)
			{
				It->AddWaterAt(StreamTo, Soak);
			}
		}
	}
	DrawStream(From, StreamTo, DeltaSeconds);
}

void ADNICharacter::DrawStream(const FVector& From, const FVector& To, float DeltaSeconds)
{
	const float Travel = DeltaSeconds / 0.28f;
	if (bPouring)
	{
		StreamTail = 0.f;
		StreamHead = FMath::Min(1.f, StreamHead + Travel);
	}
	else
	{
		StreamTail = FMath::Min(1.f, StreamTail + Travel);
		if (StreamTail >= 1.f)
		{
			StreamHead = 0.f;
		}
	}
	StreamClock += DeltaSeconds;
	Stream->SetVisibility(true);

	// Water leaves level and falls faster and faster.
	const auto Along = [&](double T) { return FVector(FMath::Lerp(From.X, To.X, T), FMath::Lerp(From.Y, To.Y, T), FMath::Lerp(From.Z, To.Z, T * T)); };
	const FVector Across = FVector::CrossProduct(FVector::UpVector, (To - From).GetSafeNormal2D());
	const int32 Total = Stream->GetInstanceCount();
	for (int32 i = 0; i < Total; ++i)
	{
		FTransform Drop(FQuat::Identity, From, FVector(0.0001));
		if (i < DNIBody::StreamDrops)
		{
			const double T = FMath::Frac(i / static_cast<double>(DNIBody::StreamDrops) + StreamClock / 0.28);
			if (T < StreamHead && T > StreamTail)
			{
				const double Fan = ((i * 5) % 7 - 3) / 3.0;
				const FVector At = Along(T) + Across * Fan * (1.6 + 5.5 * T);
				const FVector Fall = (Along(FMath::Min(T + 0.04, 1.04)) - Along(T)).GetSafeNormal();
				Drop.SetLocation(At);
				Drop.SetRotation(FRotationMatrix::MakeFromZ(Fall).ToQuat());
				Drop.SetScale3D(FVector(0.011, 0.011, 0.045 + 0.05 * T));
			}
		}
		else if (StreamHead >= 1.f && StreamTail <= 0.f)
		{
			const int32 k = i - DNIBody::StreamDrops;
			const double T = FMath::Frac(StreamClock / 0.26 + k * 0.618);
			const double Turn = k * 2.4 + FMath::FloorToDouble(StreamClock / 0.26 + k * 0.618) * 1.9;
			Drop.SetLocation(To + FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.0) * (2.0 + 9.0 * T) + FVector(0.0, 0.0, 22.0 * T * (1.0 - T)));
			Drop.SetScale3D(FVector(0.016 * (1.0 - T) + 0.0001));
		}
		Stream->UpdateInstanceTransform(i, Drop, true, i == Total - 1, true);
	}
}

// Testing aid: dni.Give <ItemId> [count]. Puts items in the first player's bag.
static FAutoConsoleCommandWithWorldAndArgs GDNIGive(TEXT("dni.Give"), TEXT("dni.Give <ItemId> [count]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		ADNICharacter* Farmer = PC ? Cast<ADNICharacter>(PC->GetPawn()) : nullptr;
		if (Farmer && Args.Num() >= 1)
		{
			Farmer->GetInventory()->Add(FName(*Args[0]), Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 1);
		}
	}));
