// Beam preview for an optic's ghost while placing: where the light would go if it were built here.
#pragma once

#include "CoreMinimal.h"

class AActor;
class UDNIOpticsSubsystem;

struct FDNILightAtColumn
{
	/** Head height above Floor that catches the most light, cm. */
	float Height = 0.f;
	/** Power that height catches (1.0 = the whole source beam), and its power-weighted direction. */
	float Power = 0.f;
	FVector Direction = FVector::ZeroVector;
};

namespace DNIOpticsPreview
{
	/** Optic apertures: a ray within this of the head is caught. */
	inline constexpr double Aperture = 46.0;

	/**
	 * Light in the last solve crossing the upright column above Floor between MinHeight and MaxHeight:
	 * the head height that catches the most power (ties go to the one nearest Preferred). Ignores rays Ignore emitted.
	 * False when no light passes within the aperture of the column.
	 */
	bool FindLightAtColumn(const UDNIOpticsSubsystem* Optics, const FVector& Floor, float MinHeight, float MaxHeight, float Preferred,
		const AActor* Ignore, FDNILightAtColumn& Out);

	/** Draws the predicted beams of the optic Ghost stands for. Called every frame by the solver while BUILDER shows a ghost. */
	void DrawGhost(UDNIOpticsSubsystem* Optics, AActor* Ghost);
}
