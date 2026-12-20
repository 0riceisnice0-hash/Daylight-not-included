// FARM (valley, 20 Dec): dni.Valley.SelfTest - the yard's factory half in ~1-2 minutes, on any map (the valley farm is switched on).
// Through the real build code (Evaluate/PlanBelt/Build, paid in coins the TEST gives itself: this is a self-test, never a proof):
// harvester beside the starter row, solar generator, belt flat -> ramp -> flat onto the market dock, into the chute.
// The light is FAKED here (plants and generator get test light) so it runs headless and before OPTICS' collector: the real light is the
// scripted route's job. Checks: grid levels on plots, dock one level up, harvester picks, belt carries, chute pays (SoldByBelt), then
// the generator is "blocked" (test light 0): the harvester stops picking while fruit already on the unpowered belt keeps arriving.
// Result: Saved/valley_selftest.txt (PASS/FAIL per line).
#if !UE_BUILD_SHIPPING

#include "Containers/Ticker.h"
#include "Core/DNIGame.h"
#include "Core/DNIItemIds.h"
#include "Crops/DNICropBed.h"
#include "Crops/DNICropPlant.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Factory/DNIFactorySubsystem.h"
#include "Factory/DNIGrid.h"
#include "Factory/DNISellChute.h"
#include "HAL/IConsoleManager.h"
#include "Machines/DNIHarvester.h"
#include "Machines/DNISolarGenerator.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Story/DNIValley.h"

namespace DNIValleySelfTest
{
	struct FRun : public TSharedFromThis<FRun>
	{
		TWeakObjectPtr<UWorld> World;
		TArray<FString> Lines;
		int32 Fails = 0;
		double T = 0.0;
		int32 Phase = 0;
		double PhaseAt = 0.0;
		TWeakObjectPtr<ADNIHarvester> Harvester;
		TWeakObjectPtr<ADNISolarGenerator> Generator;
		int32 SoldAtBlock = 0;
		int32 DeliveredAtBlock = 0;
		int32 OnBeltAtBlock = 0;
		FTSTicker::FDelegateHandle Handle;

		void Check(const TCHAR* Name, bool bOk, const FString& Detail)
		{
			Fails += bOk ? 0 : 1;
			Lines.Add(FString::Printf(TEXT("%s %s: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), Name, *Detail));
			UE_LOG(LogTemp, Display, TEXT("ValleySelfTest %s"), *Lines.Last());
		}
		void Note(const FString& Text)
		{
			Lines.Add(TEXT("     ") + Text);
			UE_LOG(LogTemp, Display, TEXT("ValleySelfTest %s"), *Text);
		}
		UDNIFarmState* Farm() const { return World.IsValid() ? World->GetSubsystem<UDNIFarmState>() : nullptr; }
		APawn* Player() const
		{
			APlayerController* PC = World.IsValid() ? World->GetFirstPlayerController() : nullptr;
			return PC ? PC->GetPawn() : nullptr;
		}
		int32 SoldByBelt() const { return Farm() ? Farm()->GetCounter(TEXT("SoldByBelt.Tomato")) : 0; }
		int32 OnBelts() const
		{
			const UDNIFactorySubsystem* F = World.IsValid() ? World->GetSubsystem<UDNIFactorySubsystem>() : nullptr;
			return F ? F->CountOnBelts(DNIItems::Tomato) : 0;
		}

		bool BuildOne(FName Item, const FIntVector& Anchor, int32 Rot, const TCHAR* Key, AActor** Out = nullptr)
		{
			UDNIBuildSubsystem* Build = UDNIBuildSubsystem::Get(World.Get());
			FDNIBuildPlan Plan;
			Plan.Pieces.Add(Build->Evaluate(Item, UDNIBuildSubsystem::ClassFor(Item), Anchor, Rot, Player()));
			Build->Price(Plan, Player());
			const FDNIPlacement& P = Plan.Pieces[0];
			const TArray<AActor*> Made = P.bValid ? Build->Build(Plan, Player()) : TArray<AActor*>();
			Check(Key, Made.Num() == 1, FString::Printf(TEXT("%s at (%d,%d,%d) rot %d: valid %d, %s"), *Item.ToString(), Anchor.X, Anchor.Y, Anchor.Z, Rot,
				P.bValid ? 1 : 0, *P.Note.ToString()));
			if (Out)
			{
				*Out = Made.Num() ? Made[0] : nullptr;
			}
			return Made.Num() == 1;
		}

		bool BuildBelt(const FIntVector& Start, const FIntPoint& End, int32 Level, int32 Axis, int32 Rot, const TCHAR* Key)
		{
			UDNIBuildSubsystem* Build = UDNIBuildSubsystem::Get(World.Get());
			FDNIBuildPlan Plan = Build->PlanBelt(Start, End, Level, Axis, Rot, Player());
			FString Shape;
			for (const FDNIPlacement& P : Plan.Pieces)
			{
				Shape += FString::Printf(TEXT(" %s(%d,%d,%d)r%d%s"), P.Units > 1 ? TEXT("RAMP") : TEXT("flat"), P.Anchor.X, P.Anchor.Y, P.Anchor.Z, P.Rot, P.bValid ? TEXT("") : TEXT("!"));
			}
			const TArray<AActor*> Made = Plan.NumValid == Plan.Pieces.Num() ? Build->Build(Plan, Player()) : TArray<AActor*>();
			Check(Key, Plan.Pieces.Num() > 0 && Made.Num() == Plan.Pieces.Num(), FString::Printf(TEXT("%d pieces, %d valid, %d built:%s %s"), Plan.Pieces.Num(), Plan.NumValid, Made.Num(), *Shape, *Plan.Note.ToString()));
			return Made.Num() == Plan.Pieces.Num();
		}

		void Setup()
		{
			UWorld* W = World.Get();
			UDNIValleyFarm* Valley = UDNIValleyFarm::Get(W);
			Valley->Activate();
			Valley->PlaceStarterPlot();
			Note(Valley->Describe());
			Farm()->AddMoney(500);
			Farm()->Reach(DNIMilestones::FirstSale);
			Farm()->Reach(DNIMilestones::MountPlaced);
			Note(TEXT("TEST SET-UP: +500 coins, FirstSale+MountPlaced unlocked, faked light (self-test, not a proof)"));

			// The starter row.
			const TArray<FIntPoint>& Row = Valley->GetStarterCells();
			int32 Beds = 0;
			for (const FIntPoint& Cell : Row)
			{
				const int32 Ground = DNIGrid::GroundLevelAt(Cell);
				if (ADNICropBed* Bed = ADNICropBed::FindAt(W, FIntVector(Cell.X, Cell.Y, Ground)))
				{
					++Beds;
					if (ADNICropPlant* Plant = Bed->GetPlant())
					{
						Plant->PlantCrop(TEXT("Tomato"));
						Plant->DebugSetMoisture(1.f);
						Plant->DebugSetLight(1.f);
					}
				}
			}
			Check(TEXT("starter_beds"), Beds == DNIValley::StarterBeds, FString::Printf(TEXT("%d of %d beds found at their cells"), Beds, DNIValley::StarterBeds));
			const UDNIGridSubsystem* Grid = UDNIGridSubsystem::Get(W);
			Check(TEXT("yard_is_floor"), Row.Num() > 0 && Grid->IsFloor(FIntVector(Row[0].X, Row[0].Y, 0)), TEXT("level 0 of the first bed's cell is buildable floor"));

			// The chute on its dock.
			const ADNISellChute* Chute = ADNISellChute::Get(W);
			const FIntVector C = Valley->GetMarketCell();
			Check(TEXT("chute_on_the_dock"), Chute && Chute->GetGrid() == C && C.Z == DNIGrid::GroundLevelAt(DNIGrid::Flat(C)) && C.Z >= 1,
				Chute ? FString::Printf(TEXT("chute at (%d,%d,%d), ground there level %d, z %.0f"), Chute->GetGrid().X, Chute->GetGrid().Y, Chute->GetGrid().Z, DNIGrid::GroundLevelAt(DNIGrid::Flat(C)), Chute->GetActorLocation().Z) : FString(TEXT("no chute")));
			if (!Chute || Row.Num() < 3)
			{
				return Finish();
			}

			// Harvester beside the second bed, facing away from the row (P); its output cell is Out.
			const FIntPoint Along = Row[1] - Row[0];
			const FIntPoint F = DNIGrid::Step(Chute->GetRot());
			// Pick the side of the row facing the chute.
			FIntPoint P(-Along.Y, Along.X);
			const FIntPoint ToChute(C.X - Row[1].X, C.Y - Row[1].Y);
			if (P.X * ToChute.X + P.Y * ToChute.Y < 0)
			{
				P = FIntPoint(-P.X, -P.Y);
			}
			const int32 RotP = P.X == 1 ? 0 : P.Y == 1 ? 1 : P.X == -1 ? 2 : 3;
			const FIntPoint H = Row[1] + P;
			AActor* Made = nullptr;
			BuildOne(DNIItems::Harvester, FIntVector(H.X, H.Y, 0), RotP, TEXT("build_harvester"), &Made);
			Harvester = Cast<ADNIHarvester>(Made);
			// Generator: 2 x 2, on the far side of the row, within 3 cells of the harvester's socket.
			for (const FIntPoint& Try : { Row[2] + P * 1 + Along * 1, Row[0] + P * 1 - Along * 2, Row[2] - P * 2, Row[0] - P * 2 })
			{
				UDNIBuildSubsystem* Build = UDNIBuildSubsystem::Get(W);
				if (Build->Evaluate(DNIItems::SolarGenerator, UDNIBuildSubsystem::ClassFor(DNIItems::SolarGenerator), FIntVector(Try.X, Try.Y, 0), 0, Player()).bValid)
				{
					BuildOne(DNIItems::SolarGenerator, FIntVector(Try.X, Try.Y, 0), 0, TEXT("build_generator"), &Made);
					Generator = Cast<ADNISolarGenerator>(Made);
					break;
				}
			}
			Check(TEXT("generator_found_room"), Generator.IsValid(), TEXT("a 2 x 2 spot near the harvester"));
			if (Generator.IsValid())
			{
				Generator->SetTestLight(0.7f);
			}
			// Belt: flat out of the harvester (Out, Out+P), then from Out+2P a path up to the dock level ending behind the chute.
			const FIntPoint Out = H + P;
			const FIntPoint Behind(C.X - F.X, C.Y - F.Y);
			const int32 Axis = P.X != 0 ? 0 : 1;
			BuildBelt(FIntVector(Out.X, Out.Y, 0), Out + P, 0, Axis, RotP, TEXT("belt_flat_out_of_the_harvester"));
			BuildBelt(FIntVector(Out.X + 2 * P.X, Out.Y + 2 * P.Y, 0), Behind, C.Z, Axis, Chute->GetRot(), TEXT("belt_ramp_then_flat_to_the_chute"));
			Phase = 1;
			PhaseAt = T;
		}

		void Finish()
		{
			Lines.Insert(Fails == 0 ? TEXT("PASS valley self-test") : FString::Printf(TEXT("FAIL valley self-test: %d checks failed"), Fails), 0);
			FFileHelper::SaveStringToFile(FString::Join(Lines, TEXT("\n")) + TEXT("\n"), *(FPaths::ProjectSavedDir() / TEXT("valley_selftest.txt")));
			UE_LOG(LogTemp, Display, TEXT("ValleySelfTest done: %s"), *Lines[0]);
			Phase = 99;
		}

		bool Tick(float Dt)
		{
			if (!World.IsValid() || Phase == 99)
			{
				return false;
			}
			T += Dt;
			if (Phase == 0)
			{
				if (T > 1.0)
				{
					Setup();
				}
				return true;
			}
			if (Phase == 1)
			{
				// Powered: wait for a belt sale.
				if (SoldByBelt() > 0)
				{
					Check(TEXT("paid_by_belt"), true, FString::Printf(TEXT("%d sold by belt %.0f s after building, money %d, harvester delivered %d"),
						SoldByBelt(), T - PhaseAt, Farm()->GetMoney(), Harvester.IsValid() ? Harvester->GetDelivered() : -1));
					Phase = 2;
					PhaseAt = T;
				}
				else if (T - PhaseAt > 90.0)
				{
					Check(TEXT("paid_by_belt"), false, FString::Printf(TEXT("nothing sold by belt in 90 s; generator %.1f W, harvester delivered %d, held %d, on belts %d"),
						Generator.IsValid() ? Generator->GetWatts() : -1.f, Harvester.IsValid() ? Harvester->GetDelivered() : -1, Harvester.IsValid() ? Harvester->GetHeldCount() : -1, OnBelts()));
					Finish();
				}
				return true;
			}
			if (Phase == 2)
			{
				// Block the generator the moment fruit is riding the belt.
				if (OnBelts() > 0 || T - PhaseAt > 40.0)
				{
					if (Generator.IsValid())
					{
						Generator->SetTestLight(0.f);
					}
					SoldAtBlock = SoldByBelt();
					DeliveredAtBlock = Harvester.IsValid() ? Harvester->GetDelivered() : 0;
					OnBeltAtBlock = OnBelts();
					Note(FString::Printf(TEXT("generator blocked: %d on the belt, %d sold by belt, harvester delivered %d"), OnBeltAtBlock, SoldAtBlock, DeliveredAtBlock));
					Phase = 3;
					PhaseAt = T;
				}
				return true;
			}
			if (Phase == 3 && T - PhaseAt > 20.0)
			{
				const int32 Delivered = Harvester.IsValid() ? Harvester->GetDelivered() : 0;
				Check(TEXT("blocked_generator_makes_no_power"), Generator.IsValid() && Generator->GetWatts() < 0.5f, FString::Printf(TEXT("%.2f W"), Generator.IsValid() ? Generator->GetWatts() : -1.f));
				// One fruit already in the claw may still be set down; no new picking after that.
				Check(TEXT("harvesting_stops"), Delivered <= DeliveredAtBlock + 1, FString::Printf(TEXT("delivered %d at the block, %d 20 s later"), DeliveredAtBlock, Delivered));
				Check(TEXT("belt_keeps_moving"), OnBeltAtBlock > 0 && SoldByBelt() >= SoldAtBlock + OnBeltAtBlock && OnBelts() <= Delivered - DeliveredAtBlock,
					FString::Printf(TEXT("%d were on the belt, sold by belt %d -> %d, %d still on belts"), OnBeltAtBlock, SoldAtBlock, SoldByBelt(), OnBelts()));
				Finish();
			}
			return true;
		}
	};

	TSharedPtr<FRun> Current;

	FAutoConsoleCommandWithWorld GCmd(TEXT("dni.Valley.SelfTest"), TEXT("Valley yard factory self-test (faked light, test coins): harvester -> belt flat/ramp/flat -> dock chute, then generator blocked. Saved/valley_selftest.txt"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (!World)
			{
				return;
			}
			if (Current.IsValid())
			{
				FTSTicker::GetCoreTicker().RemoveTicker(Current->Handle);
			}
			Current = MakeShared<FRun>();
			Current->World = World;
			TSharedPtr<FRun> Run = Current;
			Current->Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Run](float Dt) { return Run->Tick(Dt); }));
		}));
}

#endif
