// VALLEY (FARM, 20 Dec 2026): the first loop on the valley map, played through the same key, mouse and button events a person makes.
// Run: -DNIPlaytest -DNIValleyRun (tools/valley_playtest.sh). Reads game state only to steer and to judge; never sets any.
// NO console money, reputation or light anywhere: every coin is a tomato sold, all light comes from the ridge collector.
// The route (the user's playable proof): fresh save -> plant, water -> aim the ridge collector into the yard -> hand mirror onto the beds
// -> ripe -> first manual harvest and sale -> mount (paid on placement) placed by the beds -> collector onto the mount, mount onto the beds
// -> earn by hand until the machines are affordable -> splitter in the mount's beam, generator on its turned half (or, if that does not
// catch, the collector re-aimed at the generator: logged as TIME-SHARED) -> harvester, belt flat -> ramp -> flat onto the dock chute ->
// a NEWLY grown tomato picked by the powered harvester, carried, sold, wallet credited, nothing hand-loaded -> generator blocked (the
// collector turned off the panel): harvesting stops, fruit on the unpowered belt keeps moving -> save and continue -> jump and land.
#include "Testing/DNIPlaytestRunner.h"

#if !UE_BUILD_SHIPPING

#include "Core/DNIGame.h"
#include "Core/DNIItemIds.h"
#include "Core/DNITypes.h"
#include "Crops/DNICropBed.h"
#include "Crops/DNICropPlant.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIFactorySubsystem.h"
#include "Factory/DNIGrid.h"
#include "Factory/DNIBuildable.h"
#include "Factory/DNIPlacementComponent.h"
#include "Factory/DNISellChute.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Machines/DNIHarvester.h"
#include "Machines/DNISolarGenerator.h"
#include "Optics/DNIAimModeComponent.h"
#include "Optics/DNIBeamSplitter.h"
#include "Optics/DNIMirror.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Optics/DNIRidgeCollector.h"
#include "Player/DNICharacter.h"
#include "Player/DNIPlayerController.h"
#include "Save/DNISaveSubsystem.h"
#include "Story/DNIStorySubsystem.h"
#include "Story/DNIValley.h"

namespace DNIValleyRun
{
	/** The tutorial card now (v01_plant .. v08_aim; None when finished). */
	FName Card(const UWorld* World)
	{
		const UDNIStorySubsystem* Story = World ? UDNIStorySubsystem::Get(World) : nullptr;
		return Story ? Story->GetTutorialStepId() : FName(TEXT("no_story"));
	}

	int32 RotOf(const FIntPoint& Step)
	{
		return Step.X == 1 ? 0 : Step.Y == 1 ? 1 : Step.X == -1 ? 2 : 3;
	}

	/** What the factory half costs, in the order it is built: generator, harvester, belts (about 12 cells), splitter. */
	int32 MachinesCost()
	{
		const auto Price = [](FName Id) { const FDNIItemDef* Def = DNIItems::Find(Id); return Def ? Def->Price : 0; };
		return Price(DNIItems::SolarGenerator) + Price(DNIItems::Harvester) + 14 * Price(DNIItems::Conveyor) + Price(DNIItems::Splitter);
	}

	bool bTimeShared = false;
}
using namespace DNIValleyRun;

void FDNIPlaytestRunner::DeclareValleySteps(TFunctionRef<void(const TCHAR*, double, void (FDNIPlaytestRunner::*)())> Add)
{
	Add(TEXT("main menu, new game (fresh save in the valley test folder)"), 90.0, &FDNIPlaytestRunner::StepNewGame);
	Add(TEXT("in the shaded yard: starter beds, trough, market chute, the ridge collector in the sun"), 120.0, &FDNIPlaytestRunner::VStepStart);
	Add(TEXT("plant the seeds"), 90.0, &FDNIPlaytestRunner::B2StepPlant);
	Add(TEXT("water the beds, fill up at the trough"), 120.0, &FDNIPlaytestRunner::VStepWater);
	Add(TEXT("aim the ridge collector into the yard from the control post"), 150.0, &FDNIPlaytestRunner::VStepCollector);
	Add(TEXT("hand mirror: the patch onto the beds until ripe"), 300.0, &FDNIPlaytestRunner::VStepHandMirror);
	Add(TEXT("first manual harvest"), 120.0, &FDNIPlaytestRunner::B2StepHarvest);
	Add(TEXT("first sale at the market chute"), 120.0, &FDNIPlaytestRunner::VStepSell);
	Add(TEXT("mount: B, Light, Mirror, paid on placement, by the beds"), 150.0, &FDNIPlaytestRunner::VStepMount);
	Add(TEXT("collector onto the mount, mount onto the beds"), 240.0, &FDNIPlaytestRunner::VStepAimCollectorAtMount);
	Add(TEXT("earn by hand until the machines are affordable (no console money)"), 1200.0, &FDNIPlaytestRunner::VStepEarn);
	Add(TEXT("splitter and solar generator: power from the same beam"), 300.0, &FDNIPlaytestRunner::VStepGenerator);
	Add(TEXT("harvester beside the beds"), 180.0, &FDNIPlaytestRunner::VStepHarvester);
	Add(TEXT("belt: flat, ramp, flat onto the dock into the chute"), 240.0, &FDNIPlaytestRunner::VStepBelts);
	Add(TEXT("a newly grown tomato: powered harvester picks, belt carries, chute pays, nothing hand-loaded"), 480.0, &FDNIPlaytestRunner::VStepPaidByBelt);
	Add(TEXT("block the generator: harvesting stops, fruit on the unpowered belt keeps moving"), 240.0, &FDNIPlaytestRunner::VStepBlockGenerator);
	Add(TEXT("save, leave to the menu, continue"), 150.0, &FDNIPlaytestRunner::VStepSaveContinue);
	Add(TEXT("jump and land in the yard"), 60.0, &FDNIPlaytestRunner::VStepJump);
}

// ---------------------------------------------------------------- reading the valley

AActor* FDNIPlaytestRunner::VCollector() const
{
	return FindByClass(TEXT("DNIRidgeCollector"), VPatch);
}

AActor* FDNIPlaytestRunner::VControl() const
{
	return FindByClass(TEXT("DNICollectorControl"), VPatch.IsZero() ? Feet() : VPatch);
}

// ---------------------------------------------------------------- the steps

void FDNIPlaytestRunner::VStepStart()
{
	Once(TEXT("where am I"), [this]()
	{
		const UDNIValleyFarm* Valley = UDNIValleyFarm::Get(World.Get());
		if (!Valley || !Valley->IsActive())
		{
			AbortStep(TEXT("the valley farm is not on in this world (no 'Valley' in the map name and no -DNIValley?)"));
			return;
		}
		Report.RunValue(TEXT("map"), World->GetOutermost()->GetName());
		// CRITIC 003.6 / the siblings brief: only /Game/Maps/Valley counts. Anything else runs (for debugging) but this check is red.
		Report.Check(TEXT("map_is_the_real_valley"), World->GetOutermost()->GetName() == TEXT("/Game/Maps/Valley"),
			World->GetOutermost()->GetName() + (World->GetOutermost()->GetName() == TEXT("/Game/Maps/Valley") ? FString() : FString(TEXT("   TEST MAP: DOES NOT COUNT"))));
		Report.Note(TEXT("valley farm: ") + Valley->Describe());
		B2Cells = Valley->GetStarterCells();
		VTrough = Valley->GetSpot(DNIValley::Water).GetLocation();
		VChuteCell = Valley->GetMarketCell();
		if (const ADNISellChute* Chute = ADNISellChute::Get(World.Get()))
		{
			VChuteFacing = Chute->GetFacing();
		}
		const FVector Start = Feet();
		B2SideRef = FVector2D(Start);
		const FVector Mid = B2CellFloor(B2Cells.Num() / 2);
		B2MirrorNear = Mid;
		// The walking map: the yard and the market, 15 m round the beds, the start and the chute, from 15 m above the beds to 10 m below.
		FBox2D Area(FVector2D(Mid) - FVector2D(1500.0), FVector2D(Mid) + FVector2D(1500.0));
		for (const FVector2D& P : { FVector2D(Start), FVector2D(B2Floor(DNIGrid::Flat(VChuteCell))), FVector2D(VTrough) })
		{
			Area += P + FVector2D(500.0);
			Area += P - FVector2D(500.0);
		}
		if (const AActor* Control = FindByClass(TEXT("DNICollectorControl"), Start))
		{
			Area += FVector2D(Control->GetActorLocation()) + FVector2D(400.0);
			Area += FVector2D(Control->GetActorLocation()) - FVector2D(400.0);
		}
		SetWalkArea(Area.Min, Area.Max, Mid.Z + 1500.0, Mid.Z - 1000.0);
		BuildGrid();
		Report.Value(TEXT("walk_area_m"), FVector((Area.Max - Area.Min) / 100.0, 0.0));

		Report.Check(TEXT("three_starter_beds"), B2Cells.Num() == 3 && B2Bed(0) && B2Bed(1) && B2Bed(2), FString::Printf(TEXT("%d cells, beds %d %d %d"), B2Cells.Num(),
			B2Bed(0) ? 1 : 0, B2Bed(1) ? 1 : 0, B2Bed(2) ? 1 : 0));
		Report.Check(TEXT("chute_on_the_market_dock"), ADNISellChute::Get(World.Get()) != nullptr && VChuteCell.Z >= 1, FString::Printf(TEXT("chute cell (%d,%d,%d), %.0f m from the beds"),
			VChuteCell.X, VChuteCell.Y, VChuteCell.Z, FVector::Dist2D(B2Floor(DNIGrid::Flat(VChuteCell)), Mid) / 100.0));
		const ADNIRidgeCollector* Collector = ADNIRidgeCollector::FindNearest(World.Get(), Start);
		Report.Check(TEXT("ridge_collector_exists"), Collector != nullptr, Collector ? FString::Printf(TEXT("%s, %.0f m away, %.0f m above the yard, sunlit %.2f"), *Collector->GetName(),
			FVector::Dist2D(Collector->GetActorLocation(), Start) / 100.0, (Collector->GetActorLocation().Z - Mid.Z) / 100.0, Collector->GetSunlit()) : FString(TEXT("none in the level")));
		Report.Check(TEXT("collector_control_in_the_yard"), FindByClass(TEXT("DNICollectorControl"), Start) != nullptr, TEXT("an ADNICollectorControl"));
		if (Collector)
		{
			FVector Eye;
			FRotator View;
			PC->GetPlayerViewPoint(Eye, View);
			const FVector To = (Collector->GetPivotLocation() - Eye).GetSafeNormal();
			Report.Value(TEXT("collector_elevation_deg_from_start"), FMath::RadiansToDegrees(FMath::Asin(To.Z)));
			Report.Value(TEXT("collector_off_view_centre_deg"), FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(To, View.Vector()), -1.0, 1.0))));
		}
		Report.Value(TEXT("tutorial_card"), Card(World.Get()).ToString());
		Report.Check(TEXT("valley_cards_not_the_cave_tutorial"), Card(World.Get()).ToString().StartsWith(TEXT("v0")), TEXT("card ") + Card(World.Get()).ToString());
		Report.Check(TEXT("no_lift_in_the_valley"), FindByClass(TEXT("DNIProduceLift"), Start) == nullptr, TEXT("no ADNIProduceLift"));
	});
	Shot(TEXT("start_view"));
}

void FDNIPlaytestRunner::VStepWater()
{
	B2WaterAll();
	Once(TEXT("all wet"), [this]()
	{
		int32 Wet = 0;
		for (int32 Index = 0; Index < B2Cells.Num(); ++Index)
		{
			Wet += B2Plant(Index) && B2Plant(Index)->GetMoisture() >= 0.8f ? 1 : 0;
		}
		Report.Check(TEXT("beds_watered"), Wet >= 3, FString::Printf(TEXT("%d soaked (moisture >= 0.8; a tap that only just counts as wet dries in ~30 s)"), Wet));
	});
	B2Refill();
	Once(TEXT("full"), [this]() { Report.Check(TEXT("trough_refills_the_can"), Body->GetWaterFraction() > 0.95f, FString::Printf(TEXT("can %.2f"), Body->GetWaterFraction())); });
	Shot(TEXT("watered"));
}

void FDNIPlaytestRunner::VAimCollector(const FString& What, TFunction<FVector()> Point)
{
	Once(TEXT("walk to the control post"), [this]()
	{
		const AActor* Control = VControl();
		if (!Control)
		{
			AbortStep(TEXT("no collector control post"));
			return;
		}
		const FVector2D At(Control->GetActorLocation());
		const FVector2D Front(Control->GetActorForwardVector());
		for (const FVector2D& Off : { Front * 130.0, (B2SideRef - At).GetSafeNormal() * 130.0, -Front * 130.0, FVector2D(Front.Y, -Front.X) * 130.0 })
		{
			FVector2D Free;
			if (NearestFree(At + Off, 60.0, Free))
			{
				WalkTo(TEXT("the control post"), Free, 25.0, true);
				return;
			}
		}
		AbortStep(TEXT("nowhere to stand at the control post"));
	});
	LookAt(TEXT("the control post"), [this]()
	{
		const AActor* Control = VControl();
		return Control ? Control->GetActorLocation() + FVector(0.0, 0.0, 110.0) : FVector::ZeroVector;
	}, 2.0);
	Wait(0.3);
	PressKey(EKeys::E);
	Do(TEXT("E starts pointing the collector"), 3.0, [this]()
	{
		const UDNIAimModeComponent* Aim = Body->FindComponentByClass<UDNIAimModeComponent>();
		return Aim && Aim->IsActive();
	});
	Wait(0.6);
	Shot(TEXT("collector_aim_view"));
	const TSharedRef<double> Began = MakeShared<double>(-1.0);
	const TSharedRef<double> BestMiss = MakeShared<double>(1.e9);
	Do(TEXT("crosshair onto ") + What, 45.0, [this, Point, Began, BestMiss]()
	{
		const UDNIAimModeComponent* Aim = Body->FindComponentByClass<UDNIAimModeComponent>();
		if (!Aim || !Aim->IsActive())
		{
			return true;
		}
		*Began = *Began < 0.0 ? Now : *Began;
		// Steer the view so the crosshair ray from the eye goes through the wanted point, as a person points at it.
		FVector Eye;
		FRotator View;
		PC->GetPlayerViewPoint(Eye, View);
		const FVector Want = Point();
		const FRotator Need = (Want - Eye).Rotation();
		const double Yaw = FMath::FindDeltaAngleDegrees(View.Yaw, Need.Yaw);
		const double Pitch = FMath::FindDeltaAngleDegrees(View.Pitch, Need.Pitch);
		const bool bFine = FMath::Abs(Yaw) < 2.0 && FMath::Abs(Pitch) < 2.0;
		SetKey(EKeys::RightMouseButton, bFine);
		MoveMouse(CountsFor(Yaw, LookDegPerCount.X * (bFine ? 0.15 : 1.0), 0.3, 40.0), CountsFor(Pitch, LookDegPerCount.Y * (bFine ? 0.15 : 1.0), 0.3, 40.0));
		const double Miss = FVector::Dist(Aim->GetTargetPoint(), Want);
		*BestMiss = FMath::Min(*BestMiss, Miss);
		SettledFor = Miss < 30.0 ? SettledFor + Delta : 0.0;
		return SettledFor > 0.5 || Now - *Began > 35.0;
	});
	Once(TEXT("let go of precision"), [this, What, Point, BestMiss]()
	{
		SetKey(EKeys::RightMouseButton, false);
		const UDNIAimModeComponent* Aim = Body->FindComponentByClass<UDNIAimModeComponent>();
		const double Miss = Aim ? FVector::Dist(Aim->GetTargetPoint(), Point()) : -1.0;
		Report.Value(TEXT("crosshair_miss_cm_") + What.Replace(TEXT(" "), TEXT("_")), Miss);
		Report.Check(TEXT("crosshair_on_") + What.Replace(TEXT(" "), TEXT("_")), Miss >= 0.0 && Miss < 60.0, FString::Printf(TEXT("crosshair %.0f cm from it (best %.0f)"), Miss, *BestMiss));
	});
	Shot(TEXT("collector_crosshair_") + What.Replace(TEXT(" "), TEXT("_")));
	PressKey(EKeys::E);
	Do(TEXT("E confirms"), 3.0, [this]()
	{
		const UDNIAimModeComponent* Aim = Body->FindComponentByClass<UDNIAimModeComponent>();
		return !Aim || !Aim->IsActive();
	});
	// The motor slews the glass; the patch walks across the yard (slow on purpose).
	const TSharedRef<double> SlewFrom = MakeShared<double>(0.0);
	Once(TEXT("note"), [this, SlewFrom]() { *SlewFrom = Now; });
	Do(TEXT("the collector's motor arrives"), 90.0, [this]()
	{
		const ADNIRidgeCollector* Collector = ADNIRidgeCollector::FindNearest(World.Get(), Feet());
		return !Collector || !Collector->IsSlewing();
	});
	Wait(1.0);
	Once(TEXT("where the light lands"), [this, What, Point, SlewFrom]()
	{
		const ADNIRidgeCollector* Collector = ADNIRidgeCollector::FindNearest(World.Get(), Feet());
		const FDNIBeamReport Beam = Collector ? Optics()->ReportBeam(Collector, 0) : FDNIBeamReport();
		const double Off = Beam.bValid ? FVector::Dist(Beam.Landing, Point()) : -1.0;
		Report.Value(TEXT("collector_slew_seconds_") + What.Replace(TEXT(" "), TEXT("_")), Now - *SlewFrom);
		Report.Check(TEXT("patch_lands_on_") + What.Replace(TEXT(" "), TEXT("_")), Beam.bValid && Beam.Arriving > 0.2f && Off < 150.0,
			FString::Printf(TEXT("patch centre %.0f cm from the aim point, %.2f of a beam arriving, ridge sunlit %.2f"), Off, Beam.Arriving, Collector ? Collector->GetSunlit() : 0.f));
		if (Beam.bValid)
		{
			VBeamDir = Beam.Direction.GetSafeNormal();
		}
	});
}

void FDNIPlaytestRunner::VStepCollector()
{
	Once(TEXT("pick the patch spot"), [this]()
	{
		// An open spot 3-4 m from the middle bed on the start side that the ridge can see at hand height (the beds themselves may be in a
		// house's shadow: that is what the hand mirror is for).
		const ADNIRidgeCollector* Collector = ADNIRidgeCollector::FindNearest(World.Get(), Feet());
		if (!Collector)
		{
			AbortStep(TEXT("no ridge collector"));
			return;
		}
		const FVector Mid = B2CellFloor(1);
		const FVector2D Row = (FVector2D(B2CellFloor(2)) - FVector2D(B2CellFloor(0))).GetSafeNormal();
		FVector2D Side(-Row.Y, Row.X);
		if (FVector2D::DotProduct(Side, B2SideRef - FVector2D(Mid)) < 0.0)
		{
			Side = -Side;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIValleyPatch), false, Body.Get());
		for (const double Away : { 380.0, 300.0, 460.0, 540.0 })
		{
			for (const double Along : { 0.0, 120.0, -120.0, 240.0, -240.0 })
			{
				const FVector2D P2 = FVector2D(Mid) + Side * Away + Row * Along;
				FVector2D Free;
				if (!NearestFree(P2, 10.0, Free))
				{
					continue;
				}
				FHitResult Ground;
				if (!World->LineTraceSingleByChannel(Ground, FVector(P2, Mid.Z + 500.0), FVector(P2, Mid.Z - 500.0), ECC_Visibility, Params))
				{
					continue;
				}
				// The ridge sees the spot at ground and at hand height.
				const FVector Glass = Ground.ImpactPoint + FVector(0.0, 0.0, 135.0);
				if (World->LineTraceTestByChannel(Collector->GetPivotLocation(), Glass, DNI_LightBeam, Params)
					|| World->LineTraceTestByChannel(Collector->GetPivotLocation(), Ground.ImpactPoint + FVector(0.0, 0.0, 5.0), DNI_LightBeam, Params))
				{
					continue;
				}
				VPatch = Ground.ImpactPoint;
				Report.Value(TEXT("patch_spot"), VPatch);
				Report.Value(TEXT("patch_spot_from_middle_bed_cm"), FVector::Dist2D(VPatch, Mid));
				return;
			}
		}
		AbortStep(TEXT("no open spot near the beds that the ridge can see"));
	});
	Once(TEXT("does the ridge see the beds"), [this]()
	{
		const ADNIRidgeCollector* Collector = ADNIRidgeCollector::FindNearest(World.Get(), Feet());
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIValleyBeds), false, Body.Get());
		const bool bSeen = Collector && !World->LineTraceTestByChannel(Collector->GetPivotLocation(), B2CellFloor(1) + FVector(0.0, 0.0, 60.0), DNI_LightBeam, Params);
		Report.Value(TEXT("ridge_sees_the_middle_bed"), bSeen ? 1.0 : 0.0);
		Report.Note(bSeen ? TEXT("the ridge can see the beds directly: the hand mirror is a choice here, not a need (CRITIC 002c)") : TEXT("the beds are hidden from the ridge: the hand mirror is needed"));
	});
	VAimCollector(TEXT("the yard"), [this]() { return VPatch; });
	Once(TEXT("card"), [this]() { Report.Value(TEXT("tutorial_card_after_collector"), Card(World.Get()).ToString()); });
	Shot(TEXT("patch_in_the_yard"));
}

void FDNIPlaytestRunner::VStepHandMirror()
{
	const TSharedRef<double> Started = MakeShared<double>(0.0);
	const TSharedRef<float> GrowthAtStart = MakeShared<float>(0.f);
	B2StandInSun();
	LookAt(TEXT("the middle bed's soil"), [this]() { return B2CellFloor(1) + FVector(0.0, 0.0, ADNICropBed::SoilTop); }, 0.6);
	Wait(1.0);
	Once(TEXT("is it lit"), [this, Started, GrowthAtStart]()
	{
		*Started = Now;
		const ADNICropPlant* P = B2Plant(1);
		*GrowthAtStart = P ? P->GetGrowth() : 0.f;
		Report.Check(TEXT("hand_mirror_lights_a_bed"), P && P->GetReceivedIntensity() > 0.03f, FString::Printf(TEXT("middle plant gets %.3f = %.0f%% of full speed light"),
			P ? P->GetReceivedIntensity() : 0.f, P ? P->GetLightPercent() : 0.f));
		Report.Value(TEXT("hand_mirror_light_on_middle_bed"), P ? P->GetReceivedIntensity() : 0.0);
		Report.Value(TEXT("t_first_bed_lit"), Now);
	});
	Shot(TEXT("hand_mirror_lights_the_bed"));
	Wait(5.0);
	Once(TEXT("visible growth in seconds"), [this, GrowthAtStart]()
	{
		const ADNICropPlant* P = B2Plant(1);
		const float Grew = P ? P->GetGrowth() - *GrowthAtStart : 0.f;
		Report.Check(TEXT("grows_within_seconds"), Grew > 0.08f, FString::Printf(TEXT("growth +%.2f in 5 s of hand-mirrored light"), Grew));
	});
	Shot(TEXT("growing_after_5s"));
	B2GrowAll(240.0);
	Once(TEXT("ripe"), [this, Started]()
	{
		int32 Ripe = 0;
		for (int32 Index = 0; Index < B2Cells.Num(); ++Index)
		{
			Ripe += B2Plant(Index) && B2Plant(Index)->HasRipeFruit() ? 1 : 0;
		}
		Report.Check(TEXT("ripe_by_hand_mirror"), Ripe >= 1, FString::Printf(TEXT("%d of %d beds ripe"), Ripe, B2Cells.Num()));
		Report.Value(TEXT("seconds_to_ripen_by_hand"), Now - *Started);
	});
	Shot(TEXT("ripe"));
}

void FDNIPlaytestRunner::VSellByHand()
{
	Hold(DNIItems::Tomato);
	Once(TEXT("walk to the chute"), [this]()
	{
		const FVector Chute = B2Floor(DNIGrid::Flat(VChuteCell));
		const FVector2D Back(-VChuteFacing.X, -VChuteFacing.Y);
		const FVector2D Side(VChuteFacing.Y, -VChuteFacing.X);
		// In front of the dock (the yard side), or beside it.
		for (const FVector2D& Off : { Back * 260.0 + Side * 140.0, Back * 260.0 - Side * 140.0, Side * 230.0, -Side * 230.0, Back * 330.0 })
		{
			FVector2D Free;
			if (NearestFree(FVector2D(Chute) + Off, 60.0, Free))
			{
				WalkTo(TEXT("the market chute"), Free, 25.0, true);
				return;
			}
		}
		AbortStep(TEXT("nowhere to stand by the chute"));
	});
	LookAt(TEXT("the chute mouth"), [this]()
	{
		const AActor* Chute = ADNISellChute::Get(World.Get());
		return Chute ? Chute->GetActorLocation() + FVector(0.0, 0.0, 60.0) : FVector::ZeroVector;
	}, 2.0);
	Wait(0.3);
	for (int32 Press = 0; Press < 3; ++Press)
	{
		Once(TEXT("sell"), [this]()
		{
			if (Carried(DNIItems::Tomato) > 0)
			{
				PressKey(EKeys::E);
				Wait(0.6);
			}
		});
	}
}

void FDNIPlaytestRunner::VStepSell()
{
	const TSharedRef<int32> Before = MakeShared<int32>(0);
	const TSharedRef<int32> Had = MakeShared<int32>(0);
	Once(TEXT("count"), [this, Before, Had]() { *Before = Money(); *Had = Carried(DNIItems::Tomato); });
	VSellByHand();
	Once(TEXT("paid"), [this, Before, Had]()
	{
		const int32 Sold = *Had - Carried(DNIItems::Tomato);
		const FDNIItemDef* Def = DNIItems::Find(DNIItems::Tomato);
		Report.Check(TEXT("first_sale_pays_exactly"), Sold > 0 && Def && Money() == *Before + Sold * Def->SellPrice,
			FString::Printf(TEXT("%d sold by hand, money %d -> %d (%d each)"), Sold, *Before, Money(), Def ? Def->SellPrice : 0));
		Report.Check(TEXT("first_sale_milestone"), Farm() && Farm()->Has(DNIMilestones::FirstSale), TEXT("milestone FirstSale"));
		Report.Value(TEXT("t_first_sale"), Now);
		Report.Value(TEXT("money_after_first_sale"), static_cast<double>(Money()));
	});
	Shot(TEXT("sold_at_the_market"));
}

void FDNIPlaytestRunner::VStepMount()
{
	// The mount stands beside the patch spot, on the cell next to it towards the beds: the collector will be pointed at its glass.
	const TSharedRef<int32> Before = MakeShared<int32>(0);
	Once(TEXT("count"), [this, Before]() { *Before = Money(); Report.Value(TEXT("money_before_mount"), static_cast<double>(*Before)); });
	Once(TEXT("place it"), [this]()
	{
		const FIntPoint Patch = DNIGrid::Flat(DNIGrid::ToGrid(VPatch + FVector(0.0, 0.0, 5.0)));
		const FIntPoint Mid = B2Cells[1];
		const FIntPoint Toward(FMath::Sign(Mid.X - Patch.X), FMath::Sign(Mid.Y - Patch.Y));
		TArray<FIntPoint> Cells = { Patch + Toward, Patch, Patch + FIntPoint(Toward.X, 0), Patch + FIntPoint(0, Toward.Y), Patch - Toward };
		B2BuildAt(DNIItems::Mirror, TEXT("Light"), Cells, -1, TEXT("mount"));
	});
	Wait(1.0);
	Once(TEXT("paid"), [this, Before]()
	{
		const ADNIMirror* Mount = B2Mirror();
		const FDNIItemDef* Def = DNIItems::Find(DNIItems::Mirror);
		Report.Check(TEXT("mount_bought_on_placement"), Mount && Def && Money() == *Before - Def->Price, FString::Printf(TEXT("%d -> %d, price %d"), *Before, Money(), Def ? Def->Price : -1));
		Report.Check(TEXT("mount_placed_milestone"), Farm() && Farm()->Has(DNIMilestones::MountPlaced), TEXT("milestone MountPlaced"));
		Report.Value(TEXT("t_mount_placed"), Now);
		if (Mount)
		{
			B2MirrorNear = Mount->GetActorLocation();
		}
	});
	Shot(TEXT("mount_placed"));
}

void FDNIPlaytestRunner::VStepAimCollectorAtMount()
{
	VAimCollector(TEXT("the mount"), [this]()
	{
		const ADNIMirror* Mount = B2Mirror();
		return Mount ? Mount->GetPivotLocation() : VPatch;
	});
	Once(TEXT("light on the mount"), [this]()
	{
		FVector In;
		float Power = 0.f;
		if (ADNIMirror* Mount = B2Mirror())
		{
			Optics()->GetIncoming(Mount, nullptr, In, Power);
		}
		Report.Check(TEXT("collector_lights_the_mount"), Power > 0.2f, FString::Printf(TEXT("%.2f of a beam on the mount's glass"), Power));
	});
	// E on the mount, aim it at the middle bed (B2StepAim does exactly that, with precision near the end).
	B2StepAim();
}

void FDNIPlaytestRunner::VEarnUntil(int32 Want, double Limit)
{
	const TSharedRef<double> Until = MakeShared<double>(0.0);
	const TSharedRef<TFunction<void()>> Next = MakeShared<TFunction<void()>>();
	*Next = [this, Want, Until, Next]()
	{
		if (Money() >= Want || Now > *Until)
		{
			return;
		}
		// Water what is dry, pick what is ripe, sell when the bag holds enough to cover the gap (or 9), then wait a little.
		bool bDry = false;
		bool bRipe = false;
		for (int32 Index = 0; Index < B2Cells.Num(); ++Index)
		{
			const ADNICropPlant* P = B2Plant(Index);
			bDry |= P && P->IsPlanted() && !P->IsWet();
			bRipe |= P && P->HasRipeFruit();
		}
		if (bDry)
		{
			B2WaterAll();
		}
		if (bRipe)
		{
			B2PickAll();
		}
		const FDNIItemDef* Def = DNIItems::Find(DNIItems::Tomato);
		const int32 Value = Carried(DNIItems::Tomato) * (Def ? Def->SellPrice : 0);
		if (Value > 0 && (Money() + Value >= Want || Carried(DNIItems::Tomato) >= 9))
		{
			VSellByHand();
		}
		else if (!bRipe)
		{
			Hold(DNIItems::WateringCan);
			Wait(4.0);
		}
		Once(TEXT("next"), [Next]() { (*Next)(); });
	};
	Once(TEXT("earn"), [this, Until, Next, Limit]() { *Until = Now + Limit; (*Next)(); });
}

void FDNIPlaytestRunner::VStepEarn()
{
	const TSharedRef<double> Start = MakeShared<double>(0.0);
	Once(TEXT("note"), [this, Start]()
	{
		*Start = Now;
		Report.Value(TEXT("machines_cost"), static_cast<double>(MachinesCost()));
		Report.Value(TEXT("money_before_earning"), static_cast<double>(Money()));
		VHandSoldBeforeAuto = Farm() ? Farm()->GetCounter(TEXT("Sold.Tomato")) : 0;
	});
	VEarnUntil(MachinesCost(), 1100.0);
	Once(TEXT("enough"), [this, Start]()
	{
		Report.Check(TEXT("earned_the_machines_by_selling_tomatoes"), Money() >= MachinesCost(), FString::Printf(TEXT("%d coins of %d after %.0f s of picking and selling"), Money(), MachinesCost(), Now - *Start));
		Report.Value(TEXT("seconds_earning_for_the_machines"), Now - *Start);
		Report.Value(TEXT("t_machines_affordable"), Now);
		Report.Value(TEXT("tomatoes_sold_by_hand_so_far"), Farm() ? static_cast<double>(Farm()->GetCounter(TEXT("Sold.Tomato"))) : 0.0);
		if (Money() < MachinesCost())
		{
			AbortStep(TEXT("not enough money for the machines"));
		}
	});
}

void FDNIPlaytestRunner::VStepGenerator()
{
	// Splitter on the cell between the mount and the middle bed (in the mount's beam), generator beside it; the splitter's turned half
	// onto the panel. If the splitter does not catch the beam there, the run says so and lights the generator by re-aiming the collector
	// (time-shared light), which is reported as such.
	Once(TEXT("splitter in the mount's beam"), [this]()
	{
		const ADNIMirror* Mount = B2Mirror();
		if (!Mount)
		{
			AbortStep(TEXT("no mount"));
			return;
		}
		const FIntPoint M = DNIGrid::Flat(DNIGrid::ToGrid(Mount->GetActorLocation() + FVector(0.0, 0.0, 5.0)));
		const FIntPoint B = B2Cells[1];
		TArray<FIntPoint> Cells;
		// Cells on the straight line from the mount to the middle bed, nearest the mount first.
		const int32 Steps = FMath::Max(FMath::Abs(B.X - M.X), FMath::Abs(B.Y - M.Y));
		for (int32 i = 1; i < Steps; ++i)
		{
			Cells.AddUnique(FIntPoint(M.X + FMath::RoundToInt32(double(B.X - M.X) * i / Steps), M.Y + FMath::RoundToInt32(double(B.Y - M.Y) * i / Steps)));
		}
		if (Cells.IsEmpty())
		{
			Report.Note(TEXT("the mount stands right beside the bed: no cell for a splitter between them"));
			return;
		}
		B2BuildAt(DNIItems::Splitter, TEXT("Light"), Cells, -1, TEXT("splitter"));
	});
	Wait(2.0);
	Once(TEXT("does it catch"), [this]()
	{
		const ADNIBeamSplitter* Splitter = Cast<ADNIBeamSplitter>(FindByClass(TEXT("DNIBeamSplitter"), B2MirrorNear));
		FVector In;
		float Power = 0.f;
		if (Splitter)
		{
			Optics()->GetIncoming(Splitter, nullptr, In, Power);
		}
		bTimeShared = Power < 0.1f;
		Report.Value(TEXT("splitter_catches"), Power);
		Report.Note(bTimeShared ? TEXT("the splitter does not catch the mount's beam here: the generator will be lit by re-aiming the collector (TIME-SHARED light)")
			: FString::Printf(TEXT("splitter catches %.2f of a beam"), Power));
		const ADNICropPlant* P = B2Plant(1);
		Report.Value(TEXT("middle_bed_light_after_split"), P ? P->GetReceivedIntensity() : 0.0);
	});
	// Generator: 2 x 2, two cells out from the far end of the row, clear of the harvester's side and the belt.
	Once(TEXT("generator"), [this]()
	{
		const FIntPoint Along = B2Cells[2] - B2Cells[1];
		const FIntPoint End = B2Cells[2] + Along * 2;
		const FIntPoint Side(-Along.Y, Along.X);
		B2BuildAt(DNIItems::SolarGenerator, TEXT("Power"), { End, End + Side, End - Side, End + Along, End - Side * 2, End + Side * 2, B2Cells[0] - Along * 3 }, 0, TEXT("generator"));
	});
	Once(TEXT("light the panel"), [this]()
	{
		if (!bTimeShared)
		{
			// E on the splitter, turn its turned half onto the panel (as in the cave route).
			B2StepAimSplitter();
			return;
		}
		VAimCollector(TEXT("the generator"), [this]()
		{
			const ADNISolarGenerator* G = Cast<ADNISolarGenerator>(FindByClass(TEXT("DNISolarGenerator"), B2MirrorNear));
			return G ? G->GetPanelAt() : VPatch;
		});
	});
	Wait(3.0);
	Once(TEXT("power"), [this]()
	{
		const ADNISolarGenerator* G = Cast<ADNISolarGenerator>(FindByClass(TEXT("DNISolarGenerator"), B2MirrorNear));
		Report.Check(TEXT("generator_makes_power"), G && G->GetWatts() > 2.5f, FString::Printf(TEXT("light %.2f, %.1f W (%s)"), G ? G->GetLight() : 0.f, G ? G->GetWatts() : 0.f,
			bTimeShared ? TEXT("collector re-aimed: TIME-SHARED, the beds get none now") : TEXT("split beam: beds and panel share it")));
		Report.Value(TEXT("light_time_shared"), bTimeShared ? 1.0 : 0.0);
		// CRITIC 003.3: splitting one limited beam between growing and power IS the beat. Re-aiming the collector is not that: red.
		Report.Check(TEXT("split_beam_feeds_beds_and_generator"), !bTimeShared, bTimeShared ? TEXT("TIME-SHARED: the splitter did not catch the mount's beam on this layout; the generator was lit by re-aiming the collector, the beds got none")
			: TEXT("one beam split: beds and panel lit together"));
		Report.Value(TEXT("t_generator_powered"), Now);
	});
	Shot(TEXT("generator_lit"));
}

void FDNIPlaytestRunner::VStepHarvester()
{
	// CRITIC 003.1: pick everything ripe by hand first, so whatever the harvester picks ripened AFTER it was placed.
	B2PickAll();
	Once(TEXT("nothing ripe left"), [this]()
	{
		int32 Ripe = 0;
		for (int32 Index = 0; Index < B2Cells.Num(); ++Index)
		{
			Ripe += B2Plant(Index) ? B2Plant(Index)->GetRipeFruitCount() : 0;
		}
		Report.Check(TEXT("no_ripe_fruit_when_the_harvester_goes_down"), Ripe == 0, FString::Printf(TEXT("%d ripe on the plants just before placing the harvester (must be 0: the auto-picked tomato has to be newly grown)"), Ripe));
	});
	// Beside the middle bed on the chute's side, facing away from the row: its 8 neighbours hold all three beds.
	Once(TEXT("place it"), [this]()
	{
		const FIntPoint Along = B2Cells[2] - B2Cells[1];
		FIntPoint P(-Along.Y, Along.X);
		const FIntPoint ToChute(VChuteCell.X - B2Cells[1].X, VChuteCell.Y - B2Cells[1].Y);
		if (P.X * ToChute.X + P.Y * ToChute.Y < 0)
		{
			P = FIntPoint(-P.X, -P.Y);
		}
		B2BuildAt(DNIItems::Harvester, TEXT("Power"), { B2Cells[1] + P, B2Cells[1] - P }, RotOf(P), TEXT("harvester"));
	});
	Wait(2.0);
	Once(TEXT("powered"), [this]()
	{
		Report.Check(TEXT("harvester_has_power"), Farm() && Farm()->Has(DNIMilestones::FirstPower), TEXT("milestone FirstPower"));
		const ADNIHarvester* H = Cast<ADNIHarvester>(FindByClass(TEXT("DNIHarvester"), B2MirrorNear));
		Report.Value(TEXT("harvester_delivered_at_build"), H ? static_cast<double>(H->GetDelivered()) : -1.0);
	});
	Shot(TEXT("harvester_placed"));
}

void FDNIPlaytestRunner::VStepBelts()
{
	// Out of the harvester's face: two flat cells, then a drag that climbs a ramp onto the dock and runs flat into the chute.
	Once(TEXT("lay the belt"), [this]()
	{
		const FIntPoint* H = B2Built.Find(TEXT("harvester"));
		const ADNIHarvester* Harvester = Cast<ADNIHarvester>(FindByClass(TEXT("DNIHarvester"), B2MirrorNear));
		if (!H || !Harvester)
		{
			AbortStep(TEXT("no harvester"));
			return;
		}
		const FIntPoint P = Harvester->GetFacing();
		const FIntPoint Out = *H + P;
		const FIntPoint Behind(VChuteCell.X - VChuteFacing.X, VChuteCell.Y - VChuteFacing.Y);
		B2DragBelt(Out, Out + P);
		// The climbing drag: the build menu ramps up at the start when the end is a level up (PageUp/wheel raises the end, as a person does).
		Once(TEXT("ramp and flat to the chute"), [this, Out, P, Behind]()
		{
			const FIntPoint Start = Out + P * 2;
			const FVector From = B2Floor(Start);
			const FVector To = B2Floor(Behind);      // the dock's plot: its floor is the deck top
			B2TakeFromMenu(DNIItems::Conveyor, TEXT("Belts"));
			Once(TEXT("stand where both ends show"), [this, From, To]()
			{
				const FVector2D Mid = (FVector2D(From) + FVector2D(To)) * 0.5;
				const FVector2D Along = (FVector2D(To) - FVector2D(From)).GetSafeNormal();
				const FVector2D Side(-Along.Y, Along.X);
				for (const double Away : { 350.0, -350.0, 500.0, -500.0 })
				{
					FVector2D Free;
					if (NearestFree(Mid + Side * Away, 80.0, Free))
					{
						WalkTo(TEXT("beside the belt line"), Free, 30.0, true);
						return;
					}
				}
				AbortStep(TEXT("nowhere to stand beside the belt line"));
			});
			LookAt(TEXT("the first belt cell"), [From]() { return From; }, 0.5);
			Wait(0.4);
			Once(TEXT("press and hold"), [this]() { SetKey(EKeys::LeftMouseButton, true); });
			Wait(0.3);
			LookAt(TEXT("the dock cell behind the chute"), [To]() { return To; }, 0.5);
			Wait(0.4);
			Once(TEXT("climb to the dock's level"), [this]()
			{
				const UDNIPlacementComponent* Placement = Body->FindComponentByClass<UDNIPlacementComponent>();
				Report.Note(FString::Printf(TEXT("belt drag before raising: %s"), Placement ? *Placement->GetNote().ToString() : TEXT("no placement")));
			});
			Shot(TEXT("belt_drag_up"));
			Once(TEXT("let go"), [this]() { SetKey(EKeys::LeftMouseButton, false); });
			Wait(0.8);
			Once(TEXT("leave build mode"), [this]()
			{
				const UDNIPlacementComponent* Placement = Body->FindComponentByClass<UDNIPlacementComponent>();
				if (Placement && Placement->IsPlacing())
				{
					PressKey(EKeys::Escape);
				}
			});
		});
	});
	Wait(1.0);
	Once(TEXT("flat, ramp, flat, chute"), [this]()
	{
		// Walk the belt from the harvester's face along the pieces' facings and name each piece, up to the chute.
		const UDNIFactorySubsystem* Factory = World->GetSubsystem<UDNIFactorySubsystem>();
		const UDNIGridSubsystem* Grid = UDNIGridSubsystem::Get(World.Get());
		const ADNIHarvester* Harvester = Cast<ADNIHarvester>(FindByClass(TEXT("DNIHarvester"), B2MirrorNear));
		if (!Factory || !Grid || !Harvester)
		{
			AbortStep(TEXT("nothing to follow"));
			return;
		}
		FIntVector Cell = DNIGrid::Offset(Harvester->GetGrid(), Harvester->GetFacing());
		FString Shape;
		bool bChute = false;
		for (int32 Guard = 0; Guard < 60; ++Guard)
		{
			const AActor* There = Grid->GetAt(Cell);
			if (!There)
			{
				Shape += FString::Printf(TEXT(" gap(%d,%d,%d)"), Cell.X, Cell.Y, Cell.Z);
				break;
			}
			if (There->IsA<ADNISellChute>())
			{
				Shape += TEXT(" CHUTE");
				bChute = true;
				break;
			}
			const ADNIBuildable* Piece = Cast<ADNIBuildable>(There);
			const bool bRamp = There->GetClass()->GetName().Contains(TEXT("Ramp"));
			Shape += bRamp ? TEXT(" ramp") : TEXT(" flat");
			const FIntPoint F = Piece ? Piece->GetFacing() : FIntPoint(1, 0);
			// A ramp spans two cells and ends one level up.
			Cell = bRamp ? FIntVector(Cell.X + 2 * F.X, Cell.Y + 2 * F.Y, Cell.Z + 1) : DNIGrid::Offset(Cell, F);
			if (bRamp && !Grid->GetAt(Cell))
			{
				Cell.Z -= 1;      // a down ramp, or one counted from its high cell
			}
		}
		Report.Value(TEXT("belt_shape"), Shape.TrimStart());
		const int32 FirstRamp = Shape.Find(TEXT("ramp"));
		Report.Check(TEXT("belt_flat_ramp_flat_into_the_chute"), bChute && FirstRamp > 0 && Shape.Left(FirstRamp).Contains(TEXT("flat")) && Shape.Mid(FirstRamp).Contains(TEXT("flat")), Shape.TrimStart());
		Report.Value(TEXT("t_belt_laid"), Now);
	});
	Shot(TEXT("belt_to_the_chute"));
}

void FDNIPlaytestRunner::VStepPaidByBelt()
{
	const TSharedRef<int32> Before = MakeShared<int32>(0);
	const TSharedRef<int32> SoldBefore = MakeShared<int32>(0);
	const TSharedRef<int32> HandBefore = MakeShared<int32>(0);
	const TSharedRef<int32> BagBefore = MakeShared<int32>(0);
	const TSharedRef<double> Start = MakeShared<double>(0.0);
	Once(TEXT("note"), [this, Before, SoldBefore, HandBefore, BagBefore, Start]()
	{
		*Before = Money();
		*SoldBefore = Farm() ? Farm()->GetCounter(TEXT("SoldByBelt.Tomato")) : 0;
		*HandBefore = Farm() ? Farm()->GetCounter(TEXT("Sold.Tomato")) - *SoldBefore : 0;
		*BagBefore = Carried(DNIItems::Tomato);
		*Start = Now;
		int32 Ripe = 0;
		for (int32 Index = 0; Index < B2Cells.Num(); ++Index)
		{
			Ripe += B2Plant(Index) ? B2Plant(Index)->GetRipeFruitCount() : 0;
		}
		Report.Value(TEXT("ripe_fruit_when_the_line_starts"), static_cast<double>(Ripe));
		Report.Note(FString::Printf(TEXT("line starts: %d coins, %d tomatoes in the bag, %d ripe on the plants (grown since the last hand pick)"), *Before, *BagBefore, Ripe));
	});
	// Stand back by the dock and watch, can in hand: the machines do it.
	Hold(DNIItems::WateringCan);
	Once(TEXT("watch from beside the dock"), [this]()
	{
		const FVector2D Chute(B2Floor(DNIGrid::Flat(VChuteCell)));
		const FVector2D Side(VChuteFacing.Y, -VChuteFacing.X);
		for (const FVector2D& Off : { Side * 300.0 - FVector2D(VChuteFacing) * 250.0, -Side * 300.0 - FVector2D(VChuteFacing) * 250.0 })
		{
			FVector2D Free;
			if (NearestFree(Chute + Off, 120.0, Free))
			{
				WalkTo(TEXT("beside the dock"), Free, 40.0, false);
				return;
			}
		}
	});
	LookAt(TEXT("the belt"), [this]() { return B2Floor(DNIGrid::Flat(VChuteCell)) - FVector(VChuteFacing.X, VChuteFacing.Y, 0.0) * 300.0 + FVector(0.0, 0.0, 60.0); }, 2.0);
	const TSharedRef<bool> Picked = MakeShared<bool>(false);
	Do(TEXT("harvester picks, belt carries, chute pays"), 420.0, [this, SoldBefore, Picked, Start]()
	{
		if (!*Picked && Farm() && Farm()->Has(DNIMilestones::FirstAutoHarvest))
		{
			*Picked = true;
			Report.Value(TEXT("t_first_auto_harvest"), Now);
			Report.Value(TEXT("seconds_to_first_auto_harvest"), Now - *Start);
			Shot(TEXT("first_auto_pick"));
		}
		return Farm() && Farm()->GetCounter(TEXT("SoldByBelt.Tomato")) > *SoldBefore;
	});
	Shot(TEXT("paid_by_belt"));
	Once(TEXT("paid"), [this, Before, SoldBefore, HandBefore, BagBefore, Start]()
	{
		const int32 ByBelt = Farm() ? Farm()->GetCounter(TEXT("SoldByBelt.Tomato")) - *SoldBefore : 0;
		const int32 ByHand = Farm() ? Farm()->GetCounter(TEXT("Sold.Tomato")) - Farm()->GetCounter(TEXT("SoldByBelt.Tomato")) - *HandBefore : 0;
		const FDNIItemDef* Def = DNIItems::Find(DNIItems::Tomato);
		Report.Check(TEXT("paid_by_the_belt"), ByBelt > 0 && Money() >= *Before + ByBelt * (Def ? Def->SellPrice : 0),
			FString::Printf(TEXT("%d sold by belt, money %d -> %d, %.0f s after the line started"), ByBelt, *Before, Money(), Now - *Start));
		Report.Check(TEXT("nothing_hand_loaded"), ByHand == 0 && Carried(DNIItems::Tomato) == *BagBefore,
			FString::Printf(TEXT("%d sold by hand meanwhile; bag %d -> %d tomatoes"), ByHand, *BagBefore, Carried(DNIItems::Tomato)));
		Report.Check(TEXT("harvester_picked_it"), Farm() && Farm()->Has(DNIMilestones::FirstAutoHarvest), TEXT("milestone FirstAutoHarvest"));
		Report.Value(TEXT("t_first_belt_sale"), Now);
	});
}

void FDNIPlaytestRunner::VStepBlockGenerator()
{
	// Block = cut the generator's light: point the collector off it, into the empty yard. (A person would also do this by putting
	// something in the beam; aiming away is the same cut, with the same rays.)
	const TSharedRef<int32> DeliveredAtBlock = MakeShared<int32>(0);
	const TSharedRef<int32> SoldAtBlock = MakeShared<int32>(0);
	const TSharedRef<int32> OnBeltAtBlock = MakeShared<int32>(0);
	const auto Harvester = [this]() { return Cast<ADNIHarvester>(FindByClass(TEXT("DNIHarvester"), B2MirrorNear)); };
	const auto Generator = [this]() { return Cast<ADNISolarGenerator>(FindByClass(TEXT("DNISolarGenerator"), B2MirrorNear)); };
	const auto OnBelts = [this]() { const UDNIFactorySubsystem* F = World->GetSubsystem<UDNIFactorySubsystem>(); return F ? F->CountOnBelts(DNIItems::Tomato) : 0; };
	// Wait until fruit is riding the belt, so there is something to keep moving.
	Do(TEXT("fruit on the belt"), 120.0, [OnBelts]() { return OnBelts() > 0; });
	// CRITIC 003.4: a real obstacle in the generator's beam (OPTICS' test hook stands a 2 x 2 m board with collision; no money, no light
	// faked). The beds keep their light, so fruit keeps ripening in the harvester's reach while it has no power.
	Once(TEXT("board in the generator's beam"), [this]() { PC->ConsoleCommand(TEXT("dni.Optics.Block Generator")); Report.Note(TEXT("TEST HOOK: dni.Optics.Block Generator stood a board in the generator's beam")); });
	Wait(2.0);
	Once(TEXT("blocked"), [this, DeliveredAtBlock, SoldAtBlock, OnBeltAtBlock, Harvester, Generator, OnBelts]()
	{
		*DeliveredAtBlock = Harvester() ? Harvester()->GetDelivered() : 0;
		*SoldAtBlock = Farm() ? Farm()->GetCounter(TEXT("SoldByBelt.Tomato")) : 0;
		*OnBeltAtBlock = OnBelts();
		Report.Note(FString::Printf(TEXT("generator cut off: %.1f W, %d on the belt, harvester delivered %d"), Generator() ? Generator()->GetWatts() : -1.f, *OnBeltAtBlock, *DeliveredAtBlock));
	});
	Shot(TEXT("generator_blocked"));
	Wait(20.0);
	Do(TEXT("something ripens in reach while it has no power"), 45.0, [this]()
	{
		for (int32 Index = 0; Index < B2Cells.Num(); ++Index)
		{
			if (B2Plant(Index) && B2Plant(Index)->GetRipeFruitCount() > 0)
			{
				return true;
			}
		}
		return false;
	});
	Once(TEXT("what happened"), [this, DeliveredAtBlock, SoldAtBlock, OnBeltAtBlock, Harvester, Generator, OnBelts]()
	{
		const int32 Delivered = Harvester() ? Harvester()->GetDelivered() : 0;
		const int32 Sold = Farm() ? Farm()->GetCounter(TEXT("SoldByBelt.Tomato")) : 0;
		int32 Ripe = 0;
		for (int32 Index = 0; Index < B2Cells.Num(); ++Index)
		{
			Ripe += B2Plant(Index) ? B2Plant(Index)->GetRipeFruitCount() : 0;
		}
		Report.Check(TEXT("generator_dark"), Generator() && Generator()->GetWatts() < 1.f, FString::Printf(TEXT("%.2f W"), Generator() ? Generator()->GetWatts() : -1.f));
		// CRITIC 003.2: only meaningful if there was something to pick: ripe fruit in reach at the end, and none of it taken.
		Report.Check(TEXT("new_harvesting_stops"), Ripe > 0 && Delivered <= *DeliveredAtBlock + 1, FString::Printf(TEXT("delivered %d at the cut, %d 20 s later (one in the claw may still go down); %d ripe in reach, untouched%s"),
			*DeliveredAtBlock, Delivered, Ripe, Ripe > 0 ? TEXT("") : TEXT(" -> VACUOUS: nothing ripened to tempt it")));
		Report.Check(TEXT("unpowered_belt_keeps_moving"), *OnBeltAtBlock > 0 && Sold > *SoldAtBlock, FString::Printf(TEXT("%d were on the belt at the cut; sold by belt %d -> %d; %d on belts now"), *OnBeltAtBlock, *SoldAtBlock, Sold, OnBelts()));
	});
	Shot(TEXT("after_the_cut"));
	Once(TEXT("take the board away"), [this]() { PC->ConsoleCommand(TEXT("dni.Optics.Block Clear")); });
}

void FDNIPlaytestRunner::VStepSaveContinue()
{
	StepSaveAndReload();
	Once(TEXT("where the save went"), [this]()
	{
		Report.Value(TEXT("save_folder"), Saves() ? Saves()->GetFolder() : FString());
		Report.Check(TEXT("saves_in_the_valley_folder"), Saves() && Saves()->GetFolder().Contains(TEXT("SaveGames/Valley")), Saves() ? Saves()->GetFolder() : FString(TEXT("none")));
	});
}

void FDNIPlaytestRunner::VStepJump()
{
	const TSharedRef<double> Ground = MakeShared<double>(0.0);
	const TSharedRef<double> Top = MakeShared<double>(0.0);
	Do(TEXT("stand still"), 3.0, [this]() { return Body->GetVelocity().Size() < 1.0 && Body->GetCharacterMovement()->IsMovingOnGround(); });
	Once(TEXT("jump"), [this, Ground, Top]() { *Ground = Feet().Z; *Top = *Ground; PressKey(EKeys::SpaceBar); });
	Do(TEXT("up and down again"), 4.0, [this, Top]()
	{
		*Top = FMath::Max(*Top, Feet().Z);
		return *Top > Feet().Z + 5.0 && Body->GetCharacterMovement()->IsMovingOnGround();
	});
	Wait(0.5);
	Once(TEXT("landed"), [this, Ground, Top]()
	{
		Report.Check(TEXT("jump_goes_up"), *Top - *Ground > 30.0, FString::Printf(TEXT("%.0f cm up"), *Top - *Ground));
		Report.Check(TEXT("lands_where_it_started"), Body->GetCharacterMovement()->IsMovingOnGround() && FMath::Abs(Feet().Z - *Ground) < 5.0,
			FString::Printf(TEXT("feet %.1f cm from where they were, on ground %d"), Feet().Z - *Ground, Body->GetCharacterMovement()->IsMovingOnGround() ? 1 : 0));
	});
	// A running jump across the yard: lands, keeps walking.
	Once(TEXT("run and jump"), [this, Ground]() { *Ground = Feet().Z; SetKey(EKeys::W, true); });
	Wait(0.4);
	PressKey(EKeys::SpaceBar);
	Wait(1.2);
	Once(TEXT("stop"), [this]() { SetKey(EKeys::W, false); });
	Wait(0.6);
	Once(TEXT("landed again"), [this, Ground]()
	{
		Report.Check(TEXT("running_jump_lands"), Body->GetCharacterMovement()->IsMovingOnGround() && FMath::Abs(Feet().Z - *Ground) < 60.0,
			FString::Printf(TEXT("on ground %d, %.0f cm from the take-off height"), Body->GetCharacterMovement()->IsMovingOnGround() ? 1 : 0, Feet().Z - *Ground));
	});
	Shot(TEXT("after_the_jump"));
}

#endif
