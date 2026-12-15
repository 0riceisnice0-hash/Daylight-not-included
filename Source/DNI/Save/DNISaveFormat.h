// Turning a live level into bytes and back. Used by UDNISaveSubsystem; has no state of its own.
#pragma once

#include "CoreMinimal.h"

class APawn;

namespace DNISaveFormat
{
	/** False, and nothing usable in Out, when the player or the bag is missing: half a farm must never replace a whole one. */
	bool WriteWorld(UWorld& World, APawn* Pawn, TArray<uint8>& Out);
	/** Does it hold the farm, the bag and the player's place? Closing the window wrote files without the last two until Beta 1. */
	bool IsComplete(const TArray<uint8>& In);
	/** Expects a freshly opened level. Puts back what it can and logs the rest; false only if the data makes no sense at all. */
	bool ReadWorld(UWorld& World, APawn* Pawn, const TArray<uint8>& In);
}
