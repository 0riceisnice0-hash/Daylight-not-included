#include "Factory/DNIGrid.h"

#include "Save/DNISaveFormat.h"
#include "Factory/DNIFactorySubsystem.h"

#include "Core/DNILayout3.h"
#include "Engine/World.h"
#include "Factory/DNIBuildable.h"
#include "GameFramework/Pawn.h"

#define LOCTEXT_NAMESPACE "DNIGrid"

namespace DNIGrid
{
	namespace
	{
		struct FPlot
		{
			const UObject* Owner = nullptr;
			FBox2D Area;
			double BaseZ = 0.0;
			int32 GroundLevel = 0;
		};
		/** Game thread only. A handful of plots, so a linear scan. */
		TArray<FPlot>& Plots()
		{
			static TArray<FPlot> List;
			return List;
		}
	}

	void AddPlot(const UObject* Owner, const FBox2D& Area, double FloorZ, int32 GroundLevel)
	{
		RemovePlot(Owner);
		Plots().Add({ Owner, Area, FloorZ - GroundLevel * Level, GroundLevel });
	}

	void RemovePlot(const UObject* Owner)
	{
		Plots().RemoveAll([Owner](const FPlot& P) { return P.Owner == Owner; });
	}

	bool HasPlots()
	{
		return Plots().Num() > 0;
	}

	bool PlotAt(double X, double Y, double& OutBaseZ, int32* OutGroundLevel)
	{
		const FPlot* Best = nullptr;
		for (const FPlot& P : Plots())
		{
			if (X >= P.Area.Min.X && X < P.Area.Max.X && Y >= P.Area.Min.Y && Y < P.Area.Max.Y && (!Best || P.Area.GetArea() < Best->Area.GetArea()))
			{
				Best = &P;      // a dock inside a yard wins over the yard
			}
		}
		if (!Best)
		{
			return false;
		}
		OutBaseZ = Best->BaseZ;
		if (OutGroundLevel)
		{
			*OutGroundLevel = Best->GroundLevel;
		}
		return true;
	}

	int32 GroundLevelAt(const FIntPoint& Cell)
	{
		double Z = 0.0;
		int32 Ground = 0;
		return PlotAt((Cell.X + 0.5) * DNIGrid::Cell, (Cell.Y + 0.5) * DNIGrid::Cell, Z, &Ground) ? Ground : 0;
	}

	double BaseZ(double X, double Y)
	{
		if (Plots().IsEmpty())
		{
			return 0.0;
		}
		double Z = 0.0;
		if (PlotAt(X, Y, Z))
		{
			return Z;
		}
		// Belts and decks that hang over the edge of a plot keep counting from the nearest one.
		double Best = 6000.0 * 6000.0;
		for (const FPlot& P : Plots())
		{
			const double D = P.Area.ComputeSquaredDistanceToPoint(FVector2D(X, Y));
			if (D < Best)
			{
				Best = D;
				Z = P.BaseZ;
			}
		}
		return Z;
	}

	double LevelZ(const FIntVector& Grid)
	{
		return BaseZ((Grid.X + 0.5) * Cell, (Grid.Y + 0.5) * Cell) + Grid.Z * Level;
	}

	int32 LevelOf(const FVector& World)
	{
		const double CX = (FMath::FloorToDouble(World.X / Cell) + 0.5) * Cell;
		const double CY = (FMath::FloorToDouble(World.Y / Cell) + 0.5) * Cell;
		return FMath::FloorToInt32((World.Z - BaseZ(CX, CY) + 1.0) / Level);
	}

	FIntVector ToGrid(const FVector& World)
	{
		return FIntVector(FMath::FloorToInt32(World.X / Cell), FMath::FloorToInt32(World.Y / Cell), LevelOf(World));
	}

	FVector Floor(const FIntVector& Grid)
	{
		return FVector((Grid.X + 0.5) * Cell, (Grid.Y + 0.5) * Cell, LevelZ(Grid));
	}

	FIntPoint Step(int32 Rot)
	{
		switch (((Rot % 4) + 4) % 4)
		{
		case 0: return FIntPoint(1, 0);
		case 1: return FIntPoint(0, 1);
		case 2: return FIntPoint(-1, 0);
		default: return FIntPoint(0, -1);
		}
	}

	int32 RotOf(double YawDeg)
	{
		return ((FMath::RoundToInt32(YawDeg / 90.0) % 4) + 4) % 4;
	}
}

// ---------------------------------------------------------------- the layout. The one place that reads WORLD's zones.

namespace
{
	bool InRect(const DNIHollow::FRect2& R, double X, double Y)
	{
		return X >= R.MinX && X < R.MaxX && Y >= R.MinY && Y < R.MaxY;
	}

	FVector2D CentreOf(const FIntPoint& Cell)
	{
		return FVector2D((Cell.X + 0.5) * DNIGrid::Cell, (Cell.Y + 0.5) * DNIGrid::Cell);
	}
}

bool UDNIGridSubsystem::IsNoBuild(const FIntPoint& Cell) const
{
	const FVector2D At = CentreOf(Cell);
	return !DNIGrid::HasPlots() && InRect(DNIHollow::HomeZone, At.X, At.Y);
}

bool UDNIGridSubsystem::IsBuildableGround(const FIntPoint& Cell) const
{
	const FVector2D At = CentreOf(Cell);
	double FloorZ = 0.0;
	// VALLEY: plots are the buildable ground (terraces, foundations, yards). The cave: WORLD's layout.
	return DNIGrid::HasPlots() ? DNIGrid::PlotAt(At.X, At.Y, FloorZ) : DNIHollow::IsBuildableXY(At.X, At.Y);
}

// ----------------------------------------------------------------

UDNIGridSubsystem* UDNIGridSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDNIGridSubsystem>() : nullptr;
}

void UDNIGridSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	AfterLoadHandle = DNISaveFormat::OnAfterRead().AddUObject(this, &UDNIGridSubsystem::AfterLoad);
}

void UDNIGridSubsystem::AfterLoad(UWorld& World)
{
	if (&World != GetWorld())
	{
		return;
	}
	TSet<ADNIBuildable*> All;
	for (const TPair<FIntVector, TWeakObjectPtr<AActor>>& Entry : Cells)
	{
		if (ADNIBuildable* Built = Cast<ADNIBuildable>(Entry.Value.Get()))
		{
			All.Add(Built);
		}
	}
	for (ADNIBuildable* Built : All)
	{
		Built->OnNeighbourChanged();
	}
	if (UDNIFactorySubsystem* Factory = World.GetSubsystem<UDNIFactorySubsystem>())
	{
		Factory->MarkDirty();
	}
}

void UDNIGridSubsystem::Deinitialize()
{
	DNISaveFormat::OnAfterRead().Remove(AfterLoadHandle);
	Cells.Reset();
	ByActor.Reset();
	Super::Deinitialize();
}

TArray<FIntVector> UDNIGridSubsystem::CellsOf(const FDNIFootprint& Footprint, const FVector& Origin, int32 Rot)
{
	// Own frame: cell (i, j, k) has its centre at ((i + 0.5) - SizeX/2, (j + 0.5) - SizeY/2) cells from the origin.
	const FIntPoint Forward = DNIGrid::Step(Rot);
	const FIntPoint Right = DNIGrid::Step(Rot + 1);
	const FIntVector& Size = Footprint.Size;
	const int32 BaseLevel = DNIGrid::LevelOf(Origin);
	TArray<FIntVector> Out;
	const auto Add = [&](int32 I, int32 J, int32 K)
	{
		const double LocalX = (I + 0.5 - Size.X * 0.5) * DNIGrid::Cell;
		const double LocalY = (J + 0.5 - Size.Y * 0.5) * DNIGrid::Cell;
		const double WorldX = Origin.X + Forward.X * LocalX + Right.X * LocalY;
		const double WorldY = Origin.Y + Forward.Y * LocalX + Right.Y * LocalY;
		Out.Add(FIntVector(FMath::FloorToInt32(WorldX / DNIGrid::Cell), FMath::FloorToInt32(WorldY / DNIGrid::Cell), BaseLevel + K));
	};
	if (Footprint.Only.Num() > 0)
	{
		for (const FIntVector& Own : Footprint.Only)
		{
			Add(Own.X, Own.Y, Own.Z);
		}
		return Out;
	}
	for (int32 K = 0; K < FMath::Max(1, Size.Z); ++K)
	{
		for (int32 I = 0; I < FMath::Max(1, Size.X); ++I)
		{
			for (int32 J = 0; J < FMath::Max(1, Size.Y); ++J)
			{
				Add(I, J, K);
			}
		}
	}
	return Out;
}

FVector UDNIGridSubsystem::OriginFor(const FDNIFootprint& Footprint, const FIntVector& Anchor, int32 Rot)
{
	const FIntPoint Forward = DNIGrid::Step(Rot);
	const FIntPoint Right = DNIGrid::Step(Rot + 1);
	// The anchor cell's centre sits at (0.5 - SizeX/2, 0.5 - SizeY/2) cells from the origin in the own frame.
	const double LocalX = (0.5 - Footprint.Size.X * 0.5) * DNIGrid::Cell;
	const double LocalY = (0.5 - Footprint.Size.Y * 0.5) * DNIGrid::Cell;
	const FVector Centre = DNIGrid::Floor(Anchor);
	return FVector(Centre.X - Forward.X * LocalX - Right.X * LocalY, Centre.Y - Forward.Y * LocalX - Right.Y * LocalY, Centre.Z);
}

bool UDNIGridSubsystem::IsFloor(const FIntVector& Grid) const
{
	if (Grid.Z < 0 || Grid.Z > DNIGrid::MaxLevel)
	{
		return false;
	}
	const int32 Ground = DNIGrid::GroundLevelAt(DNIGrid::Flat(Grid));
	if (Grid.Z == Ground)
	{
		return IsBuildableGround(DNIGrid::Flat(Grid));
	}
	if (Grid.Z < Ground)
	{
		return false;      // inside a dock or terrace
	}
	const ADNIBuildable* Below = FindAt<ADNIBuildable>(Grid - FIntVector(0, 0, 1));
	return Below && Below->GetFootprint().bDeck && Below->GetTopLevel() == Grid.Z;
}

int32 UDNIGridSubsystem::FloorBelow(const FIntPoint& Cell, int32 Level) const
{
	for (int32 Z = FMath::Min(Level, DNIGrid::MaxLevel); Z > 0; --Z)
	{
		if (IsFloor(FIntVector(Cell.X, Cell.Y, Z)))
		{
			return Z;
		}
	}
	return 0;
}

bool UDNIGridSubsystem::Fits(const FDNIFootprint& Footprint, const FVector& Origin, int32 Rot, const AActor* Ignore, FText& Why) const
{
	const TArray<FIntVector> Want = CellsOf(Footprint, Origin, Rot);
	const int32 Base = DNIGrid::LevelOf(Origin);
	if (Base < 0)
	{
		Why = LOCTEXT("Below", "Nothing goes below the floor");
		return false;
	}
	for (const FIntVector& Grid : Want)
	{
		if (Grid.Z > DNIGrid::MaxLevel)
		{
			Why = LOCTEXT("High", "Too high");
			return false;
		}
		const FIntPoint Flat = DNIGrid::Flat(Grid);
		if (IsNoBuild(Flat))
		{
			Why = LOCTEXT("Home", "Home is no place for building");
			return false;
		}
		if (!IsBuildableGround(Flat))
		{
			Why = LOCTEXT("Ground", "You can only build on the farm floor");
			return false;
		}
		if (Grid.Z < DNIGrid::GroundLevelAt(Flat))
		{
			Why = LOCTEXT("Inside", "That is inside the ground");
			return false;
		}
		const AActor* There = GetAt(Grid);
		if (There && There != Ignore)
		{
			Why = LOCTEXT("Taken", "Something is already there");
			return false;
		}
	}
	// What it stands on: each cell of its bottom level needs a floor, unless it floats (belts get supports).
	if (!Footprint.bFloats)
	{
		for (const FIntVector& Grid : Want)
		{
			if (Grid.Z != Base)
			{
				continue;
			}
			if (Footprint.bGroundOnly && Base > DNIGrid::GroundLevelAt(DNIGrid::Flat(Grid)))
			{
				Why = LOCTEXT("GroundOnly", "This goes on the cave floor");
				return false;
			}
			if (!IsFloor(Grid))
			{
				Why = Base > 0 ? LOCTEXT("NoDeck", "Needs a scaffold or platform under it") : LOCTEXT("Ground", "You can only build on the farm floor");
				return false;
			}
		}
	}
	return true;
}

void UDNIGridSubsystem::Claim(AActor* Actor, const TArray<FIntVector>& InCells)
{
	if (!Actor)
	{
		return;
	}
	Release(Actor);
	TArray<FIntVector>& Mine = ByActor.FindOrAdd(Actor);
	for (const FIntVector& Grid : InCells)
	{
		TWeakObjectPtr<AActor>& Slot = Cells.FindOrAdd(Grid);
		if (Slot.IsValid() && Slot.Get() != Actor)
		{
			UE_LOG(LogTemp, Warning, TEXT("Grid: %s and %s both claim %s"), *Slot->GetName(), *Actor->GetName(), *Grid.ToString());
			continue;
		}
		Slot = Actor;
		Mine.Add(Grid);
	}
	for (const FIntVector& Grid : Mine)
	{
		OnChanged.Broadcast(Grid, Actor, true);
	}
	TellNeighbours(Mine, Actor);
}

void UDNIGridSubsystem::Release(AActor* Actor)
{
	TArray<FIntVector> Mine;
	if (!ByActor.RemoveAndCopyValue(Actor, Mine))
	{
		return;
	}
	for (const FIntVector& Grid : Mine)
	{
		if (Cells.FindRef(Grid).Get() == Actor || !Cells.FindRef(Grid).IsValid())
		{
			Cells.Remove(Grid);
		}
	}
	for (const FIntVector& Grid : Mine)
	{
		OnChanged.Broadcast(Grid, Actor, false);
	}
	TellNeighbours(Mine, Actor);
}

void UDNIGridSubsystem::TellNeighbours(const TArray<FIntVector>& Changed, const AActor* Except)
{
	if (DNISaveFormat::IsLoading())
	{
		return;      // AfterLoad tells everyone once
	}
	TSet<ADNIBuildable*> Told;
	for (const FIntVector& Grid : Changed)
	{
		for (const FIntVector& Side : { FIntVector(1, 0, 0), FIntVector(-1, 0, 0), FIntVector(0, 1, 0), FIntVector(0, -1, 0), FIntVector(0, 0, 1), FIntVector(0, 0, -1) })
		{
			ADNIBuildable* Next = FindAt<ADNIBuildable>(Grid + Side);
			if (Next && Next != Except && !Told.Contains(Next))
			{
				Told.Add(Next);
			}
		}
	}
	for (ADNIBuildable* Next : Told)
	{
		Next->OnNeighbourChanged();
	}
}

#undef LOCTEXT_NAMESPACE
