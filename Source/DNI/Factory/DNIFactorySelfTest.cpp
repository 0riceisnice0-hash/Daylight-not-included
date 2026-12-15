// Console command dni.Factory.SelfTest: builds real lines on the farm floor through the same functions the player's ghost uses, runs them
// fast-forward, and checks the grid, prices, refunds, ramps, supports, mergers, splitters, crates, the chute, saving and undo.
// Puts everything back afterwards. Result to the log ("FactorySelfTest: ...") and to Saved/factory_selftest.txt.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Core/DNIGame.h"
#include "Core/DNILayout3.h"
#include "Core/DNITypes.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIBeltExtras.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Factory/DNIConveyor.h"
#include "Factory/DNICrate.h"
#include "Factory/DNIFactorySubsystem.h"
#include "Factory/DNIGrid.h"
#include "Factory/DNISellChute.h"
#include "Factory/DNIStructures.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

namespace
{
	TArray<uint8> Write(TFunctionRef<void(FArchive&)> Save)
	{
		TArray<uint8> Bytes;
		FMemoryWriter Memory(Bytes);
		FObjectAndNameAsStringProxyArchive Ar(Memory, false);
		Save(Ar);
		return Bytes;
	}

	void Read(const TArray<uint8>& Bytes, TFunctionRef<void(FArchive&)> Load)
	{
		FMemoryReader Memory(Bytes);
		FObjectAndNameAsStringProxyArchive Ar(Memory, false);
		Load(Ar);
	}

	struct FRun
	{
		UWorld* World = nullptr;
		APawn* Player = nullptr;
		UDNIInventoryComponent* Bag = nullptr;
		UDNIBuildSubsystem* Build = nullptr;
		UDNIFactorySubsystem* Factory = nullptr;
		UDNIGridSubsystem* Grid = nullptr;
		UDNIFarmState* Farm = nullptr;
		TArray<FString> Lines;
		TArray<TWeakObjectPtr<AActor>> Made;
		int32 Failed = 0;
		/** Test area: a quiet corner of the big farm floor, far from home and the start. */
		FIntPoint Origin = FIntPoint(-55, -28);

		void Check(bool bOk, const FString& What)
		{
			Failed += !bOk;
			Lines.Add(FString(bOk ? TEXT("ok    ") : TEXT("FAIL  ")) + What);
		}

		FIntVector At(int32 X, int32 Y, int32 Z = 0) const { return FIntVector(Origin.X + X, Origin.Y + Y, Z); }

		TArray<AActor*> Keep(const TArray<AActor*>& Built)
		{
			for (AActor* Actor : Built)
			{
				Made.Add(Actor);
			}
			return Built;
		}

		TArray<AActor*> Belt(const FIntVector& From, const FIntPoint& To, int32 Level, int32 Axis = 0, int32 Rot = 0)
		{
			const FDNIBuildPlan Plan = Build->PlanBelt(From, To, Level, Axis, Rot, Player);
			return Keep(Build->Build(Plan, Player));
		}

		AActor* Put(FName Item, const FIntVector& Cell, int32 Rot = 0)
		{
			FDNIBuildPlan Plan;
			Plan.Pieces.Add(Build->Evaluate(Item, nullptr, Cell, Rot, Player));
			Build->Price(Plan, Player);
			const TArray<AActor*> Built = Keep(Build->Build(Plan, Player));
			Check(Built.Num() == 1, FString::Printf(TEXT("place %s at %s %s"), *Item.ToString(), *Cell.ToString(), *Plan.Note.ToString()));
			return Built.Num() == 1 ? Built[0] : nullptr;
		}

		void Steps(float Seconds)
		{
			for (float Time = 0.f; Time < Seconds; Time += 1.f / 30.f)
			{
				Factory->Step(1.f / 30.f);
			}
		}

		int32 OnBelts() const { return Factory->NumItems(); }

		bool SpacingOk() const
		{
			for (TActorIterator<ADNIBeltPiece> It(World); It; ++It)
			{
				for (int32 i = 1; i < It->Items.Num(); ++i)
				{
					if (It->Items[i].Left - It->Items[i - 1].Left < ADNIBeltPiece::Spacing - 0.1)
					{
						return false;
					}
				}
			}
			return true;
		}
	};

	void TestGrid(FRun& R)
	{
		bool bRound = true;
		for (const FIntVector Size : { FIntVector(1, 1, 1), FIntVector(2, 2, 1), FIntVector(2, 1, 2), FIntVector(1, 2, 1) })
		{
			FDNIFootprint Print;
			Print.Size = Size;
			for (int32 Rot = 0; Rot < 4; ++Rot)
			{
				const FIntVector Anchor(-7, 3, 2);
				const FVector Origin = UDNIGridSubsystem::OriginFor(Print, Anchor, Rot);
				const TArray<FIntVector> Cells = UDNIGridSubsystem::CellsOf(Print, Origin, Rot);
				bRound &= Cells.Num() == Size.X * Size.Y * Size.Z && Cells[0] == Anchor;
			}
		}
		R.Check(bRound, TEXT("footprints: anchor and cell count survive every quarter turn"));
		const FIntPoint Home((DNIHollow::HomeZone.MinX + 150.f) / 100.f, (DNIHollow::HomeZone.MinY + 150.f) / 100.f);
		R.Check(R.Grid->IsNoBuild(Home) && !R.Grid->IsBuildableGround(Home), TEXT("home zone is no-build"));
		R.Check(R.Grid->IsBuildableGround(FIntPoint(R.Origin.X, R.Origin.Y)), TEXT("test area is buildable floor"));
		R.Check(!R.Build->Evaluate(DNIItems::Conveyor, nullptr, FIntVector(Home.X, Home.Y, 0), 0, R.Player).bValid, TEXT("no belt in the home zone"));
		R.Check(!R.Build->Evaluate(DNIItems::Conveyor, nullptr, FIntVector(-200, 0, 0), 0, R.Player).bValid, TEXT("no belt outside the farm floor"));
	}

	void TestMoney(FRun& R)
	{
		const int32 Before = R.Farm->GetMoney();
		const int32 Price = DNIItems::Find(DNIItems::Conveyor)->Price;
		const int32 BagBelts = R.Bag->CountOf(DNIItems::Conveyor);
		R.Bag->Remove(DNIItems::Conveyor, BagBelts);
		const TArray<AActor*> Line = R.Belt(R.At(0, 0), FIntPoint(R.Origin.X + 4, R.Origin.Y), 0);
		R.Check(Line.Num() == 5, FString::Printf(TEXT("drag of 5 belts builds 5 (%d)"), Line.Num()));
		R.Check(R.Farm->GetMoney() == Before - 5 * Price, FString::Printf(TEXT("paid 5 x %d"), Price));
		R.Check(R.Build->UndoLast(R.Player) && R.Farm->GetMoney() == Before, TEXT("Z takes the whole drag back with a full refund"));
		const TArray<AActor*> Again = R.Belt(R.At(0, 0), FIntPoint(R.Origin.X + 2, R.Origin.Y), 0);
		R.Check(Again.Num() == 3 && R.Build->PickUp(Again[1], R.Player) && R.Farm->GetMoney() == Before - 2 * Price, TEXT("F refunds one piece in full"));
		R.Build->UndoLast(R.Player);
		R.Check(R.Farm->GetMoney() == Before, TEXT("undo after a pick-up refunds only what is left"));
		R.Bag->Add(DNIItems::Conveyor, BagBelts);
	}

	void TestPaths(FRun& R)
	{
		FDNIBuildPlan L = R.Build->PlanBelt(R.At(0, 2), FIntPoint(R.Origin.X + 3, R.Origin.Y + 5), 0, 0, 0, R.Player);
		R.Check(L.Pieces.Num() == 7 && L.Pieces[3].Rot == 1 && L.Pieces[0].Rot == 0, FString::Printf(TEXT("L path: 7 cells, turns at the corner (%d)"), L.Pieces.Num()));
		FDNIBuildPlan Up = R.Build->PlanBelt(R.At(0, 2), FIntPoint(R.Origin.X + 5, R.Origin.Y + 2), 1, 0, 0, R.Player);
		R.Check(Up.Pieces.Num() == 5 && Up.Pieces[0].Class == ADNIBeltRamp::StaticClass() && Up.Pieces.Last().Anchor.Z == 1,
			TEXT("climbing path: ramp first (2 cells), then belts one level up"));
		FDNIBuildPlan Short = R.Build->PlanBelt(R.At(0, 2), FIntPoint(R.Origin.X, R.Origin.Y + 2), 1, 0, 0, R.Player);
		R.Check(!Short.Note.IsEmpty(), FString::Printf(TEXT("a one-cell climb says why not: %s"), *Short.Note.ToString()));
		FDNIBuildPlan Down = R.Build->PlanBelt(R.At(0, 2, 2), FIntPoint(R.Origin.X + 6, R.Origin.Y + 2), 0, 0, 0, R.Player);
		R.Check(Down.Pieces.Num() == 5 && Down.Pieces.Last().Class == ADNIBeltRampDown::StaticClass() && Down.Pieces.Last().Anchor.Z == 0,
			TEXT("coming down: two ramps at the end, last one lands on level 0"));
		R.Check(!R.Build->PlanBelt(R.At(0, 2, 0), FIntPoint(R.Origin.X + 4, R.Origin.Y + 2), -1, 0, 0, R.Player).Pieces.ContainsByPredicate(
			[](const FDNIPlacement& P) { return P.Anchor.Z < 0; }), TEXT("never below level 0"));
	}

	void TestBridge(FRun& R)
	{
		// A raised run over a ground belt, ending in a crate; items climb, cross and come down.
		const int32 Y = 8;
		const TArray<AActor*> Ground = R.Belt(R.At(4, Y - 3), FIntPoint(R.Origin.X + 4, R.Origin.Y + Y + 3), 0, 1, 1);
		R.Check(Ground.Num() == 7, TEXT("ground belt across the bridge's path"));
		const TArray<AActor*> Up = R.Belt(R.At(0, Y), FIntPoint(R.Origin.X + 6, R.Origin.Y + Y), 1, 0, 0);
		R.Check(Up.Num() == 6, FString::Printf(TEXT("ramp up and raised belts over it (%d pieces)"), Up.Num()));
		const TArray<AActor*> Down = R.Belt(R.At(7, Y, 1), FIntPoint(R.Origin.X + 9, R.Origin.Y + Y), 0, 0, 0);
		R.Check(Down.Num() == 2, FString::Printf(TEXT("then down again (%d pieces)"), Down.Num()));
		ADNICrate* Crate = Cast<ADNICrate>(R.Put(DNIItems::Crate, R.At(10, Y)));
		R.Factory->Step(0.01f);
		const ADNIBeltPiece* Over = R.Factory->FindPiece(R.At(4, Y, 1));
		const ADNIBeltPiece* Under = R.Factory->FindPiece(R.At(4, Y, 0));
		R.Check(Over && Under && Over != Under, TEXT("the raised belt and the ground belt share a column"));
		int32 Holding = 0;
		for (const FDNISupport& Support : R.Factory->GetSupports())
		{
			Holding += FMath::Abs(Support.Base.Y - DNIGrid::Floor(R.At(0, Y)).Y) < 1.0;
		}
		R.Check(Holding >= 2, FString::Printf(TEXT("supports stand under the bridge (%d)"), Holding));
		if (!Crate || Up.IsEmpty())
		{
			return;
		}
		int32 Put = 0;
		for (int32 i = 0; i < 12; ++i)
		{
			Put += R.Factory->InsertItem(R.At(0, Y), DNIItems::Tomato, FIntPoint(R.Origin.X, R.Origin.Y + Y - 1), DNIGrid::Floor(R.At(0, Y - 1)));
			R.Steps(0.4f);
		}
		R.Steps(12.f);
		R.Check(Put >= 8 && Crate->GetCount() == Put, FString::Printf(TEXT("%d dropped on, %d came over the bridge into the crate"), Put, Crate->GetCount()));
		R.Check(R.SpacingOk(), TEXT("no two items ever closer than the spacing"));
	}

	void TestQueue(FRun& R)
	{
		const int32 Y = 14;
		const TArray<AActor*> Line = R.Belt(R.At(0, Y), FIntPoint(R.Origin.X + 2, R.Origin.Y + Y), 0);
		int32 Put = 0;
		for (int32 i = 0; i < 20; ++i)
		{
			Put += R.Factory->InsertItem(R.At(0, Y), DNIItems::Tomato, FIntPoint(R.Origin.X, R.Origin.Y + Y - 1), DNIGrid::Floor(R.At(0, Y)));
			R.Steps(0.25f);
		}
		R.Steps(8.f);
		int32 On = 0;
		for (AActor* Actor : Line)
		{
			On += Cast<ADNIBeltPiece>(Actor)->NumItems();
		}
		R.Check(On == Put && Put >= 9 && Put <= 13, FString::Printf(TEXT("a dead end queues: %d put on, %d still there, none lost"), Put, On));
		R.Check(R.SpacingOk(), TEXT("the queue keeps its spacing"));

		// Save and load in place.
		TArray<TArray<uint8>> Saved;
		TArray<double> Places;
		for (AActor* Actor : Line)
		{
			for (const FDNIBeltItem& Item : Cast<ADNIBeltPiece>(Actor)->Items)
			{
				Places.Add(Item.Left);
			}
			Saved.Add(Write([&](FArchive& Ar) { Cast<IDNISaveable>(Actor)->SaveState(Ar); }));
			Cast<ADNIBeltPiece>(Actor)->ClearContents();
		}
		for (int32 i = 0; i < Line.Num(); ++i)
		{
			Read(Saved[i], [&](FArchive& Ar) { Cast<IDNISaveable>(Line[i])->SaveState(Ar); });
		}
		TArray<double> After;
		for (AActor* Actor : Line)
		{
			for (const FDNIBeltItem& Item : Cast<ADNIBeltPiece>(Actor)->Items)
			{
				After.Add(Item.Left);
			}
		}
		R.Check(After == Places, TEXT("save and load: the same items in the same places"));
	}

	void TestMergeSplit(FRun& R)
	{
		// Two feeds into a merger, then a splitter to three crates.
		const int32 Y = 20;
		R.Belt(R.At(0, Y), FIntPoint(R.Origin.X + 2, R.Origin.Y + Y), 0);
		R.Belt(R.At(3, Y - 3), FIntPoint(R.Origin.X + 3, R.Origin.Y + Y - 1), 0, 1, 1);
		AActor* Merger = R.Put(TEXT("BeltMerger"), R.At(3, Y), 0);
		R.Belt(R.At(4, Y), FIntPoint(R.Origin.X + 4, R.Origin.Y + Y), 0);
		AActor* Splitter = R.Put(TEXT("BeltSplitter"), R.At(5, Y), 0);
		ADNICrate* Left = Cast<ADNICrate>(R.Put(DNIItems::Crate, R.At(5, Y - 1)));
		ADNICrate* Ahead = Cast<ADNICrate>(R.Put(DNIItems::Crate, R.At(6, Y)));
		ADNICrate* Right = Cast<ADNICrate>(R.Put(DNIItems::Crate, R.At(5, Y + 1)));
		if (!Merger || !Splitter || !Left || !Ahead || !Right)
		{
			R.Check(false, TEXT("merger and splitter test could not be built"));
			return;
		}
		int32 Put = 0;
		for (int32 i = 0; i < 30; ++i)
		{
			Put += R.Factory->InsertItem(R.At(0, Y), DNIItems::Tomato, FIntPoint(R.Origin.X, R.Origin.Y + Y - 1), DNIGrid::Floor(R.At(0, Y)));
			Put += R.Factory->InsertItem(R.At(3, Y - 3), DNIItems::Tomato, FIntPoint(R.Origin.X + 2, R.Origin.Y + Y - 3), DNIGrid::Floor(R.At(3, Y - 3)));
			R.Steps(0.2f);
		}
		R.Steps(15.f);
		const int32 Got = Left->GetCount() + Ahead->GetCount() + Right->GetCount();
		R.Check(Got == Put, FString::Printf(TEXT("merger and splitter lose nothing: %d in, %d in crates"), Put, Got));
		const int32 Low = FMath::Min3(Left->GetCount(), Ahead->GetCount(), Right->GetCount());
		const int32 High = FMath::Max3(Left->GetCount(), Ahead->GetCount(), Right->GetCount());
		R.Check(Low > 0 && High - Low <= 2, FString::Printf(TEXT("splitter shares in turn: %d / %d / %d"), Left->GetCount(), Ahead->GetCount(), Right->GetCount()));

		// The crate passes items on to a belt that leaves its front.
		const TArray<AActor*> Out = R.Belt(R.At(7, Y), FIntPoint(R.Origin.X + 9, R.Origin.Y + Y), 0);
		const int32 Before = Ahead->GetCount();
		R.Steps(3.f);
		R.Check(Before > 0 && Ahead->GetCount() < Before, FString::Printf(TEXT("a crate feeds a belt leaving its front (%d -> %d)"), Before, Ahead->GetCount()));
	}

	void TestChute(FRun& R)
	{
		ADNISellChute* Chute = ADNISellChute::Get(R.World);
		R.Check(Chute != nullptr, TEXT("the sell chute stands at the home-zone edge"));
		if (!Chute)
		{
			return;
		}
		const int32 Before = R.Farm->GetMoney();
		const FIntVector Mouth = Chute->GetGrid();
		R.Check(R.Factory->InsertItem(Mouth, DNIItems::Tomato, FIntPoint(Mouth.X - 1, Mouth.Y), Chute->GetActorLocation() + FVector(-80.0, 0.0, 60.0)), TEXT("the chute takes an item"));
		R.Check(R.Farm->GetMoney() == Before + DNIItems::Find(DNIItems::Tomato)->SellPrice, TEXT("and pays its price"));
		const FIntVector Feed(DNIHollow::SellChuteCell.X, DNIHollow::SellChuteCell.Y, 0);
		R.Check(R.Build->Evaluate(DNIItems::Conveyor, nullptr, Feed, 0, R.Player).bValid || R.Grid->GetAt(Feed) != nullptr, TEXT("a belt can stand in the cell that feeds the chute"));
	}

	void TestDecks(FRun& R)
	{
		const int32 Y = 26;
		AActor* Scaffold = R.Put(TEXT("Scaffold"), R.At(0, Y));
		R.Check(!R.Build->Evaluate(TEXT("Crate"), nullptr, R.At(2, Y, 1), 0, R.Player).bValid, TEXT("a crate in the air without a deck is refused"));
		AActor* OnTop = R.Put(DNIItems::Crate, R.At(0, Y, 1));
		AActor* Second = R.Put(TEXT("Scaffold"), R.At(1, Y));
		AActor* Stacked = R.Put(TEXT("Scaffold"), R.At(1, Y, 1));
		R.Check(Scaffold && OnTop && Second && Stacked, TEXT("scaffolds stack and carry things on their deck"));
		FText Why;
		R.Check(Scaffold && !Cast<ADNIBuildable>(Scaffold)->CanPickUp(Why), FString::Printf(TEXT("a scaffold with something on it stays: %s"), *Why.ToString()));
		R.Put(TEXT("Platform"), R.At(3, Y));
		R.Put(TEXT("Stairs"), R.At(6, Y));
	}

	void TestBlueprint(FRun& R)
	{
		// Three belts and a splitter, copied, pasted a quarter turn round elsewhere, then undone.
		const int32 Y = 30;
		R.Belt(R.At(0, Y), FIntPoint(R.Origin.X + 2, R.Origin.Y + Y), 0);
		AActor* Splitter = R.Put(TEXT("BeltSplitter"), R.At(3, Y), 0);
		const FDNIBlueprint Copy = R.Build->CopyArea(FIntPoint(R.Origin.X, R.Origin.Y + Y), FIntPoint(R.Origin.X + 3, R.Origin.Y + Y));
		R.Check(Splitter && Copy.Pieces.Num() == 4, FString::Printf(TEXT("copy: 3 belts and a splitter (%d pieces)"), Copy.Pieces.Num()));
		const FIntVector Target = R.At(12, Y + 1);
		const FDNIBuildPlan Plan = R.Build->PlanBlueprint(Copy, Target, 1, R.Player);
		bool bTurned = Plan.Pieces.Num() == 4;
		for (const FDNIPlacement& Piece : Plan.Pieces)
		{
			bTurned &= Piece.Rot == 1 && Piece.Anchor.X == Plan.Pieces[0].Anchor.X && Piece.Anchor.Z == 0;
		}
		R.Check(bTurned, TEXT("paste turned: every piece faces +Y, in one column"));
		R.Check(Plan.NumAffordable == 4 && Plan.CostAll > 0, FString::Printf(TEXT("paste plan valid and priced (%d of %d, %d coins) %s"),
			Plan.NumAffordable, Plan.Pieces.Num(), Plan.CostAll, *Plan.Note.ToString()));
		const int32 Before = R.Farm->GetMoney();
		const TArray<AActor*> Pasted = R.Keep(R.Build->Build(Plan, R.Player));
		R.Check(Pasted.Num() == 4 && R.Farm->GetMoney() == Before - Plan.Cost, FString::Printf(TEXT("paste builds 4 and pays %d"), Plan.Cost));
		int32 Splitters = 0;
		for (const AActor* Actor : Pasted)
		{
			Splitters += Actor && Actor->IsA<ADNIBeltSplitter>() && DNIGrid::RotOf(Actor->GetActorRotation().Yaw) == 1;
		}
		R.Check(Splitters == 1, TEXT("the pasted splitter is turned too"));
		R.Check(!R.Build->PlanBlueprint(Copy, Target, 1, R.Player).Pieces.ContainsByPredicate([](const FDNIPlacement& P) { return P.bValid; }),
			TEXT("a second paste on top is refused"));
		R.Check(R.Build->UndoLast(R.Player) && R.Farm->GetMoney() == Before, TEXT("Z takes the whole paste back with a full refund"));
		bool bGone = true;
		for (const AActor* Actor : Pasted)
		{
			bGone &= !IsValid(Actor) || Actor->IsActorBeingDestroyed();
		}
		R.Check(bGone, TEXT("and none of it is left standing"));
		// The village's pieces are buildable in the cave.
		for (const TCHAR* Id : { TEXT("TownBench"), TEXT("TownPlanter"), TEXT("TownLampPost"), TEXT("PicketFence") })
		{
			R.Check(UDNIBuildSubsystem::ClassFor(Id) && R.Build->GetOffer(Id, R.Player).State != EDNIOffer::Locked, FString::Printf(TEXT("%s is in the build menu"), Id));
		}
	}

	/** Spawned straight in (not through the build menu, so no price needed), removed at the end of the test. */
	template <class T>
	T* Raw(FRun& R, TArray<TWeakObjectPtr<AActor>>& Extra, UClass* Class, const FIntVector& Cell, int32 Rot)
	{
		const FDNIFootprint Print = UDNIBuildSubsystem::FootprintOf(Class);
		const FVector Origin = UDNIGridSubsystem::OriginFor(Print, Cell, Rot);
		FText Why;
		if (!R.Grid->Fits(Print, Origin, Rot, nullptr, Why))
		{
			R.Check(false, FString::Printf(TEXT("room for %s at %s: %s"), *Class->GetName(), *Cell.ToString(), *Why.ToString()));
			return nullptr;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Made = R.World->SpawnActor<AActor>(Class, FTransform(FRotator(0.0, DNIGrid::YawOf(Rot), 0.0), Origin), Params);
		Extra.Add(Made);
		return Cast<T>(Made);
	}

	void TestMoreBelts(FRun& R)
	{
		TArray<TWeakObjectPtr<AActor>> Extra;
		// Merger fairness: two full crates into one merger, from behind and from the side.
		int32 Y = 2;
		ADNICrate* Back = Raw<ADNICrate>(R, Extra, ADNICrate::StaticClass(), R.At(20, Y), 0);
		ADNICrate* Side = Raw<ADNICrate>(R, Extra, ADNICrate::StaticClass(), R.At(23, Y - 3), 1);
		R.Belt(R.At(21, Y), FIntPoint(R.Origin.X + 20 + 2, R.Origin.Y + Y), 0);
		R.Belt(R.At(23, Y - 2), FIntPoint(R.Origin.X + 20 + 3, R.Origin.Y + Y - 1), 0, 1, 1);
		R.Put(TEXT("BeltMerger"), R.At(23, Y), 0);
		R.Belt(R.At(24, Y), FIntPoint(R.Origin.X + 20 + 5, R.Origin.Y + Y), 0);
		ADNICrate* Sink = Raw<ADNICrate>(R, Extra, ADNICrate::StaticClass(), R.At(26, Y), 0);
		if (Back && Side && Sink)
		{
			Back->Fill(DNIItems::Tomato, ADNICrate::Capacity);
			Side->Fill(DNIItems::Tomato, ADNICrate::Capacity);
			R.Factory->MarkDirty();
			R.Steps(5.f);
			const int32 FromBack = ADNICrate::Capacity - Back->GetCount();
			const int32 FromSide = ADNICrate::Capacity - Side->GetCount();
			R.Check(FromBack > 4 && FromSide > 4 && FMath::Abs(FromBack - FromSide) <= 3,
				FString::Printf(TEXT("merger takes turns: %d from behind, %d from the side"), FromBack, FromSide));
		}

		// Counter: a full crate through a counter; about 6 items a second at most.
		Y = 6;
		ADNICrate* Source = Raw<ADNICrate>(R, Extra, ADNICrate::StaticClass(), R.At(20, Y), 0);
		R.Belt(R.At(21, Y), FIntPoint(R.Origin.X + 20 + 1, R.Origin.Y + Y), 0);
		ADNIBeltCounter* Counter = Raw<ADNIBeltCounter>(R, Extra, ADNIBeltCounter::StaticClass(), R.At(22, Y), 0);
		R.Belt(R.At(23, Y), FIntPoint(R.Origin.X + 20 + 3, R.Origin.Y + Y), 0);
		Raw<ADNICrate>(R, Extra, ADNICrate::StaticClass(), R.At(24, Y), 0);
		if (Source && Counter)
		{
			Source->Fill(DNIItems::Tomato, ADNICrate::Capacity);
			R.Factory->MarkDirty();
			R.Steps(4.f);
			R.Check(Counter->GetTotal() >= 10 && Counter->GetPerMinute() >= 150 && Counter->GetPerMinute() <= 400,
				FString::Printf(TEXT("counter: %d passed, %d / min"), Counter->GetTotal(), Counter->GetPerMinute()));
		}

		// Tunnel: under a cross belt, 3 cells between entrance and exit.
		Y = 10;
		ADNICrate* Feed = Raw<ADNICrate>(R, Extra, ADNICrate::StaticClass(), R.At(20, Y), 0);
		R.Belt(R.At(21, Y), FIntPoint(R.Origin.X + 20 + 1, R.Origin.Y + Y), 0);
		ADNIBeltTunnelIn* In = Raw<ADNIBeltTunnelIn>(R, Extra, ADNIBeltTunnelIn::StaticClass(), R.At(22, Y), 0);
		const TArray<AActor*> Cross = R.Belt(R.At(24, Y - 1), FIntPoint(R.Origin.X + 20 + 4, R.Origin.Y + Y + 1), 0, 1, 1);
		ADNIBeltTunnelOut* Out = Raw<ADNIBeltTunnelOut>(R, Extra, ADNIBeltTunnelOut::StaticClass(), R.At(26, Y), 0);
		R.Belt(R.At(27, Y), FIntPoint(R.Origin.X + 20 + 7, R.Origin.Y + Y), 0);
		ADNICrate* Far = Raw<ADNICrate>(R, Extra, ADNICrate::StaticClass(), R.At(28, Y), 0);
		ADNIBeltTunnelIn* Lonely = Raw<ADNIBeltTunnelIn>(R, Extra, ADNIBeltTunnelIn::StaticClass(), R.At(20, Y + 3), 0);
		Raw<ADNIBeltTunnelOut>(R, Extra, ADNIBeltTunnelOut::StaticClass(), R.At(26, Y + 3), 0);
		if (Feed && In && Out && Far && Lonely)
		{
			R.Check(In->FindExit() == Out && Lonely->FindExit() == nullptr, TEXT("tunnel: an entrance finds its exit 4 cells ahead, not 6"));
			Feed->Fill(DNIItems::Tomato, 20);
			R.Factory->MarkDirty();
			R.Steps(8.f);
			int32 OnCross = 0;
			for (const AActor* Piece : Cross)
			{
				OnCross += Piece ? Cast<ADNIBeltPiece>(Piece)->NumItems() : 0;
			}
			R.Check(Far->GetCount() == 20 && OnCross == 0, FString::Printf(TEXT("tunnel: %d of 20 came up on the far side, none on the belt it passed under"), Far->GetCount()));
		}

		// The chute sells what a belt brings, at the normal price.
		const FIntVector Mouth(DNIHollow::SellChuteCell.X, DNIHollow::SellChuteCell.Y, 0);
		if (ADNISellChute::Get(R.World) && !R.Grid->GetAt(Mouth))
		{
			const TArray<AActor*> Last = R.Belt(Mouth, FIntPoint(Mouth.X, Mouth.Y), 0, 0, 0);
			const int32 Before = R.Farm->GetMoney();
			R.Factory->InsertItem(Mouth, DNIItems::Tomato, FIntPoint(Mouth.X - 1, Mouth.Y), DNIGrid::Floor(Mouth));
			R.Steps(2.f);
			R.Check(Last.Num() == 1 && R.Farm->GetMoney() == Before + DNIItems::Find(DNIItems::Tomato)->SellPrice,
				FString::Printf(TEXT("a belt into the chute sells at the normal price (%d -> %d)"), Before, R.Farm->GetMoney()));
		}

		for (const TWeakObjectPtr<AActor>& Each : Extra)
		{
			if (AActor* Gone = Each.Get())
			{
				Gone->Destroy();
			}
		}
		R.Factory->MarkDirty();
	}

	void TestTicking(FRun& R)
	{
		// Everything in the build menu that keeps ticking is built the real way (plan, price, build, landing) and must still be
		// ticking once its landing is over; a belt must have stopped. The base's own Tick is run by hand, so only its rule is tested.
		const auto Land = [](ADNIBuildable* Built)
		{
			for (int32 i = 0; i < 4; ++i)
			{
				Built->ADNIBuildable::Tick(0.2f);
			}
		};
		TArray<FString> Ticking, Stopped, NoRoom;
		TSet<UClass*> Done;
		int32 Slot = 0;
		for (const FDNIItemDef& Def : DNIItems::All())
		{
			UClass* Class = UDNIBuildSubsystem::FindRule(Def.Id) ? UDNIBuildSubsystem::ClassFor(Def.Id) : nullptr;
			const ADNIBuildable* Default = Class ? Cast<ADNIBuildable>(Class->GetDefaultObject()) : nullptr;
			if (!Default || !Default->KeepsTicking() || Done.Contains(Class))
			{
				continue;
			}
			Done.Add(Class);
			ADNIBuildable* Built = nullptr;
			for (int32 Tries = 0; Tries < 60 && !Built; ++Tries, ++Slot)
			{
				FDNIBuildPlan Plan;
				Plan.Pieces.Add(R.Build->Evaluate(Def.Id, Class, R.At(40 + (Slot % 10) * 3, 2 + (Slot / 10) * 3), 0, R.Player));
				R.Build->Price(Plan, R.Player);
				if (Plan.NumAffordable == 1)
				{
					const TArray<AActor*> Made = R.Keep(R.Build->Build(Plan, R.Player));
					Built = Made.Num() == 1 ? Cast<ADNIBuildable>(Made[0]) : nullptr;
				}
			}
			if (!Built)
			{
				NoRoom.Add(Def.Id.ToString());
				continue;
			}
			Land(Built);
			(Built->IsActorTickEnabled() ? Ticking : Stopped).Add(Def.Id.ToString());
		}
		R.Check(Stopped.IsEmpty() && !Ticking.IsEmpty(), FString::Printf(TEXT("keep ticking after landing: %s%s%s"), *FString::Join(Ticking, TEXT(" ")),
			Stopped.IsEmpty() ? TEXT("") : *(TEXT(" | STOPPED: ") + FString::Join(Stopped, TEXT(" "))),
			NoRoom.IsEmpty() ? TEXT("") : *(TEXT(" | not placed: ") + FString::Join(NoRoom, TEXT(" ")))));
		// And a belt does not.
		const TArray<AActor*> Belt = R.Belt(R.At(40, 0), FIntPoint(R.Origin.X + 40, R.Origin.Y), 0);
		if (ADNIBuildable* Piece = Belt.Num() == 1 ? Cast<ADNIBuildable>(Belt[0]) : nullptr)
		{
			Land(Piece);
			R.Check(!Piece->IsActorTickEnabled(), TEXT("a belt stops ticking after its landing"));
		}
	}

	void SelfTest(UWorld* World)
	{
		FRun R;
		R.World = World;
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		R.Player = Controller ? Controller->GetPawn() : nullptr;
		R.Bag = R.Player ? R.Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
		if (!R.Bag)
		{
			UE_LOG(LogDNI, Error, TEXT("FactorySelfTest: no player with a bag"));
			return;
		}
		R.Build = World->GetSubsystem<UDNIBuildSubsystem>();
		R.Factory = World->GetSubsystem<UDNIFactorySubsystem>();
		R.Grid = World->GetSubsystem<UDNIGridSubsystem>();
		R.Farm = World->GetSubsystem<UDNIFarmState>();
		const TArray<uint8> OldBag = Write([&](FArchive& Ar) { R.Bag->SaveState(Ar); });
		const TArray<uint8> OldFarm = Write([&](FArchive& Ar) { R.Farm->SaveState(Ar); });

		// Everything unlocked and plenty of coins, for the length of the test.
		for (const FDNIItemDef& Def : DNIItems::All())
		{
			if (!Def.Requires.IsNone())
			{
				R.Farm->Reach(Def.Requires);
			}
		}
		R.Farm->AddMoney(100000);

		TestGrid(R);
		TestMoney(R);
		TestPaths(R);
		TestBridge(R);
		TestQueue(R);
		TestMergeSplit(R);
		TestChute(R);
		TestDecks(R);
		TestBlueprint(R);
		TestMoreBelts(R);
		TestTicking(R);

		// Newest first by undo, until nothing is left.
		const int32 MoneyBeforeUndo = R.Farm->GetMoney();
		int32 Undone = 0;
		while (Undone < 200 && R.Build->UndoLast(R.Player))
		{
			++Undone;
		}
		int32 Standing = 0;
		for (const TWeakObjectPtr<AActor>& Entry : R.Made)
		{
			Standing += Entry.IsValid() && !Entry->IsActorBeingDestroyed();
		}
		R.Check(Standing == 0, FString::Printf(TEXT("undo takes everything back, %d steps, %d left standing"), Undone, Standing));
		R.Check(R.Farm->GetMoney() > MoneyBeforeUndo, TEXT("and refunds coins"));
		for (const TWeakObjectPtr<AActor>& Entry : R.Made)
		{
			if (AActor* Left = Entry.Get(); Left && !Left->IsActorBeingDestroyed())
			{
				Left->Destroy();
			}
		}
		Read(OldBag, [&](FArchive& Ar) { R.Bag->SaveState(Ar); });
		Read(OldFarm, [&](FArchive& Ar) { R.Farm->SaveState(Ar); });

		R.Lines.Insert(FString::Printf(TEXT("%s: %d checks, %d failed"), R.Failed ? TEXT("FAILED") : TEXT("PASSED"), R.Lines.Num(), R.Failed), 0);
		for (const FString& Line : R.Lines)
		{
			UE_LOG(LogDNI, Display, TEXT("FactorySelfTest: %s"), *Line);
		}
		FFileHelper::SaveStringArrayToFile(R.Lines, *(FPaths::ProjectSavedDir() / TEXT("factory_selftest.txt")));
	}

	FAutoConsoleCommandWithWorld SelfTestCommand(TEXT("dni.Factory.SelfTest"), TEXT("Builds, runs and removes test lines, then reports."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&SelfTest), ECVF_Cheat);
}

#endif
