// Stress farm and save checks (SAVEPERF). Development builds only; nothing here ships.
#pragma once

#include "CoreMinimal.h"

class UWorld;
class AActor;

namespace DNISaveTest
{
	struct FStressCounts
	{
		int32 Belts = 0, BeltItems = 0, Beds = 0, Harvesters = 0, Optics = 0, Other = 0;
		/** Where the parts are (world), for cameras. */
		FVector BeltCentre = FVector::ZeroVector, BedCentre = FVector::ZeroVector, HarvestCentre = FVector::ZeroVector, OpticCentre = FVector::ZeroVector;
		TArray<AActor*> Made;
	};

	/**
	 * Fills an area with a big factory: belts carrying items, beds, harvesters, mirrors and so on.
	 * Scale 1 = the target farm (1000+ belts, 300 beds, 40 harvesters, 30 optics); everything is saved like a real build.
	 * Corner is the south-west corner on the floor. Classes that do not exist yet are skipped and named in the log.
	 */
	DNI_API FStressCounts SpawnStressFarm(UWorld& World, const FVector& Corner, float Scale = 1.f);

	/** An exact farm: BeltLines lines of BeltRun belts, Beds beds (two in three planted), Harvesters (each with its belt and 7 beds), Optics mirrors/splitters. */
	struct FStressSpec { int32 BeltLines = 0, BeltRun = 0, Beds = 0, Harvesters = 0, Optics = 0; };
	DNI_API FStressCounts SpawnFarm(UWorld& World, const FVector& Corner, const FStressSpec& Spec);
}
