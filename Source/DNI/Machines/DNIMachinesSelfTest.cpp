// dni.Machines.SelfTest [x y]   builds a rig, steps it by hand, checks the power rules, writes Saved/machines_selftest.txt.
// dni.Machines.Demo [x y [fake]] builds the showcase: generator, pylons, battery, harvester facing a belt, sprinkler, beds.
// dni.Machines.Clear              removes everything either command built.
// dni.Machines.Bench [nodes]      times links and balance for a big random network, then removes it.
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Machines/DNIHarvester.h"
#include "Machines/DNIMachineLinks.h"
#include "Machines/DNIComposter.h"
#include "Machines/DNIGrowLamp.h"
#include "Machines/DNIMirrorMotor.h"
#include "Machines/DNIPlanter.h"
#include "Machines/DNIPowerPylon.h"
#include "Machines/DNIPowerSubsystem.h"
#include "Machines/DNISolarGenerator.h"
#include "Machines/DNISprinkler.h"
#include "Misc/FileHelper.h"
#include "TimerManager.h"
#include "Misc/Paths.h"
#include "Core/DNITypes.h"
#include "Core/DNILayout3.h"

namespace
{
	const FName TestTag(TEXT("DNIMachinesTest"));

	template <class T>
	T* SpawnAt(UWorld* World, const FVector& At, double Yaw = 0.0)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		T* Actor = World->SpawnActor<T>(At, FRotator(0.0, Yaw, 0.0), Spawn);
		if (Actor)
		{
			Actor->Tags.Add(TestTag);
		}
		return Actor;
	}

	/** A 1 x 1 machine's location in cell (X, Y), on the ground. */
	FVector CellAt(const FIntPoint& Cell, double Z = 0.0)
	{
		return FVector(Cell.X * 100.0 + 50.0, Cell.Y * 100.0 + 50.0, Z);
	}

	/** A 2 x 2's location: the corner shared by its four cells; Cell is the one with the smallest X and Y. */
	FVector CornerAt(const FIntPoint& Cell, double Z = 0.0)
	{
		return FVector(Cell.X * 100.0 + 100.0, Cell.Y * 100.0 + 100.0, Z);
	}

	/** A bed from CROPS' console: crop (or Empty) at growth 0..1, lit and wet so it stays as asked. */
	void CropBed(UWorld* World, const FIntPoint& Cell, const TCHAR* Crop, float Growth)
	{
		const FVector At = CellAt(Cell);
		GEngine->Exec(World, *FString::Printf(TEXT("DNI.Crop.Bed %s %.0f %.0f 0 %.2f 1 1"), Crop, At.X, At.Y, Growth));
	}

	/** A straight belt in Cell running along +Y (BUILDER's class). */
	AActor* Belt(UWorld* World, const FIntPoint& Cell)
	{
		UClass* Class = LoadObject<UClass>(nullptr, TEXT("/Script/DNI.DNIConveyor"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Class)
		{
			return nullptr;
		}
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FTransform At(FRotator(0.0, 90.0, 0.0), CellAt(Cell));
		AActor* Made = World->SpawnActor(Class, &At, Spawn);
		if (Made)
		{
			Made->Tags.Add(TestTag);
		}
		return Made;
	}

	void Clear(UWorld* World)
	{
		GEngine->Exec(World, TEXT("DNI.Crop.Clear"));
		TArray<AActor*> Gone;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TestTag))
			{
				Gone.Add(*It);
			}
		}
		for (AActor* Actor : Gone)
		{
			Actor->Destroy();
		}
		if (UDNIPowerSubsystem* Power = World->GetSubsystem<UDNIPowerSubsystem>())
		{
			Power->Step(0.1f);
		}
	}

	/** Where to build: the arguments, else a few cells in front of the player. */
	FIntPoint Origin(UWorld* World, const TArray<FString>& Args)
	{
		if (Args.Contains(TEXT("beam")))
		{
			// The generator's 2 x 2 over the Sunspot (WORLD's anchor), its centre half a cell short of it: the beam, 30 degrees down, then
			// crosses the panel (hinge 70 cm up) near its middle. Further back the beam passes over the panel and the ramp rock is in the way.
			const FVector Corner(FMath::RoundToDouble((DNIHollow::SunspotCentre.X - 50.0) / 100.0) * 100.0, FMath::RoundToDouble(DNIHollow::SunspotCentre.Y / 100.0) * 100.0, 0.0);
			return FIntPoint(FMath::RoundToInt32(Corner.X / 100.0) - 1, FMath::RoundToInt32(Corner.Y / 100.0) - 1);
		}
		if (Args.Num() >= 2 && Args[0].IsNumeric() && Args[1].IsNumeric())
		{
			return FIntPoint(FMath::FloorToInt32(FCString::Atod(*Args[0]) / 100.0), FMath::FloorToInt32(FCString::Atod(*Args[1]) / 100.0));
		}
		if (const APlayerController* Pc = World->GetFirstPlayerController())
		{
			if (const APawn* Pawn = Pc->GetPawn())
			{
				const FVector Ahead = Pawn->GetActorLocation() + Pawn->GetActorForwardVector().GetSafeNormal2D() * 400.0;
				return FIntPoint(FMath::FloorToInt32(Ahead.X / 100.0), FMath::FloorToInt32(Ahead.Y / 100.0));
			}
		}
		return FIntPoint(0, 0);
	}

	/** Steps every machine and the network by hand: Seconds of game time in 50 ms steps. */
	void Run(UWorld* World, float Seconds)
	{
		UDNIPowerSubsystem* Power = World->GetSubsystem<UDNIPowerSubsystem>();
		const float Dt = 0.05f;
		for (float T = 0.f; T < Seconds; T += Dt)
		{
			for (TActorIterator<ADNIMachine> It(World); It; ++It)
			{
				if (It->ActorHasTag(TestTag))
				{
					It->Simulate(Dt);
				}
			}
			Power->Step(Dt);
		}
	}

	struct FReport
	{
		TArray<FString> Lines;
		int32 Passed = 0;
		int32 Failed = 0;
		void Check(bool bOk, const FString& What)
		{
			Lines.Add(FString::Printf(TEXT("%s  %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *What));
			(bOk ? Passed : Failed)++;
		}
		void Note(const FString& What) { Lines.Add(FString::Printf(TEXT("      %s"), *What)); }
	};

	void SelfTest(const TArray<FString>& Args, UWorld* World)
	{
		UDNIPowerSubsystem* Power = World ? World->GetSubsystem<UDNIPowerSubsystem>() : nullptr;
		if (!Power)
		{
			UE_LOG(LogDNI, Error, TEXT("dni.Machines.SelfTest: needs a game world"));
			return;
		}
		Clear(World);
		const FIntPoint O = Origin(World, Args);
		FReport R;
		R.Note(FString::Printf(TEXT("Rig at cell (%d, %d)"), O.X, O.Y));

		// 1. A generator in light and a harvester right beside it: no pylon needed.
		ADNISolarGenerator* Gen = SpawnAt<ADNISolarGenerator>(World, CornerAt(O));
		ADNIHarvester* Harv = SpawnAt<ADNIHarvester>(World, CellAt(O + FIntPoint(2, 1)));
		Gen->SetTestLight(0.5f);
		Run(World, 2.f);
		R.Check(Power->GetNetworkCount() == 1, FString::Printf(TEXT("generator and harvester side by side share one network (%d networks)"), Power->GetNetworkCount()));
		R.Check(FMath::IsNearlyEqual(Gen->GetWatts(), 50.f, 1.5f), FString::Printf(TEXT("half a beam makes 50 W (%.1f W)"), Gen->GetWatts()));
		R.Check(Harv->GetPower()->HasPower(), TEXT("harvester has power"));
		R.Check(FMath::IsNearlyEqual(Harv->GetPower()->GetDemand(), ADNIHarvester::IdleWatts), FString::Printf(TEXT("idle harvester asks %.1f W"), Harv->GetPower()->GetDemand()));
		R.Check(!Harv->GetPower()->HasPower() || Harv->GetPhase() == EDNIHarvestPhase::Idle, TEXT("no belt ahead and nothing ripe: harvester stays idle"));

		// 2. Light goes: the harvester loses power.
		Gen->SetTestLight(0.f);
		Run(World, 2.f);
		R.Check(Gen->GetWatts() < 0.5f, FString::Printf(TEXT("dark generator makes nothing (%.2f W)"), Gen->GetWatts()));
		R.Check(!Harv->GetPower()->HasPower(), TEXT("harvester without power stops"));

		// 3. A battery stores the surplus and carries the harvester through the dark.
		ADNIBattery* Battery = SpawnAt<ADNIBattery>(World, CellAt(O + FIntPoint(-1, 0)));
		Gen->SetTestLight(1.f);
		Run(World, 10.f);
		const float Charged = Battery->GetPower()->GetStored();
		R.Check(Charged > 300.f && Charged <= 10.f * ADNIBattery::RateWatts + 1.f,
			FString::Printf(TEXT("battery charges at most %.0f W: %.0f J after 10 s"), ADNIBattery::RateWatts, Charged));
		Gen->SetTestLight(0.f);
		Run(World, 1.5f); // the generator's output fades over about a second
		const float AtDusk = Battery->GetPower()->GetStored();
		Run(World, 5.f);
		R.Check(Harv->GetPower()->HasPower(), TEXT("in the dark the battery keeps the harvester powered"));
		R.Check(Battery->GetPower()->GetStored() < AtDusk - 4.f, FString::Printf(TEXT("battery drains by the harvester's 1 W (%.1f J to %.1f J in 5 s)"), AtDusk, Battery->GetPower()->GetStored()));

		// 4. Pylons carry power: two pylons 7 cells apart, a sprinkler far from the generator by the second one.
		Gen->SetTestLight(0.8f);
		ADNIPowerPylon* P1 = SpawnAt<ADNIPowerPylon>(World, CellAt(O + FIntPoint(2, -2)));
		ADNIPowerPylon* P2 = SpawnAt<ADNIPowerPylon>(World, CellAt(O + FIntPoint(9, -2)));
		ADNISprinkler* Spr = SpawnAt<ADNISprinkler>(World, CellAt(O + FIntPoint(12, -1)));
		Run(World, 2.f);
		R.Check(Spr->GetPower()->IsConnected() && Spr->GetPower()->GetNetworkId() == Gen->GetPower()->GetNetworkId(),
			TEXT("sprinkler 11 cells away is on the generator's network through two pylons"));
		R.Check(Spr->GetPower()->HasPower(), TEXT("sprinkler has power through the pylons"));
		FDNIPowerNetInfo Info;
		Power->GetNetInfoFor(Gen, Info);
		R.Note(FString::Printf(TEXT("network: %d nodes, %.0f W made, %.1f W asked, %.0f%% given, %d links"),
			Info.Nodes, Info.Supply, Info.Demand, Info.Factor() * 100.f, Power->GetLinkCount()));

		// 5. Break the chain: the far pylon goes, the sprinkler is on its own.
		P2->Destroy();
		Run(World, 1.f);
		R.Check(!Spr->GetPower()->HasPower(), TEXT("removing the far pylon cuts the sprinkler off"));
		R.Check(Harv->GetPower()->HasPower(), TEXT("the harvester near the generator is not affected"));

		// 6. Too far: a pylon 9 cells from P1 does not link.
		ADNIPowerPylon* P3 = SpawnAt<ADNIPowerPylon>(World, CellAt(O + FIntPoint(11, -2)));
		Run(World, 1.f);
		R.Check(P3->GetPower()->GetNetworkId() != P1->GetPower()->GetNetworkId(), TEXT("pylons 9 cells apart do not link (reach is 8)"));

		// 7. Brown-out: four sprinklers spraying (20 W) on a 10 W network share what there is.
		Gen->SetTestLight(0.1f);
		TArray<ADNISprinkler*> Thirsty;
		for (int32 I = 0; I < 4; ++I)
		{
			ADNISprinkler* Each = SpawnAt<ADNISprinkler>(World, CellAt(O + FIntPoint(3 + I, -3)));
			Thirsty.Add(Each);
		}
		Run(World, 2.f);
		Power->GetNetInfoFor(Gen, Info);
		R.Note(FString::Printf(TEXT("brown-out network: %.1f W made, %.1f W asked, %.0f%% given (sprinklers spray only with a dry bed in range)"),
			Info.Supply, Info.Demand, Info.Factor() * 100.f));
		R.Check(Info.Delivered <= Info.Supply + ADNIBattery::RateWatts + 0.1f, TEXT("never more delivered than made plus the battery's rate"));

		// 8. A real pick: a ripe tomato beside a powered harvester with a belt ahead ends up on the belt.
		Gen->SetTestLight(1.f);
		const FIntPoint HCell(Harv->GetMachineGrid().X, Harv->GetMachineGrid().Y);
		AActor* Ahead1 = Belt(World, HCell + FIntPoint(1, 0));
		CropBed(World, HCell + FIntPoint(0, 1), TEXT("Tomato"), 1.f);
		const bool bBed = DNIMachineLinks::FindBed(World, FIntVector(HCell.X, HCell.Y + 1, 0)) != nullptr;
		const bool bRipe = bBed && DNIMachineLinks::IsRipe(DNIMachineLinks::FindBed(World, FIntVector(HCell.X, HCell.Y + 1, 0)));
		R.Note(FString::Printf(TEXT("pick test: belt %s, bed %s, ripe %s"), Ahead1 ? TEXT("made") : TEXT("missing"), bBed ? TEXT("found") : TEXT("missing"), bRipe ? TEXT("yes") : TEXT("no")));
		const int32 Before = Harv->GetDelivered();
		Run(World, 8.f);
		R.Check(Harv->GetDelivered() > Before, FString::Printf(TEXT("harvester picked and put %d fruit on the belt in 8 s (phase now %d)"), Harv->GetDelivered() - Before, int32(Harv->GetPhase())));

		// 9. The planter fills an empty bed beside it.
		ADNIPlanter* Planter = SpawnAt<ADNIPlanter>(World, CellAt(O + FIntPoint(-1, 3)));
		Planter->Load(TEXT("TomatoSeed"), 3);
		CropBed(World, O + FIntPoint(0, 3), TEXT("Empty"), 0.f);
		Run(World, 3.f);
		R.Check(Planter->GetSeedCount() == 2, FString::Printf(TEXT("planter planted the empty bed (%d seeds left of 3)"), Planter->GetSeedCount()));

		// 10. A mirror motor beside a mirror turns its beam onto a bed 4 cells away and holds it there.
		{
			UClass* MirrorClass = LoadObject<UClass>(nullptr, TEXT("/Script/DNI.DNIMirror"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			FActorSpawnParameters Spawn;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FTransform MirrorAt(FRotator::ZeroRotator, CellAt(O + FIntPoint(4, 5)));
			AActor* Mirror = MirrorClass ? World->SpawnActor(MirrorClass, &MirrorAt, Spawn) : nullptr;
			if (Mirror)
			{
				Mirror->Tags.Add(TestTag);
			}
			ADNIMirrorMotor* Motor = SpawnAt<ADNIMirrorMotor>(World, CellAt(O + FIntPoint(5, 5)));
			CropBed(World, O + FIntPoint(1, 8), TEXT("Empty"), 0.f);
			AActor* Bed = DNIMachineLinks::FindBed(World, FIntVector(O.X + 1, O.Y + 8, 0));
			Motor->SetAssumeLit(true);
			Run(World, 2.5f); // finds its optic and the nearest target on its own
			R.Check(Mirror && Motor->GetOptic() == Mirror, FString::Printf(TEXT("mirror motor found the mirror beside it (%s)"), Mirror ? TEXT("mirror spawned") : TEXT("no mirror class")));
			Motor->SetLink(Mirror, Bed);
			Motor->SetAssumeLit(true);
			Run(World, 0.3f);
			const float Start = Motor->GetError();
			Run(World, 20.f);
			R.Check(Bed && Start > 1.f && Motor->GetError() >= 0.f && Motor->GetError() < 1.f,
				FString::Printf(TEXT("mirror motor turned the beam onto the bed: %.1f deg off at the start, %.2f deg after 20 s"), Start, Motor->GetError()));
			R.Check(FMath::IsNearlyEqual(Motor->GetPower()->GetDemand(), ADNIMirrorMotor::IdleWatts), FString::Printf(TEXT("mirror motor holding asks %.1f W"), Motor->GetPower()->GetDemand()));
		}

		// 11. Composter: four tomatoes in, one fertiliser sack out after 20 s. Grow lamp: lit on power, and its cell light (if OPTICS has it).
		{
			ADNIComposter* Heap = SpawnAt<ADNIComposter>(World, CellAt(O + FIntPoint(6, 3)));
			int32 Took = 0;
			for (int32 I = 0; I < 5; ++I)
			{
				Took += Heap->Consume(TEXT("Tomato"), Heap->GetActorLocation()) ? 1 : 0;
			}
			const bool bRefusesSeeds = !Heap->Consume(TEXT("TomatoSeed"), Heap->GetActorLocation());
			for (int32 I = 0; I < 22 * 4; ++I)
			{
				Heap->Simulate(0.25f);
			}
			R.Check(Took == 5 && bRefusesSeeds && Heap->GetSacks() == 1 && Heap->GetProduce() == 1,
				FString::Printf(TEXT("composter took %d produce (seeds refused: %s), made %d sack(s) in 22 s, %d produce left"), Took, bRefusesSeeds ? TEXT("yes") : TEXT("no"), Heap->GetSacks(), Heap->GetProduce()));
			Heap->PopSource();
			R.Check(Heap->GetSacks() == 0, TEXT("a sack leaves the composter by its front (belt source)"));

			ADNIGrowLamp* GrowLamp = SpawnAt<ADNIGrowLamp>(World, CellAt(O + FIntPoint(2, -1)));
			Gen->SetTestLight(1.f);
			Run(World, 1.f);
			R.Check(GrowLamp->IsLit() && FMath::IsNearlyEqual(GrowLamp->GetPower()->GetDemand(), ADNIGrowLamp::LampWatts),
				FString::Printf(TEXT("grow lamp on the network is lit and asks %.0f W"), GrowLamp->GetPower()->GetDemand()));
			R.Note(FString::Printf(TEXT("grow lamp cell light: %s"), GrowLamp->GetLightHandle() != INDEX_NONE ? TEXT("registered with OPTICS") : TEXT("OPTICS has no RegisterCellLight in this build (looks only)")));
			GrowLamp->SetSwitchedOff(true);
			Run(World, 0.5f);
			R.Check(!GrowLamp->IsLit(), TEXT("grow lamp switched off goes dark"));
		}

		// 12. Belt and crop links answer (the harvester's real cycle is shown by dni.Machines.Demo).
		const FIntPoint Ahead = Harv->GetForward();
		R.Note(FString::Printf(TEXT("belt-taker in front of the harvester: %s; crop bed API: %s"),
			DNIMachineLinks::HasItemTaker(World, FIntVector(Ahead.X, Ahead.Y, 0)) ? TEXT("yes") : TEXT("none"),
			DNIMachineLinks::FindBed(World, FIntVector(O.X, O.Y, 0)) ? TEXT("bed found") : TEXT("no bed here (or CROPS API not in yet)")));
		R.Note(FString::Printf(TEXT("harvester cycle at full power: %.2f s"), Harv->GetCycleSeconds()));
		R.Note(FString::Printf(TEXT("last rebuild %.3f ms, last step %.3f ms"), Power->LastRebuildMs, Power->LastStepMs));

		R.Lines.Insert(FString::Printf(TEXT("MACHINES self-test: %d passed, %d failed (%s)"), R.Passed, R.Failed, *FDateTime::Now().ToString()), 0);
		const FString Text = FString::Join(R.Lines, TEXT("\n")) + TEXT("\n");
		FFileHelper::SaveStringToFile(Text, *(FPaths::ProjectSavedDir() / TEXT("machines_selftest.txt")));
		UE_LOG(LogDNI, Display, TEXT("%s"), *Text);
		// The rig stays up for pictures with real light from now on. dni.Machines.Clear removes it.
		Gen->SetTestLight(-1.f);
	}

	void Demo(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || !World->GetSubsystem<UDNIPowerSubsystem>())
		{
			return;
		}
		Clear(World);
		const FIntPoint O = Origin(World, Args);
		const bool bFake = Args.Contains(TEXT("fake"));
		// Generator at O (2 x 2), a battery beside it, a pylon, and towards -Y the harvester facing +X with a belt ahead, ripe beds round
		// it, a sprinkler and a planter. In the Hollow, `dni.Machines.Demo 1300 2100` puts the panel in the beam just before the Sunspot.
		ADNISolarGenerator* Gen = SpawnAt<ADNISolarGenerator>(World, CornerAt(O));
		if (bFake)
		{
			Gen->SetTestLight(0.7f);
		}
		// Battery and pylon on the -Y side, out of the beam (it comes down along the generator's +Y half from -X).
		SpawnAt<ADNIBattery>(World, CellAt(O + FIntPoint(-1, -1)));
		SpawnAt<ADNIPowerPylon>(World, CellAt(O + FIntPoint(0, -2)));
		const FIntPoint H = O + FIntPoint(4, -6);
		SpawnAt<ADNIHarvester>(World, CellAt(H), 0.0);
		SpawnAt<ADNISprinkler>(World, CellAt(H + FIntPoint(-2, 0)));
		// Belt ahead (BUILDER's), ripe beds round the harvester (CROPS' console), and a planter by an empty bed.
		for (int32 Y = -3; Y <= 3; ++Y)
		{
			Belt(World, H + FIntPoint(1, Y));
		}
		static const FIntPoint Around[5] = { {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1} };
		const TCHAR* Crops[5] = { TEXT("Tomato"), TEXT("Strawberry"), TEXT("Tomato"), TEXT("Chili"), TEXT("Tomato") };
		for (int32 I = 0; I < 5; ++I)
		{
			CropBed(World, H + Around[I], Crops[I], 1.f);
		}
		ADNIPlanter* Planter = SpawnAt<ADNIPlanter>(World, CellAt(H + FIntPoint(-1, 3)));
		Planter->Load(TEXT("CarrotSeed"), 12);
		CropBed(World, H + FIntPoint(0, 3), TEXT("Empty"), 0.f);
		CropBed(World, H + FIntPoint(-2, 3), TEXT("Empty"), 0.f);
		// One harvester out of every reach, to show the unplugged icon.
		SpawnAt<ADNIHarvester>(World, CellAt(O + FIntPoint(9, -6)), 180.0);
		UE_LOG(LogDNI, Display, TEXT("dni.Machines.Demo: built at cell (%d, %d)%s"), O.X, O.Y, bFake ? TEXT(", generator on test light") : TEXT(""));
	}

	/** A mirror on the Sunspot (WORLD's anchor) with a mirror motor beside it, turning the beam onto a tomato bed 4 cells away. */
	void MotorDemo(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || !World->GetSubsystem<UDNIPowerSubsystem>())
		{
			return;
		}
		Clear(World);
		const FIntPoint Spot(FMath::FloorToInt32(DNIHollow::SunspotCentre.X / 100.0), FMath::FloorToInt32(DNIHollow::SunspotCentre.Y / 100.0));
		UClass* MirrorClass = LoadObject<UClass>(nullptr, TEXT("/Script/DNI.DNIMirror"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FTransform MirrorAt(FRotator::ZeroRotator, CellAt(Spot));
		AActor* Mirror = MirrorClass ? World->SpawnActor(MirrorClass, &MirrorAt, Spawn) : nullptr;
		if (Mirror)
		{
			Mirror->Tags.Add(TestTag);
		}
		// Power: a generator on test light (the mirror takes the real beam) with the motor in its 3-cell reach.
		ADNISolarGenerator* Gen = SpawnAt<ADNISolarGenerator>(World, CornerAt(Spot + FIntPoint(-2, 3)));
		Gen->SetTestLight(0.6f);
		ADNIMirrorMotor* Motor = SpawnAt<ADNIMirrorMotor>(World, CellAt(Spot + FIntPoint(0, 1)));
		const FIntPoint BedCell = Spot + FIntPoint(2, -4);
		CropBed(World, BedCell, TEXT("Tomato"), 0.5f);
		Motor->SetLink(Mirror, DNIMachineLinks::FindBed(World, FIntVector(BedCell.X, BedCell.Y, 0)));
		UE_LOG(LogDNI, Display, TEXT("dni.Machines.MotorDemo: mirror at cell (%d, %d), motor beside it, bed at (%d, %d)%s"),
			Spot.X, Spot.Y, BedCell.X, BedCell.Y, Mirror ? TEXT("") : TEXT(" (no mirror class!)"));
	}

	/** Real-time test (the light solver and the plants tick on their own): a tomato under a powered grow lamp, far from any beam, must
	 *  ripen in about the time the crop rules say for half a beam; a control bed 6 cells away, with no lamp, must not grow. */
	void LampTest(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || !World->GetSubsystem<UDNIPowerSubsystem>())
		{
			return;
		}
		Clear(World);
		const FIntPoint L = Args.Num() >= 2 && Args[0].IsNumeric() ? Origin(World, Args) : FIntPoint(-40, -40);
		const float Speed = 8.f;
		IConsoleVariable* GrowthSpeed = IConsoleManager::Get().FindConsoleVariable(TEXT("dni.Crop.GrowthSpeed"));
		const float OldSpeed = GrowthSpeed ? GrowthSpeed->GetFloat() : 1.f;
		if (GrowthSpeed)
		{
			GrowthSpeed->Set(Speed, ECVF_SetByCode);
		}
		ADNISolarGenerator* Gen = SpawnAt<ADNISolarGenerator>(World, CornerAt(L + FIntPoint(-3, -1)));
		Gen->SetTestLight(1.f);
		SpawnAt<ADNIGrowLamp>(World, CellAt(L));
		// Two tomato beds at growth 0, wet, on real light ("-1" = no debug light): one under the lamp, one 6 cells away.
		const FVector LitAt = CellAt(L + FIntPoint(1, 0));
		const FVector DarkAt = CellAt(L + FIntPoint(6, 0));
		GEngine->Exec(World, *FString::Printf(TEXT("DNI.Crop.Bed Tomato %.0f %.0f 0 0 -1 1"), LitAt.X, LitAt.Y));
		GEngine->Exec(World, *FString::Printf(TEXT("DNI.Crop.Bed Tomato %.0f %.0f 0 0 -1 1"), DarkAt.X, DarkAt.Y));
		const float Expected = DNIMachineLinks::SecondsToRipen(TEXT("Tomato"), ADNIGrowLamp::LightPerCell) / Speed;
		const float Limit = Expected * 1.5f + 6.f;
		struct FState { double Start = 0.0; float Ripe = -1.f; FTimerHandle Handle; };
		TSharedRef<FState> State = MakeShared<FState>();
		State->Start = World->GetTimeSeconds();
		TWeakObjectPtr<UWorld> WeakWorld(World);
		UE_LOG(LogDNI, Display, TEXT("dni.Machines.LampTest: lamp at cell (%d, %d); the lamp should ripen a tomato in %.1f s at growth speed %.0f"), L.X, L.Y, Expected, Speed);
		World->GetTimerManager().SetTimer(State->Handle, FTimerDelegate::CreateLambda([WeakWorld, State, L, Expected, Limit, GrowthSpeed, OldSpeed]()
		{
			UWorld* W = WeakWorld.Get();
			if (!W)
			{
				return;
			}
			AActor* Lit = DNIMachineLinks::FindBed(W, FIntVector(L.X + 1, L.Y, 0));
			AActor* Dark = DNIMachineLinks::FindBed(W, FIntVector(L.X + 6, L.Y, 0));
			const float Elapsed = static_cast<float>(W->GetTimeSeconds() - State->Start);
			const float LitGrowth = DNIMachineLinks::GetGrowth(Lit);
			if (State->Ripe < 0.f && LitGrowth >= 1.f)
			{
				State->Ripe = Elapsed;
			}
			if (State->Ripe < 0.f && Elapsed < Limit)
			{
				return;
			}
			W->GetTimerManager().ClearTimer(State->Handle);
			if (GrowthSpeed)
			{
				GrowthSpeed->Set(OldSpeed, ECVF_SetByCode);
			}
			FReport R;
			R.Check(Lit != nullptr && Dark != nullptr, TEXT("both test beds exist"));
			R.Check(State->Ripe > 0.f && State->Ripe <= Limit,
				FString::Printf(TEXT("tomato under the powered grow lamp (no beam) ripened in %.1f s (rules say %.1f s for the lamp's light; limit %.1f s)"),
					State->Ripe, Expected, Limit));
			const float DarkGrowth = DNIMachineLinks::GetGrowth(Dark);
			R.Check(DarkGrowth >= 0.f && DarkGrowth < 0.02f, FString::Printf(TEXT("control tomato with no lamp did not grow (growth %.3f after %.1f s)"), DarkGrowth, Elapsed));
			R.Note(FString::Printf(TEXT("light: lamp bed %.0f%%, control bed %.0f%% of enough"), DNIMachineLinks::GetLightPercent(Lit), DNIMachineLinks::GetLightPercent(Dark)));
			R.Lines.Insert(FString::Printf(TEXT("MACHINES grow-lamp test: %d passed, %d failed (%s)"), R.Passed, R.Failed, *FDateTime::Now().ToString()), 0);
			const FString Text = FString::Join(R.Lines, TEXT("\n")) + TEXT("\n");
			FFileHelper::SaveStringToFile(Text, *(FPaths::ProjectSavedDir() / TEXT("machines_lamptest.txt")));
			UE_LOG(LogDNI, Display, TEXT("%s"), *Text);
			Clear(W);
		}), 0.5f, true);
	}

	void Bench(const TArray<FString>& Args, UWorld* World)
	{
		UDNIPowerSubsystem* Power = World ? World->GetSubsystem<UDNIPowerSubsystem>() : nullptr;
		if (!Power)
		{
			return;
		}
		Clear(World);
		const int32 Count = Args.Num() > 0 && Args[0].IsNumeric() ? FMath::Clamp(FCString::Atoi(*Args[0]), 10, 20000) : 2000;
		const FIntPoint O(-400, -400);
		FRandomStream Random(7);
		const int32 Side = FMath::CeilToInt32(FMath::Sqrt(float(Count)));
		for (int32 I = 0; I < Count; ++I)
		{
			const FIntPoint Cell = O + FIntPoint((I % Side) * 3, (I / Side) * 3);
			const float Pick = Random.FRand();
			if (Pick < 0.25f)
			{
				SpawnAt<ADNIPowerPylon>(World, CellAt(Cell, -5000.0));
			}
			else if (Pick < 0.35f)
			{
				SpawnAt<ADNISolarGenerator>(World, CornerAt(Cell, -5000.0))->SetTestLight(0.5f);
			}
			else
			{
				SpawnAt<ADNISprinkler>(World, CellAt(Cell, -5000.0));
			}
		}
		const double T0 = FPlatformTime::Seconds();
		Power->RebuildNow();
		const double T1 = FPlatformTime::Seconds();
		double StepTotal = 0.0;
		for (int32 I = 0; I < 50; ++I)
		{
			const double S = FPlatformTime::Seconds();
			Power->Step(0.1f);
			StepTotal += FPlatformTime::Seconds() - S;
		}
		const FString Text = FString::Printf(TEXT("MACHINES bench: %d nodes, %d links, %d networks. Rebuild %.2f ms, balance step %.3f ms (avg of 50). %s\n"),
			Power->GetNodeCount(), Power->GetLinkCount(), Power->GetNetworkCount(), (T1 - T0) * 1000.0, StepTotal / 50.0 * 1000.0, *FDateTime::Now().ToString());
		FFileHelper::SaveStringToFile(Text, *(FPaths::ProjectSavedDir() / TEXT("machines_bench.txt")));
		UE_LOG(LogDNI, Display, TEXT("%s"), *Text);
		Clear(World);
	}

	FAutoConsoleCommandWithWorldAndArgs SelfTestCommand(TEXT("dni.Machines.SelfTest"),
		TEXT("dni.Machines.SelfTest [x y]: builds a power rig, checks the rules, writes Saved/machines_selftest.txt, leaves the rig up."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World) { SelfTest(Args, World); }));
	FAutoConsoleCommandWithWorldAndArgs DemoCommand(TEXT("dni.Machines.Demo"),
		TEXT("dni.Machines.Demo [x y | beam] [fake]: builds the machines showcase there (fake = generator lit without a beam)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World) { Demo(Args, World); }));
	FAutoConsoleCommandWithWorld SprayCommand(TEXT("dni.Machines.Spray"), TEXT("Every powered sprinkler sprays now, dry beds or not."),
		FConsoleCommandWithWorldDelegate::CreateStatic([](UWorld* World)
		{
			for (TActorIterator<ADNISprinkler> It(World); It; ++It)
			{
				It->ForceSpray();
			}
		}));
	FAutoConsoleCommandWithWorld ReportCommand(TEXT("dni.Machines.Report"), TEXT("Logs every machine's state and network (and each generator's light and watts)."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (!World)
			{
				return;
			}
			int32 Count = 0;
			for (TActorIterator<ADNIMachine> It(World); It; ++It)
			{
				if (It->IsGhost())
				{
					continue;
				}
				++Count;
				FString Extra;
				if (const ADNISolarGenerator* Gen = Cast<ADNISolarGenerator>(*It))
				{
					Extra = FString::Printf(TEXT(" [light %.2f, %.1f W, light box at %s]"), Gen->GetLight(), Gen->GetWatts(), *Gen->GetPanelAt().ToCompactString());
				}
				UE_LOG(LogDNI, Display, TEXT("Machines report: %s at %s%s: %s"), *It->GetName(), *It->GetActorLocation().ToCompactString(), *Extra,
					*It->GetInteractHint(nullptr, nullptr).ToString());
			}
			UE_LOG(LogDNI, Display, TEXT("Machines report: %d machines"), Count);
		}));
	FAutoConsoleCommandWithWorldAndArgs MotorDemoCommand(TEXT("dni.Machines.MotorDemo"),
		TEXT("dni.Machines.MotorDemo: a mirror on the Sunspot with a mirror motor turning its beam onto a bed."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World) { MotorDemo(Args, World); }));
	FAutoConsoleCommandWithWorldAndArgs LampTestCommand(TEXT("dni.Machines.LampTest"),
		TEXT("dni.Machines.LampTest [x y]: real-time check that a grow lamp alone ripens a tomato and a bed without it does not. Writes Saved/machines_lamptest.txt."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World) { LampTest(Args, World); }));
	FAutoConsoleCommandWithWorld ClearCommand(TEXT("dni.Machines.Clear"), TEXT("Removes what dni.Machines.SelfTest or Demo built."),
		FConsoleCommandWithWorldDelegate::CreateStatic([](UWorld* World) { if (World) { Clear(World); } }));
	FAutoConsoleCommandWithWorldAndArgs BenchCommand(TEXT("dni.Machines.Bench"),
		TEXT("dni.Machines.Bench [nodes]: times power links and balance, writes Saved/machines_bench.txt."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World) { Bench(Args, World); }));
}
