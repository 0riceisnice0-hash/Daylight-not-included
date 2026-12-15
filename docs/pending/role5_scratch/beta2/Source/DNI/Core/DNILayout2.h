// v2 cavern anchors, Unreal cm. Mirrors docs/CONTRACT_V2.md. Integrator-owned. DNILayout.h is v1 and goes once nothing uses it.
#pragma once

#include "CoreMinimal.h"

namespace DNICavern
{
	inline const FVector PlayerStart(-900.f, 250.f, 0.f);        // feet, facing +X
	inline const FVector Crack(1400.f, -1300.f, 2600.f);         // narrow opening in the roof
	inline const FVector LightPool(300.f, -300.f, 0.f);          // where the shaft meets the floor
	inline const FVector BedCentre(1000.f, -250.f, 0.f);         // v1 bed, unrotated, six planting spots along Y
	inline const FVector Lift(-500.f, -900.f, 0.f);              // produce lift, opens towards +Y
	inline const FVector DripPool(-250.f, 1050.f, 0.f);
	inline const FVector Lookout(1500.f, 1150.f, 320.f);         // ledge with the view over the cavern
	inline const FVector BridgeFrom(1950.f, 300.f, 0.f);
	inline const FVector BridgeTo(2650.f, 300.f, 60.f);          // first expansion ledge starts here
	inline constexpr float ShaftRadius = 60.f;

	inline FVector SunDirection() { return (LightPool - Crack).GetSafeNormal(); }
}
