// Aim mode: E on a placed optic flies the camera to it, looking along its output beam. The screen centre is where the beam goes.
// PLAYER creates this on the character and routes keys to it; OPTICS owns the camera, the aiming and the HUD data.
#pragma once

#include "Components/ActorComponent.h"
#include "Player/DNIHUD.h"
#include "DNIAimModeComponent.generated.h"

class ACameraActor;
class APlayerController;

UCLASS(ClassGroup = DNI, meta = (BlueprintSpawnableComponent))
class DNI_API UDNIAimModeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDNIAimModeComponent();

	/** Flies the camera in. False if Optic cannot be aimed or there is no local player. */
	bool Begin(AActor* Optic, int32 Head = -1);
	/** Flies back. bConfirm = false puts the aim back as it was on Begin. */
	void End(bool bConfirm);
	bool IsActive() const { return Optic.IsValid(); }
	AActor* GetOptic() const { return Optic.Get(); }

	/** Degrees after the player's sensitivity, as given to AddYawInput / AddPitchInput (Y positive = look up). */
	void AddLook(FVector2D MouseDelta, bool bPrecision);
	/** One unit = NudgeDegrees (x right, y up). */
	void Nudge(FVector2D Arrows);
	/** Aim at the centre of the cell under the crosshair. */
	void Snap();
	/** Mouse wheel: positive zooms in. */
	void Zoom(float Scroll);

	const FDNIAimHud& GetHud() const { return Hud; }
	/** Where the crosshair points (and so where the beam is sent). */
	FVector GetTargetPoint() const { return TargetPoint; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, Category = "Aim") float PrecisionScale = 0.15f;
	UPROPERTY(EditAnywhere, Category = "Aim") float NudgeDegrees = 0.1f;
	/** Camera behind and above the optic's head. */
	UPROPERTY(EditAnywhere, Category = "Aim") float CameraBack = 150.f;
	UPROPERTY(EditAnywhere, Category = "Aim") float CameraLift = 95.f;
	UPROPERTY(EditAnywhere, Category = "Aim") float FlyTime = 0.45f;
	UPROPERTY(EditAnywhere, Category = "Aim") FVector2D FovRange = FVector2D(22.0, 75.0);
	UPROPERTY(EditAnywhere, Category = "Aim") float MaxAimDistance = 6000.f;
	/** Pointing a ridge collector from where you stand: how far the crosshair reaches, cm. */
	UPROPERTY(EditAnywhere, Category = "Aim") float RemoteAimDistance = 600000.f;

	/** Steering an optic by pointing from the player's own eye (ridge collector), not from a camera behind the optic. */
	bool IsRemote() const { return bRemote; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	APlayerController* GetController() const;
	FVector CameraLocationFor(const FRotator& View) const;
	/** Trace the crosshair; send the beam there. */
	void Steer();
	void UpdateHud();
	/** Push an inactive aim panel to the HUD. Every way out of aim mode calls it. */
	void ClearHud();
	void DrawPatch() const;
	/** The last panel pushed to the HUD was active. */
	bool bHudShown = false;

	TWeakObjectPtr<AActor> Optic;
	int32 Head = 0;
	FVector StartDirection = FVector::ForwardVector;
	FRotator View = FRotator::ZeroRotator;
	FRotator LastView = FRotator::ZeroRotator;
	float Fov = 70.f;
	float BlendLeft = 0.f;
	FVector TargetPoint = FVector::ZeroVector;
	bool bTargetHit = false;
	bool bRemote = false;
	/** Remote: the player's eye when aiming began, and the optic's goal then (put back on cancel). */
	FVector RemoteEye = FVector::ZeroVector;
	FVector StartAimPoint = FVector::ZeroVector;
	/** Remote: the goal only follows the crosshair once the mouse has moved, so pressing E never throws the patch at the control box. */
	bool bRemoteMoved = false;
	bool bPrecision = false;
	bool bDirty = false;
	FDNIAimHud Hud;

	UPROPERTY(Transient) TObjectPtr<ACameraActor> Camera;
};
