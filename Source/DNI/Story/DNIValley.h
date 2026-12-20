// VALLEY (FARM, 20 Dec 2026): what the valley map needs from the farm side, and the switch that keeps the cave's route out of it.
// - DNIValley::IsValley(World): a map whose name contains "Valley", or any map run with -DNIValley.
// - ADNIValleyMarker: TERRAIN places these in /Game/Maps/Valley (Kind = Yard | Beds | Market | Water | Ridge). Missing ones get a
//   default near the PlayerStart, so the loop also runs on a bare test map.
// - UDNIValleyFarm: on a valley map makes sure there is a build plot for the yard, a sell chute at the market, a water trough, and
//   on a NEW farm puts down the starter plot (4 empty beds). Retired here (code kept for the cave/archive): the cave tutorial and
//   its green boxes, the produce lift and lift shop, charity seeds, the cave story/orders (valley_story.json replaces story.json).
#pragma once

#include "CoreMinimal.h"
#include "Crops/DNIDripPool.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "DNIValley.generated.h"

class UArrowComponent;
class UStaticMeshComponent;

namespace DNIValley
{
	/** For code with no world at hand (story data, saves): -DNIValley, or the level New game opens (-DNIMap= or the default map) is a Valley map. */
	DNI_API bool IsValleyRun();
	/** This world is the valley. */
	DNI_API bool IsValley(const UObject* WorldContext);

	/** Milestone: the starter plot was put down (so a loaded farm never gets a second one). Saved: never rename. */
	inline const FName StarterPlot(TEXT("ValleyStarterPlot"));

	inline const FName Yard(TEXT("Yard"));
	inline const FName Beds(TEXT("Beds"));
	inline const FName Market(TEXT("Market"));
	inline const FName Water(TEXT("Water"));
	inline const FName Ridge(TEXT("Ridge"));

	/** Starter plot: a row of three beds (the three seeds of the starting kit; a harvester beside the middle one reaches all three). */
	inline constexpr int32 StarterBeds = 3;
}

/** A named spot in the valley map. Its location is the spot on the ground; its yaw is the way the thing there faces. */
UCLASS()
class DNI_API ADNIValleyMarker : public AActor
{
	GENERATED_BODY()

public:
	ADNIValleyMarker();

	/** Yard (centre of the starter build plot), Beds (back-left corner cell of the starter beds), Market (the sell chute), Water (trough), Ridge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Valley") FName Kind = DNIValley::Yard;
	/** Yard only: half size of the build plot made there, cm (unless the map has its own ADNIBuildPlots). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Valley") FVector2D PlotExtent = FVector2D(1200.0, 900.0);
	/** Market only: the sell chute stands on a loading dock this many levels (metres) above the yard, so the belt goes flat, up a ramp,
	 *  flat, into it. 0 = chute on the yard floor. If a plot with GroundLevel > 0 is already under the marker, it is used as the dock.
	 *  The marker's yaw is the way a belt travels INTO the chute (from the yard side). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Valley") int32 DockLevel = 1;

	static ADNIValleyMarker* Find(const UObject* WorldContext, FName Kind);

private:
	UPROPERTY(VisibleAnywhere, Category = "Valley") TObjectPtr<UArrowComponent> Arrow;
};

/** Where the can is filled in the valley: a plank trough by the beds. Stand-in look (FARM); ENVART may dress it. */
UCLASS()
class ADNIWaterTrough : public ADNIDripPool
{
	GENERATED_BODY()

public:
	ADNIWaterTrough();

private:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Tub;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Surface;
};

UCLASS()
class DNI_API UDNIValleyFarm : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDNIValleyFarm* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override { return Type == EWorldType::Game || Type == EWorldType::PIE; }
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	bool IsActive() const { return bActive; }
	/** Where things go (world space, on the ground). Valid once active. */
	FTransform GetSpot(FName Kind) const { return Spots.FindRef(Kind); }
	/** The chute's cell (its level is the dock's). */
	FIntVector GetMarketCell() const { return MarketCell; }
	/** Grid cells of the starter beds. */
	const TArray<FIntPoint>& GetStarterCells() const { return StarterCells; }

	/** Turns the valley farm on in this world even if it is not a valley map (console dni.Valley.Setup, tests). */
	void Activate();
	/** Puts the starter plot down now if this farm has none yet. */
	void PlaceStarterPlot();
	FString Describe() const;

private:
	static bool IsValleyRun_Or_Map(const UWorld& World);
	void FindSpots();
	void OnGameStarted();

	bool bActive = false;
	TMap<FName, FTransform> Spots;
	TArray<FIntPoint> StarterCells;
	FIntVector MarketCell = FIntVector::ZeroValue;
	FDelegateHandle StartedHandle;
};
