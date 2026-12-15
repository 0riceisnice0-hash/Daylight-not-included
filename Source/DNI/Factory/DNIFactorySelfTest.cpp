// Console command dni.Factory.SelfTest: builds a real line on the terrace through the same functions the player uses, runs it
// fast-forward, and checks that no tomato is ever lost, duplicated or pushed into another. Puts everything back afterwards.
// Result goes to the log ("FactorySelfTest: ...") and to Saved/factory_selftest.txt.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Core/DNIGame.h"
#include "Core/DNITypes.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Factory/DNIConveyor.h"
#include "Factory/DNICrate.h"
#include "Factory/DNIFactorySubsystem.h"
#include "Factory/DNIFoundation.h"
#include "Factory/DNIHopper.h"
#include "Factory/DNIProduceLift.h"
#include "Factory/DNISolarPanel.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

namespace
{
	struct FRun
	{
		UWorld* World;
		APawn* Player;
		UDNIInventoryComponent* Bag;
		UDNIBuildSubsystem* Build;
		UDNIFactorySubsystem* Factory;
		UDNIFarmState* Farm;
		TArray<FString> Lines;
		TArray<TWeakObjectPtr<AActor>> Made;
		int32 Failed = 0;

		void Check(bool bOk, const FString& What)
		{
			Failed += !bOk;
			Lines.Add(FString(bOk ? TEXT("ok    ") : TEXT("FAIL  ")) + What);
		}

		FDNIPlacement Try(FName Item, double X, double Y, double Z, float Yaw = 0.f) const
		{
			FHitResult Aim;
			Aim.bBlockingHit = true;
			Aim.ImpactPoint = FVector(X, Y, Z);
			return Build->Evaluate(Item, Aim, Yaw, Player);
		}

		AActor* Put(FName Item, double X, double Y, double Z, float Yaw = 0.f)
		{
			const FDNIPlacement Where = Try(Item, X, Y, Z, Yaw);
			AActor* Actor = Build->Place(Where, Player);
			Check(Actor != nullptr, FString::Printf(TEXT("place %s at %.0f %.0f %s"), *Item.ToString(), X, Y, *Where.Note.ToString()));
			if (Actor)
			{
				Made.Add(Actor);
			}
			return Actor;
		}

		int32 Tomatoes() const
		{
			int32 Total = Bag->CountOf(DNIItems::Tomato);
			for (const TWeakObjectPtr<AActor>& Entry : Made)
			{
				TArray<FDNIStack> Inside;
				if (const ADNIBuildable* Thing = Cast<ADNIBuildable>(Entry.Get()))
				{
					Thing->GetContents(Inside);
				}
				for (const FDNIStack& Stack : Inside)
				{
					Total += Stack.Item == DNIItems::Tomato ? Stack.Count : 0;
				}
			}
			return Total;
		}

		/** Runs the line; returns false the moment the count or the spacing is wrong. */
		bool Run(float Seconds, ADNISolarPanel* Panel, float Light, int32 Expect)
		{
			bool bGood = true;
			FDNIReceivedLight Shine;
			Shine.Power = FLinearColor(Light, Light, Light);
			for (float Time = 0.f; Time < Seconds; Time += 1.f / 30.f)
			{
				if (Panel)
				{
					Panel->ReceiveLight(Shine);
					Panel->Tick(1.f / 30.f);
				}
				Factory->Step(1.f / 30.f);
				bGood &= Tomatoes() == Expect;
				for (const TWeakObjectPtr<AActor>& Entry : Made)
				{
					if (const ADNIConveyor* Belt = Cast<ADNIConveyor>(Entry.Get()))
					{
						for (int32 i = 1; i < Belt->Items.Num(); ++i)
						{
							bGood &= Belt->Items[i].Left - Belt->Items[i - 1].Left >= UDNIFactorySubsystem::Spacing - 0.1;
						}
					}
				}
			}
			return bGood;
		}
	};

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

	TArray<double> Places(const FRun& R)
	{
		TArray<double> All;
		for (const TWeakObjectPtr<AActor>& Entry : R.Made)
		{
			if (const ADNIConveyor* Belt = Cast<ADNIConveyor>(Entry.Get()))
			{
				for (const FDNIBeltItem& Item : Belt->Items)
				{
					All.Add(Belt->GetItemTransform(Item).GetLocation().X * 1000.0 + Item.Left);
				}
			}
		}
		return All;
	}

	/** Coins, bag and undo: whatever the order, nothing is made and nothing is lost. */
	void TestMoney(FRun& R)
	{
		const FName Mount = DNIItems::MirrorMount;
		const int32 Price = DNIItems::Find(Mount)->Price;
		R.Bag->Remove(Mount, R.Bag->CountOf(Mount));
		R.Farm->Spend(R.Farm->GetMoney());
		R.Farm->Reach(DNIMilestones::MountPlaced);
		R.Farm->AddMoney(Price * 2 + 5);
		const auto Is = [&R, Mount](int32 Money, int32 InBag) { return R.Farm->GetMoney() == Money && R.Bag->CountOf(Mount) == InBag; };
		const auto Now = [&R, Mount]() { return FString::Printf(TEXT(" (%d coins, %d in the bag)"), R.Farm->GetMoney(), R.Bag->CountOf(Mount)); };

		AActor* First = R.Put(Mount, 300.0, -300.0, 0.0);
		R.Check(First && Is(Price + 5, 0), TEXT("placing without stock costs one price") + Now());
		R.Put(Mount, 600.0, 100.0, 0.0);
		R.Check(Is(5, 0), TEXT("and once more") + Now());
		R.Check(!R.Build->Place(R.Try(Mount, 600.0, 350.0, 0.0), R.Player) && Is(5, 0), TEXT("too poor for a third, nothing taken") + Now());
		R.Check(R.Build->UndoLast(R.Player) && Is(Price + 5, 0), TEXT("undo of a paid placement gives the coins, not the item") + Now());
		R.Check(R.Build->PickUp(First, R.Player) && Is(Price + 5, 1), TEXT("F gives the item, not the coins") + Now());
		R.Build->UndoLast(R.Player);
		R.Check(Is(Price + 5, 1), TEXT("undo after F refunds nothing again") + Now());
		R.Put(Mount, 300.0, -300.0, 0.0);
		R.Check(Is(Price + 5, 0), TEXT("stock goes first, coins untouched") + Now());
		R.Check(R.Build->UndoLast(R.Player) && Is(Price + 5, 1), TEXT("undo of that gives the item, not coins") + Now());

		// The bag packed with tomatoes: an undo that would give the item has to wait, and may lose nothing.
		AActor* Waiting = R.Put(Mount, 300.0, -300.0, 0.0);
		int32 Filled = R.Bag->Add(DNIItems::Tomato, 100000);
		R.Check(!R.Build->UndoLast(R.Player) && IsValid(Waiting) && Is(Price + 5, 0), TEXT("full bag: undo refused, the mirror stays") + Now());
		R.Bag->Remove(DNIItems::Tomato, Filled);
		R.Check(R.Build->UndoLast(R.Player) && Is(Price + 5, 1), TEXT("with room again the same undo works") + Now());

		// Paid at one price, undone at another, bag full: coins need no room, and it is the old price that counts.
		R.Bag->Remove(Mount, 1);
		R.Put(Mount, 300.0, -300.0, 0.0);
		R.Check(Is(5, 0), TEXT("paid again") + Now());
		Filled = R.Bag->Add(DNIItems::Tomato, 100000);
		FDNIItemDef* Def = const_cast<FDNIItemDef*>(DNIItems::Find(Mount));
		Def->Price = Price * 3;
		const bool bUndone = R.Build->UndoLast(R.Player);
		Def->Price = Price;
		R.Bag->Remove(DNIItems::Tomato, Filled);
		R.Check(bUndone && Is(Price + 5, 0), TEXT("price tripled meanwhile: undo returns what was paid, even with a full bag") + Now());
	}

	/** A floor that no longer fits hands back everything on it. */
	void TestSettle(FRun& R)
	{
		AActor* Good = R.Put(DNIItems::Foundation, 700.0, 500.0, 0.0);
		AActor* Deck = R.Put(DNIItems::Foundation, 900.0, 500.0, 0.0);
		ADNIConveyor* Belt = Deck ? Cast<ADNIConveyor>(R.Put(DNIItems::Conveyor, 850.0, 450.0, Deck->GetActorLocation().Z)) : nullptr;
		if (!Good || !Belt)
		{
			return;
		}
		Belt->Enter(DNIItems::Tomato, 0, 60.0, 5, 0.f);
		const int32 Standing = R.Made.Num();
		const int32 Decks = R.Bag->CountOf(DNIItems::Foundation);
		const int32 Belts = R.Bag->CountOf(DNIItems::Conveyor);
		const int32 Fruit = R.Bag->CountOf(DNIItems::Tomato);
		Deck->AddActorWorldOffset(FVector(0.0, 0.0, -60.0));
		R.Build->SettleAfterLoad(R.Player);
		int32 Left = 0;
		for (const TWeakObjectPtr<AActor>& Entry : R.Made)
		{
			Left += Entry.IsValid();
		}
		R.Check(R.Bag->CountOf(DNIItems::Foundation) == Decks + 1 && R.Bag->CountOf(DNIItems::Conveyor) == Belts + 1 && R.Bag->CountOf(DNIItems::Tomato) == Fruit + 1,
			TEXT("a buried floor, its belt and the tomato on it all come back"));
		R.Check(IsValid(Good), FString::Printf(TEXT("what still fits stays (%d of %d)"), Left, Standing));

		// Undo of something that carries goods hands those over as well, and a floor in use is refused.
		ADNIConveyor* Again = Cast<ADNIConveyor>(R.Put(DNIItems::Conveyor, 650.0, 450.0, Good->GetActorLocation().Z));
		if (Again)
		{
			R.Check(!R.Build->PickUp(Good, R.Player), TEXT("a floor with a belt on it stays"));
			const int32 HadBelts = R.Bag->CountOf(DNIItems::Conveyor);
			const int32 HadFruit = R.Bag->CountOf(DNIItems::Tomato);
			Again->Enter(DNIItems::Tomato, 0, 60.0, 5, 0.f);
			const int32 Filled = R.Bag->Add(DNIItems::Tomato, 100000);
			TArray<FDNIStack> Riding;
			const bool bRefused = !R.Build->UndoLast(R.Player);
			if (IsValid(Again))
			{
				Again->GetContents(Riding);
			}
			R.Bag->Remove(DNIItems::Tomato, Filled);
			R.Check(bRefused && Riding.Num() == 1 && R.Bag->CountOf(DNIItems::Conveyor) == HadBelts && R.Bag->CountOf(DNIItems::Tomato) == HadFruit,
				TEXT("full bag: undo of a loaded belt refused, belt and tomato stay"));
			R.Check(R.Build->UndoLast(R.Player) && R.Bag->CountOf(DNIItems::Conveyor) == HadBelts + 1 && R.Bag->CountOf(DNIItems::Tomato) == HadFruit + 1,
				TEXT("undo of a loaded belt returns the belt and its tomato"));
		}
		R.Build->PickUp(Good, R.Player);
	}

	void TestLine(FRun& R)
	{
		// Decks x -400..600, y 400..600: open terrace, clear of bed, pool, lift and shaft.
		double Z = 0.0;
		for (const double X : { -300.0, -100.0, 100.0, 300.0 })
		{
			if (const AActor* Deck = R.Put(DNIItems::Foundation, X, 500.0, 0.0))
			{
				R.Check(Z == 0.0 || FMath::IsNearlyEqual(Deck->GetActorLocation().Z, Z, 0.01), TEXT("deck is level with the first"));
				Z = Deck->GetActorLocation().Z;
			}
		}
		R.Check(!R.Try(DNIItems::Conveyor, 50.0, 1350.0, 0.0).bValid, TEXT("no belt on bare ground"));

		ADNIHopper* Hopper = Cast<ADNIHopper>(R.Put(DNIItems::Hopper, 350.0, 450.0, Z, 180.f));
		TArray<ADNIConveyor*> Belts;
		for (const double X : { 250.0, 150.0, 50.0, -50.0, -150.0 })
		{
			Belts.Add(Cast<ADNIConveyor>(R.Put(DNIItems::Conveyor, X, 450.0, Z, 180.f)));
		}
		ADNIConveyor* Corner = Cast<ADNIConveyor>(R.Put(DNIItems::Conveyor, -250.0, 450.0, Z, 90.f));
		Belts.Add(Corner);
		Belts.Add(Cast<ADNIConveyor>(R.Put(DNIItems::Conveyor, -250.0, 550.0, Z, 180.f)));
		ADNICrate* Crate = Cast<ADNICrate>(R.Put(DNIItems::Crate, -350.0, 550.0, Z));
		ADNISolarPanel* Panel = Cast<ADNISolarPanel>(R.Put(DNIItems::SolarPanel, 150.0, 550.0, Z, 90.f));
		R.Check(!R.Try(DNIItems::Conveyor, 50.0, 450.0, Z).bValid, TEXT("two belts cannot share a cell"));
		if (!Hopper || !Crate || !Panel || Belts.Contains(nullptr))
		{
			return;
		}

		R.Bag->Add(DNIItems::Tomato, 40);
		const int32 All = R.Tomatoes();
		R.Bag->Remove(DNIItems::Tomato, 15);
		R.Check(Hopper->Fill(15) == 15, TEXT("hopper takes 15"));

		R.Check(R.Run(4.f, Panel, 0.05f, All) && Hopper->GetCount() == 15 && Panel->BeltsRun == 0, TEXT("dim light: nothing moves"));
		R.Check(R.Run(12.f, Panel, 0.4f, All), TEXT("full light: 12 s without loss or overlap"));
		R.Check(Panel->BeltsRun == 7, FString::Printf(TEXT("panel runs all 7 belts (%d)"), Panel->BeltsRun));
		R.Check(FMath::IsNearlyEqual(Belts[2]->GetSpeed(), UDNIFactorySubsystem::FullSpeed, 0.1f), TEXT("full light is full speed"));
		R.Check(Hopper->GetCount() < 15 && Places(R).Num() > 3, FString::Printf(TEXT("%d riding, %d still in the hopper"), Places(R).Num(), Hopper->GetCount()));

		R.Run(4.f, Panel, 0.f, All);
		const TArray<double> Stopped = Places(R);
		R.Run(3.f, Panel, 0.f, All);
		R.Check(Places(R) == Stopped && Stopped.Num() > 0, TEXT("no power: everything stands still where it was"));

		// Save and load in place.
		TArray<TArray<uint8>> Saved;
		// Anything the test made may since have gone (settled away, picked up): skip it, never dereference it.
		for (const TWeakObjectPtr<AActor>& Entry : R.Made)
		{
			IDNISaveable* Saveable = Cast<IDNISaveable>(Entry.Get());
			Saved.Add(Saveable ? Write([&](FArchive& Ar) { Saveable->SaveState(Ar); }) : TArray<uint8>());
		}
		for (ADNIConveyor* Belt : Belts)
		{
			Belt->ClearContents();
		}
		Crate->ClearContents();
		Hopper->ClearContents();
		for (int32 i = 0; i < Saved.Num(); ++i)
		{
			if (IDNISaveable* Saveable = Cast<IDNISaveable>(R.Made[i].Get()); Saveable && Saved[i].Num() > 0)
			{
				Read(Saved[i], [&](FArchive& Ar) { Saveable->SaveState(Ar); });
			}
		}
		R.Check(R.Tomatoes() == All && Places(R) == Stopped, TEXT("save and load: same tomatoes in the same places"));

		R.Run(6.f, Panel, 0.18f, All);
		R.Check(Belts[2]->GetSpeed() > 5.f && Belts[2]->GetSpeed() < UDNIFactorySubsystem::FullSpeed * 0.9f, FString::Printf(TEXT("weak light runs slowly (%.0f cm/s)"), Belts[2]->GetSpeed()));
		R.Check(R.Run(60.f, Panel, 0.4f, All) && Crate->GetCount() == 15 && Hopper->GetCount() == 0, FString::Printf(TEXT("all 15 arrive in the crate (%d)"), Crate->GetCount()));

		// Far more than the crate holds: the belt has to back up and the hopper has to wait.
		R.Bag->Add(DNIItems::Tomato, 80);
		const int32 More = R.Tomatoes();
		for (int32 Round = 0; Round < 3; ++Round)
		{
			const int32 Put = FMath::Min(R.Bag->CountOf(DNIItems::Tomato), ADNIHopper::Capacity - Hopper->GetCount());
			R.Bag->Remove(DNIItems::Tomato, Put);
			Hopper->Fill(Put);
			R.Check(R.Run(70.f, Panel, 0.4f, More), FString::Printf(TEXT("overfilling, round %d"), Round + 1));
		}
		const int32 Queue = Places(R).Num();
		R.Check(Crate->GetCount() == ADNICrate::Capacity && Queue > 15, FString::Printf(TEXT("crate full at %d, %d queueing, %d waiting in the hopper"), Crate->GetCount(), Queue, Hopper->GetCount()));
		const TArray<double> Jam = Places(R);
		R.Run(5.f, Panel, 0.4f, More);
		R.Check(Places(R) == Jam, TEXT("a full queue stands still"));

		// Take the corner away while it is loaded, run, and put it back.
		const int32 OnCorner = Corner->GetItems().Num();
		const int32 Before = R.Bag->CountOf(DNIItems::Tomato);
		R.Check(OnCorner > 0 && R.Build->PickUp(Corner, R.Player) && R.Bag->CountOf(DNIItems::Tomato) == Before + OnCorner, FString::Printf(TEXT("picking up a loaded belt returns its %d tomatoes"), OnCorner));
		R.Check(R.Run(3.f, Panel, 0.4f, More), TEXT("the line survives a missing belt"));
		R.Put(DNIItems::Conveyor, -250.0, 450.0, Z, 90.f);
		R.Check(R.Run(8.f, Panel, 0.4f, More), TEXT("and carries on when it is back"));

		AActor* Deck = R.Made[0].Get();
		R.Check(!R.Build->PickUp(Deck, R.Player), TEXT("a foundation with something on it stays"));

		// This one's face hangs over the edge at y 600.
		if (AActor* Edge = R.Put(DNIItems::SolarPanel, -50.0, 550.0, Z))
		{
			R.Check(R.Try(DNIItems::Foundation, -100.0, 700.0, 0.0).bValid, TEXT("the floor can be extended under a panel's edge"));
			const TArray<uint8> Bytes = Write([Edge](FArchive& Ar) { Cast<IDNISaveable>(Edge)->SaveState(Ar); });
			bool bRead = false;
			Read(Bytes, [Edge, &bRead](FArchive& Ar) { Cast<IDNISaveable>(Edge)->SaveState(Ar); bRead = !Ar.IsError() && Ar.AtEnd(); });
			R.Check(bRead && R.Build->PickUp(Edge, R.Player), TEXT("the second panel saves, loads and comes back"));
		}
	}

	void TestLift(FRun& R)
	{
		ADNIProduceLift* Lift = ADNIProduceLift::Get(R.World);
		R.Check(Lift != nullptr, TEXT("there is a lift"));
		if (!Lift)
		{
			return;
		}
		R.Check(!R.Try(DNIItems::Foundation, -500.0, -900.0, 0.0).bValid, TEXT("no building inside the lift"));
		const AActor* Deck = R.Put(DNIItems::Foundation, -300.0, -900.0, 0.0);
		ADNIConveyor* Belt = Deck ? Cast<ADNIConveyor>(R.Put(DNIItems::Conveyor, -350.0, -850.0, Deck->GetActorLocation().Z, 180.f)) : nullptr;
		ADNISolarPanel* Panel = Deck ? Cast<ADNISolarPanel>(R.Put(DNIItems::SolarPanel, -250.0, -950.0, Deck->GetActorLocation().Z)) : nullptr;
		if (Belt && Panel)
		{
			const int32 Money = R.Farm->GetMoney();
			const int32 Held = R.Tomatoes();
			Belt->Enter(DNIItems::Tomato, 0, 100.0, 77, 0.f);
			FDNIReceivedLight Shine;
			Shine.Power = FLinearColor(0.5f, 0.5f, 0.5f);
			for (int32 i = 0; i < 150; ++i)
			{
				Panel->ReceiveLight(Shine);
				Panel->Tick(1.f / 30.f);
				R.Factory->Step(1.f / 30.f);
			}
			R.Check(R.Farm->GetMoney() == Money + DNIItems::Find(DNIItems::Tomato)->SellPrice && R.Tomatoes() == Held, FString::Printf(TEXT("a belt sells one tomato to the lift once (%d to %d)"), Money, R.Farm->GetMoney()));
		}

		// By hand, then spend it and ride the purchase down.
		R.Bag->Add(DNIItems::Tomato, 12);
		const int32 Tomatoes = R.Bag->CountOf(DNIItems::Tomato);
		const int32 Money = R.Farm->GetMoney();
		const int32 Sold = Lift->Sell(R.Player, DNIItems::Tomato, 12);
		R.Check(Sold == 12 && R.Bag->CountOf(DNIItems::Tomato) == Tomatoes - 12 && R.Farm->GetMoney() == Money + 12 * 5, TEXT("selling 12 by hand pays 60"));
		R.Check(R.Farm->Has(DNIMilestones::FirstSale), TEXT("first sale is noted"));
		R.Farm->AddMoney(100);
		const int32 Mirrors = R.Bag->CountOf(DNIItems::MirrorMount);
		const int32 Purse = R.Farm->GetMoney();
		FText Why;
		R.Check(Lift->Buy(R.Player, DNIItems::MirrorMount, 1, Why) && R.Farm->GetMoney() == Purse - 60, FString::Printf(TEXT("buying a mirror mount costs 60 %s"), *Why.ToString()));
		float Waited = 0.f;
		while (Waited < 60.f && !(Lift->GetPhase() == EDNILiftPhase::Waiting && Waited > 3.f))
		{
			Lift->Tick(1.f / 30.f);
			Waited += 1.f / 30.f;
		}
		R.Check(Lift->Collect(R.Player) >= 1 && R.Bag->CountOf(DNIItems::MirrorMount) == Mirrors + 1, FString::Printf(TEXT("it arrives after %.1f s and goes into the bag"), Waited));

		// Bare ground, where the shaft lands.
		AActor* Mirror = R.Put(DNIItems::MirrorMount, 300.0, -300.0, 0.0, 45.f);
		R.Check(Mirror && R.Build->PickUp(Mirror, R.Player) && R.Bag->CountOf(DNIItems::MirrorMount) >= Mirrors + 1, TEXT("a mirror stands on bare ground and comes back whole"));
		R.Check(!R.Try(DNIItems::MirrorMount, 1000.0, -250.0, 45.0).bValid, TEXT("no mirror in the crop bed"));
		const FVector Feet = R.Player->GetActorLocation();
		R.Check(!R.Try(DNIItems::MirrorMount, Feet.X, Feet.Y, 0.0).bValid, TEXT("no mirror on top of the player"));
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
		R.Farm = World->GetSubsystem<UDNIFarmState>();
		const TArray<uint8> OldBag = Write([&](FArchive& Ar) { R.Bag->SaveState(Ar); });
		const TArray<uint8> OldFarm = Write([&](FArchive& Ar) { R.Farm->SaveState(Ar); });

		TestMoney(R);
		for (const FDNIItemDef& Def : DNIItems::All())
		{
			if (Def.Kind == EDNIItemKind::Buildable)
			{
				R.Bag->Add(Def.Id, FMath::Min(Def.MaxStack, 12));
			}
		}
		const int32 BeltsBefore = R.Bag->CountOf(DNIItems::Conveyor);
		const int32 DecksBefore = R.Bag->CountOf(DNIItems::Foundation);
		TestSettle(R);
		TestLine(R);
		TestLift(R);

		// Newest first by undo, until nothing is left.
		R.Bag->Remove(DNIItems::Tomato, R.Bag->CountOf(DNIItems::Tomato));
		const int32 Inside = R.Tomatoes();
		int32 Undone = 0;
		while (Undone < 60 && R.Build->UndoLast(R.Player))
		{
			++Undone;
		}
		int32 Standing = 0;
		for (const TWeakObjectPtr<AActor>& Entry : R.Made)
		{
			Standing += Entry.IsValid() && !Entry->IsActorBeingDestroyed();
		}
		R.Check(Standing == 0, FString::Printf(TEXT("undo takes everything back, %d steps, %d left standing"), Undone, Standing));
		R.Check(R.Bag->CountOf(DNIItems::Conveyor) == BeltsBefore && R.Bag->CountOf(DNIItems::Foundation) == DecksBefore, TEXT("belts and foundations come back at full count"));
		R.Check(R.Bag->CountOf(DNIItems::Tomato) == Inside, FString::Printf(TEXT("and %d tomatoes with them"), Inside));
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

	FAutoConsoleCommandWithWorld SelfTestCommand(TEXT("dni.Factory.SelfTest"), TEXT("Builds, runs and removes a test line, then reports."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&SelfTest), ECVF_Cheat);
}

#endif
