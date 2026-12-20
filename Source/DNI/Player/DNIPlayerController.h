#pragma once

#include "CoreMinimal.h"
#include "Crops/DNICropPlant.h"
#include "GameFramework/PlayerController.h"
#include "Optics/DNIMirror.h"
#include "DNIPlayerController.generated.h"

class ADNICharacter;
class ADNIHUD;
class IDNIAimable;
class UInputAction;
class UInputMappingContext;
class USoundBase;
struct FInputActionValue;

/** Turns input into walking, looking, using what is held and aiming equipment. */
UCLASS()
class ADNIPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ADNIPlayerController();

	virtual void BeginPlay() override;
	virtual void PlayerTick(float DeltaTime) override;

	/** Takes hold of an IDNIAimable: the mouse now moves its beam. Ends on E, Escape or walking away. */
	void BeginAdjust(AActor* Equipment, int32 Head);
	/** (action, key) pairs for the Controls screen. */
	static void GetBindings(TArray<TPair<FText, FText>>& Out);
	void EndAdjust();

	// Read-only state
	AActor* GetFocusActor() const { return FocusActor.Get(); }
	UPrimitiveComponent* GetFocusPart() const { return FocusPart.Get(); }
	bool IsAdjusting() const { return Adjusted.IsValid(); }
	AActor* GetAdjustedActor() const { return Adjusted.Get(); }
	int32 GetAdjustedHead() const { return AdjustedHead; }
	ADNIMirror* GetHeldMirror() const { return Cast<ADNIMirror>(Adjusted.Get()); }
	bool IsHoldingMirror() const { return IsAdjusting(); }
	/** True when pressing E or F right now would do something to what is being looked at. */
	bool HasFocus() const { return FocusActor.IsValid(); }
	ADNIMirror* GetFocusedMirror() const { return Cast<ADNIMirror>(FocusActor.Get()); }
	ADNICropPlant* GetFocusedPlant() const { return Cast<ADNICropPlant>(FocusActor.Get()); }
	/** The first hint on screen, empty when there is none. */
	FText GetHintText() const { return HintText; }
	FText GetHintKey() const { return HintKey; }
	/** 0..1 while holding E to dig a plant up. */
	float GetDigProgress() const { return DigTime; }

	UPROPERTY(EditAnywhere, Category = "DNI|Look") float LookDegreesPerUnit = 1.6f;
	/** Look speed with the hand mirror while right mouse is held. */
	UPROPERTY(EditAnywhere, Category = "DNI|Look") float SteadyLookScale = 0.25f;

	/** Degrees the beam itself turns, so the patch of light tracks the hand like a cursor. */
	UPROPERTY(EditAnywhere, Category = "DNI|Aim") float AimDegreesPerUnit = 1.6f;
	UPROPERTY(EditAnywhere, Category = "DNI|Aim") float NudgeDegrees = 0.1f;
	UPROPERTY(EditAnywhere, Category = "DNI|Aim") float FineAimScale = 0.2f;
	UPROPERTY(EditAnywhere, Category = "DNI|Aim") float AimSmoothTime = 0.045f;

	UPROPERTY(EditAnywhere, Category = "DNI|Reach") float Reach = 260.f;
	/** Horizontal distance from body to equipment at which hands come off. */
	UPROPERTY(EditAnywhere, Category = "DNI|Reach") float ReleaseDistance = 290.f;

	/** While aiming, turn the view gently so the light stays within FollowDeadZone degrees of centre. */
	UPROPERTY(EditAnywhere, Category = "DNI|Assist") bool bViewFollowsLight = true;
	UPROPERTY(EditAnywhere, Category = "DNI|Assist") float FollowDeadZone = 7.f;
	UPROPERTY(EditAnywhere, Category = "DNI|Assist") float FollowTime = 0.5f;
	UPROPERTY(EditAnywhere, Category = "DNI|Assist") float FollowMaxSpeed = 60.f;
	/** On taking hold from behind, take one step to the side so the equipment does not hide the light. */
	UPROPERTY(EditAnywhere, Category = "DNI|Assist") bool bSidestepOnGrab = true;

	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> GrabSound;
	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> ReleaseSound;

protected:
	virtual void SetupInputComponent() override;

private:
	void HandleMove(const FInputActionValue& Value);
	void HandleLook(const FInputActionValue& Value);
	void HandleWheel(const FInputActionValue& Value);
	void HandleSlot(int32 Slot);
	void HandleInteract();
	void HandleInteractUp();
	void HandleBuild();
	void HandleAlt();
	void HandleUse();
	void HandleUseUp();
	void HandleFineOn();
	void HandleFineOff() { bFineMouse = false; }
	void HandleCopy();
	void HandlePaste();
	void HandleJournal();
	void HandlePhoto();
	void EndPhoto();
	void UpdatePhoto(float DeltaTime);
	bool IsPhoto() const;
	void HandleCrouch();
	void HandleCrouchUp();
	void HandleSnap();
	void HandleNudgeLeft() { Nudge(FVector2D(-1.0, 0.0)); }
	void HandleNudgeRight() { Nudge(FVector2D(1.0, 0.0)); }
	void HandleNudgeUp() { Nudge(FVector2D(0.0, 1.0)); }
	void HandleNudgeDown() { Nudge(FVector2D(0.0, -1.0)); }
	void Nudge(const FVector2D& Arrows);
	void HandleJump();
	void HandleJumpUp();
	void HandleRotate();
	void HandleUndo();
	void HandleBag();
	void HandleBack();
	void HandleMenu();
	/** SIBLINGS (valley): G swaps to the other sibling, T radios them. */
	void HandleSwitch();
	void HandleRadio();

	ADNICharacter* GetFarmer() const;
	/** A screen or menu has the keyboard and mouse. */
	bool IsBlocked() const;

	void UpdateAdjust(float DeltaTime);
	void UpdateViewAssist(float DeltaTime);
	void UpdateSidestep(float DeltaTime);
	void UpdateFocus();
	void UpdateHints();
	/** The lit plant nearest to where the player looks, while aiming light. */
	const class ADNICropPlant* FindLitPlant() const;

	/** Where the light leaving the adjusted head lands, from the solver's own segments. */
	bool FindLandingPoint(FVector& OutPoint) const;
	double BodyDistanceTo(const FVector& Point) const;

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Mapping;
	UPROPERTY(Transient) TArray<TObjectPtr<UInputAction>> Actions;

	TWeakObjectPtr<AActor> Adjusted;
	int32 AdjustedHead = INDEX_NONE;
	TWeakObjectPtr<AActor> FocusActor;
	TWeakObjectPtr<UPrimitiveComponent> FocusPart;

	// Beam yaw and pitch.
	FVector2D AimGoal = FVector2D::ZeroVector;
	FVector2D AimNow = FVector2D::ZeroVector;
	FVector2D FollowVelocity = FVector2D::ZeroVector;
	bool bFineMouse = false;
	int32 CrouchKeys = 0;
	FVector2D FreeAxis = FVector2D::ZeroVector;
	UPROPERTY(Transient) TObjectPtr<class ACameraActor> FreeCam;
	bool AimWasComponent = false;
	float DigTime = 0.f;
	bool bInteractDown = false;
	double NextPick = 0.0;
	float SidestepTimeLeft = 0.f;
	float SidestepSide = 1.f;

	// Each teaching hint goes away for good once the player has done what it says.
	float AimedDegrees = 0.f;
	float FineTime = 0.f;
	float PouredTime = 0.f;

	FText HintKey;
	FText HintText;
};
