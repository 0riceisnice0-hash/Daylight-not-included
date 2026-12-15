// Developer commands for looking at crops without playing: DNI.Crop.Row, DNI.Crop.Bed, DNI.Crop.Clear.
#include "Crops/DNICropBed.h"
#include "Crops/DNICropDefs.h"
#include "Crops/DNICropPlant.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

#if !UE_BUILD_SHIPPING

namespace
{
	const FName GalleryTag(TEXT("DNICropGallery"));

	ADNICropBed* SpawnBed(UWorld* World, const FVector& Cell, FName Crop, float Growth, float Light, float Wet)
	{
		const FVector At(FMath::FloorToDouble(Cell.X / 100.0) * 100.0 + 50.0, FMath::FloorToDouble(Cell.Y / 100.0) * 100.0 + 50.0, Cell.Z);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ADNICropBed* Bed = World->SpawnActor<ADNICropBed>(ADNICropBed::StaticClass(), At, FRotator::ZeroRotator, Params);
		if (!Bed)
		{
			return nullptr;
		}
		Bed->Tags.Add(GalleryTag);
		if (ADNICropPlant* Plant = Bed->GetPlant())
		{
			Plant->DebugSetMoisture(Wet);
			if (Light >= 0.f)
			{
				Plant->DebugSetLight(Light);
			}
			if (!Crop.IsNone() && Plant->PlantCrop(Crop))
			{
				Plant->DebugSetGrowth(Growth);
			}
		}
		return Bed;
	}

	void Clear(UWorld* World)
	{
		for (TActorIterator<ADNICropBed> It(World); It; ++It)
		{
			if (It->ActorHasTag(GalleryTag))
			{
				It->Destroy();
			}
		}
	}

	// DNI.Crop.Bed <Crop|Empty> <x> <y> <z> <growth 0..1> [light] [wet]
	FAutoConsoleCommandWithWorldAndArgs CmdBed(TEXT("DNI.Crop.Bed"), TEXT("Crop x y z growth [light] [wet]: one bed with a crop at that growth."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (Args.Num() < 5 || !World)
			{
				return;
			}
			const FName Crop = Args[0].Equals(TEXT("Empty"), ESearchCase::IgnoreCase) ? NAME_None : FName(*Args[0]);
			SpawnBed(World, FVector(FCString::Atof(*Args[1]), FCString::Atof(*Args[2]), FCString::Atof(*Args[3])), Crop, FCString::Atof(*Args[4]),
				Args.Num() > 5 ? FCString::Atof(*Args[5]) : -1.f, Args.Num() > 6 ? FCString::Atof(*Args[6]) : 1.f);
		}));

	// DNI.Crop.Row <Crop> <x> <y> <z> [light] [wet]: five beds side by side along Y at growth 0.08, 0.3, 0.55, 0.8, 1.0.
	FAutoConsoleCommandWithWorldAndArgs CmdRow(TEXT("DNI.Crop.Row"), TEXT("Crop x y z [light] [wet]: five merged beds, growth 0.08 .. 1.0, along +Y."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (Args.Num() < 4 || !World)
			{
				return;
			}
			const float Growth[5] = { 0.08f, 0.3f, 0.55f, 0.8f, 1.f };
			const FVector Origin(FCString::Atof(*Args[1]), FCString::Atof(*Args[2]), FCString::Atof(*Args[3]));
			for (int32 i = 0; i < 5; ++i)
			{
				SpawnBed(World, Origin + FVector(0.0, 100.0 * i, 0.0), FName(*Args[0]), Growth[i],
					Args.Num() > 4 ? FCString::Atof(*Args[4]) : -1.f, Args.Num() > 5 ? FCString::Atof(*Args[5]) : 1.f);
			}
		}));

	FAutoConsoleCommandWithWorld CmdClear(TEXT("DNI.Crop.Clear"), TEXT("Removes the beds made by DNI.Crop.Bed and DNI.Crop.Row."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World) { if (World) { Clear(World); } }));
}

#endif
