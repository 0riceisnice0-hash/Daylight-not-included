// VALLEY (FARM): where the build grid exists on real terrain. A plot is a flat-floored box: its actor Z is the floor of grid level 0
// there, PlotExtent is its half size in X/Y (cm, world-aligned). TERRAIN places them on terraces, foundations and the big buildable
// stretches; cells inside one are buildable ground, and grid levels count up from that plot's floor. With no plot in the level
// (the cave maps) the grid works exactly as before: level 0 at Z = 0, buildable ground from DNIHollow.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DNIBuildPlot.generated.h"

class UBoxComponent;

UCLASS()
class DNI_API ADNIBuildPlot : public AActor
{
	GENERATED_BODY()

public:
	ADNIBuildPlot();

	/** Half size in X and Y, cm. Snapped outwards to whole grid cells. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plot") FVector2D PlotExtent = FVector2D(600.0, 600.0);
	/** What the plot is for (Yard, Terrace, Ridge, ...). Only for tools and logs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plot") FName PlotName = TEXT("Yard");

	virtual void PostInitializeComponents() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif

	/** Registers this plot with the grid now (spawned at runtime with a changed extent: call after setting it). */
	void Register();

private:
	UPROPERTY(VisibleAnywhere, Category = "Plot") TObjectPtr<UBoxComponent> Bounds;
};
