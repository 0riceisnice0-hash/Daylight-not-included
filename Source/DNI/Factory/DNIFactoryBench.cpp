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
#include "Factory/DNIBuildable.h"
#include "Factory/DNIConveyor.h"
#include "Factory/DNICrate.h"
#include "Factory/DNIFactorySubsystem.h"
#include "Factory/DNIGrid.h"
#include "Factory/DNIPlacementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Factory/DNISellChute.h"
#include "Factory/DNIStructures.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/DNIArt.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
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
		while (Built.Num() < Wanted && Row < 44)
		{
			const FIntVector Start(-59, -30 + Row, 0);      // inside WORLD's FarmFloorA (x -6000..1200, y -3100..1500)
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

	/** dni.Factory.Yard: structures and decor for pictures, south of the showcase: scaffolds under a platform, a ladder, a fence
	 * with a corner and a T, the village's pieces and crates at two fill levels. */
	void Yard(UWorld* World)
	{
		if (!World)
		{
			return;
		}
		const int32 X = DNIHollow::SellChuteCell.X - 10;
		const int32 Y = DNIHollow::SellChuteCell.Y - 18;
		for (int32 i = 0; i < 4; ++i)
		{
			Spawn<AActor>(World, ADNIScaffold::StaticClass(), FIntVector(X + i % 2, Y + i / 2, 0), 0);
		}
		Spawn<AActor>(World, ADNIPlatform::StaticClass(), FIntVector(X, Y, 1), 0);
		Spawn<AActor>(World, ADNIScaffold::StaticClass(), FIntVector(X + 3, Y + 1, 0), 2);
		// Fence: a run along +X with a corner at its start and a T in the middle.
		for (const FIntPoint& At : { FIntPoint(5, 0), FIntPoint(6, 0), FIntPoint(7, 0), FIntPoint(8, 0), FIntPoint(5, 1), FIntPoint(5, 2), FIntPoint(7, 1) })
		{
			Spawn<AActor>(World, ADNIFence::StaticClass(), FIntVector(X + At.X, Y + At.Y, 0), 0);
		}
		Spawn<AActor>(World, ADNIDecorTownBench::StaticClass(), FIntVector(X + 7, Y + 3, 0), 2);
		Spawn<AActor>(World, ADNIDecorTownPlanter::StaticClass(), FIntVector(X + 9, Y + 3, 0), 2);
		Spawn<AActor>(World, ADNIDecorTownLampPost::StaticClass(), FIntVector(X + 9, Y + 1, 0), 0);
		for (int32 i = 0; i < 3; ++i)
		{
			Spawn<AActor>(World, ADNIDecorPicketFence::StaticClass(), FIntVector(X + 6 + i, Y + 6, 0), 0);
		}
		if (ADNICrate* Full = Spawn<ADNICrate>(World, ADNICrate::StaticClass(), FIntVector(X + 2, Y + 4, 0), 0))
		{
			Full->Fill(DNIItems::Tomato, ADNICrate::Capacity);
		}
		if (ADNICrate* Half = Spawn<ADNICrate>(World, ADNICrate::StaticClass(), FIntVector(X + 3, Y + 4, 0), 0))
		{
			Half->Fill(DNIItems::Tomato, ADNICrate::Capacity / 3);
		}
		UE_LOG(LogDNI, Display, TEXT("FactoryYard: built at cells %d..%d, %d..%d (world %d %d)"), X, X + 9, Y, Y + 6, X * 100, Y * 100);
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

	/**
	 * dni.Factory.Kit [group|clear]: every mesh in FACTORYART's Art/export/factory3/manifest.json as a plain static mesh, in labelled rows
	 * on the far west of the farm floor (x from -5800, y from -2900), one row per kind. Group = belt, machine, optic, structure, decor,
	 * biome, or tier (names with _T2/_T3). Meshes not imported yet show as a small red cube with their name, so gaps are visible.
	 */
	void Kit(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("DNIKit")))
			{
				It->Destroy();
			}
		}
		const FString Group = Args.Num() > 0 ? Args[0].ToLower() : FString();
		if (Group == TEXT("clear"))
		{
			return;
		}
		FString Text;
		const FString Path = FPaths::ProjectDir() / TEXT("Art/export/factory3/manifest.json");
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
		{
			UE_LOG(LogDNI, Warning, TEXT("dni.Factory.Kit: cannot read %s"), *Path);
			return;
		}
		// assets is a list of objects with name and kind (or a map of name -> object).
		TArray<TPair<FString, FString>> Assets;
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		const TSharedPtr<FJsonObject>* Map = nullptr;
		if (Root->TryGetArrayField(TEXT("assets"), List))
		{
			for (const TSharedPtr<FJsonValue>& Value : *List)
			{
				const TSharedPtr<FJsonObject> Entry = Value->AsObject();
				if (Entry.IsValid())
				{
					Assets.Emplace(Entry->GetStringField(TEXT("name")), Entry->GetStringField(TEXT("kind")));
				}
			}
		}
		else if (Root->TryGetObjectField(TEXT("assets"), Map))
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*Map)->Values)
			{
				const TSharedPtr<FJsonObject> Entry = Pair.Value->AsObject();
				Assets.Emplace(Pair.Key, Entry.IsValid() ? Entry->GetStringField(TEXT("kind")) : FString());
			}
		}
		const auto IsTier = [](const FString& Name) { return Name.Contains(TEXT("_T2")) || Name.Contains(TEXT("_T3")); };
		const TArray<FString> Kinds = { TEXT("belt"), TEXT("structure"), TEXT("machine"), TEXT("optic"), TEXT("decor"), TEXT("biome") };
		double RowY = -2900.0;
		int32 Shown = 0;
		int32 Missing = 0;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const auto Label = [&](const FString& Words, const FVector& At, float Size, const FColor& Colour)
		{
			AActor* Holder = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(At), Params);
			UTextRenderComponent* Words3D = NewObject<UTextRenderComponent>(Holder);
			Holder->SetRootComponent(Words3D);
			Words3D->RegisterComponent();
			Words3D->SetWorldLocationAndRotation(At, FRotator(0.0, -90.0, 0.0));
			Words3D->SetText(FText::FromString(Words));
			Words3D->SetWorldSize(Size);
			Words3D->SetTextRenderColor(Colour);
			Words3D->SetHorizontalAlignment(EHTA_Center);
			Holder->Tags.Add(TEXT("DNIKit"));
		};
		const auto Light = [&](const FVector& At, float Intensity, float Radius)
		{
			AActor* Holder = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(At), Params);
			UPointLightComponent* Lamp = NewObject<UPointLightComponent>(Holder);
			Holder->SetRootComponent(Lamp);
			Lamp->SetMobility(EComponentMobility::Movable);
			Lamp->RegisterComponent();
			Lamp->SetWorldLocation(At);
			Lamp->SetIntensity(Intensity);
			Lamp->SetAttenuationRadius(Radius);
			Lamp->SetSourceRadius(60.f);
			Lamp->SetLightColor(FLinearColor(1.f, 0.96f, 0.9f));
			Lamp->SetCastShadows(false);
			Holder->Tags.Add(TEXT("DNIKit"));
		};
		for (const FString& Kind : Kinds)
		{
			TArray<FString> Row;
			for (const TPair<FString, FString>& Asset : Assets)
			{
				const bool bWanted = Group.IsEmpty() || Group == Asset.Value.ToLower() || (Group == TEXT("tier") && IsTier(Asset.Key));
				if (Asset.Value.ToLower() == Kind && bWanted)
				{
					Row.Add(Asset.Key);
				}
			}
			if (Row.IsEmpty())
			{
				continue;
			}
			Row.Sort();
			Label(Kind.ToUpper(), FVector(-5900.0, RowY, 60.0), 40.f, FColor(255, 220, 120));
			double X = -5800.0;
			double Deepest = 100.0;
			for (const FString& Name : Row)
			{
				UStaticMesh* Mesh = DNIFactoryArt::Mesh(*Name);
				const FBox Bounds = Mesh ? Mesh->GetBoundingBox() : FBox(FVector(-10.0), FVector(10.0));
				const double Width = FMath::Max(60.0, Bounds.GetSize().X) + 60.0;
				Deepest = FMath::Max(Deepest, Bounds.GetSize().Y);
				const FVector At(X + Width * 0.5 - Bounds.GetCenter().X, RowY, FMath::Max(0.0, -Bounds.Min.Z));
				AStaticMeshActor* Shown3D = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(At), Params);
				if (Shown3D)
				{
					Shown3D->SetMobility(EComponentMobility::Movable);
					DNIArt::SetMesh(Shown3D->GetStaticMeshComponent(), Mesh ? Mesh : DNIArt::Shape(TEXT("Cube")));
					if (!Mesh)
					{
						Shown3D->SetActorScale3D(FVector(0.2));
						if (UMaterialInstanceDynamic* Red = Shown3D->GetStaticMeshComponent()->CreateDynamicMaterialInstance(0)) { Red->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.05f, 0.03f)); }
					}
					Shown3D->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					Shown3D->Tags.Add(TEXT("DNIKit"));
				}
				Label(Name.RightChop(3), FVector(X + Width * 0.5, RowY - FMath::Max(60.0, Bounds.GetSize().Y * 0.5 + 30.0), 8.0), 10.f,
					Mesh ? FColor::White : FColor(255, 80, 60));
				Mesh ? ++Shown : ++Missing;
				X += Width;
			}
			UE_LOG(LogDNI, Display, TEXT("dni.Factory.Kit: row %s %.0f %.0f %.0f %.0f"), *Kind, -5800.0, X, RowY, 0.0);
			// Work lights: the hall is dark away from the sunspot. Every 4 m along the row, 4 m up, plus one wide fill per row.
			for (double LightX = -5800.0; LightX <= X + 1.0; LightX += 400.0)
			{
				Light(FVector(LightX + 200.0, RowY - 150.0, 400.0), 3000.f, 900.f);
			}
			Light(FVector((-5800.0 + X) * 0.5, RowY - 400.0, 700.0), 8000.f, FMath::Max(1500.f, static_cast<float>(X + 5800.0)));
			RowY += Deepest + 250.0;
		}
		UE_LOG(LogDNI, Display, TEXT("dni.Factory.Kit: %d meshes shown, %d not imported yet (red cubes)"), Shown, Missing);
	}

	FAutoConsoleCommandWithWorldAndArgs KitCommand(TEXT("dni.Factory.Kit"), TEXT("dni.Factory.Kit [belt|machine|optic|structure|decor|biome|tier|clear]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Kit), ECVF_Cheat);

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
	FAutoConsoleCommandWithWorld YardCommand(TEXT("dni.Factory.Yard"), TEXT("Builds structures and decor for pictures."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&Yard), ECVF_Cheat);
	FAutoConsoleCommandWithWorld ClearCommand(TEXT("dni.Factory.Clear"), TEXT("Removes every player-built piece, without refunds."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&Clear), ECVF_Cheat);
}

#endif
