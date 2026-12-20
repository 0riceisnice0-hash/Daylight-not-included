#include "Player/DNIPlayerController.h"

#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Core/DNIItemIds.h"
#include "Core/DNITypes.h"
#include "Crops/DNICropBed.h"
#include "Crops/DNICropPlant.h"
#include "Engine/GameInstance.h"
#include "Engine/HitResult.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Factory/DNIPlacementComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/GameplayStatics.h"
#include "Optics/DNIAimable.h"
#include "Optics/DNIHandMirrorComponent.h"
#if __has_include("Optics/DNIAimModeComponent.h")
#include "Optics/DNIAimModeComponent.h"
#define DNI_HAS_AIMMODE 1
#else
#define DNI_HAS_AIMMODE 0
#endif
#include "Optics/DNIOpticsSubsystem.h"
#include "Player/DNIArt.h"
#include "Player/DNICharacter.h"
#include "Player/DNIHUD.h"
#include "Settings/DNIGameUserSettings.h"
#include "Siblings/DNISiblings.h"
#include "Settings/DNISettingsSubsystem.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "DNI"

/** Calls into OPTICS' aim mode when its header exists; every call is a no-op before then. */
namespace DNIAim
{
#if DNI_HAS_AIMMODE
	static UDNIAimModeComponent* Of(const ADNICharacter* Farmer) { return Farmer ? Cast<UDNIAimModeComponent>(Farmer->GetAimModeComponent()) : nullptr; }
	static bool Begin(const ADNICharacter* F, AActor* Optic, int32 Head) { UDNIAimModeComponent* C = Of(F); return C && C->Begin(Optic, Head); }
	static void End(const ADNICharacter* F) { if (UDNIAimModeComponent* C = Of(F); C && C->IsActive()) { C->End(true); } }
	static bool IsActive(const ADNICharacter* F) { const UDNIAimModeComponent* C = Of(F); return C && C->IsActive(); }
	static AActor* Optic(const ADNICharacter* F) { const UDNIAimModeComponent* C = Of(F); return C ? C->GetOptic() : nullptr; }
	static void Look(const ADNICharacter* F, const FVector2D& D, bool bFine) { if (UDNIAimModeComponent* C = Of(F)) { C->AddLook(D, bFine); } }
	static void Nudge(const ADNICharacter* F, const FVector2D& A) { if (UDNIAimModeComponent* C = Of(F)) { C->Nudge(A); } }
	static void Snap(const ADNICharacter* F) { if (UDNIAimModeComponent* C = Of(F)) { C->Snap(); } }
	static void Zoom(const ADNICharacter* F, float S) { if (UDNIAimModeComponent* C = Of(F)) { C->Zoom(S); } }
#else
	static bool Begin(const ADNICharacter*, AActor*, int32) { return false; }
	static void End(const ADNICharacter*) {}
	static bool IsActive(const ADNICharacter*) { return false; }
	static AActor* Optic(const ADNICharacter*) { return nullptr; }
	static void Look(const ADNICharacter*, const FVector2D&, bool) {}
	static void Nudge(const ADNICharacter*, const FVector2D&) {}
	static void Snap(const ADNICharacter*) {}
	static void Zoom(const ADNICharacter*, float) {}
#endif
}

namespace DNIControl
{
	constexpr float DigSeconds = 1.f;

	// Calls that other owners are still landing. Each uses the real function once it exists, a stand-in until then.
	template <class T> auto CancelPlacement(T* P, int) -> decltype(P->Cancel()) { return P->Cancel(); }
	template <class T> bool CancelPlacement(T* P, ...) { P->StopBuilding(); return true; }
	template <class T> auto UsesHeight(T* P, int) -> decltype(P->UsesHeight()) { return P->UsesHeight(); }
	template <class T> bool UsesHeight(T*, ...) { return false; }
	template <class T> auto AdjustHeight(T* P, int32 D, int) -> decltype(P->AdjustHeight(D)) { return P->AdjustHeight(D); }
	template <class T> bool AdjustHeight(T*, int32, ...) { return false; }
	template <class T> auto CanDig(const T* P, int) -> decltype(P->CanDigUp()) { return P->CanDigUp(); }
	template <class T> bool CanDig(const T* P, ...) { return P->IsPlanted() && P->GetRipeFruitCount() == 0; }
	template <class T, class F> auto Dig(T* P, F* By, int) -> decltype(P->DigUp(By)) { return P->DigUp(By); }
	template <class T, class F> void Dig(T*, F*, ...) {}

	constexpr float SidestepMaxTime = 1.2f;
	constexpr float ViewPitchLimit = 80.f;
	constexpr float BeamPitchLimit = 85.f;
	/** Forgiveness around the crosshair, cm. */
	constexpr float FocusRadius = 12.f;
	constexpr double PickInterval = 0.16;

	constexpr float AimHintDegrees = 10.f;
	constexpr float FineHintSeconds = 1.f;
	constexpr float PourHintSeconds = 3.f;
}

ADNIPlayerController::ADNIPlayerController()
{
	OverridePlayerInputClass = UEnhancedPlayerInput::StaticClass();
}

void ADNIPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!GrabSound)
	{
		GrabSound = DNIArt::Sound(TEXT("S_Mirror_Grab"));
	}
	if (!ReleaseSound)
	{
		ReleaseSound = DNIArt::Sound(TEXT("S_Mirror_Set"));
	}
	if (PlayerCameraManager)
	{
		PlayerCameraManager->ViewPitchMin = -DNIControl::ViewPitchLimit;
		PlayerCameraManager->ViewPitchMax = DNIControl::ViewPitchLimit;
	}
	const ADNIHUD* HUD = ADNIHUD::Get(this);
	if (!HUD || (!HUD->IsInMainMenu() && !HUD->IsScreenOpen()))
	{
		SetInputMode(FInputModeGameOnly());
		SetShowMouseCursor(false);
	}
}

void ADNIPlayerController::SetupInputComponent()
{
	if (!InputComponent)
	{
		InputComponent = NewObject<UEnhancedInputComponent>(this, TEXT("PC_InputComponent0"));
		InputComponent->RegisterComponent();
	}
	Super::SetupInputComponent();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (!Input || !Subsystem)
	{
		UE_LOG(LogDNI, Error, TEXT("Enhanced Input is not available; the player has no controls"));
		return;
	}
	Mapping = NewObject<UInputMappingContext>(this);
	Actions.Reset();
	const auto Make = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, MakeUniqueObjectName(this, UInputAction::StaticClass(), Name));
		Action->ValueType = Type;
		Actions.Add(Action);
		return Action;
	};
	const auto Button = [&](const TCHAR* Name, const FKey& Key, void (ADNIPlayerController::*Down)(), void (ADNIPlayerController::*Up)() = nullptr)
	{
		UInputAction* Action = Make(Name, EInputActionValueType::Boolean);
		Mapping->MapKey(Action, Key);
		Input->BindAction(Action, ETriggerEvent::Started, this, Down);
		if (Up)
		{
			Input->BindAction(Action, ETriggerEvent::Completed, this, Up);
			Input->BindAction(Action, ETriggerEvent::Canceled, this, Up);
		}
	};

	UInputAction* Move = Make(TEXT("IA_Move"), EInputActionValueType::Axis2D);
	// Opposite keys cancel out.
	Move->AccumulationBehavior = EInputActionAccumulationBehavior::Cumulative;
	const auto MapMove = [this, Move](const FKey& Key, bool bForwardAxis, bool bNegative)
	{
		FEnhancedActionKeyMapping& Entry = Mapping->MapKey(Move, Key);
		if (bForwardAxis)
		{
			Entry.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Mapping));
		}
		if (bNegative)
		{
			Entry.Modifiers.Add(NewObject<UInputModifierNegate>(Mapping));
		}
	};
	MapMove(EKeys::W, true, false);
	MapMove(EKeys::S, true, true);
	MapMove(EKeys::D, false, false);
	MapMove(EKeys::A, false, true);
	Input->BindAction(Move, ETriggerEvent::Triggered, this, &ADNIPlayerController::HandleMove);

	UInputAction* Look = Make(TEXT("IA_Look"), EInputActionValueType::Axis2D);
	Mapping->MapKey(Look, EKeys::Mouse2D);
	Input->BindAction(Look, ETriggerEvent::Triggered, this, &ADNIPlayerController::HandleLook);

	UInputAction* Wheel = Make(TEXT("IA_Wheel"), EInputActionValueType::Axis1D);
	Mapping->MapKey(Wheel, EKeys::MouseWheelAxis);
	Input->BindAction(Wheel, ETriggerEvent::Triggered, this, &ADNIPlayerController::HandleWheel);

	const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Digits) && i < UDNIInventoryComponent::HotbarSlots; ++i)
	{
		UInputAction* Slot = Make(*FString::Printf(TEXT("IA_Slot%d"), i + 1), EInputActionValueType::Boolean);
		Mapping->MapKey(Slot, Digits[i]);
		Input->BindAction(Slot, ETriggerEvent::Started, this, &ADNIPlayerController::HandleSlot, i);
	}

	Button(TEXT("IA_Interact"), EKeys::E, &ADNIPlayerController::HandleInteract, &ADNIPlayerController::HandleInteractUp);
	Button(TEXT("IA_Alt"), EKeys::F, &ADNIPlayerController::HandleAlt);
	Button(TEXT("IA_Use"), EKeys::LeftMouseButton, &ADNIPlayerController::HandleUse, &ADNIPlayerController::HandleUseUp);
	Button(TEXT("IA_Fine"), EKeys::RightMouseButton, &ADNIPlayerController::HandleFineOn, &ADNIPlayerController::HandleFineOff);
	Button(TEXT("IA_Jump"), EKeys::SpaceBar, &ADNIPlayerController::HandleJump, &ADNIPlayerController::HandleJumpUp);
	Button(TEXT("IA_Rotate"), EKeys::R, &ADNIPlayerController::HandleRotate);
	Button(TEXT("IA_Undo"), EKeys::Z, &ADNIPlayerController::HandleUndo);
	Button(TEXT("IA_Crouch"), EKeys::C, &ADNIPlayerController::HandleCrouch, &ADNIPlayerController::HandleCrouchUp);
	Button(TEXT("IA_CrouchCtrl"), EKeys::LeftControl, &ADNIPlayerController::HandleCrouch, &ADNIPlayerController::HandleCrouchUp);
	Button(TEXT("IA_Snap"), EKeys::Q, &ADNIPlayerController::HandleSnap);
	Button(TEXT("IA_NudgeL"), EKeys::Left, &ADNIPlayerController::HandleNudgeLeft);
	Button(TEXT("IA_NudgeR"), EKeys::Right, &ADNIPlayerController::HandleNudgeRight);
	Button(TEXT("IA_NudgeU"), EKeys::Up, &ADNIPlayerController::HandleNudgeUp);
	Button(TEXT("IA_NudgeD"), EKeys::Down, &ADNIPlayerController::HandleNudgeDown);
	Button(TEXT("IA_Build"), EKeys::B, &ADNIPlayerController::HandleBuild);
	Button(TEXT("IA_Copy"), EKeys::X, &ADNIPlayerController::HandleCopy);
	Button(TEXT("IA_Paste"), EKeys::V, &ADNIPlayerController::HandlePaste);
	Button(TEXT("IA_Journal"), EKeys::J, &ADNIPlayerController::HandleJournal);
	Button(TEXT("IA_Photo"), EKeys::F12, &ADNIPlayerController::HandlePhoto);
	Button(TEXT("IA_Bag"), EKeys::Tab, &ADNIPlayerController::HandleBag);
	Button(TEXT("IA_Back"), EKeys::Escape, &ADNIPlayerController::HandleBack);
	// Escape stops play-in-editor before the game sees it.
	Button(TEXT("IA_Menu"), EKeys::F10, &ADNIPlayerController::HandleMenu);
	Button(TEXT("IA_Switch"), EKeys::G, &ADNIPlayerController::HandleSwitch);
	Button(TEXT("IA_Radio"), EKeys::T, &ADNIPlayerController::HandleRadio);
	Subsystem->AddMappingContext(Mapping, 0);
}

void ADNIPlayerController::PlayerTick(float DeltaTime)
{
	// Input handlers run inside Super, so everything below reacts to this frame's mouse.
	Super::PlayerTick(DeltaTime);

	if (IsPhoto())
	{
		UpdatePhoto(DeltaTime);
	}
	else if (FreeCam)
	{
		EndPhoto();
	}

	// OPTICS' optic Interact starts aim mode on the component itself; take it on here so every key path sees "adjusting".
	if (ADNICharacter* AimFarmer = GetFarmer())
	{
		// A build item in hand and aim mode never go together (the build menu can choose while aiming).
		if (IsAdjusting() && AimFarmer->GetPlacement()->IsPlacing())
		{
			EndAdjust();
		}
		const bool bAimOn = DNIAim::IsActive(AimFarmer);
		if (bAimOn && !IsAdjusting())
		{
			Adjusted = DNIAim::Optic(AimFarmer);
			AdjustedHead = 0;
			AimedDegrees = 0.f;
			AimFarmer->SetHandsBusy(true);
			if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
			{
				Optics->SetAiming(Adjusted.Get(), true);
			}
		}
		else if (!bAimOn && IsAdjusting() && AimWasComponent)
		{
			EndAdjust();
		}
		AimWasComponent = bAimOn;
	}

	const bool bBlocked = IsBlocked();
	if (bBlocked && IsAdjusting())
	{
		EndAdjust();
	}
	if (ADNICharacter* Farmer = GetFarmer())
	{
		if (bBlocked)
		{
			Farmer->ReleaseUse();
			bInteractDown = false;
		}
		Farmer->SetSteady(bFineMouse && !bBlocked);
		Farmer->GetPlacement()->SetAllowed(!bBlocked && !IsAdjusting());
		if (bFineMouse && (IsAdjusting() || Farmer->GetHeldTool() == EDNIHeldTool::HandMirror))
		{
			FineTime += DeltaTime;
		}
		PouredTime += Farmer->IsPouring() ? DeltaTime : 0.f;
	}

	if (IsAdjusting())
	{
		UpdateAdjust(DeltaTime);
	}
	else if (AdjustedHead != INDEX_NONE)
	{
		// Covers equipment that was removed while in hand.
		EndAdjust();
	}
	if (IsAdjusting() && !DNIAim::IsActive(GetFarmer()))
	{
		UpdateSidestep(DeltaTime);
		UpdateViewAssist(DeltaTime);
	}
	UpdateFocus();

	// Holding E strips ripe plants without hammering the key; on a plant with nothing ripe it digs it up.
	ADNICropPlant* Plant = GetFocusedPlant();
	ADNIHUD* RingHUD = ADNIHUD::Get(this);
	if (bInteractDown && Plant && DNIControl::CanDig(Plant, 0))
	{
		DigTime += DeltaTime / DNIControl::DigSeconds;
		if (DigTime >= 1.f)
		{
			DigTime = 0.f;
			bInteractDown = false;
			DNIControl::Dig(Plant, GetFarmer(), 0);
		}
	}
	else
	{
		DigTime = 0.f;
	}
	if (RingHUD)
	{
		RingHUD->SetHoldProgress(DigTime > 0.f ? DigTime : -1.f);
	}
	if (bInteractDown && Plant && Plant->GetRipeFruitCount() > 0 && GetWorld()->GetTimeSeconds() >= NextPick)
	{
		HandleInteract();
		UpdateFocus();
	}
	UpdateHints();
}

void ADNIPlayerController::GetBindings(TArray<TPair<FText, FText>>& Out)
{
	const auto Add = [&Out](const FText& Action, const FText& Key) { Out.Emplace(Action, Key); };
	Add(LOCTEXT("BWalk", "Walk"), LOCTEXT("KWalk", "W A S D"));
	Add(LOCTEXT("BLook", "Look"), LOCTEXT("KLook", "Mouse"));
	Add(LOCTEXT("BJump", "Jump"), LOCTEXT("KJump", "Space"));
	Add(LOCTEXT("BCrouch", "Crouch"), LOCTEXT("KCrouch", "C or Ctrl (hold)"));
	Add(LOCTEXT("BSlot", "Choose tool"), LOCTEXT("KSlot", "1 to 9, mouse wheel"));
	Add(LOCTEXT("BUse", "Use tool / place (hold and drag to build lines)"), LOCTEXT("KUse", "Left click"));
	Add(LOCTEXT("BSteady", "Steady aim / put build item away"), LOCTEXT("KSteady", "Right click"));
	Add(LOCTEXT("BInteract", "Interact, pick, aim a mirror"), LOCTEXT("KInteract", "E"));
	Add(LOCTEXT("BDig", "Dig up a plant"), LOCTEXT("KDig", "Hold E"));
	Add(LOCTEXT("BPickUp", "Pick up what you built"), LOCTEXT("KPickUp", "F"));
	Add(LOCTEXT("BRotate", "Rotate"), LOCTEXT("KRotate", "R"));
	Add(LOCTEXT("BUndo", "Undo"), LOCTEXT("KUndo", "Z"));
	Add(LOCTEXT("BBuild", "Build menu"), LOCTEXT("KBuild", "B"));
	Add(LOCTEXT("BBag", "Bag"), LOCTEXT("KBag", "Tab"));
	Add(LOCTEXT("BCopy", "Blueprint: copy an area, then drag"), LOCTEXT("KCopy", "X"));
	Add(LOCTEXT("BPaste", "Blueprint: paste (R rotates, click builds all)"), LOCTEXT("KPaste", "V"));
	Add(LOCTEXT("BJournal", "Journal"), LOCTEXT("KJournal", "J"));
	Add(LOCTEXT("BPhoto", "Photo mode: hide the HUD, fly the camera (WASD, mouse, E up, Q down, Shift fast)"), LOCTEXT("KPhoto", "F12"));
	Add(LOCTEXT("BAim", "While aiming: mouse aims, right click is precise"), LOCTEXT("KAim", "Mouse, right click"));
	Add(LOCTEXT("BNudge", "While aiming: nudge"), LOCTEXT("KNudge", "Arrow keys"));
	Add(LOCTEXT("BSnap", "While aiming: snap to the cell"), LOCTEXT("KSnap", "Q"));
	Add(LOCTEXT("BZoom", "While aiming: zoom"), LOCTEXT("KZoom", "Mouse wheel"));
	Add(LOCTEXT("BDone", "While aiming: done"), LOCTEXT("KDone", "E, Esc or left click"));
	Add(LOCTEXT("BSwitch", "Valley: switch between Ingrid (yard) and Tor (mirror station)"), LOCTEXT("KSwitch", "G"));
	Add(LOCTEXT("BRadio", "Valley: radio the other one (Ingrid marks where she wants light)"), LOCTEXT("KRadio", "T"));
	Add(LOCTEXT("BPause", "Pause"), LOCTEXT("KPause", "Esc"));
}

void ADNIPlayerController::HandleSwitch()
{
	UDNISiblings* Siblings = UDNISiblings::Get(this);
	if (!Siblings || (IsBlocked() && !Siblings->IsSwitching()))
	{
		return;
	}
	if (IsAdjusting())
	{
		EndAdjust();
	}
	Siblings->Switch(this);
}

void ADNIPlayerController::HandleRadio()
{
	if (UDNISiblings* Siblings = UDNISiblings::Get(this); Siblings && !IsBlocked())
	{
		Siblings->Radio(this);
	}
}

ADNICharacter* ADNIPlayerController::GetFarmer() const
{
	return Cast<ADNICharacter>(GetPawn());
}

bool ADNIPlayerController::IsBlocked() const
{
	const ADNIHUD* HUD = ADNIHUD::Get(this);
	const UDNISettingsSubsystem* Settings = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDNISettingsSubsystem>() : nullptr;
	return (HUD && (HUD->IsInMainMenu() || HUD->IsScreenOpen() || HUD->IsPhotoMode())) || (Settings && Settings->IsMenuOpen());
}

void ADNIPlayerController::HandleMove(const FInputActionValue& Value)
{
	APawn* Body = GetPawn();
	if (IsPhoto())
	{
		// Free camera: the player stands still while the camera flies.
		FreeAxis = Value.Get<FVector2D>().GetClampedToMaxSize(1.0);
		return;
	}
	if (!Body || IsBlocked() || DNIAim::IsActive(GetFarmer()))
	{
		return;
	}
	SidestepTimeLeft = 0.f;
	const FVector2D Axis = Value.Get<FVector2D>().GetClampedToMaxSize(1.0);
	const FRotationMatrix Facing(FRotator(0.0, GetControlRotation().Yaw, 0.0));
	Body->AddMovementInput(Facing.GetUnitAxis(EAxis::X), static_cast<float>(Axis.Y));
	Body->AddMovementInput(Facing.GetUnitAxis(EAxis::Y), static_cast<float>(Axis.X));
}

void ADNIPlayerController::HandleLook(const FInputActionValue& Value)
{
	if (IsPhoto())
	{
		const FVector2D Mouse = Value.Get<FVector2D>() * UDNIGameUserSettings::GetMouseSensitivity();
		RotationInput.Yaw += Mouse.X * LookDegreesPerUnit;
		RotationInput.Pitch += Mouse.Y * LookDegreesPerUnit;
		return;
	}
	if (IsBlocked())
	{
		return;
	}
	const FVector2D Mouse = Value.Get<FVector2D>() * UDNIGameUserSettings::GetMouseSensitivity();
	if (!IsAdjusting())
	{
		const ADNICharacter* Farmer = GetFarmer();
		const bool bSteady = bFineMouse && Farmer && Farmer->GetHeldTool() == EDNIHeldTool::HandMirror;
		// Written directly rather than through AddYawInput, whose legacy scales depend on project settings.
		const double Scale = LookDegreesPerUnit * (bSteady ? SteadyLookScale : 1.f);
		RotationInput.Yaw += Mouse.X * Scale;
		RotationInput.Pitch += Mouse.Y * Scale;
		return;
	}
	if (DNIAim::IsActive(GetFarmer()))
	{
		// OPTICS' aim mode: degrees after sensitivity, like AddYawInput; it applies the precision factor itself.
		DNIAim::Look(GetFarmer(), Mouse * LookDegreesPerUnit, bFineMouse);
		return;
	}
	// Hand right sends the patch right, hand up sends it up or further away.
	const double Scale = AimDegreesPerUnit * (bFineMouse ? FineAimScale : 1.f);
	AimGoal.X += Mouse.X * Scale;
	AimGoal.Y = FMath::Clamp(AimGoal.Y + Mouse.Y * Scale, -DNIControl::BeamPitchLimit, DNIControl::BeamPitchLimit);
	AimedDegrees += static_cast<float>(Mouse.Size() * Scale);
}

void ADNIPlayerController::HandleWheel(const FInputActionValue& Value)
{
	const ADNICharacter* Farmer = GetFarmer();
	const float Turn = Value.Get<float>();
	if (Farmer && !IsBlocked() && DNIAim::IsActive(Farmer))
	{
		DNIAim::Zoom(Farmer, Turn);
		return;
	}
	if (Farmer && !IsBlocked() && !IsAdjusting() && !FMath::IsNearlyZero(Turn) && DNIControl::UsesHeight(Farmer->GetPlacement(), 0))
	{
		// Holding belts: the wheel raises and lowers the run, not the hotbar.
		DNIControl::AdjustHeight(Farmer->GetPlacement(), Turn > 0.f ? 1 : -1, 0);
		return;
	}
	if (Farmer && !IsBlocked() && !IsAdjusting() && !FMath::IsNearlyZero(Turn))
	{
		const int32 Slots = UDNIInventoryComponent::HotbarSlots;
		HandleSlot((Farmer->GetInventory()->GetSelected() + (Turn > 0.f ? Slots - 1 : 1)) % Slots);
	}
}

void ADNIPlayerController::HandleSlot(int32 Slot)
{
	ADNICharacter* Farmer = GetFarmer();
	if (Farmer && !IsBlocked())
	{
		// Picking another slot leaves aim mode first.
		EndAdjust();
		Farmer->ReleaseUse();
		Farmer->GetPlacement()->StopBuilding();
		Farmer->GetInventory()->Select(Slot);
	}
}

void ADNIPlayerController::HandleInteract()
{
	if (IsBlocked())
	{
		return;
	}
	if (IsAdjusting())
	{
		EndAdjust();
		return;
	}
	ADNICharacter* Farmer = GetFarmer();
	IDNIInteractable* Target = Cast<IDNIInteractable>(FocusActor.Get());
	const bool bOffersUse = Farmer && Target && !Target->GetInteractHint(Farmer, FocusPart.Get()).IsEmpty();
	// A ripe crop is picked with E; only a plant with nothing to pick is dug up by holding E.
	if (Farmer && !bOffersUse && GetFocusedPlant() && DNIControl::CanDig(GetFocusedPlant(), 0))
	{
		// Nothing to pick: holding E digs the plant up.
		bInteractDown = true;
		DigTime = 0.f;
		return;
	}
	if (!Farmer || !Target || Target->GetInteractHint(Farmer, FocusPart.Get()).IsEmpty())
	{
		return;
	}
	bInteractDown = true;
	NextPick = GetWorld()->GetTimeSeconds() + DNIControl::PickInterval;
	if (const ADNICropPlant* Plant = GetFocusedPlant())
	{
		Farmer->PlayHandMotion(Plant->IsPlanted() ? EDNIHandMotion::Pick : EDNIHandMotion::Plant);
	}
	Target->Interact(Farmer, FocusPart.Get());
}

void ADNIPlayerController::HandleInteractUp()
{
	bInteractDown = false;
	DigTime = 0.f;
}

void ADNIPlayerController::HandleBuild()
{
	ADNIHUD* HUD = ADNIHUD::Get(this);
	if (HUD && !HUD->IsInMainMenu() && !IsAdjusting() && (!HUD->IsScreenOpen() || HUD->IsBuildMenuOpen()))
	{
		HUD->OpenBuildMenu();
	}
}

void ADNIPlayerController::HandleAlt()
{
	ADNICharacter* Farmer = GetFarmer();
	IDNIInteractable* Target = Cast<IDNIInteractable>(FocusActor.Get());
	if (Farmer && Target && !IsBlocked() && !IsAdjusting() && !Target->GetAltHint(Farmer, FocusPart.Get()).IsEmpty())
	{
		Farmer->PlayHandMotion(EDNIHandMotion::Pull);
		Target->AltInteract(Farmer, FocusPart.Get());
	}
}

void ADNIPlayerController::HandleUse()
{
	ADNICharacter* Farmer = GetFarmer();
	if (Farmer && !IsBlocked() && DNIAim::IsActive(Farmer))
	{
		EndAdjust();
		return;
	}
	if (!Farmer || IsBlocked() || IsAdjusting())
	{
		return;
	}
	if (Farmer->GetPlacement()->IsPlacing())
	{
		// Placement wins over whatever the hotbar holds (build-menu choice, or a held buildable).
		Farmer->PressUse();
		return;
	}
	if (Farmer->GetInventory()->GetHeld().Item == DNIItems::Fertiliser)
	{
		// Fertiliser: LMB on the bed in front of you (or one of its plants) spends one from the bag.
		FVector Eye;
		FRotator View;
		GetPlayerViewPoint(Eye, View);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIFertilise), false, Farmer);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + View.Vector() * Reach, ECC_Visibility, Params))
		{
			ADNICropBed* Bed = Cast<ADNICropBed>(Hit.GetActor());
			if (!Bed)
			{
				if (const ADNICropPlant* Hit_ = Cast<ADNICropPlant>(Hit.GetActor()))
				{
					Bed = Hit_->GetBed();
				}
			}
			if (Bed)
			{
				Bed->Fertilise(Farmer);
			}
		}
		return;
	}
	if (Farmer->GetHeldTool() == EDNIHeldTool::Seed)
	{
		// A seed packet: LMB on a bed (or its plant) plants it, even when the bed is not the focused interactable.
		FVector Eye;
		FRotator View;
		GetPlayerViewPoint(Eye, View);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIPlantSeed), false, Farmer);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + View.Vector() * Reach, ECC_Visibility, Params))
		{
			if (IDNIInteractable* Spot = Cast<IDNIInteractable>(Hit.GetActor()); Spot && Cast<ADNICropBed>(Hit.GetActor()))
			{
				Spot->Interact(Farmer, Hit.GetComponent());
				return;
			}
		}
	}
	const ADNICropPlant* Plant = GetFocusedPlant();
	if (Farmer->GetHeldTool() == EDNIHeldTool::Seed && Plant && !Plant->IsPlanted())
	{
		HandleInteract();
		bInteractDown = false;
		return;
	}
	Farmer->PressUse();
}

void ADNIPlayerController::HandleUseUp()
{
	if (ADNICharacter* Farmer = GetFarmer())
	{
		Farmer->ReleaseUse();
	}
}

bool ADNIPlayerController::IsPhoto() const
{
	const ADNIHUD* HUD = ADNIHUD::Get(this);
	return HUD && HUD->IsPhotoMode();
}

void ADNIPlayerController::HandleCopy()
{
	const ADNICharacter* Farmer = GetFarmer();
	if (Farmer && !IsBlocked() && !IsAdjusting())
	{
		// X, not C: C is crouch.
		Farmer->GetPlacement()->StopBuilding();
		Farmer->GetPlacement()->BeginCopy();
	}
}

void ADNIPlayerController::HandlePaste()
{
	const ADNICharacter* Farmer = GetFarmer();
	if (Farmer && !IsBlocked() && !IsAdjusting())
	{
		Farmer->GetPlacement()->BeginPaste();
	}
}

void ADNIPlayerController::HandleJournal()
{
	ADNIHUD* HUD = ADNIHUD::Get(this);
	if (HUD && !HUD->IsInMainMenu() && !IsPhoto() && !IsAdjusting() && (!HUD->IsScreenOpen() || HUD->GetScreen() == EDNIScreen::Journal))
	{
		HUD->OpenJournal();
	}
}

void ADNIPlayerController::HandlePhoto()
{
	ADNIHUD* HUD = ADNIHUD::Get(this);
	if (!HUD || HUD->IsInMainMenu() || IsAdjusting())
	{
		return;
	}
	HUD->TogglePhotoMode();
	if (HUD->IsPhotoMode() && !FreeCam)
	{
		FVector Eye;
		FRotator View;
		GetPlayerViewPoint(Eye, View);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		FreeCam = GetWorld()->SpawnActor<ACameraActor>(Eye, View, Params);
		if (FreeCam)
		{
			SetViewTargetWithBlend(FreeCam, 0.f);
		}
	}
	else if (!HUD->IsPhotoMode())
	{
		EndPhoto();
	}
}

void ADNIPlayerController::EndPhoto()
{
	if (FreeCam)
	{
		FreeCam->Destroy();
		FreeCam = nullptr;
	}
	if (GetPawn())
	{
		SetViewTargetWithBlend(GetPawn(), 0.f);
	}
	FreeAxis = FVector2D::ZeroVector;
}

void ADNIPlayerController::UpdatePhoto(float DeltaTime)
{
	if (!FreeCam)
	{
		return;
	}
	const FRotator Look = GetControlRotation();
	const FRotationMatrix Frame(Look);
	const float Up = (IsInputKeyDown(EKeys::E) ? 1.f : 0.f) - (IsInputKeyDown(EKeys::Q) ? 1.f : 0.f);
	const float Speed = IsInputKeyDown(EKeys::LeftShift) ? 1800.f : 500.f;
	const FVector Move = Frame.GetUnitAxis(EAxis::X) * FreeAxis.Y + Frame.GetUnitAxis(EAxis::Y) * FreeAxis.X + FVector::UpVector * Up;
	FreeCam->SetActorLocationAndRotation(FreeCam->GetActorLocation() + Move * Speed * DeltaTime, Look);
	FreeAxis = FVector2D::ZeroVector;
}

void ADNIPlayerController::HandleCrouch()
{
	++CrouchKeys;
	if (ADNICharacter* Farmer = GetFarmer())
	{
		Farmer->SetCrouchHeld(!IsBlocked() && !IsAdjusting());
	}
}

void ADNIPlayerController::HandleCrouchUp()
{
	CrouchKeys = FMath::Max(0, CrouchKeys - 1);
	if (ADNICharacter* Farmer = GetFarmer(); Farmer && CrouchKeys == 0)
	{
		Farmer->SetCrouchHeld(false);
	}
}

void ADNIPlayerController::Nudge(const FVector2D& Arrows)
{
	if (IsAdjusting() && !IsBlocked() && DNIAim::IsActive(GetFarmer()))
	{
		DNIAim::Nudge(GetFarmer(), Arrows);
		return;
	}
	if (IsAdjusting() && !IsBlocked())
	{
		// One press is a tenth of a degree, so the nudge works at any frame rate.
		AimGoal.X += Arrows.X * NudgeDegrees;
		AimGoal.Y = FMath::Clamp(AimGoal.Y + Arrows.Y * NudgeDegrees, -DNIControl::BeamPitchLimit, DNIControl::BeamPitchLimit);
		AimedDegrees += NudgeDegrees;
	}
}

void ADNIPlayerController::HandleSnap()
{
	// Snapping to a cell centre belongs to OPTICS' aim mode; the old path has nothing to snap to.
	if (IsAdjusting() && !IsBlocked())
	{
		DNIAim::Snap(GetFarmer());
	}
}

void ADNIPlayerController::HandleFineOn()
{
	bFineMouse = true;
	const ADNICharacter* Farmer = GetFarmer();
	if (Farmer && !IsBlocked() && !IsAdjusting() && Farmer->GetPlacement()->IsPlacing())
	{
		// Right click in build mode puts the thing away (or drops a drag).
		DNIControl::CancelPlacement(Farmer->GetPlacement(), 0);
	}
}

void ADNIPlayerController::HandleJump()
{
	ADNICharacter* Farmer = GetFarmer();
	if (Farmer && !IsBlocked() && !IsAdjusting())
	{
		Farmer->Jump();
	}
}

void ADNIPlayerController::HandleJumpUp()
{
	if (ADNICharacter* Farmer = GetFarmer())
	{
		Farmer->StopJumping();
	}
}

void ADNIPlayerController::HandleRotate()
{
	const ADNICharacter* Farmer = GetFarmer();
	if (Farmer && !IsBlocked() && Farmer->GetPlacement()->IsPlacing())
	{
		Farmer->GetPlacement()->Rotate();
	}
}

void ADNIPlayerController::HandleUndo()
{
	const ADNICharacter* Farmer = GetFarmer();
	if (Farmer && !IsBlocked() && !IsAdjusting())
	{
		Farmer->GetPlacement()->Undo();
	}
}

void ADNIPlayerController::HandleBag()
{
	ADNIHUD* HUD = ADNIHUD::Get(this);
	if (HUD && !HUD->IsInMainMenu())
	{
		EndAdjust();
		HUD->ToggleBag();
	}
}

void ADNIPlayerController::HandleBack()
{
	if (IsPhoto())
	{
		HandlePhoto();
		return;
	}
	const ADNIHUD* HUD = ADNIHUD::Get(this);
	if (HUD && (HUD->IsScreenOpen() || HUD->IsInMainMenu()))
	{
		return;
	}
	if (IsAdjusting())
	{
		EndAdjust();
		return;
	}
	const ADNICharacter* Farmer = GetFarmer();
	if (Farmer && Farmer->GetPlacement()->IsPlacing() && !Farmer->GetPlacement()->GetChosen().IsNone())
	{
		Farmer->GetPlacement()->StopBuilding();
		return;
	}
	if (ADNIHUD* Pause = const_cast<ADNIHUD*>(HUD))
	{
		Pause->OpenPause();
	}
}

void ADNIPlayerController::HandleMenu()
{
	EndAdjust();
	if (UDNISettingsSubsystem* Settings = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDNISettingsSubsystem>() : nullptr)
	{
		Settings->ToggleMenu(this);
	}
}

// ---------------------------------------------------------------- aiming equipment

void ADNIPlayerController::BeginAdjust(AActor* Equipment, int32 Head)
{
	const IDNIAimable* Aimable = Cast<IDNIAimable>(Equipment);
	if (!Aimable)
	{
		return;
	}
	Adjusted = Equipment;
	AdjustedHead = Head;
	const FRotator Beam = Aimable->GetBeamDirection(Head).Rotation();
	AimGoal = AimNow = FVector2D(Beam.Yaw, Beam.Pitch);
	FollowVelocity = FVector2D::ZeroVector;
	SidestepTimeLeft = bSidestepOnGrab ? DNIControl::SidestepMaxTime : 0.f;
	SidestepSide = 0.f;
	if (ADNICharacter* Farmer = GetFarmer())
	{
		Farmer->SetHandsBusy(true);
		DNIAim::Begin(Farmer, Equipment, Head);
	}
	if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
	{
		Optics->SetAiming(Equipment, true);
	}
	if (GrabSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, GrabSound, Aimable->GetHeadLocation(Head));
	}
}

void ADNIPlayerController::EndAdjust()
{
	if (AdjustedHead == INDEX_NONE)
	{
		return;
	}
	AActor* Equipment = Adjusted.Get();
	Adjusted.Reset();
	AdjustedHead = INDEX_NONE;
	if (ADNICharacter* Farmer = GetFarmer())
	{
		DNIAim::End(Farmer);
		Farmer->SetHandsBusy(false);
	}
	if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
	{
		Optics->SetAiming(Equipment, false);
	}
	if (Equipment && ReleaseSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ReleaseSound, Equipment->GetActorLocation());
	}
}

double ADNIPlayerController::BodyDistanceTo(const FVector& Point) const
{
	const APawn* Body = GetPawn();
	return Body ? FVector::Dist2D(Body->GetActorLocation(), Point) : UE_BIG_NUMBER;
}

void ADNIPlayerController::UpdateAdjust(float DeltaTime)
{
	if (DNIAim::IsActive(GetFarmer()))
	{
		return;
	}
	IDNIAimable* Aimable = Cast<IDNIAimable>(Adjusted.Get());
	if (BodyDistanceTo(Aimable->GetHeadLocation(AdjustedHead)) > ReleaseDistance)
	{
		EndAdjust();
		return;
	}
	if (AimNow.Equals(AimGoal, 0.0005))
	{
		return;
	}
	// Exponential approach: frame-rate independent and cannot pass the goal.
	AimNow += (AimGoal - AimNow) * (1.0 - FMath::Exp(-DeltaTime / FMath::Max(AimSmoothTime, 0.001f)));
	if (AimNow.Equals(AimGoal, 0.001))
	{
		AimNow = AimGoal;
	}
	Aimable->AimBeam(AdjustedHead, FRotator(AimNow.Y, AimNow.X, 0.0).Vector());

	// At the end of a joint's travel the goal stops too, so there is no dead travel coming back.
	const FRotator Real = Aimable->GetBeamDirection(AdjustedHead).Rotation();
	const double YawOff = FMath::FindDeltaAngleDegrees(AimNow.X, Real.Yaw);
	const double PitchOff = Real.Pitch - AimNow.Y;
	if (FMath::Abs(YawOff) > 0.05 && FMath::Abs(Real.Pitch) < 88.0)
	{
		AimNow.X += YawOff;
		AimGoal.X = AimNow.X;
	}
	if (FMath::Abs(PitchOff) > 0.05)
	{
		AimNow.Y += PitchOff;
		AimGoal.Y = AimNow.Y;
	}
}

bool ADNIPlayerController::FindLandingPoint(FVector& OutPoint) const
{
	const UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>();
	const IDNIAimable* Aimable = Cast<IDNIAimable>(Adjusted.Get());
	if (!Optics || !Aimable)
	{
		return false;
	}
	const FVector Beam = Aimable->GetBeamDirection(AdjustedHead);
	FVector Sum = FVector::ZeroVector;
	double Weight = 0.0;
	for (const FDNIBeamSegment& Segment : Optics->GetLastSegments())
	{
		// The direction test tells the two heads of a splitter apart.
		if (Segment.bHit && Segment.Emitter.Get() == Adjusted.Get() && FVector::DotProduct((Segment.End - Segment.Start).GetSafeNormal(), Beam) > 0.98)
		{
			const double Power = Segment.Power.GetLuminance();
			Sum += Segment.End * Power;
			Weight += Power;
		}
	}
	if (Weight <= UE_SMALL_NUMBER)
	{
		return false;
	}
	OutPoint = Sum / Weight;
	return true;
}

void ADNIPlayerController::UpdateSidestep(float DeltaTime)
{
	if (SidestepTimeLeft <= 0.f)
	{
		return;
	}
	SidestepTimeLeft -= DeltaTime;

	const IDNIAimable* Aimable = Cast<IDNIAimable>(Adjusted.Get());
	APawn* Body = GetPawn();
	FVector Landing;
	if (!Body || !FindLandingPoint(Landing))
	{
		return;
	}
	const FVector Pivot = Aimable->GetHeadLocation(AdjustedHead);
	const FVector Along = (Landing - Pivot).GetSafeNormal2D();
	const FVector Right(-Along.Y, Along.X, 0.0);
	const FVector FromPivot = Body->GetActorLocation() - Pivot;
	const double Side = FVector::DotProduct(FromPivot, Right);
	if (SidestepSide == 0.f)
	{
		SidestepSide = Side < -40.0 ? -1.f : 1.f;
	}
	const bool bInFrontOfGlass = FVector::DotProduct(FromPivot, Along) > 0.0;
	const bool bClear = Side * SidestepSide >= Aimable->GetViewClearance();
	if (bInFrontOfGlass || bClear || BodyDistanceTo(Pivot) > ReleaseDistance - 40.f)
	{
		SidestepTimeLeft = 0.f;
		return;
	}
	Body->AddMovementInput(Right, SidestepSide * 0.35f);
}

void ADNIPlayerController::UpdateViewAssist(float DeltaTime)
{
	if (!bViewFollowsLight)
	{
		return;
	}
	FVector Eye;
	FRotator View;
	GetPlayerViewPoint(Eye, View);
	FRotator Control = GetControlRotation();

	FVector2D Wanted = FVector2D::ZeroVector;
	FVector Landing;
	if (FindLandingPoint(Landing) && FVector::Dist2D(Eye, Landing) > 100.0)
	{
		const FRotator ToLight = (Landing - Eye).Rotation();
		FVector2D Error(FMath::FindDeltaAngleDegrees(Control.Yaw, ToLight.Yaw), FMath::FindDeltaAngleDegrees(Control.Pitch, ToLight.Pitch));
		const double Off = Error.Size();
		if (Off > FollowDeadZone)
		{
			// Only the part outside the dead zone pulls, so small nudges move the patch and not the room.
			Error *= (Off - FollowDeadZone) / Off;
			Wanted = (Error / FMath::Max(FollowTime, 0.05f)).GetClampedToMaxSize(FollowMaxSpeed);
		}
	}
	FollowVelocity += (Wanted - FollowVelocity) * (1.0 - FMath::Exp(-DeltaTime / 0.12f));
	if (FollowVelocity.IsNearlyZero(0.01))
	{
		return;
	}
	Control.Yaw += FollowVelocity.X * DeltaTime;
	Control.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Control.Pitch) + FollowVelocity.Y * DeltaTime, -DNIControl::ViewPitchLimit, DNIControl::ViewPitchLimit);
	SetControlRotation(Control);
}

void ADNIPlayerController::UpdateFocus()
{
	FocusActor.Reset();
	FocusPart.Reset();

	APawn* Body = GetPawn();
	if (!Body || IsAdjusting() || IsBlocked())
	{
		return;
	}
	FVector Eye;
	FRotator View;
	GetPlayerViewPoint(Eye, View);
	const FVector End = Eye + View.Vector() * Reach;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIInteract), false, Body);

	const auto Take = [&](const FHitResult& Hit)
	{
		const IDNIInteractable* Target = Cast<IDNIInteractable>(Hit.GetActor());
		if (!Target || (Target->GetInteractHint(Body, Hit.GetComponent()).IsEmpty() && Target->GetAltHint(Body, Hit.GetComponent()).IsEmpty()))
		{
			return false;
		}
		FocusActor = Hit.GetActor();
		FocusPart = Hit.GetComponent();
		return true;
	};
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, End, ECC_Visibility, Params) && Take(Hit))
	{
		return;
	}
	if (GetWorld()->SweepSingleByChannel(Hit, Eye, End, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(DNIControl::FocusRadius), Params))
	{
		Take(Hit);
	}
}

const ADNICropPlant* ADNIPlayerController::FindLitPlant() const
{
	const ADNICharacter* Farmer = GetFarmer();
	const bool bHandMirror = Farmer && Farmer->GetHeldTool() == EDNIHeldTool::HandMirror && Farmer->GetHandMirror()->IsLit();
	if (!bHandMirror && !IsAdjusting())
	{
		return nullptr;
	}
	FVector Eye;
	FRotator View;
	GetPlayerViewPoint(Eye, View);
	const ADNICropPlant* Best = nullptr;
	double BestDot = FMath::Cos(FMath::DegreesToRadians(15.0));
	for (TActorIterator<ADNICropPlant> It(GetWorld()); It; ++It)
	{
		const double Dot = FVector::DotProduct(View.Vector(), (It->GetReceptorBounds().GetCenter() - Eye).GetSafeNormal());
		if (It->IsPlanted() && It->IsBeingFed() && Dot > BestDot)
		{
			BestDot = Dot;
			Best = *It;
		}
	}
	return Best;
}

void ADNIPlayerController::UpdateHints()
{
	ADNIHUD* HUD = ADNIHUD::Get(this);
	const ADNICharacter* Farmer = GetFarmer();
	TArray<FDNIHint> Hints;
	FDNIHeldState Held;
	const auto Say = [&Hints](const FText& Key, const FText& Text)
	{
		if (!Text.IsEmpty() && Hints.Num() < 3)
		{
			Hints.Add({ Key, Text });
		}
	};
	bool bPrompted = false;
	const FText KeyE = LOCTEXT("KeyE", "E");
	const FText KeyLeft = LOCTEXT("KeyLeft", "LMB");
	const FText KeyRight = LOCTEXT("KeyRight", "RMB");

	if (Farmer && !IsBlocked())
	{
		if (IsAdjusting())
		{
			if (AimedDegrees < DNIControl::AimHintDegrees)
			{
				Say(LOCTEXT("KeyMouse", "Mouse"), LOCTEXT("HintAim", "Aim the light"));
			}
			else if (FineTime < DNIControl::FineHintSeconds)
			{
				Say(KeyRight, LOCTEXT("HintFine", "Aim slowly"));
			}
			Say(KeyE, LOCTEXT("HintRelease", "Let go"));
		}
		else if (const IDNIInteractable* Target = Cast<IDNIInteractable>(FocusActor.Get()))
		{
			Say(KeyE, Target->GetInteractHint(Farmer, FocusPart.Get()));
			Say(LOCTEXT("KeyF", "F"), Target->GetAltHint(Farmer, FocusPart.Get()));
		}

		switch (Farmer->GetHeldTool())
		{
		case EDNIHeldTool::HandMirror:
			if (!Farmer->GetHandMirror()->IsLit())
			{
				Held.Note = LOCTEXT("MirrorDark", "Stand in the light");
			}
			else if (FineTime < DNIControl::FineHintSeconds)
			{
				Say(KeyRight, LOCTEXT("HintFine", "Aim slowly"));
			}
			break;
		case EDNIHeldTool::WateringCan:
			Held.Gauge = Farmer->GetWaterFraction();
			if (Held.Gauge <= 0.f)
			{
				Held.Note = LOCTEXT("CanEmpty", "Empty. Fill at the drip pool");
				Held.bWarn = true;
			}
			else if (PouredTime < DNIControl::PourHintSeconds)
			{
				Say(KeyLeft, LOCTEXT("HintPour", "Pour"));
			}
			break;
		case EDNIHeldTool::Buildable:
			Held.Note = Farmer->GetPlacement()->GetNote();
			Held.bWarn = !Held.Note.IsEmpty() && !Farmer->GetPlacement()->IsGhostValid();
			if (Farmer->GetPlacement()->IsGhostValid())
			{
				Say(KeyLeft, Farmer->GetPlacement()->IsCopying() ? LOCTEXT("HintCopy", "Drag to copy an area") : LOCTEXT("HintPlace", "Place"));
			}
			if (Farmer->GetPlacement()->IsPasting())
			{
				Say(LOCTEXT("KeyR", "R"), LOCTEXT("HintPaste", "Rotate, click to build all"));
			}
			else
			{
				Say(LOCTEXT("KeyR", "R"), LOCTEXT("HintTurn", "Turn"));
			}
			break;
		default:
			break;
		}
	}

	if (const ADNICropPlant* Plant = Farmer && !IsBlocked() && Held.Note.IsEmpty() ? FindLitPlant() : nullptr)
	{
		Held.bWarn = Plant->NeedsWater();
		Held.Note = Held.bWarn ? LOCTEXT("PlantDry", "Needs water") : Plant->IsGrowing() ? LOCTEXT("PlantGrowing", "Growing") : FText::GetEmpty();
	}

	HintKey = Hints.IsEmpty() ? FText::GetEmpty() : Hints[0].Key;
	HintText = Hints.IsEmpty() ? FText::GetEmpty() : Hints[0].Text;
	if (HUD)
	{
		if (!bPrompted)
		{
			HUD->SetPrompt(FText::GetEmpty(), FText::GetEmpty());
		}
		HUD->SetHeldState(Held);
		HUD->SetCrosshair(!IsAdjusting(), HasFocus());
		HUD->SetHints(MoveTemp(Hints));
	}
}

#undef LOCTEXT_NAMESPACE
