// What drinks from the pipes. The water network itself comes with Beta 3, see Art/factory/BETA3_DESIGN.md.
#pragma once

#include "UObject/Interface.h"
#include "DNIWater.generated.h"

UINTERFACE(MinimalAPI)
class UDNIWaterUser : public UInterface { GENERATED_BODY() };

/** Stands in one cell; pipes connect from any of its four sides. */
class IDNIWaterUser
{
	GENERATED_BODY()
public:
	/** UDNIBuildSubsystem::CellOf where it stands. */
	virtual FIntPoint GetWaterCell() const = 0;
	/** Litres per second, 0 = none right now. */
	virtual float GetWaterWanted() const = 0;
	/** Called ten times a second with the present flow, zero included. */
	virtual void ReceiveWater(float LitresPerSecond) = 0;
};
