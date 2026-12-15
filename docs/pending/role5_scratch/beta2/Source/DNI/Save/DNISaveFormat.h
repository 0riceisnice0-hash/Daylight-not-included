// Turning a live level into bytes and back. Used by UDNISaveSubsystem; has no state of its own.
#pragma once

#include "CoreMinimal.h"

class APawn;

namespace DNISaveFormat
{
	void WriteWorld(UWorld& World, APawn* Pawn, TArray<uint8>& Out);
	/** Expects a freshly opened level. Puts back what it can and logs the rest; false only if the data makes no sense at all. */
	bool ReadWorld(UWorld& World, APawn* Pawn, const TArray<uint8>& In);
}
