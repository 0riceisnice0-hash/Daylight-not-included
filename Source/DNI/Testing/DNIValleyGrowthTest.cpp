// FARM (valley, 20 Dec 23:59): dni.Valley.GrowthTest - milestone 1 of SIBLINGS_PLAN: on the REAL map, with the REAL ridge collector's rays.
// No faked light anywhere: the collector is pointed (SetTarget, instant, as the aim confirms) and the optics solver credits the plants.
// TEST SET-UP (said in the output): the three starter beds are planted by code, and their soil is set wet / dry by code, so that each
// rule is tested in isolation. Bed 0 wet, bed 1 DRY, bed 2 wet (beds are 1 m apart in a row).
// Phases (each: aim, let the solver settle, wait out the 8 s of banked sun, then measure growth over a window):
//   A patch on bed 0:      bed 0 (lit+wet) grows; bed 2 (2 m away, wet, unlit) does not.
//   B patch 5 m off:       nothing is credited; bed 0 stops growing (credit follows the patch off).
//   C patch on bed 1:      bed 1 (lit+DRY) does not grow.
//   D patch on bed 2:      bed 2 (lit+wet) grows.
//   E patch back on bed 0: bed 0 grows again, until a fruit is ripe: seconds of lit time to ripe (target ~25-35 s).
// In every phase: a plant counts as lit (> 0.03) only if it is inside the patch's drawn spot (ray ends from ReportBeam).
// Result: Saved/valley_growthtest.txt, first line = the map name; anything but /Game/Maps/Valley is labelled TEST MAP (does not count).
#if !UE_BUILD_SHIPPING

#include "Containers/Ticker.h"
#include "Core/DNIGame.h"
#include "Core/DNITypes.h"
#include "Crops/DNICropBed.h"
#include "Crops/DNICropPlant.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIGrid.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Optics/DNIRidgeCollector.h"
#include "Story/DNIValley.h"

namespace DNIValleyGrowthTest
{
	constexpr float LitAbove = 0.03f;      // the tomato's MinLight: below it nothing grows
	constexpr double Settle = 11.0;        // solve (4 Hz) + 8 s banked sun + easing
	constexpr double Window = 8.0;         // growth measured over this

	struct FRun : public TSharedFromThis<FRun>
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ADNIRidgeCollector> Collector;
		TArray<TWeakObjectPtr<ADNICropPlant>> Plants;
		TArray<FVector> Soil;
		TArray<FString> Lines;
		int32 Fails = 0;
		double T = 0.0;
		int32 Phase = 0;
		double PhaseAt = 0.0;
		bool bMeasuring = false;
		TArray<float> G0;
		double LitOnBed0 = 0.0;      // seconds bed 0 has been lit+wet (phases A and E)
		FTSTicker::FDelegateHandle Handle;

		void Check(const FString& Name, bool bOk, const FString& Detail)
		{
			Fails += bOk ? 0 : 1;
			Lines.Add(FString::Printf(TEXT("%s %s: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *Name, *Detail));
			UE_LOG(LogTemp, Display, TEXT("ValleyGrowthTest %s"), *Lines.Last());
		}
		void Note(const FString& Text)
		{
			Lines.Add(TEXT("     ") + Text);
			UE_LOG(LogTemp, Display, TEXT("ValleyGrowthTest %s"), *Text);
		}
		ADNICropPlant* P(int32 i) const { return Plants.IsValidIndex(i) ? Plants[i].Get() : nullptr; }
		float Light(int32 i) const { return P(i) ? P(i)->GetReceivedIntensity() : -1.f; }
		float Growth(int32 i) const
		{
			// Growth to the first crop, then fruit phases: one number that only rises while it grows.
			const ADNICropPlant* Plant = P(i);
			return Plant ? Plant->GetGrowth() + Plant->GetRipeFruitCount() : 0.f;
		}

		void Aim(const FVector& At, const TCHAR* What)
		{
			Collector->SetTarget(At, true);
			if (UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(World.Get()))
			{
				Optics->RequestSolve();
			}
			Note(FString::Printf(TEXT("aim at %s (%.0f %.0f %.0f)"), What, At.X, At.Y, At.Z));
		}

		/** The patch as drawn: landing centre and the farthest ray end from it. */
		bool Patch(FVector& Centre, double& Radius) const
		{
			const UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(World.Get());
			const FDNIBeamReport Beam = Optics && Collector.IsValid() ? Optics->ReportBeam(Collector.Get(), 0) : FDNIBeamReport();
			if (!Beam.bValid)
			{
				return false;
			}
			Centre = Beam.Landing;
			Radius = 0.0;
			for (const FVector& End : Beam.Ends)
			{
				Radius = FMath::Max(Radius, FVector::Dist2D(End, Centre));
			}
			return true;
		}

		/** Every plant: lit (credited) iff inside the drawn spot (+30 cm for the plant's own size). */
		void CheckPatchMatchesCredit(const TCHAR* PhaseName)
		{
			FVector Centre;
			double Radius = 0.0;
			if (!Patch(Centre, Radius))
			{
				Check(FString::Printf(TEXT("%s_patch_exists"), PhaseName), false, TEXT("no beam report from the collector"));
				return;
			}
			FString Detail = FString::Printf(TEXT("patch at (%.0f %.0f %.0f) r %.0f cm, %.2f arriving;"), Centre.X, Centre.Y, Centre.Z, Radius,
				UDNIOpticsSubsystem::Get(World.Get())->ReportBeam(Collector.Get(), 0).Arriving);
			bool bAll = true;
			for (int32 i = 0; i < Plants.Num(); ++i)
			{
				const double D = FVector::Dist2D(Soil[i], Centre);
				const bool bInside = D < Radius + 30.0 && FMath::Abs(Soil[i].Z - Centre.Z) < 200.0;
				const bool bLit = Light(i) > LitAbove;
				// A plant at the very rim may honestly go either way: only a clear mismatch fails.
				const bool bRim = FMath::Abs(D - Radius) < 30.0;
				bAll &= bRim || bInside == bLit;
				Detail += FString::Printf(TEXT(" bed%d %.0f cm from centre, light %.3f%s;"), i, D, Light(i), bRim ? TEXT(" (rim)") : TEXT(""));
			}
			Check(FString::Printf(TEXT("%s_patch_matches_credit"), PhaseName), bAll, Detail);
		}

		void Setup()
		{
			UWorld* W = World.Get();
			const FString Map = W->GetMapName();
			const bool bReal = Map.EndsWith(TEXT("Valley")) && !Map.Contains(TEXT("Template"));
			Lines.Add(FString::Printf(TEXT("MAP %s%s"), *W->GetOutermost()->GetName(), bReal ? TEXT("") : TEXT("   TEST MAP: DOES NOT COUNT")));
			UDNIValleyFarm* Valley = UDNIValleyFarm::Get(W);
			if (!Valley)
			{
				Check(TEXT("valley_farm"), false, TEXT("no valley farm subsystem"));
				return Finish();
			}
			Valley->Activate();
			Valley->PlaceStarterPlot();
			Note(Valley->Describe());
			Note(TEXT("TEST SET-UP: beds planted by code; soil set wet/dry by code (bed0 wet, bed1 DRY, bed2 wet). Light is REAL (the ridge collector's rays)."));

			Collector = ADNIRidgeCollector::FindNearest(W, Valley->GetSpot(DNIValley::Beds).GetLocation());
			Check(TEXT("ridge_collector"), Collector.IsValid(), Collector.IsValid() ? FString::Printf(TEXT("%s, sunlit %.2f, %.0f m from the beds"), *Collector->GetName(), Collector->GetSunlit(),
				FVector::Dist(Collector->GetPivotLocation(), Valley->GetSpot(DNIValley::Beds).GetLocation()) / 100.0) : FString(TEXT("none")));

			int32 FromGame = 0;
			for (const FIntPoint& Cell : Valley->GetStarterCells())
			{
				const int32 Ground = DNIGrid::GroundLevelAt(Cell);
				ADNICropBed* Bed = ADNICropBed::FindAt(W, FIntVector(Cell.X, Cell.Y, Ground));
				if (Bed)
				{
					++FromGame;
				}
				else
				{
					FActorSpawnParameters Params;
					Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					Bed = W->SpawnActor<ADNICropBed>(ADNICropBed::StaticClass(), FTransform(DNIGrid::Floor(FIntVector(Cell.X, Cell.Y, Ground))), Params);
				}
				ADNICropPlant* Plant = Bed ? Bed->GetPlant() : nullptr;
				if (Plant)
				{
					Plant->PlantCrop(TEXT("Tomato"));
					Plant->DebugSetMoisture(Plants.Num() == 1 ? 0.f : 1.f);
					Plants.Add(Plant);
					Soil.Add(Bed->GetActorLocation() + FVector(0.0, 0.0, ADNICropBed::SoilTop));
				}
			}
			Check(TEXT("starter_beds_placed_by_the_game"), FromGame == 3, FString::Printf(TEXT("%d of 3 starter beds were in the yard at start%s"), FromGame,
				FromGame == 3 ? TEXT("") : TEXT(" (the rest spawned by the TEST so the growth rules still get checked: why weren't they there? a save from another map?)")));
			Check(TEXT("three_planted_beds_in_the_yard"), Plants.Num() == 3, FString::Printf(TEXT("%d beds with a planted tomato"), Plants.Num()));
			if (!Collector.IsValid() || Plants.Num() < 3)
			{
				return Finish();
			}
			// Can the collector see each bed's soil at all (the real terrain, houses, trees)?
			FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIGrowthSight), false, Collector.Get());
			for (int32 i = 0; i < 3; ++i)
			{
				FHitResult Hit;
				const bool bBlocked = W->LineTraceSingleByChannel(Hit, Collector->GetPivotLocation(), Soil[i] + FVector(0.0, 0.0, 20.0), DNI_LightBeam, Params)
					&& !(Hit.GetActor() && (Hit.GetActor()->IsA<ADNICropPlant>() || Hit.GetActor()->IsA<ADNICropBed>()));
				Check(FString::Printf(TEXT("ridge_sees_bed%d"), i), !bBlocked, bBlocked ? FString::Printf(TEXT("blocked by %s at %.0f m from the collector"),
					Hit.GetActor() ? *Hit.GetActor()->GetName() : TEXT("?"), Hit.Distance / 100.0) : FString(TEXT("clear line from the glass")));
			}
			Phase = 1;
			PhaseAt = T;
			Aim(Soil[0], TEXT("bed 0 (wet)"));
		}

		void Finish()
		{
			Lines.Add(Fails == 0 ? TEXT("PASS valley growth test") : FString::Printf(TEXT("FAIL valley growth test: %d checks failed"), Fails));
			FFileHelper::SaveStringToFile(FString::Join(Lines, TEXT("\n")) + TEXT("\n"), *(FPaths::ProjectSavedDir() / TEXT("valley_growthtest.txt")));
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
			Phase = -1;
		}

		bool Grew(int32 i) const { return Growth(i) - G0[i] > 0.02f; }
		FString Delta(int32 i) const { return FString::Printf(TEXT("bed%d growth +%.3f in %.0f s, light %.3f, moisture %.2f"), i, Growth(i) - G0[i], Window, Light(i), P(i) ? P(i)->GetMoisture() : -1.f); }

		/** One phase: aim, settle, start the window, then judge. Returns true when the window is over. */
		bool Window_(double Dt)
		{
			if (!bMeasuring && T - PhaseAt >= Settle)
			{
				bMeasuring = true;
				G0.Reset();
				for (int32 i = 0; i < 3; ++i)
				{
					G0.Add(Growth(i));
				}
			}
			return bMeasuring && T - PhaseAt >= Settle + Window;
		}

		void Next(const FVector& At, const TCHAR* What)
		{
			++Phase;
			PhaseAt = T;
			bMeasuring = false;
			Aim(At, What);
		}

		bool Tick(float Dt)
		{
			T += Dt;
			if (Phase == 0)
			{
				if (T > 3.0)
				{
					Setup();
				}
				return Phase >= 0;
			}
			if (Phase < 0 || !Collector.IsValid() || !P(0) || !P(1) || !P(2))
			{
				if (Phase > 0)
				{
					Check(TEXT("actors_alive"), false, TEXT("the collector or a plant went away"));
					Finish();
				}
				return false;
			}
			// Bed 0 lit and wet: count its lit time for the ripening figure.
			if ((Phase == 1 || Phase == 5) && Light(0) > LitAbove && P(0)->IsWet())
			{
				LitOnBed0 += Dt;
			}
			if (T > 400.0)
			{
				Check(TEXT("finished_in_time"), false, FString::Printf(TEXT("still in phase %d after 400 s"), Phase));
				Finish();
				return false;
			}
			const FVector Row = (Soil[2] - Soil[0]).GetSafeNormal2D();
			const FVector Off = Soil[1] + FVector(-Row.Y, Row.X, 0.0) * 500.0;
			switch (Phase)
			{
			case 1:
				if (Window_(Dt))
				{
					CheckPatchMatchesCredit(TEXT("A"));
					Check(TEXT("A_lit_wet_grows"), Light(0) > LitAbove && Grew(0), Delta(0));
					Check(TEXT("A_wet_unlit_does_not_grow"), Light(2) <= LitAbove && !Grew(2), Delta(2));
					Note(TEXT("A neighbour (dry, in the halo or not): ") + Delta(1));
					Next(Off, TEXT("5 m off the row"));
				}
				break;
			case 2:
				if (Window_(Dt))
				{
					CheckPatchMatchesCredit(TEXT("B"));
					Check(TEXT("B_patch_off_credit_stops"), Light(0) <= LitAbove && Light(2) <= LitAbove && !Grew(0) && !Grew(2), Delta(0) + TEXT("; ") + Delta(2));
					Next(Soil[1], TEXT("bed 1 (DRY)"));
				}
				break;
			case 3:
				if (Window_(Dt))
				{
					CheckPatchMatchesCredit(TEXT("C"));
					Check(TEXT("C_lit_dry_does_not_grow"), Light(1) > LitAbove && !Grew(1), Delta(1));
					Next(Soil[2], TEXT("bed 2 (wet)"));
				}
				break;
			case 4:
				if (Window_(Dt))
				{
					CheckPatchMatchesCredit(TEXT("D"));
					Check(TEXT("D_lit_wet_grows"), Light(2) > LitAbove && Grew(2), Delta(2));
					Check(TEXT("D_bed0_unlit_now_stopped"), Light(0) <= LitAbove && !Grew(0), Delta(0));
					Next(Soil[0], TEXT("bed 0 again"));
				}
				break;
			case 5:
				if (Window_(Dt) && !Grew(0) && Light(0) <= LitAbove)
				{
					Check(TEXT("E_back_on_grows_again"), false, Delta(0));
				}
				if (P(0)->GetRipeFruitCount() > 0)
				{
					CheckPatchMatchesCredit(TEXT("E"));
					Check(TEXT("E_ripe_from_real_light"), true, FString::Printf(TEXT("first ripe tomato after %.0f s of lit+wet time on bed 0 (light %.2f; target ~25-35 s)"), LitOnBed0, Light(0)));
					Check(TEXT("E_ripen_time_in_range"), LitOnBed0 > 15.0 && LitOnBed0 < 50.0, FString::Printf(TEXT("%.0f s"), LitOnBed0));
					Finish();
					return false;
				}
				if (T - PhaseAt > 120.0)
				{
					Check(TEXT("E_ripe_from_real_light"), false, FString::Printf(TEXT("nothing ripe after 120 s back under the patch (%.0f s lit); %s"), LitOnBed0, *Delta(0)));
					Finish();
					return false;
				}
				break;
			default:
				break;
			}
			return true;
		}
	};

	TSharedPtr<FRun> GRun;

	FAutoConsoleCommandWithWorld GCmd(TEXT("dni.Valley.GrowthTest"),
		TEXT("On the real map with the real ridge collector: lit+wet grows, wet+unlit and lit+dry do not, credit follows the patch off and back, ripe time. Saved/valley_growthtest.txt"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (!World)
			{
				return;
			}
			GRun = MakeShared<FRun>();
			GRun->World = World;
			TWeakPtr<FRun> Weak = GRun;
			GRun->Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak](float Dt)
			{
				const TSharedPtr<FRun> Run = Weak.Pin();
				return Run.IsValid() && Run->Tick(Dt);
			}));
		}));
}

#endif
