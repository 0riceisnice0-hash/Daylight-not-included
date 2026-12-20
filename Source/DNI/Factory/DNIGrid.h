// The one grid everything is built on, and the one map of what stands in each cell. See docs/design/BUILDER.md.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DNIGrid.generated.h"

/** Cells of 100 x 100 cm, levels of 100 cm. Ground is level 0; nothing goes below it. */
namespace DNIGrid
{
	inline constexpr double Cell = 100.0;
	inline constexpr double Level = 100.0;
	inline constexpr int32 MaxLevel = 8;
	/** Top of a belt above the floor of its level. Agreed with FACTORYART and MACHINES. */
	inline constexpr double BeltSurface = 30.0;

	// VALLEY plots (Factory/DNIBuildPlot.h). With none registered (the cave) the base is Z = 0 everywhere and nothing below changes.
	/** GroundLevel: the grid level of this plot's floor. Terraces beside each other share level numbers: a dock 1 m above the yard says 1. */
	DNI_API void AddPlot(const UObject* Owner, const FBox2D& Area, double FloorZ, int32 GroundLevel = 0);
	DNI_API void RemovePlot(const UObject* Owner);
	DNI_API bool HasPlots();
	/** The smallest plot containing this point; false if none. OutBaseZ is the world Z of ITS level 0 (FloorZ - GroundLevel * Level). */
	DNI_API bool PlotAt(double X, double Y, double& OutBaseZ, int32* OutGroundLevel = nullptr);
	/** Grid level of the ground here: the plot's GroundLevel, 0 without one. */
	DNI_API int32 GroundLevelAt(const FIntPoint& Cell);
	/** World Z of grid level 0 under this point: its plot's floor, else the nearest plot's (within 60 m), else 0. */
	DNI_API double BaseZ(double X, double Y);
	/** World Z of the floor of Grid's level. */
	DNI_API double LevelZ(const FIntVector& Grid);
	/** Level containing a world point (the Z of ToGrid). */
	DNI_API int32 LevelOf(const FVector& World);

	/** Cell and level that contain a world point. */
	DNI_API FIntVector ToGrid(const FVector& World);
	/** Centre of the cell, on the floor of its level. */
	DNI_API FVector Floor(const FIntVector& Grid);
	/** Unit step for a rotation: 0 = +X, 1 = +Y, 2 = -X, 3 = -Y. */
	DNI_API FIntPoint Step(int32 Rot);
	/** Nearest of 0..3 for a yaw in degrees. */
	DNI_API int32 RotOf(double YawDeg);
	inline double YawOf(int32 Rot) { return 90.0 * (((Rot % 4) + 4) % 4); }
	inline FIntVector Offset(const FIntVector& Grid, const FIntPoint& Step, int32 Up = 0) { return FIntVector(Grid.X + Step.X, Grid.Y + Step.Y, Grid.Z + Up); }
	inline FIntPoint Flat(const FIntVector& Grid) { return FIntPoint(Grid.X, Grid.Y); }
}

/** How much room a buildable takes, in its own frame: X forward, Y right, Z levels. */
struct FDNIFootprint
{
	FIntVector Size = FIntVector(1, 1, 1);
	/** Its top is a floor others can build on (scaffold, platform). The floor is at the top of its last level. */
	bool bDeck = false;
	/** Hangs in the air at any level; the factory draws supports under it (belts). */
	bool bFloats = false;
	/** Only on the cave floor, never on a deck. */
	bool bGroundOnly = false;
	/** Cells in its own frame that it leaves free (a ramp's upper half lies only over its far cell). Empty = the whole box. */
	TArray<FIntVector> Only;
};

DECLARE_MULTICAST_DELEGATE_ThreeParams(FDNIGridChanged, const FIntVector& /*Cell*/, AActor* /*Actor*/, bool /*bAdded*/);

UCLASS()
class DNI_API UDNIGridSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDNIGridSubsystem* Get(const UObject* WorldContext);

	/**
	 * Every cell a footprint covers when its bottom centre is at Origin and it is turned Rot quarter turns.
	 * The first is the anchor: the back-left cell of the lowest level in the actor's own frame.
	 */
	static TArray<FIntVector> CellsOf(const FDNIFootprint& Footprint, const FVector& Origin, int32 Rot);
	/** Where the bottom centre goes for a footprint whose own-frame back-left bottom cell is Anchor. */
	static FVector OriginFor(const FDNIFootprint& Footprint, const FIntVector& Anchor, int32 Rot);

	AActor* GetAt(const FIntVector& Grid) const { return Cells.FindRef(Grid).Get(); }
	template <class T> T* FindAt(const FIntVector& Grid) const { return Cast<T>(GetAt(Grid)); }

	/** The cave floor may be built on here (inside the farm floor, outside every no-build zone). */
	bool IsBuildableGround(const FIntPoint& Cell) const;
	/** Inside the home zone (or another no-build zone). */
	bool IsNoBuild(const FIntPoint& Cell) const;
	/** Something can stand at this cell and level: buildable ground at level 0, or the top of a deck. */
	bool IsFloor(const FIntVector& Grid) const;
	/** Highest floor at or below Level in this column (0 when only the ground). Used for supports. */
	int32 FloorBelow(const FIntPoint& Cell, int32 Level) const;

	/** The one "may it go here" check. Ignore is left out of the count (for moving or replacing). */
	bool Fits(const FDNIFootprint& Footprint, const FVector& Origin, int32 Rot, const AActor* Ignore, FText& Why) const;

	/** Called by ADNIBuildable. Replaces whatever Actor held before. */
	void Claim(AActor* Actor, const TArray<FIntVector>& InCells);
	void Release(AActor* Actor);

	int32 NumClaimed() const { return Cells.Num(); }

	FDNIGridChanged OnChanged;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	/** After a save is loaded: every buildable hears about its neighbours once, instead of once per neighbour spawned. */
	void AfterLoad(UWorld& World);
	FDelegateHandle AfterLoadHandle;
	void TellNeighbours(const TArray<FIntVector>& Changed, const AActor* Except);

	TMap<FIntVector, TWeakObjectPtr<AActor>> Cells;
	TMap<TObjectKey<AActor>, TArray<FIntVector>> ByActor;
};
