// Console commands for measuring and showing the factory.
//   dni.Factory.Bench [N] [keep]  builds N belt pieces (half raised, with supports), fills them, times the factory, writes Saved/factory_bench.txt.
//   dni.Factory.Showcase          builds a small working factory by the start for pictures: a crate feeding a belt that climbs over another
//                                 belt on supports and comes down into the sell chute, and a splitter sharing into three crates. Kept.
//   dni.Factory.Clear             removes every player-built belt piece, crate and structure (no refunds; for tests and pictures only).
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Core/DNIGame.h"
#include "Core/DNILayout3.h"
#include "Core/DNITypes.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Factory/DNIConveyor.h"
#include "Factory/DNICrate.h"
#include "Factory/DNIFactorySubsystem.h"
#include "Factory/DNIGrid.h"
#include "Factory/DNIPlacementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Factory/DNISellChute.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	template <class T>
	T* Spawn(UWorld* World, UClass* Class, const FIntVector& Anchor, int32 Rot)
	{
		const FDNIFootprint Footprint = UDNIBuildSubsystem::FootprintOf(Class);
		const FVector Origin = UDNIGridSubsystem::OriginFor(Footprint, Anchor, Rot);
		FText Why;
		const UDNIGridSubsystem* Grid = World->GetSubsystem<UDNIGridSubsystem>();
		if (!Grid || !Grid->Fits(Footprint, Origin, Rot, nullptr, Why))
		{
			return nullptr;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return Cast<T>(World->SpawnActor<AActor>(Class, FTransform(FRotator(0.0, DNIGrid::YawOf(Rot), 0.0), Origin), Params));
	}

	/** A straight run of belts from Start in direction Rot, climbing to Level with a ramp when it is higher. */
	int32 Run(UWorld* World, FIntVector Start, int32 Rot, int32 Cells, int32 Level, TArray<AActor*>* Out = nullptr)
	{
		int32 Made = 0;
		const FIntPoint Step = DNIGrid::Step(Rot);
		FIntVector At = Start;
		for (int32 i = 0; i < Cells;)
		{
			AActor* Piece = nullptr;
			int32 Used = 1;
			if (At.Z < Level && i + 1 < Cells)
			{
				Piece = Spawn<AActor>(World, ADNIBeltRamp::StaticClass(), At, Rot);
				Used = 2;
				At.Z += Piece ? 1 : 0;
			}
			else if (At.Z > Level && i + 1 < Cells)
			{
				At.Z -= 1;
				Piece = Spawn<AActor>(World, ADNIBeltRampDown::StaticClass(), At, Rot);
				Used = 2;
			}
			else
			{
				Piece = Spawn<AActor>(World, ADNIConveyor::StaticClass(), At, Rot);
			}
			if (Piece)
			{
				++Made;
				if (Out)
				{
					Out->Add(Piece);
				}
			}
			At = DNIGrid::Offset(At, FIntPoint(Step.X * Used, Step.Y * Used));
			i += Used;
		}
		return Made;
	}

	void Clear(UWorld* World)
	{
		for (TActorIterator<ADNIBuildable> It(World); It; ++It)
		{
			if (!It->IsGhost() && !It->IsA<ADNISellChute>())
			{
				It->Destroy();
			}
		}
	}

	void Bench(const TArray<FString>& Args, UWorld* World)
	{
		const int32 Wanted = Args.Num() > 0 ? FMath::Clamp(FCString::Atoi(*Args[0]), 10, 20000) : 1000;
		const bool bKeep = Args.Contains(TEXT("keep"));
		UDNIFactorySubsystem* Factory = World ? World->GetSubsystem<UDNIFactorySubsystem>() : nullptr;
		if (!Factory)
		{
			return;
		}
		// Rows of 40 along X on the big floor; every other row is raised one level over its whole length (ramp at the start).
		TArray<AActor*> Built;
		int32 Row = 0;
		const double BuildStart = FPlatformTime::Seconds();
		while (Built.Num() < Wanted && Row < 60)
		{
			const FIntVector Start(-64, -32 + Row, 0);
			Run(World, Start, 0, FMath::Min(40, Wanted - Built.Num()), Row % 2, &Built);
			++Row;
		}
		const double BuildMs = (FPlatformTime::Seconds() - BuildStart) * 1000.0;
		int32 Items = 0;
		for (AActor* Actor : Built)
		{
			if (ADNIBeltPiece* Piece = Cast<ADNIBeltPiece>(Actor))
			{
				for (int32 k = 0; k < 3; ++k)
				{
					const double Left = 10.0 + k * 30.0;
					if (Left < Piece->LengthFor(0))
					{
						Piece->Enter(DNIItems::Tomato, 0, Left, static_cast<uint16>(FMath::Rand()), 0.f);
						++Items;
					}
				}
			}
		}
		Factory->MarkDirty();
		double Start = FPlatformTime::Seconds();
		Factory->Step(1.f / 60.f);
		const double RebuildMs = (FPlatformTime::Seconds() - Start) * 1000.0;
		constexpr int32 Frames = 240;
		double StepTotal = 0.0;
		double StepWorst = 0.0;
		double DrawTotal = 0.0;
		for (int32 i = 0; i < Frames; ++i)
		{
			Start = FPlatformTime::Seconds();
			Factory->Step(1.f / 60.f);
			const double Ms = (FPlatformTime::Seconds() - Start) * 1000.0;
			StepTotal += Ms;
			StepWorst = FMath::Max(StepWorst, Ms);
			Start = FPlatformTime::Seconds();
			Factory->DrawItems(1.f / 60.f);
			DrawTotal += (FPlatformTime::Seconds() - Start) * 1000.0;
		}
		TArray<FString> Lines;
		Lines.Add(FString::Printf(TEXT("dni.Factory.Bench %d: %d pieces in %d rows (odd rows raised), %d items, %d supports"),
			Wanted, Factory->NumPieces(), Row, Factory->NumItems(), Factory->NumSupports()));
		Lines.Add(FString::Printf(TEXT("spawn %.1f ms, first rebuild %.2f ms"), BuildMs, RebuildMs));
		Lines.Add(FString::Printf(TEXT("step: average %.3f ms, worst %.3f ms over %d frames of 1/60 s"), StepTotal / Frames, StepWorst, Frames));
		Lines.Add(FString::Printf(TEXT("draw items: average %.3f ms"), DrawTotal / Frames));
		Lines.Add(FString::Printf(TEXT("items put on: %d, items now: %d (%s)"), Items, Factory->NumItems(), Items == Factory->NumItems() ? TEXT("none lost") : TEXT("LOST ITEMS")));
		for (const FString& Line : Lines)
		{
			UE_LOG(LogDNI, Display, TEXT("FactoryBench: %s"), *Line);
		}
		FFileHelper::SaveStringArrayToFile(Lines, *(FPaths::ProjectSavedDir() / TEXT("factory_bench.txt")));
		if (!bKeep)
		{
			for (AActor* Actor : Built)
			{
				Actor->Destroy();
			}
		}
	}

	void Showcase(UWorld* World)
	{
		if (!World)
		{
			return;
		}
		// Line 1, along +X at the chute's row: a full crate, a ramp up, four raised belts over a cross belt, a ramp down, into the chute.
		const FIntPoint Feed = DNIHollow::SellChuteCell;
		const int32 Y = Feed.Y;
		if (ADNICrate* Crate = Spawn<ADNICrate>(World, ADNICrate::StaticClass(), FIntVector(Feed.X - 12, Y, 0), 0))
		{
			Crate->Fill(DNIItems::Tomato, ADNICrate::Capacity);
		}
		Run(World, FIntVector(Feed.X - 11, Y, 0), 0, 8, 1);
		Run(World, FIntVector(Feed.X - 3, Y, 1), 0, 4, 0);
		// The belt it bridges, running across underneath (+Y), fed by its own crate.
		if (ADNICrate* Crate = Spawn<ADNICrate>(World, ADNICrate::StaticClass(), FIntVector(Feed.X - 7, Y - 5, 0), 1))
		{
			Crate->Fill(DNIItems::Tomato, 20);
		}
		Run(World, FIntVector(Feed.X - 7, Y - 4, 0), 1, 8, 0);
		Spawn<ADNICrate>(World, ADNICrate::StaticClass(), FIntVector(Feed.X - 7, Y + 4, 0), 1);

		// Line 2, a few rows over: crate, belt, splitter, three crates.
		const int32 Y2 = Y - 8;
		if (ADNICrate* Crate = Spawn<ADNICrate>(World, ADNICrate::StaticClass(), FIntVector(Feed.X - 12, Y2, 0), 0))
		{
			Crate->Fill(DNIItems::Tomato, ADNICrate::Capacity);
		}
		// A merger in the middle, fed from the side by a second crate.
		Run(World, FIntVector(Feed.X - 11, Y2, 0), 0, 1, 0);
		Spawn<AActor>(World, ADNIBeltMerger::StaticClass(), FIntVector(Feed.X - 10, Y2, 0), 0);
		Run(World, FIntVector(Feed.X - 9, Y2, 0), 0, 1, 0);
		if (ADNICrate* Side = Spawn<ADNICrate>(World, ADNICrate::StaticClass(), FIntVector(Feed.X - 10, Y2 - 3, 0), 1))
		{
			Side->Fill(DNIItems::Tomato, 30);
		}
		Run(World, FIntVector(Feed.X - 10, Y2 - 2, 0), 1, 2, 0);
		Spawn<AActor>(World, ADNIBeltSplitter::StaticClass(), FIntVector(Feed.X - 8, Y2, 0), 0);
		Run(World, FIntVector(Feed.X - 7, Y2, 0), 0, 2, 0);
		Run(World, FIntVector(Feed.X - 8, Y2 - 1, 0), 3, 2, 0);
		Run(World, FIntVector(Feed.X - 8, Y2 + 1, 0), 1, 2, 0);
		Spawn<ADNICrate>(World, ADNICrate::StaticClass(), FIntVector(Feed.X - 5, Y2, 0), 0);
		Spawn<ADNICrate>(World, ADNICrate::StaticClass(), FIntVector(Feed.X - 8, Y2 - 3, 0), 3);
		Spawn<ADNICrate>(World, ADNICrate::StaticClass(), FIntVector(Feed.X - 8, Y2 + 3, 0), 1);
		if (UDNIFactorySubsystem* Factory = World->GetSubsystem<UDNIFactorySubsystem>())
		{
			Factory->MarkDirty();
			UE_LOG(LogDNI, Display, TEXT("FactoryShowcase: %d pieces, %d supports"), Factory->NumPieces(), Factory->NumSupports());
		}
	}

	UDNIPlacementComponent* PlayerPlacement(UWorld* World)
	{
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		return Pawn ? Pawn->FindComponentByClass<UDNIPlacementComponent>() : nullptr;
	}

	/** dni.Factory.Hold <Item> | none: puts a buildable in the player's hands as the build menu does. */
	void Hold(const TArray<FString>& Args, UWorld* World)
	{
		if (UDNIPlacementComponent* Placement = PlayerPlacement(World))
		{
			if (Args.IsEmpty() || Args[0] == TEXT("none"))
			{
				Placement->StopBuilding();
			}
			else
			{
				// Pictures and tests: unlock it first if the story has not got there yet.
				const FDNIItemDef* Def = DNIItems::Find(FName(*Args[0]));
				UDNIFarmState* Farm = World->GetSubsystem<UDNIFarmState>();
				if (Def && Farm && !Def->Requires.IsNone())
				{
					Farm->Reach(Def->Requires);
				}
			}
			if (!Args.IsEmpty() && Args[0] != TEXT("none") && !Placement->Choose(FName(*Args[0])))
			{
				UE_LOG(LogDNI, Warning, TEXT("dni.Factory.Hold: %s cannot be chosen (locked or not a buildable)"), *Args[0]);
			}
		}
	}

	/** dni.Factory.Aim <cellX> <cellY> [level] | off: the ghost aims at this cell instead of the crosshair (pictures and scripted players). */
	void Aim(const TArray<FString>& Args, UWorld* World)
	{
		if (UDNIPlacementComponent* Placement = PlayerPlacement(World))
		{
			if (Args.Num() >= 2)
			{
				Placement->SetAimOverride(true, FIntVector(FCString::Atoi(*Args[0]), FCString::Atoi(*Args[1]), Args.Num() > 2 ? FCString::Atoi(*Args[2]) : 0));
			}
			else
			{
				Placement->SetAimOverride(false);
			}
		}
	}

	/** dni.Factory.Money <N>: sets the purse, to show the orange can't-afford ghost. */
	void Money(const TArray<FString>& Args, UWorld* World)
	{
		UDNIFarmState* Farm = World ? World->GetSubsystem<UDNIFarmState>() : nullptr;
		if (Farm && Args.Num() > 0)
		{
			const int32 Wanted = FMath::Max(0, FCString::Atoi(*Args[0]));
			if (Wanted > Farm->GetMoney())
			{
				Farm->AddMoney(Wanted - Farm->GetMoney());
			}
			else
			{
				Farm->Spend(Farm->GetMoney() - Wanted);
			}
		}
	}

	FAutoConsoleCommandWithWorldAndArgs HoldCommand(TEXT("dni.Factory.Hold"), TEXT("dni.Factory.Hold <Item>|none"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Hold), ECVF_Cheat);
	FAutoConsoleCommandWithWorldAndArgs AimCommand(TEXT("dni.Factory.Aim"), TEXT("dni.Factory.Aim <x> <y> [level] | off"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Aim), ECVF_Cheat);
	FAutoConsoleCommandWithWorldAndArgs MoneyCommand(TEXT("dni.Factory.Money"), TEXT("dni.Factory.Money <N>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Money), ECVF_Cheat);

	FAutoConsoleCommandWithWorldAndArgs BenchCommand(TEXT("dni.Factory.Bench"), TEXT("dni.Factory.Bench [N] [keep]: times N belt pieces with items."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Bench), ECVF_Cheat);
	FAutoConsoleCommandWithWorld ShowcaseCommand(TEXT("dni.Factory.Showcase"), TEXT("Builds a small working factory near the start, for pictures."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&Showcase), ECVF_Cheat);
	FAutoConsoleCommandWithWorld ClearCommand(TEXT("dni.Factory.Clear"), TEXT("Removes every player-built piece, without refunds."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&Clear), ECVF_Cheat);
}

#endif
