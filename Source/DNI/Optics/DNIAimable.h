// Anything the player can take hold of and point: the mounted mirror, each head of the splitter.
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
	virtual FVector GetHeadLocation(int32 Head) const = 0;
	/** Where the outgoing beam points, or would point if light arrived. */
	virtual FVector GetBeamDirection(int32 Head) const = 0;
	/** Turns the head so the beam leaves along Direction, as far as its joints allow. */
	virtual void AimBeam(int32 Head, const FVector& Direction) = 0;
	/** Sideways distance from the beam that a person behind it needs to see past the equipment. */
	virtual float GetViewClearance() const { return 90.f; }
};
