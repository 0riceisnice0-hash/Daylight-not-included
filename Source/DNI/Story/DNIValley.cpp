#include "Story/DNIValley.h"

#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DNIGame.h"
#include "Crops/DNICropBed.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIBuildPlot.h"
#include "Factory/DNIGrid.h"
#include "Factory/DNISellChute.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerStart.h"
#include "GameMapsSettings.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Save/DNISaveSubsystem.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogDNIValley, Log, All);

// ---------------------------------------------------------------- the switch

bool DNIValley::IsValleyRun()
{
	static const bool bValley = []
	{
		const TCHAR* Line = FCommandLine::Get();
		if (FParse::Param(Line, TEXT("DNIValley")))
		{
			return true;
		}
		FString Map;
		if (FParse::Value(Line, TEXT("DNIMap="), Map) && !Map.IsEmpty())
		{
			return Map.Contains(TEXT("Valley"));
		}
		// The map given as the first word ("DaylightNotIncluded.exe /Game/Maps/Valley ...").
		FString First;
		const TCHAR* Stream = Line;
		if (FParse::Token(Stream, First, false) && !First.StartsWith(TEXT("-")) && First.Contains(TEXT("Valley")))
		{
			return true;
		}
		return UGameMapsSettings::GetGameDefaultMap().Contains(TEXT("Valley"));
	}();
	return bValley;
}

bool DNIValley::IsValley(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return IsValleyRun();
	}
	if (const UDNIValleyFarm* Farm = World->GetSubsystem<UDNIValleyFarm>(); Farm && Farm->IsActive())
	{
		return true;
	}
	return IsValleyRun() || World->GetMapName().Contains(TEXT("Valley"));
}

// ---------------------------------------------------------------- marker

ADNIValleyMarker::ADNIValleyMarker()
{
	PrimaryActorTick.bCanEverTick = false;
	Arrow = CreateDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	Arrow->ArrowSize = 4.f;
	Arrow->SetHiddenInGame(true);
	RootComponent = Arrow;
}

ADNIValleyMarker* ADNIValleyMarker::Find(const UObject* WorldContext, FName Kind)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ADNIValleyMarker> It(World); It; ++It)
	{
		if (It->Kind == Kind)
		{
			return *It;
		}
	}
	return nullptr;
}

// ---------------------------------------------------------------- trough

ADNIWaterTrough::ADNIWaterTrough()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	// Stand-in planks and water until ENVART dresses it: a 160 x 60 x 55 cm trough on the ground at the actor's feet.
	Tub = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Tub"));
	Tub->SetupAttachment(RootComponent);
	Tub->SetStaticMesh(Cube.Object);
	Tub->SetRelativeLocation(FVector(0.0, 0.0, -70.0 + 27.5));
	Tub->SetRelativeScale3D(FVector(1.6, 0.6, 0.55));
	Tub->SetCollisionProfileName(TEXT("BlockAll"));
	Surface = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Surface"));
	Surface->SetupAttachment(RootComponent);
	Surface->SetStaticMesh(Plane.Object);
	Surface->SetRelativeLocation(FVector(0.0, 0.0, -70.0 + 56.0));
	Surface->SetRelativeScale3D(FVector(1.5, 0.5, 1.0));
	Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

// ---------------------------------------------------------------- the valley farm

UDNIValleyFarm* UDNIValleyFarm::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDNIValleyFarm>() : nullptr;
}

void UDNIValleyFarm::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (IsValleyRun_Or_Map(InWorld))
	{
		Activate();
	}
}

void UDNIValleyFarm::Deinitialize()
{
	if (UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(GetWorld()))
	{
		Save->OnGameStarted.Remove(StartedHandle);
	}
	Super::Deinitialize();
}

namespace
{
	double GroundZ(UWorld& World, const FVector& At, double Fallback)
	{
		FHitResult Hit;
		FCollisionQueryParams Params(TEXT("DNIValleyGround"), false);
		const FVector From(At.X, At.Y, At.Z + 3000.0);
		const FVector To(At.X, At.Y, At.Z - 3000.0);
		// Terrain and buildings, not pawns or our own trigger boxes.
		if (World.LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			return Hit.ImpactPoint.Z;
		}
		return Fallback;
	}

	template <class T> T* SpawnAt(UWorld& World, const FTransform& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World.SpawnActor<T>(T::StaticClass(), Where, Params);
	}
}

bool UDNIValleyFarm::IsValleyRun_Or_Map(const UWorld& World)
{
	return DNIValley::IsValleyRun() || World.GetMapName().Contains(TEXT("Valley"));
}

void UDNIValleyFarm::Activate()
{
	UWorld* World = GetWorld();
	if (bActive || !World)
	{
		return;
	}
	bActive = true;
	FindSpots();

	// The yard's build plot, unless TERRAIN put plots in the map.
	bool bHasPlot = false;
	for (TActorIterator<ADNIBuildPlot> It(World); It; ++It)
	{
		bHasPlot = true;
	}
	if (!bHasPlot)
	{
		const ADNIValleyMarker* YardMarker = ADNIValleyMarker::Find(World, DNIValley::Yard);
		if (ADNIBuildPlot* Plot = SpawnAt<ADNIBuildPlot>(*World, FTransform(GetSpot(DNIValley::Yard).GetLocation())))
		{
			Plot->PlotExtent = YardMarker ? YardMarker->PlotExtent : FVector2D(1200.0, 900.0);
			Plot->Register();
		}
	}

	// The market's sell chute, on a whole cell facing a quarter turn.
	if (!ADNISellChute::Get(World))
	{
		const FTransform Market = GetSpot(DNIValley::Market);
		const FIntVector Cell = DNIGrid::ToGrid(Market.GetLocation() + FVector(0.0, 0.0, 5.0));
		const double Yaw = DNIGrid::YawOf(DNIGrid::RotOf(Market.Rotator().Yaw));
		SpawnAt<ADNISellChute>(*World, FTransform(FRotator(0.0, Yaw, 0.0), DNIGrid::Floor(FIntVector(Cell.X, Cell.Y, 0))));
	}

	// Somewhere to fill the can.
	{
		const FTransform Water = GetSpot(DNIValley::Water);
		SpawnAt<ADNIWaterTrough>(*World, FTransform(Water.GetRotation(), Water.GetLocation() + FVector(0.0, 0.0, 70.0)));
	}

	// Starter beds go down when a NEW farm starts (a loaded one brings its own beds back).
	if (UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(World))
	{
		StartedHandle = Save->OnGameStarted.AddUObject(this, &UDNIValleyFarm::OnGameStarted);
		if (Save->IsPlaying())
		{
			OnGameStarted();
		}
	}
	UE_LOG(LogDNIValley, Display, TEXT("Valley farm on: %s"), *Describe());
}

void UDNIValleyFarm::FindSpots()
{
	UWorld* World = GetWorld();
	// Defaults are laid out from the PlayerStart, so a bare map still gets a working yard: 7 m ahead of where the player looks.
	FTransform Start = FTransform::Identity;
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		Start = FTransform(FRotator(0.0, It->GetActorRotation().Yaw, 0.0), It->GetActorLocation());
		break;
	}
	const FVector Fwd = Start.GetRotation().GetForwardVector();
	const FVector Right = Start.GetRotation().GetRightVector();
	const FVector Centre = Start.GetLocation() + Fwd * 700.0;
	struct FDefault { FName Kind; FVector At; double Yaw; };
	const double Facing = Start.Rotator().Yaw;
	const FDefault Defaults[] = {
		{ DNIValley::Yard, Centre, Facing },
		{ DNIValley::Beds, Centre - Fwd * 100.0 - Right * 150.0, Facing },
		{ DNIValley::Water, Centre - Fwd * 300.0 - Right * 450.0, Facing },
		{ DNIValley::Market, Centre + Fwd * 400.0 + Right * 700.0, Facing + 180.0 },
		{ DNIValley::Ridge, Centre + Fwd * 60000.0 + FVector(0.0, 0.0, 45000.0), Facing },
	};
	for (const FDefault& D : Defaults)
	{
		if (const ADNIValleyMarker* Marker = ADNIValleyMarker::Find(World, D.Kind))
		{
			Spots.Add(D.Kind, FTransform(FRotator(0.0, Marker->GetActorRotation().Yaw, 0.0), Marker->GetActorLocation()));
			continue;
		}
		FVector At = D.At;
		if (D.Kind != DNIValley::Ridge)
		{
			At.Z = GroundZ(*World, At, Start.GetLocation().Z - 90.0);
		}
		Spots.Add(D.Kind, FTransform(FRotator(0.0, D.Yaw, 0.0), At));
	}
}

void UDNIValleyFarm::OnGameStarted()
{
	PlaceStarterPlot();
}

void UDNIValleyFarm::PlaceStarterPlot()
{
	UWorld* World = GetWorld();
	UDNIFarmState* Farm = World ? World->GetSubsystem<UDNIFarmState>() : nullptr;
	StarterCells.Reset();
	const FVector Corner = GetSpot(DNIValley::Beds).GetLocation();
	const FIntVector First = DNIGrid::ToGrid(Corner + FVector(0.0, 0.0, 5.0));
	// A row of four along the marker's axis (X or Y, whichever its yaw is nearer).
	const FIntPoint Step = DNIGrid::Step(DNIGrid::RotOf(GetSpot(DNIValley::Beds).Rotator().Yaw) + 1);
	for (int32 i = 0; i < DNIValley::StarterBeds; ++i)
	{
		StarterCells.Add(FIntPoint(First.X + Step.X * i, First.Y + Step.Y * i));
	}
	if (!Farm || Farm->Has(DNIValley::StarterPlot))
	{
		return;
	}
	for (const FIntPoint& Cell : StarterCells)
	{
		SpawnAt<ADNICropBed>(*World, FTransform(DNIGrid::Floor(FIntVector(Cell.X, Cell.Y, 0))));
	}
	Farm->Reach(DNIValley::StarterPlot);
	UE_LOG(LogDNIValley, Display, TEXT("Valley: starter plot of %d beds at cell (%d, %d)"), StarterCells.Num(), First.X, First.Y);
}

FString UDNIValleyFarm::Describe() const
{
	FString Out = FString::Printf(TEXT("active=%d"), bActive ? 1 : 0);
	for (const TPair<FName, FTransform>& Spot : Spots)
	{
		const bool bMarked = ADNIValleyMarker::Find(GetWorld(), Spot.Key) != nullptr;
		Out += FString::Printf(TEXT(" %s=(%.0f %.0f %.0f yaw %.0f%s)"), *Spot.Key.ToString(), Spot.Value.GetLocation().X, Spot.Value.GetLocation().Y,
			Spot.Value.GetLocation().Z, Spot.Value.Rotator().Yaw, bMarked ? TEXT(", marker") : TEXT(", default"));
	}
	double Z = 0.0;
	const FVector Yard = GetSpot(DNIValley::Yard).GetLocation();
	Out += FString::Printf(TEXT(" plots=%d yardplot=%d"), DNIGrid::HasPlots() ? 1 : 0, DNIGrid::PlotAt(Yard.X, Yard.Y, Z) ? 1 : 0);
	return Out;
}

// ---------------------------------------------------------------- console

namespace
{
	FAutoConsoleCommandWithWorld GDNIValleySetup(TEXT("dni.Valley.Setup"), TEXT("Turn the valley farm on in this world (yard plot, chute, trough, starter beds), even on a non-valley map."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UDNIValleyFarm* Farm = UDNIValleyFarm::Get(World))
			{
				Farm->Activate();
				Farm->PlaceStarterPlot();
				UE_LOG(LogDNIValley, Display, TEXT("dni.Valley.Setup: %s"), *Farm->Describe());
			}
		}));

	FAutoConsoleCommandWithWorld GDNIValleyStatus(TEXT("dni.Valley.Status"), TEXT("Log where the valley farm put its yard, beds, market and trough."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (const UDNIValleyFarm* Farm = UDNIValleyFarm::Get(World))
			{
				UE_LOG(LogDNIValley, Display, TEXT("dni.Valley.Status: valley=%d %s"), DNIValley::IsValley(World) ? 1 : 0, *Farm->Describe());
			}
		}));
}
