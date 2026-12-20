#include "Factory/DNIBuildPlot.h"

#include "Components/BoxComponent.h"
#include "Factory/DNIGrid.h"

ADNIBuildPlot::ADNIBuildPlot()
{
	PrimaryActorTick.bCanEverTick = false;
	Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("Bounds"));
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bounds->SetHiddenInGame(true);
	Bounds->SetBoxExtent(FVector(PlotExtent.X, PlotExtent.Y, 50.0));
	Bounds->ShapeColor = FColor(90, 200, 120);
	RootComponent = Bounds;
}

void ADNIBuildPlot::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	if (GetWorld() && GetWorld()->IsGameWorld())
	{
		Register();
	}
}

void ADNIBuildPlot::Register()
{
	Bounds->SetBoxExtent(FVector(PlotExtent.X, PlotExtent.Y, 50.0));
	const FVector At = GetActorLocation();
	// Whole cells only, so a cell is either in the plot or not.
	const double MinX = FMath::FloorToDouble((At.X - PlotExtent.X) / DNIGrid::Cell) * DNIGrid::Cell;
	const double MinY = FMath::FloorToDouble((At.Y - PlotExtent.Y) / DNIGrid::Cell) * DNIGrid::Cell;
	const double MaxX = FMath::CeilToDouble((At.X + PlotExtent.X) / DNIGrid::Cell) * DNIGrid::Cell;
	const double MaxY = FMath::CeilToDouble((At.Y + PlotExtent.Y) / DNIGrid::Cell) * DNIGrid::Cell;
	DNIGrid::AddPlot(this, FBox2D(FVector2D(MinX, MinY), FVector2D(MaxX, MaxY)), At.Z);
}

void ADNIBuildPlot::EndPlay(const EEndPlayReason::Type Reason)
{
	DNIGrid::RemovePlot(this);
	Super::EndPlay(Reason);
}

#if WITH_EDITOR
void ADNIBuildPlot::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);
	Bounds->SetBoxExtent(FVector(PlotExtent.X, PlotExtent.Y, 50.0));
}
#endif
