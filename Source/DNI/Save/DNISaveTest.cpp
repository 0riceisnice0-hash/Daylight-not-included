#include "Save/DNISaveTest.h"

#include "Core/DNIGame.h"
#include "Core/DNITypes.h"
#include "Crops/DNICropBed.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIConveyor.h"
#include "Factory/DNICrate.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Optics/DNIMirror.h"
#include "Save/DNISaveFormat.h"

namespace
{
	UClass* FindDNIClass(const TCHAR* Name)
	{
		return FindObject<UClass>(nullptr, *FString::Printf(TEXT("/Script/DNI.%s"), Name));
	}

	/** First class of these that exists. Beta 2 names are listed so this picks them up on its own as the owners land them. */
	UClass* FirstClass(std::initializer_list<const TCHAR*> Names)
	{
		for (const TCHAR* Name : Names)
		{
			if (UClass* Class = FindDNIClass(Name))
			{
				return Class;
			}
		}
		return nullptr;
	}

	AActor* Put(UWorld& World, UClass* Class, const FVector& At, double Yaw)
	{
		if (!Class)
		{
			return nullptr;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World.SpawnActor<AActor>(Class, FTransform(FRotator(0.0, Yaw, 0.0), At), Params);
	}

	void Round(const TArray<FString>& Args, UWorld* World)
	{
		const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
		if (!Player || !Player->GetPawn())
		{
			UE_LOG(LogDNI, Error, TEXT("SaveTest: no player in this world"));
			return;
		}
		FString Report;
		const bool bOk = DNISaveFormat::RoundTrip(*World, Player->GetPawn(), Report);
		UE_LOG(LogDNI, Display, TEXT("SaveTest: %s\n%s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *Report);
		FFileHelper::SaveStringToFile(FString::Printf(TEXT("%s\n%s\n"), bOk ? TEXT("PASS") : TEXT("FAIL"), *Report), *(FPaths::ProjectSavedDir() / TEXT("save_roundtrip.txt")));
	}

	void Cover(const TArray<FString>& Args, UWorld* World)
	{
		if (World)
		{
			FString Report;
			DNISaveFormat::Coverage(*World, Report);
			UE_LOG(LogDNI, Display, TEXT("SaveTest: %s"), *Report);
			FFileHelper::SaveStringToFile(Report + TEXT("\n"), *(FPaths::ProjectSavedDir() / TEXT("save_coverage.txt")));
		}
	}

	void Stress(const TArray<FString>& Args, UWorld* World)
	{
		if (World)
		{
			const float Scale = Args.IsEmpty() ? 1.f : FCString::Atof(*Args[0]);
			const DNISaveTest::FStressCounts Made = DNISaveTest::SpawnStressFarm(*World, FVector(100000.0, 100000.0, -5000.0), Scale);
			UE_LOG(LogDNI, Display, TEXT("SaveTest: stress farm made %d belts (%d items), %d beds, %d harvesters, %d optics, %d other"),
				Made.Belts, Made.BeltItems, Made.Beds, Made.Harvesters, Made.Optics, Made.Other);
		}
	}

	FAutoConsoleCommandWithWorldAndArgs RoundCommand(TEXT("dni.Save.RoundTrip"), TEXT("Writes the world, loads it back, writes again, and reports every difference."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Round), ECVF_Cheat);
	FAutoConsoleCommandWithWorldAndArgs CoverCommand(TEXT("dni.Save.Coverage"), TEXT("Lists what would be saved and which DNI actors would not."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Cover), ECVF_Cheat);
	FAutoConsoleCommandWithWorldAndArgs StressCommand(TEXT("dni.Save.Stress"), TEXT("dni.Save.Stress [scale]: builds the big test factory (1 = 1000+ belts, 300 beds, 40 harvesters, 30 optics)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Stress), ECVF_Cheat);
}

DNISaveTest::FStressCounts DNISaveTest::SpawnStressFarm(UWorld& World, const FVector& Corner, float Scale)
{
	FStressSpec Spec;
	Spec.BeltRun = 60;      // lines of 60 so the farm fits the 72 m wide Hollow floor
	Spec.BeltLines = FMath::Max(1, FMath::RoundToInt(18.f * Scale));      // 18 lines of 60 = 1080 belts
	Spec.Beds = FMath::RoundToInt(300.f * Scale);
	Spec.Harvesters = FMath::RoundToInt(40.f * Scale);
	Spec.Optics = FMath::RoundToInt(30.f * Scale);
	return SpawnFarm(World, Corner, Spec);
}

DNISaveTest::FStressCounts DNISaveTest::SpawnFarm(UWorld& World, const FVector& Corner, const FStressSpec& Spec)
{
	FStressCounts Out;
	const int32 BeltRun = Spec.BeltRun;
	const int32 BeltLines = Spec.BeltLines;
	const int32 BedCount = Spec.Beds;
	const int32 HarvesterCount = Spec.Harvesters;
	const int32 OpticCount = Spec.Optics;

	// Belts: straight lines along +X, two tomatoes on each belt. Every cell 100 cm, rotation 0.
	for (int32 Line = 0; Line < BeltLines; ++Line)
	{
		for (int32 i = 0; i < BeltRun; ++i)
		{
			const FVector At = Corner + FVector(i * 100.0 + 50.0, Line * 100.0 + 50.0, 0.0);
			if (ADNIConveyor* Belt = Cast<ADNIConveyor>(Put(World, ADNIConveyor::StaticClass(), At, 0.0)))
			{
				Out.Made.Add(Belt);
				++Out.Belts;
				for (int32 k = 0; k < 2; ++k, ++Out.BeltItems)
				{
					Belt->Enter(DNIItems::Tomato, 0, 30.0 + k * 50.0, static_cast<uint16>(Out.BeltItems * 7919), 0.f);
				}
			}
		}
	}

	// Beds, harvesters and optics: Beta 2's own classes when they exist, the nearest older class until then.
	UClass* BedClass = FirstClass({ TEXT("DNICropBed"), TEXT("DNICropBedTile") });
	UClass* HarvesterClass = FirstClass({ TEXT("DNIHarvester") });
	UClass* DiffuserClass = FirstClass({ TEXT("DNIDiffuser") });
	UClass* PrismClass = FirstClass({ TEXT("DNIPrism") });
	UClass* SplitterClass = FirstClass({ TEXT("DNIBeamSplitter"), TEXT("DNISplitter") });
	UE_LOG(LogDNI, Display, TEXT("SaveTest: bed class %s, harvester %s, diffuser %s, prism %s, splitter %s (a missing one is skipped or replaced by a mirror or deck)"),
		*GetNameSafe(BedClass), *GetNameSafe(HarvesterClass), *GetNameSafe(DiffuserClass), *GetNameSafe(PrismClass), *GetNameSafe(SplitterClass));

	const double BedY = (BeltLines + 2) * 100.0;
	for (int32 i = 0; i < BedCount; ++i)
	{
		const FVector At = Corner + FVector((i % 60) * 100.0 + 50.0, BedY + (i / 60) * 100.0 + 50.0, 0.0);
		if (AActor* Bed = Put(World, BedClass ? BedClass : ADNICrate::StaticClass(), At, 0.0))
		{
			Out.Made.Add(Bed);
			++Out.Beds;
			// Two beds in three carry a tomato plant, so the round trip proves planted beds come back whole.
			if (ADNICropBed* Planted = Cast<ADNICropBed>(Bed); Planted && i % 3 != 2)
			{
				Planted->PlantSeedItem(DNIItems::TomatoSeed);
			}
		}
	}
	// Harvesters as MACHINES describes: bottom centre of a cell, a belt in the cell it faces, beds in the other neighbours, power nearby.
	const double HarvestY = BedY + (BedCount / 60 + 2) * 100.0;
	UClass* GeneratorClass = FirstClass({ TEXT("DNISolarGenerator") });
	UClass* PylonClass = FirstClass({ TEXT("DNIPowerPylon") });
	for (int32 i = 0; i < HarvesterCount; ++i)
	{
		const int32 Quarter = i % 4;
		const FIntPoint Face(Quarter == 0 ? 1 : Quarter == 2 ? -1 : 0, Quarter == 1 ? 1 : Quarter == 3 ? -1 : 0);
		const FVector Centre = Corner + FVector((i % 14) * 500.0 + 250.0, HarvestY + (i / 14) * 500.0 + 250.0, 0.0);
		if (AActor* H = Put(World, HarvesterClass, Centre, Quarter * 90.0))
		{
			Out.Made.Add(H);
			++Out.Harvesters;
		}
		for (int32 dx = -1; dx <= 1; ++dx)
		for (int32 dy = -1; dy <= 1; ++dy)
		{
			if (dx == 0 && dy == 0)
			{
				continue;
			}
			const FVector At = Centre + FVector(dx * 100.0, dy * 100.0, 0.0);
			const bool bFront = dx == Face.X && dy == Face.Y;
			if (AActor* N = Put(World, bFront ? ADNIConveyor::StaticClass() : (BedClass ? BedClass : ADNICrate::StaticClass()), At, bFront ? Quarter * 90.0 : 0.0))
			{
				Out.Made.Add(N);
				(bFront ? Out.Belts : Out.Beds)++;
			}
		}
		if (PylonClass && i % 2 == 0)
		{
			if (AActor* P = Put(World, PylonClass, Centre + FVector(200.0, 200.0, 0.0), 0.0)) { Out.Made.Add(P); ++Out.Other; }
		}
	}
	if (GeneratorClass)
	{
		for (int32 g = 0; g < FMath::Max(1, HarvesterCount / 10); ++g)
		{
			if (AActor* G = Put(World, GeneratorClass, Corner + FVector(g * 500.0 + 50.0, HarvestY - 300.0, 0.0), 0.0)) { Out.Made.Add(G); ++Out.Other; }
		}
	}
	const double OpticY = HarvestY + (HarvesterCount / 14 + 1) * 500.0 + 200.0;
	Out.BeltCentre = Corner + FVector(BeltRun * 50.0, BeltLines * 50.0, 0.0);
	Out.BedCentre = Corner + FVector(3000.0, BedY + 250.0, 0.0);
	Out.HarvestCentre = Corner + FVector(3500.0, HarvestY + 750.0, 0.0);
	Out.OpticCentre = Corner + FVector(1500.0, OpticY + 200.0, 0.0);
	UClass* Choices[] = { ADNIMirror::StaticClass(), SplitterClass, DiffuserClass, PrismClass };
	for (int32 i = 0; i < OpticCount; ++i)
	{
		UClass* Class = Choices[i % 4] ? Choices[i % 4] : ADNIMirror::StaticClass();
		const FVector At = Corner + FVector((i % 30) * 200.0 + 50.0, OpticY + (i / 30) * 200.0 + 50.0, 0.0);
		if (AActor* Optic = Put(World, Class, At, (i % 4) * 90.0))
		{
			Out.Made.Add(Optic);
			++Out.Optics;
		}
	}
	return Out;
}
