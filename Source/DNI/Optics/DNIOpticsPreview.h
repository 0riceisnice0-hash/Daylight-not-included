// Beam preview for an optic's ghost while placing: where the light would go if it were built here.
#pragma once

#include "CoreMinimal.h"

class AActor;
class UDNIOpticsSubsystem;

namespace DNIOpticsPreview
{
	/** Draws the predicted beams of the optic Ghost stands for. Called every frame by the solver while BUILDER shows a ghost. */
	void DrawGhost(UDNIOpticsSubsystem* Optics, AActor* Ghost);
}
