// Scene anchor points in Unreal centimetres. Mirrors docs/CONTRACT.md and tools/layout.json. Integrator-owned.
#pragma once

#include "CoreMinimal.h"

namespace DNILayout
{
	inline const FVector PlayerStart(-560.f, 40.f, 0.f);   // feet, facing +X
	inline const FVector MirrorPivot(-150.f, -180.f, 150.f);
	inline const FVector OpeningCentre(600.f, -380.f, 560.f);
	inline const FVector BedCentre(250.f, 80.f, 0.f);
	inline constexpr float SoilHeight = 45.f;
	inline constexpr int32 PlantCount = 6;
	inline constexpr float PlantSpacing = 55.f;            // along Y, centred on BedCentre
	inline constexpr float SunBeamRadius = 34.f;
	inline constexpr float MirrorHalfWidth = 55.f;
	inline constexpr float MirrorHalfHeight = 45.f;

	/** Direction sunlight travels: in through the opening, down to the mirror. */
	inline FVector SunDirection() { return (MirrorPivot - OpeningCentre).GetSafeNormal(); }
}
