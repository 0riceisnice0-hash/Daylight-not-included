// The one place OPTICS reads world anchors from. WORLD owns the numbers (Core/DNILayout3.h, namespace DNIHollow).
#pragma once

#include "CoreMinimal.h"
#include "Core/DNILayout3.h"

namespace DNIOpticsLayout
{
	/** Glass centre of the Perfect Mirror: the source of all light. */
	inline FVector SourceOrigin() { return DNIHollow::PerfectMirror; }
	/** Where the source beam's axis meets the floor. */
	inline FVector SourceAim() { return DNIHollow::SunspotCentre; }
	inline FVector SourceDirection() { return (SourceAim() - SourceOrigin()).GetSafeNormal(); }
	inline float SourceRadius() { return DNIHollow::BeamRadius; }
	/** Light travels this far from the mirror before it is inside the cave and starts to fade. */
	inline float FreeLength() { return static_cast<float>((DNIHollow::SlopePortal - DNIHollow::PerfectMirror) | SourceDirection()); }
	inline FVector Sunspot() { return DNIHollow::SunspotCentre; }

	/** Grid: same as BUILDER's (100 cm cells and levels, origin at world zero). */
	inline constexpr double Cell = 100.0;
	inline FIntPoint CellOf(const FVector& P) { return FIntPoint(FMath::FloorToInt32(P.X / Cell), FMath::FloorToInt32(P.Y / Cell)); }
	/** Level of a surface point: a bed top at z 30 is level 0, a scaffold deck at z 100 is level 1. */
	inline int32 LevelOf(double Z) { return FMath::FloorToInt32((Z + 2.0) / Cell); }
	inline FVector CellCentre(const FIntPoint& C, double Z = 0.0) { return FVector((C.X + 0.5) * Cell, (C.Y + 0.5) * Cell, Z); }
}
