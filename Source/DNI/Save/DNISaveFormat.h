// Turning a live level into bytes and back. Used by UDNISaveSubsystem; has no state of its own.
// Format v3 (Beta 2, grid world): see docs/design/SAVEPERF.md.
#pragma once

#include "CoreMinimal.h"

class APawn;
class AActor;
class UWorld;

namespace DNISaveFormat
{
	/** State version this game writes. Beta 1 wrote 1; anything below 3 is an old farm in the old cave. */
	constexpr int32 CurrentVersion = 3;

	/** False, and nothing usable in Out, when the player or the bag is missing: half a farm must never replace a whole one. */
	bool WriteWorld(UWorld& World, APawn* Pawn, TArray<uint8>& Out);
	/** Does it hold the farm, the bag and the player's place? Closing the window wrote files without the last two until Beta 1. */
	bool IsComplete(const TArray<uint8>& In);
	/** Expects a freshly opened level. Puts back what it can and logs the rest; false only if the data makes no sense at all. */
	bool ReadWorld(UWorld& World, APawn* Pawn, const TArray<uint8>& In);

	/** The version number at the front of a state block, or 0 if it is empty. */
	int32 PeekVersion(const TArray<uint8>& In);
	/** True for a state block from before the grid world (Beta 1). It cannot be loaded; offer "New farm". */
	inline bool IsOldFarm(int32 Version) { return Version > 0 && Version < CurrentVersion; }
	/** True for a block written by a newer game than this one. */
	inline bool IsNewerFarm(int32 Version) { return Version > CurrentVersion; }

	// ---- For IDNISaveable::SaveState implementations (all of them run after every actor exists) ----

	/**
	 * A stable number for a player-built actor, to store instead of a pointer (a cable's two pylons, a harvester's belt).
	 * Valid only while SaveState runs, when saving and when loading; -1 for null or for an actor that is not saved.
	 * Always write it with ActorToRef and read it back with RefToActor:
	 *     int32 Ref = DNISaveFormat::ActorToRef(Target.Get());  Ar << Ref;     // saving
	 *     Ar << Ref;  Target = DNISaveFormat::RefToActor(Ref);                  // loading
	 */
	int32 ActorToRef(const AActor* Actor);
	AActor* RefToActor(int32 Ref);

	/** Where a transform sits on the grid: cells of 100 cm and levels of 100 cm, rotation in quarter turns. */
	struct FGridPlace
	{
		FIntVector Cell = FIntVector::ZeroValue;      // X, Y = cell, Z = level
		int32 Quarter = 0;                            // 0..3
		bool bSquare = true;                          // rotation is a multiple of 90 degrees
	};
	FGridPlace GridPlaceOf(const FTransform& Transform);

	/**
	 * True while ReadWorld is spawning and loading. During it, BUILDER (grid neighbour notifications, belt connections),
	 * OPTICS (RequestSolve) and MACHINES (power links) should only mark themselves dirty and skip real work;
	 * OnAfterRead then fires once and each rebuilds once.
	 */
	bool IsLoading();

	/** Fired once ReadWorld has put everything back and before the player is placed. BUILDER rebuilds its occupancy and connections here. */
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnAfterRead, UWorld&);
	FOnAfterRead& OnAfterRead();

	/** Write, read it all back into this world, write again and compare. Report is plain text; true when there were 0 differences. */
	bool RoundTrip(UWorld& World, APawn* Pawn, FString& Report);
	/** Everything that would be saved right now, one line per class, and everything buildable-looking that would not be. */
	void Coverage(UWorld& World, FString& Report);
}
