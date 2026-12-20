// ENVART (valley): spruce forest scattered over the real slopes when the map starts. Procedural placement (the brief: "procedural
// work where it helps with repetition and placement"), scanned trees (Poly Haven CC0, /Game/Valley/Env/Trees). Trees go only on the
// landscape, where it is not too steep, below the treeline, and never inside a keep-clear box (town, yard, roads, ridge site).
// Trees do NOT block light beams or the player: they are scenery on slopes nobody farms. Deterministic: same seed, same forest.
#pragma once

#include "GameFramework/Actor.h"
#include "DNIValleyForest.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;

UCLASS()
class DNI_API ADNIValleyForest : public AActor
{
	GENERATED_BODY()

public:
	ADNIValleyForest();

	/** Half-size (cm) of the area to fill, centred on the actor, in X and Y. */
	UPROPERTY(EditAnywhere, Category = "Forest") FVector2D Extent = FVector2D(380000.0, 310000.0);
	/** Mean distance between trees (cm). A jittered grid: no rows. */
	UPROPERTY(EditAnywhere, Category = "Forest", meta = (ClampMin = 300)) float Spacing = 1100.f;
	/** Bare where steeper than this (cliffs, scree). */
	UPROPERTY(EditAnywhere, Category = "Forest") float MaxSlopeDeg = 42.f;
	/** Treeline, world Z (cm). Rjukan's spruce gives out around 850-900 m above sea level (square = 0 = 296.6 m). */
	UPROPERTY(EditAnywhere, Category = "Forest") float TreelineZ = 58000.f;
	/** Thinning band below the treeline (cm). */
	UPROPERTY(EditAnywhere, Category = "Forest") float TreelineFade = 12000.f;
	/** Nothing grows below this Z (the valley floor: town, river flats). */
	UPROPERTY(EditAnywhere, Category = "Forest") float FloorZ = 2500.f;
	/** Kept clear (world-space boxes, Z ignored): town, yards, roads, the ridge site and its view. */
	UPROPERTY(EditAnywhere, Category = "Forest") TArray<FBox> KeepClear;
	/** Actors with this tag are kept clear too (their bounds grown by KeepClearMargin). */
	UPROPERTY(EditAnywhere, Category = "Forest") FName KeepClearTag = TEXT("DNIKeepClear");
	UPROPERTY(EditAnywhere, Category = "Forest") float KeepClearMargin = 1500.f;
	/** Trees are drawn up to this far (cm). Beyond it the snow/rock ground carries the slope. */
	UPROPERTY(EditAnywhere, Category = "Forest") float DrawDistance = 400000.f;
	UPROPERTY(EditAnywhere, Category = "Forest") int32 Seed = 1912;
	/** Tree meshes by name in /Game/Valley/Env/Trees (missing ones are skipped). */
	UPROPERTY(EditAnywhere, Category = "Forest") TArray<FName> TreeMeshes = { TEXT("SM_VT_Fir01c"), TEXT("SM_VT_Fir01c"), TEXT("SM_VT_Fir01b") };
	/** dni.Forest.Density (0..1) thins it on lower settings. */

	UFUNCTION(BlueprintCallable, Category = "Forest") int32 Grow();
	int32 GetCount() const { return Count; }

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Kinds;
	int32 Count = 0;
};
