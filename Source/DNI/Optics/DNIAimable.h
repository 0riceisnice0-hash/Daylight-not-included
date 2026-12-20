// Anything the player can take hold of and point: mirror, beam splitter, prism.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "DNIAimable.generated.h"

class UPrimitiveComponent;

UINTERFACE(MinimalAPI)
class UDNIAimable : public UInterface { GENERATED_BODY() };

class IDNIAimable
{
	GENERATED_BODY()
public:
	/** Which head a looked-at component belongs to. */
	virtual int32 HeadFromPart(const UPrimitiveComponent* Part) const { return 0; }
	/** The output that aim mode steers (splitter: the turned half; prism: beam 0, the others follow). */
	virtual int32 GetAimHead() const { return 0; }
	/** False for optics with nothing to steer (diffuser, lens). */
	virtual bool CanAim() const { return true; }
	/** Name shown in the aim HUD. */
	virtual FText GetAimTitle() const { return FText::GetEmpty(); }
	virtual FVector GetHeadLocation(int32 Head) const = 0;
	/** Where the outgoing beam points, or would point if light arrived. */
	virtual FVector GetBeamDirection(int32 Head) const = 0;
	/** Turns the head so the beam leaves along Direction, as far as its joints allow. */
	virtual void AimBeam(int32 Head, const FVector& Direction) = 0;
	/**
	 * True for optics you steer by pointing at where the light should land, from wherever you stand (the ridge collector): aim mode
	 * then keeps the camera at the player's eye instead of flying to the optic, and sends the crosshair point to AimAtPoint.
	 */
	virtual bool AimsAtPoint() const { return false; }
	virtual void AimAtPoint(int32 Head, const FVector& Point) {}
	/** Where it is steering to right now (may still be slewing there). */
	virtual FVector GetAimPoint(int32 Head) const { return GetHeadLocation(Head) + GetBeamDirection(Head) * 1000.0; }
	/** Sideways distance from the beam that a person behind it needs to see past the equipment. */
	virtual float GetViewClearance() const { return 90.f; }
};
