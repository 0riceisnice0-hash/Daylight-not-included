// Beta 2: the first 20 minutes in the Hollow, played through the same key, mouse and button events a person makes.
// Run: -DNIPlaytest -DNIBeta2 (tools/playtest.sh b2). INTEGRATOR owns it; it grows as features land (design: docs/BETA2_DESIGN.md §7).
// Reads game state only to steer and to judge; never sets any. Classes that may not have landed yet are found by class name.
#include "Testing/DNIPlaytestRunner.h"

#if !UE_BUILD_SHIPPING

#include "Core/DNIGame.h"
#include "Core/DNIItemIds.h"
#include "Core/DNILayout3.h"
#include "Crops/DNICropBed.h"
#include "Crops/DNICropPlant.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIGrid.h"
#include "Story/DNIValley.h"
#include "Factory/DNIPlacementComponent.h"
#include "Factory/DNIProduceLift.h"
#include "Kismet/GameplayStatics.h"
#include "Machines/DNIHarvester.h"
#include "Machines/DNISolarGenerator.h"
#include "Optics/DNIBeamSplitter.h"
#include "Optics/DNIMirror.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Player/DNICharacter.h"
#include "Player/DNIPlayerController.h"
#include "Story/DNIStorySubsystem.h"
#include "Story/DNITutorial.h"

namespace DNIBeta2Run
{
	constexpr double HandHeight = 135.0;      // where the held hand mirror is, above the feet
	constexpr double HandAhead = 45.0;        // and how far in front of the eyes
	constexpr double BesideBeds = 200.0;      // where to stand to work on a bed

	/** PROGRESSION's tutorial step now (t01_look .. t12_auto; None when finished). */
	FName TutorialStep(const UWorld* World)
	{
		const UDNIStorySubsystem* Story = World ? UDNIStorySubsystem::Get(World) : nullptr;
		return Story ? Story->GetTutorialStepId() : FName(TEXT("no_story"));
	}
}
using namespace DNIBeta2Run;

void FDNIPlaytestRunner::DeclareBeta2Steps(TFunctionRef<void(const TCHAR*, double, void (FDNIPlaytestRunner::*)())> Add)
{
	Add(TEXT("main menu, new game"), 60.0, &FDNIPlaytestRunner::StepNewGame);
	Add(TEXT("start at the top of the slope, walk down into the cave"), 100.0, &FDNIPlaytestRunner::B2StepStart);
	Add(TEXT("place crop beds in the green box"), 120.0, &FDNIPlaytestRunner::B2StepBeds);
	Add(TEXT("plant the seeds"), 90.0, &FDNIPlaytestRunner::B2StepPlant);
	Add(TEXT("water the beds, refill at the spring"), 120.0, &FDNIPlaytestRunner::B2StepWater);
	Add(TEXT("light the beds with the hand mirror until ripe"), 480.0, &FDNIPlaytestRunner::B2StepHandMirror);
	Add(TEXT("pick the ripe crops"), 120.0, &FDNIPlaytestRunner::B2StepHarvest);
	Add(TEXT("sell at the chute"), 90.0, &FDNIPlaytestRunner::B2StepSell);
	Add(TEXT("look in at Village Trade (buy seeds and upgrades; nothing to place)"), 120.0, &FDNIPlaytestRunner::B2StepBuyMirror);
	Add(TEXT("build the Mirror from B, paid on placement, in the green box"), 90.0, &FDNIPlaytestRunner::B2StepPlaceMirror);
	Add(TEXT("aim mode: aim the Mirror at the beds"), 120.0, &FDNIPlaytestRunner::B2StepAim);
	// Beta 3 (FLOW): the rest of the user's route. Reputation and coins are fast-forwarded by console (logged as FAST-FORWARD);
	// everything after that is keys and mouse, and no fruit is ever put on a belt by hand.
	Add(TEXT("FAST-FORWARD the village: reputation 3 and coins (console)"), 30.0, &FDNIPlaytestRunner::B2StepFastForward);
	Add(TEXT("beam splitter upstream of the Mirror"), 120.0, &FDNIPlaytestRunner::B2StepSplitter);
	Add(TEXT("solar generator beside the beam"), 120.0, &FDNIPlaytestRunner::B2StepGenerator);
	Add(TEXT("aim the splitter's turned beam at the generator"), 120.0, &FDNIPlaytestRunner::B2StepAimSplitter);
	Add(TEXT("harvester by the beds, a pylon to the generator"), 180.0, &FDNIPlaytestRunner::B2StepHarvester);
	Add(TEXT("belt from the harvester to the sell chute"), 180.0, &FDNIPlaytestRunner::B2StepBelts);
	Add(TEXT("a tomato grows, is picked by the harvester, rides the belt into the chute: paid"), 360.0, &FDNIPlaytestRunner::B2StepPaidByBelt);
	// Next, as they land: splitter and more beds; belts to the chute; generator and harvester; diffuser on a scaffold; prism; upgrade.
}

// ---------------------------------------------------------------- reading the world

AActor* FDNIPlaytestRunner::FindByClass(const TCHAR* ClassName, const FVector& Near) const
{
	AActor* Best = nullptr;
	double BestDist = UE_BIG_NUMBER;
	for (TActorIterator<AActor> It(World.Get()); It; ++It)
	{
		for (const UClass* Class = It->GetClass(); Class; Class = Class->GetSuperClass())
		{
			if (Class->GetName() == ClassName)
			{
				const double Dist = FVector::DistSquared(It->GetActorLocation(), Near);
				if (Dist < BestDist && !It->HasAnyFlags(RF_Transient))
				{
					Best = *It;
					BestDist = Dist;
				}
				break;
			}
		}
	}
	return Best;
}

ADNICropBed* FDNIPlaytestRunner::B2Bed(int32 Index) const
{
	return B2Cells.IsValidIndex(Index) && World.IsValid() ? ADNICropBed::FindAt(World.Get(), FIntVector(B2Cells[Index].X, B2Cells[Index].Y, DNIGrid::GroundLevelAt(B2Cells[Index]))) : nullptr;
}

ADNICropPlant* FDNIPlaytestRunner::B2Plant(int32 Index) const
{
	const ADNICropBed* TheBed = B2Bed(Index);
	return TheBed ? TheBed->GetPlant(0) : nullptr;
}

FVector FDNIPlaytestRunner::B2CellFloor(int32 Index) const
{
	return B2Cells.IsValidIndex(Index) ? B2Floor(B2Cells[Index]) : FVector::ZeroVector;
}

FVector FDNIPlaytestRunner::B2Floor(const FIntPoint& Cell) const
{
	// VALLEY: the yard's plots (any height); the cave: the Hollow floor at z 0.
	return bValley ? DNIGrid::Floor(FIntVector(Cell.X, Cell.Y, DNIGrid::GroundLevelAt(Cell))) : DNIHollow::CellCentre(Cell, 0.f);
}

void FDNIPlaytestRunner::B2Refill()
{
	if (bValley)
	{
		WalkTo(TEXT("the trough"), FVector2D(VTrough) + (B2SideRef - FVector2D(VTrough)).GetSafeNormal() * 150.0, 30.0, true);
		LookAt(TEXT("the trough"), [this]() { return VTrough + FVector(0.0, 0.0, 45.0); }, 2.0);
	}
	else
	{
		WalkTo(TEXT("the spring"), FVector2D(DNIHollow::SpringPos) + FVector2D(-170.0, -60.0), 30.0, true);
		LookAt(TEXT("the spring basin"), []() { return DNIHollow::SpringPos + FVector(0.0, 0.0, 40.0); }, 2.0);
	}
	Wait(0.3);
	PressKey(EKeys::E);
	Do(TEXT("the can fills"), 6.0, [this]() { return Body->GetWaterFraction() > 0.95f; });
}

FVector2D FDNIPlaytestRunner::B2StandBeside(int32 Index, double Distance) const
{
	const FVector2D Cell(B2CellFloor(Index));
	const FVector2D Row = B2Cells.Num() > 1 ? FVector2D(B2Cells.Last() - B2Cells[0]).GetSafeNormal() : FVector2D(1.0, 0.0);
	FVector2D Side(-Row.Y, Row.X);
	if (FVector2D::DotProduct(Side, B2SideRef - Cell) < 0.0)
	{
		Side = -Side;
	}
	return Cell + Side * Distance;
}

ADNIMirror* FDNIPlaytestRunner::B2Mirror() const
{
	ADNIMirror* Best = nullptr;
	for (TActorIterator<ADNIMirror> It(World.Get()); It; ++It)
	{
		if (!It->HasAnyFlags(RF_Transient) && !It->ActorHasTag(TEXT("DNIGhost"))
			&& (!Best || FVector::Dist2D(It->GetActorLocation(), B2MirrorNear) < FVector::Dist2D(Best->GetActorLocation(), B2MirrorNear)))
		{
			Best = *It;
		}
	}
	return Best;
}

// ---------------------------------------------------------------- doing things

void FDNIPlaytestRunner::TakeBuildable(FName Item)
{
	Once(TEXT("get a ") + Item.ToString() + TEXT(" into the hand"), [this, Item]()
	{
		if (Carried(Item) > 0)
		{
			Hold(Item);
			return;
		}
		const FDNIItemDef* Def = DNIItems::Find(Item);
		if (!Def)
		{
			AbortStep(FString::Printf(TEXT("there is no item %s"), *Item.ToString()));
			return;
		}
		if (!FindText(TEXT("Beds")))
		{
			PressKey(EKeys::B);
			Wait(0.6);
		}
		Shot(TEXT("build_menu"));
		// The menu opens on one tab; Click finds only visible words, so pick the item's tab first, as a person would.
		Click(Item == DNIItems::CropBed ? TEXT("Beds") : TEXT("Light"));
		Wait(0.3);
		Click(Def->Name.ToString());
		Do(TEXT("the build menu puts it in hand"), 4.0, [this, Item]()
		{
			const UDNIPlacementComponent* Placement = Body->FindComponentByClass<UDNIPlacementComponent>();
			return Placement && Placement->GetChosen() == Item;
		});
	});
}

void FDNIPlaytestRunner::B2WaterAll()
{
	Hold(DNIItems::WateringCan);
	for (int32 Index = 0; Index < B2Cells.Num(); ++Index)
	{
		Once(TEXT("water a bed"), [this, Index]()
		{
			const ADNICropPlant* P = B2Plant(Index);
			if (!P || !P->IsPlanted() || P->GetMoisture() >= 0.9f)
			{
				return;
			}
			if (Body->GetWaterFraction() < 0.1f)
			{
				B2Refill();
			}
			WalkTo(TEXT("beside the bed"), B2StandBeside(Index, BesideBeds), 20.0, true);
			LookAt(TEXT("the soil"), [this, Index]() { return B2CellFloor(Index) + FVector(0.0, 0.0, ADNICropBed::SoilTop); }, 1.5);
			Wait(0.2);
			// Hold the pour like a person does until the soil is soaked (a tap only wets it to ~0.1, which dries in half a minute:
			// the 23:30 "needs water" after a passed watering step).
			Once(TEXT("press and hold"), [this]() { SetKey(EKeys::LeftMouseButton, true); });
			Do(TEXT("the soil is soaked"), 10.0, [this, Index]() { return B2Plant(Index) && B2Plant(Index)->GetMoisture() >= 0.9f; });
			Once(TEXT("let go"), [this]() { SetKey(EKeys::LeftMouseButton, false); });
		});
	}
}

void FDNIPlaytestRunner::B2StandInSun()
{
	Hold(DNIItems::HandMirror);
	const TSharedRef<int32> Try = MakeShared<int32>(0);
	const TSharedRef<double> Best = MakeShared<double>(0.0);
	const TSharedRef<TFunction<void()>> Attempt = MakeShared<TFunction<void()>>();
	*Attempt = [this, Try, Best, Attempt]()
	{
		// Where the beam axis is at hand height, then step back so the held glass, not the body, is in it.
		// VALLEY: the ridge collector's patch (VPatch, on the ground) and its beam direction.
		const FVector SunDir = bValley ? VBeamDir : DNIHollow::SunDirection;
		const FVector Axis = (bValley ? VPatch : DNIHollow::SunspotCentre) - SunDir * (HandHeight / FMath::Max(0.05, -SunDir.Z));
		const FVector2D ToBeds = (FVector2D(B2CellFloor(B2Cells.Num() / 2)) - FVector2D(Axis)).GetSafeNormal();
		const FVector2D Side(-ToBeds.Y, ToBeds.X);
		static const FVector2D Shifts[] = { { 0, 0 }, { -20, 0 }, { 20, 0 }, { 0, 20 }, { 0, -20 }, { -40, 0 }, { 40, 0 }, { 0, 40 }, { 0, -40 }, { -60, 0 } };
		// Beta 3: first try the green box the tutorial shows (UDNITutorial::GetHandSpot), as a player would.
		const FVector2D Guide = bValley ? FVector2D::ZeroVector : FVector2D(UDNITutorial::GetHandSpot(World.Get()));
		const FVector2D Spot = (B2MirrorStand.IsZero() ? (Guide.IsZero() ? FVector2D(Axis) - ToBeds * HandAhead : Guide) : B2MirrorStand) + ToBeds * Shifts[*Try].X + Side * Shifts[*Try].Y;
		if (*Try == 0 && B2MirrorStand.IsZero())
		{
			Report.Value(TEXT("hand_spot_guide"), FVector(Guide, 0.0));
		}
		WalkTo(TEXT("the beam"), Spot, 10.0, true);
		LookAt(TEXT("the beds"), [this]() { return B2CellFloor(B2Cells.Num() / 2) + FVector(0.0, 0.0, 40.0); }, 1.5);
		Wait(0.6);
		Once(TEXT("is the beam on the glass"), [this, Try, Best, Attempt, Spot]()
		{
			const double Caught = Body->GetHandMirrorLight();
			*Best = FMath::Max(*Best, Caught);
			if (Caught > (bValley ? 0.15 : 0.3))      // VALLEY: ~0.57 arrives from 700 m, the hand glass catches part of the patch; growth is judged next
			{
				B2MirrorStand = Spot;
				Report.Value(TEXT("beam_on_hand_mirror"), Caught);
				Report.Value(TEXT("standing_places_tried"), static_cast<double>(*Try + 1));
				Report.Check(bValley ? TEXT("first_stand_puts_the_glass_in_the_patch") : TEXT("green_box_puts_the_glass_in_the_sun"), *Try == 0 || bValley, FString::Printf(TEXT("caught %.2f on try %d (1 = standing in the tutorial's green box)"), Caught, *Try + 1));
			}
			else if (++*Try < UE_ARRAY_COUNT(Shifts))
			{
				(*Attempt)();
			}
			else
			{
				AbortStep(FString::Printf(TEXT("nowhere near the %s did the hand mirror catch more than %.2f of the beam"), bValley ? TEXT("collector's patch") : TEXT("Sunspot"), *Best));
			}
		});
	};
	Once(TEXT("find the beam"), [Attempt]() { (*Attempt)(); });
}

void FDNIPlaytestRunner::B2GrowAll(double Limit)
{
	const TSharedRef<double> Until = MakeShared<double>(0.0);
	const TSharedRef<TFunction<void()>> Next = MakeShared<TFunction<void()>>();
	*Next = [this, Until, Next]()
	{
		int32 Behind = INDEX_NONE;
		bool bDry = false;
		for (int32 Index = 0; Index < B2Cells.Num(); ++Index)
		{
			const ADNICropPlant* P = B2Plant(Index);
			if (P && P->IsPlanted() && !P->HasRipeFruit())
			{
				bDry |= !P->IsWet();
				if (Behind == INDEX_NONE || P->GetGrowth() < B2Plant(Behind)->GetGrowth())
				{
					Behind = Index;
				}
			}
		}
		if (Behind == INDEX_NONE || Now > *Until)
		{
			return;
		}
		if (bDry)
		{
			B2WaterAll();
			B2StandInSun();
		}
		LookAt(TEXT("the plant furthest behind"), [this, Behind]() { return B2Plant(Behind) ? B2Plant(Behind)->GetActorLocation() + FVector(0.0, 0.0, 25.0) : FVector::ZeroVector; }, 0.8);
		Wait(5.0);
		Once(TEXT("next"), [Next]() { (*Next)(); });
	};
	Once(TEXT("grow"), [this, Until, Next, Limit]() { *Until = Now + Limit; (*Next)(); });
}

void FDNIPlaytestRunner::B2PickAll()
{
	const TSharedRef<int32> Picks = MakeShared<int32>(0);
	const TSharedRef<TFunction<void()>> Next = MakeShared<TFunction<void()>>();
	*Next = [this, Picks, Next]()
	{
		int32 Found = INDEX_NONE;
		for (int32 Index = 0; Index < B2Cells.Num() && Found == INDEX_NONE; ++Index)
		{
			if (B2Plant(Index) && B2Plant(Index)->HasRipeFruit())
			{
				Found = Index;
			}
		}
		if (Found == INDEX_NONE || ++*Picks > 40)
		{
			return;
		}
		WalkTo(TEXT("beside the ripe plant"), B2StandBeside(Found, 160.0), 20.0, true);
		LookAt(TEXT("the fruit"), [this, Found]() { return B2Plant(Found) ? B2Plant(Found)->GetFruitWorldLocation() : FVector::ZeroVector; }, 1.0);
		Wait(0.2);
		PressKey(EKeys::E);
		Wait(0.4);
		Once(TEXT("next"), [Next]() { (*Next)(); });
	};
	Once(TEXT("pick"), [Next]() { (*Next)(); });
}

// ---------------------------------------------------------------- the steps

void FDNIPlaytestRunner::B2StepStart()
{
	Once(TEXT("where am I"), [this]()
	{
		UDNITutorial::GetBedCells(B2Cells);
		Report.Value(TEXT("start_feet"), Feet());
		Report.Check(TEXT("starts_at_the_top_of_the_slope"), FVector::Dist2D(Feet(), DNIHollow::PlayerStart) < 150.0 && Feet().Z > 1000.0,
			FString::Printf(TEXT("%.0f cm from DNIHollow::PlayerStart"), FVector::Dist2D(Feet(), DNIHollow::PlayerStart)));
		FVector Eye;
		FRotator View;
		PC->GetPlayerViewPoint(Eye, View);
		Report.Value(TEXT("start_view"), FVector(View.Pitch, View.Yaw, 0.0));
		Report.Check(TEXT("starts_facing_down_into_the_cave"), FMath::Abs(FMath::FindDeltaAngleDegrees(View.Yaw, DNIHollow::PlayerStartYaw)) < 30.0 && FMath::Abs(FMath::FindDeltaAngleDegrees(View.Yaw, 0.0)) < 45.0,
			FString::Printf(TEXT("pitch %.0f yaw %.0f"), View.Pitch, View.Yaw));
		Report.Check(TEXT("tutorial_box_has_cells"), B2Cells.Num() > 0, FString::Printf(TEXT("%d recommended bed cells"), B2Cells.Num()));
		const UDNITutorial* Tutorial = UDNITutorial::Get(World.Get());
		Report.Value(TEXT("first_goal"), Tutorial ? Tutorial->GetGuideId().ToString() : FString(TEXT("no tutorial")));
		const FName Step = TutorialStep(World.Get());
		Report.Check(TEXT("tutorial_starts"), Step == FName(TEXT("t01_look")) || Step == FName(TEXT("t02_bed")), TEXT("tutorial step ") + Step.ToString());
		if (B2Cells.IsEmpty())
		{
			AbortStep(TEXT("no tutorial bed cells: nothing to build on"));
		}
	});
	Shot(TEXT("first_view_untouched"));
	// (Beta 3, lead decision) New games start at the top of the entrance slope: walk down it like the user, beside the beam, and look
	// at the cave as it opens up. The route's grid only covers the hall floor, so the slope is walked by steering alone.
	const auto WalkDown = [this](const FString& What, double UntilX, double Timeout)
	{
		Do(What, Timeout, [this, UntilX]()
		{
			const FVector F = Feet();
			const FVector2D Goal(DNIHollow::RampFootX + 300.0, 2250.0);
			const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(Goal.Y - F.Y, Goal.X - F.X));
			SteerView(FRotator(-8.0, Yaw, 0.0), 2.0, 200.0);
			const bool bThere = F.X >= UntilX;
			SetKey(EKeys::W, !bThere);
			return bThere;
		});
	};
	WalkDown(TEXT("walk down the slope to where the cave opens"), DNIHollow::RampTop.X + 200.0, 30.0);
	Once(TEXT("stop"), [this]() { SetKey(EKeys::W, false); });
	Wait(0.6);
	Shot(TEXT("the_cave_opens_up"));
	WalkDown(TEXT("walk on down to the floor"), DNIHollow::RampFootX + 250.0, 40.0);
	Once(TEXT("on the floor"), [this]()
	{
		SetKey(EKeys::W, false);
		Report.Check(TEXT("walked_down_the_slope"), Feet().Z < 60.0, FString::Printf(TEXT("feet at %s after %.0f s"), *Feet().ToCompactString(), Now));
		const FName Step = TutorialStep(World.Get());
		Report.Check(TEXT("tutorial_past_t01_after_the_walk_down"), Step != FName(TEXT("t01_look")), TEXT("tutorial step ") + Step.ToString());
	});
	LookAt(TEXT("the Perfect Mirror"), []() { return DNIHollow::PerfectMirror; }, 0.5);
	Wait(0.5);
	Shot(TEXT("perfect_mirror_from_the_floor"));
	LookAt(TEXT("the Sunspot"), []() { return DNIHollow::SunspotCentre; }, 1.0);
	Wait(0.3);
	Once(TEXT("is the Sunspot lit"), [this]()
	{
		// The beam must reach the floor: a quick look at what the solver has drawn.
		bool bLands = false;
		for (const auto& Segment : Optics()->GetLastSegments())
		{
			bLands |= Segment.bHit && FVector::Dist2D(Segment.End, DNIHollow::SunspotCentre) < 200.0;
		}
		Report.Check(TEXT("beam_lands_on_the_sunspot"), bLands, FString::Printf(TEXT("%d solver segments"), Optics()->GetLastSegments().Num()));
	});
	Shot(TEXT("sunspot"));
}

void FDNIPlaytestRunner::B2StepBeds()
{
	TakeBuildable(DNIItems::CropBed);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Once(TEXT("place a bed"), [this, Index]()
		{
			if (!B2Cells.IsValidIndex(Index))
			{
				return;
			}
			// Placing a bed ends the build choice (seen 22:13): pick Crop bed from the B menu again, as a player would.
			const UDNIPlacementComponent* Placing = Body->FindComponentByClass<UDNIPlacementComponent>();
			if (Index > 0 && !(Placing && Placing->IsPlacing() && Placing->GetChosen() == DNIItems::CropBed))
			{
				TakeBuildable(DNIItems::CropBed);
			}
			WalkTo(TEXT("beside the green box"), B2StandBeside(Index, 260.0), 20.0, true);
			LookAt(TEXT("the cell"), [this, Index]() { return B2CellFloor(Index); }, 0.6);
			Wait(0.5);
			Once(TEXT("what the ghost says"), [this, Index]()
			{
				// Bed 2 never fitted at 22:13 and 22:34: keep what the placement said, for BUILDER.
				const UDNIPlacementComponent* Placement = Body->FindComponentByClass<UDNIPlacementComponent>();
				Report.Note(Placement ? FString::Printf(TEXT("bed %d: chosen %s, placing %d, ghost %s, note \"%s\", cell floor (%.0f, %.0f)"), Index,
					*Placement->GetChosen().ToString(), Placement->IsPlacing() ? 1 : 0,
					Placement->IsGhostValid() ? TEXT("valid") : Placement->IsGhostVisible() ? TEXT("blocked") : TEXT("not shown"),
					*Placement->GetNote().ToString(), B2CellFloor(Index).X, B2CellFloor(Index).Y) : FString(TEXT("no placement component")));
			});
			Do(TEXT("the ghost fits"), 5.0, [this]()
			{
				const UDNIPlacementComponent* Placement = Body->FindComponentByClass<UDNIPlacementComponent>();
				return Placement && Placement->IsGhostValid();
			});
			if (Index == 0)
			{
				Shot(TEXT("bed_ghost_in_green_box"));
			}
			PressKey(EKeys::LeftMouseButton);
			Do(TEXT("a bed stands on the cell"), 4.0, [this, Index]() { return B2Bed(Index) != nullptr; });
		});
	}
	Once(TEXT("count the beds"), [this]()
	{
		int32 Beds = 0;
		for (int32 Index = 0; Index < B2Cells.Num(); ++Index)
		{
			Beds += B2Bed(Index) ? 1 : 0;
		}
		Report.Check(TEXT("beds_in_the_green_box"), Beds == FMath::Min(3, B2Cells.Num()), FString::Printf(TEXT("%d beds on %d recommended cells"), Beds, B2Cells.Num()));
		Report.Value(TEXT("t_beds_placed"), Now);
	});
	PressKey(EKeys::Escape);
	Shot(TEXT("beds_placed"));
	Once(TEXT("tutorial moves on"), [this]()
	{
		const FName Step = TutorialStep(World.Get());
		Report.Value(TEXT("tutorial_step"), Step.ToString());
		Report.Check(TEXT("tutorial_past_t02_bed"), Step != FName(TEXT("t02_bed")), TEXT("tutorial step now ") + Step.ToString() + TEXT(" (expected t03_plant or later)"));
	});
}

void FDNIPlaytestRunner::B2StepPlant()
{
	Hold(DNIItems::TomatoSeed);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Once(TEXT("plant a seed"), [this, Index]()
		{
			if (!B2Bed(Index))
			{
				return;
			}
			WalkTo(TEXT("beside the bed"), B2StandBeside(Index, BesideBeds), 20.0, true);
			LookAt(TEXT("the soil"), [this, Index]() { return B2CellFloor(Index) + FVector(0.0, 0.0, ADNICropBed::SoilTop); }, 1.0);
			Wait(0.2);
			PressKey(EKeys::LeftMouseButton);
			Do(TEXT("a seed goes in"), 3.0, [this, Index]() { return B2Plant(Index) && B2Plant(Index)->IsPlanted(); });
		});
	}
	Once(TEXT("count"), [this]()
	{
		int32 Planted = 0;
		for (int32 Index = 0; Index < B2Cells.Num(); ++Index)
		{
			Planted += B2Plant(Index) && B2Plant(Index)->IsPlanted() ? 1 : 0;
		}
		Report.Check(TEXT("three_planted"), Planted >= 3, FString::Printf(TEXT("%d planted, %d seeds left"), Planted, Carried(DNIItems::TomatoSeed)));
	});
	Shot(TEXT("planted"));
	Once(TEXT("tutorial moves on"), [this]()
	{
		const FName Step = TutorialStep(World.Get());
		Report.Value(TEXT("tutorial_step"), Step.ToString());
		Report.Check(TEXT("tutorial_past_t03_plant"), Step != FName(TEXT("t03_plant")), TEXT("tutorial step now ") + Step.ToString() + TEXT(" (expected t04_water or later)"));
	});
}

void FDNIPlaytestRunner::B2StepWater()
{
	B2WaterAll();
	Once(TEXT("all wet"), [this]()
	{
		int32 Wet = 0;
		for (int32 Index = 0; Index < B2Cells.Num(); ++Index)
		{
			Wet += B2Plant(Index) && B2Plant(Index)->IsWet() ? 1 : 0;
		}
		Report.Check(TEXT("beds_watered"), Wet >= 3, FString::Printf(TEXT("%d wet"), Wet));
		Report.Value(TEXT("can_after_watering"), static_cast<double>(Body->GetWaterFraction()));
	});
	Shot(TEXT("watered"));
	// The spring: free and endless.
	WalkTo(TEXT("the spring"), FVector2D(DNIHollow::SpringPos) + FVector2D(-170.0, -60.0), 30.0, true);
	LookAt(TEXT("the spring basin"), []() { return DNIHollow::SpringPos + FVector(0.0, 0.0, 40.0); }, 2.0);
	Wait(0.3);
	Shot(TEXT("spring"));
	PressKey(EKeys::E);
	Do(TEXT("the can fills at the spring"), 6.0, [this]() { return Body->GetWaterFraction() > 0.95f; });
	Once(TEXT("full"), [this]() { Report.Check(TEXT("spring_refills_the_can"), Body->GetWaterFraction() > 0.95f, FString::Printf(TEXT("can %.2f"), Body->GetWaterFraction())); });
}

void FDNIPlaytestRunner::B2StepHandMirror()
{
	const TSharedRef<double> Started = MakeShared<double>(0.0);
	B2StandInSun();
	// OPTICS (23:1x): aim the hand mirror at the middle bed's soil, as a player aiming at the bed would.
	LookAt(TEXT("the middle bed's soil"), [this]() { return B2CellFloor(1) + FVector(0.0, 0.0, ADNICropBed::SoilTop); }, 0.6);
	Wait(1.0);
	Once(TEXT("is it lit"), [this, Started]()
	{
		*Started = Now;
		const float Light = B2Plant(1) ? B2Plant(1)->GetReceivedIntensity() : 0.f;
		const ADNICropPlant* P = B2Plant(1);
		Report.Check(TEXT("hand_mirror_lights_a_bed"), P && P->GetLightPercent() >= 99.f, FString::Printf(TEXT("middle plant gets %.3f = %.0f%% of full light"), Light, P ? P->GetLightPercent() : 0.f));
		// Not a pass/fail: the hand mirror aims at the bed you look at (critic 019), so all three in full light is a skill for the placed
		// Mirror, not a given. Record how close one hand aim gets.
		int32 Full = 0;
		FString Each;
		for (int32 Index = 0; Index < B2Cells.Num(); ++Index)
		{
			const float Pct = B2Plant(Index) ? B2Plant(Index)->GetLightPercent() : 0.f;
			Full += Pct >= 99.f ? 1 : 0;
			Each += FString::Printf(TEXT(" %.0f%%"), Pct);
		}
		Report.Value(TEXT("hand_aim_beds_in_full_light"), static_cast<double>(Full));
		Report.Note(FString::Printf(TEXT("one hand aim at the middle bed: %d of %d in full light (%s)"), Full, B2Cells.Num(), *Each.TrimStart()));
		Report.Value(TEXT("t_first_bed_lit"), Now);
	});
	Shot(TEXT("hand_mirror_lights_the_bed"));
	B2GrowAll(400.0);
	Once(TEXT("ripe"), [this, Started]()
	{
		int32 Ripe = 0;
		for (int32 Index = 0; Index < B2Cells.Num(); ++Index)
		{
			Ripe += B2Plant(Index) && B2Plant(Index)->HasRipeFruit() ? 1 : 0;
		}
		Report.Check(TEXT("all_ripe"), Ripe >= 3, FString::Printf(TEXT("%d ripe"), Ripe));
		Report.Value(TEXT("seconds_to_ripen_by_hand"), Now - *Started);
	});
	Shot(TEXT("ripe"));
}

void FDNIPlaytestRunner::B2StepHarvest()
{
	const TSharedRef<int32> Had = MakeShared<int32>(0);
	Once(TEXT("count"), [this, Had]() { *Had = Carried(DNIItems::Tomato); });
	B2PickAll();
	Once(TEXT("count again"), [this, Had]()
	{
		Report.Check(TEXT("picked"), Carried(DNIItems::Tomato) > *Had, FString::Printf(TEXT("%d -> %d tomatoes"), *Had, Carried(DNIItems::Tomato)));
		Report.Value(TEXT("t_first_harvest"), Now);
	});
	Shot(TEXT("harvested"));
}

void FDNIPlaytestRunner::B2StepSell()
{
	const TSharedRef<int32> Before = MakeShared<int32>(0);
	const TSharedRef<int32> Had = MakeShared<int32>(0);
	Hold(DNIItems::Tomato);
	WalkTo(TEXT("the sell chute"), FVector2D(DNIHollow::SellChutePos) + FVector2D(-180.0, 0.0), 25.0, true);
	LookAt(TEXT("the chute mouth"), [this]()
	{
		const AActor* Chute = FindByClass(TEXT("DNISellChute"), DNIHollow::SellChutePos);
		return Chute ? Chute->GetActorLocation() + FVector(0.0, 0.0, 80.0) : DNIHollow::SellChutePos + FVector(0.0, 0.0, 80.0);
	}, 2.0);
	Once(TEXT("count"), [this, Before, Had]()
	{
		*Before = Money();
		*Had = Carried(DNIItems::Tomato);
		Report.Check(TEXT("chute_exists"), FindByClass(TEXT("DNISellChute"), DNIHollow::SellChutePos) != nullptr, TEXT("an ADNISellChute in the level"));
	});
	Once(TEXT("what the eye hits"), [this]()
	{
		// For BUILDER (22:40): the chute gave no prompt. Name what a Visibility trace from the eye hits, as the player's focus would.
		FVector Eye;
		FRotator View;
		PC->GetPlayerViewPoint(Eye, View);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIPlaytestChuteLook), false, Body.Get());
		const bool bHit = World->LineTraceSingleByChannel(Hit, Eye, Eye + View.Vector() * 400.0, ECC_Visibility, Params);
		Report.Note(bHit ? FString::Printf(TEXT("chute look hits %s / %s at %.0f cm"), Hit.GetActor() ? *Hit.GetActor()->GetName() : TEXT("none"),
			Hit.GetComponent() ? *Hit.GetComponent()->GetName() : TEXT("none"), Hit.Distance) : FString(TEXT("chute look hits nothing within 4 m")));
	});
	Shot(TEXT("at_the_chute"));
	for (int32 Press = 0; Press < 6; ++Press)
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
	Once(TEXT("paid"), [this, Before, Had]()
	{
		const int32 Sold = *Had - Carried(DNIItems::Tomato);
		Report.Check(TEXT("chute_pays"), Sold > 0 && Money() > *Before, FString::Printf(TEXT("%d sold, money %d -> %d"), Sold, *Before, Money()));
		Report.Value(TEXT("t_first_sale"), Now);
	});
	Shot(TEXT("sold"));
	Once(TEXT("tutorial moves on"), [this]()
	{
		const FName Step = TutorialStep(World.Get());
		Report.Value(TEXT("tutorial_step"), Step.ToString());
		Report.Check(TEXT("tutorial_past_t08_sell"), Step != FName(TEXT("t08_sell")), TEXT("tutorial step now ") + Step.ToString() + TEXT(" (expected t09_buy or later)"));
	});
}

void FDNIPlaytestRunner::B2StepBuyMirror()
{
	// Beta 3 (FLOW): the lift is Village Trade: seeds and upgrades only. Mirrors are built from B and paid for on placement.
	Once(TEXT("find room in front of the lift"), [this]()
	{
		static const FVector2D Offsets[] = { {-300.0, 0.0}, {-280.0, -200.0}, {-280.0, 200.0}, {-120.0, -320.0}, {-120.0, 320.0}, {-380.0, 0.0} };
		for (const FVector2D& Offset : Offsets)
		{
			FVector2D Free;
			if (NearestFree(FVector2D(DNIHollow::LiftPos) + Offset, 60.0, Free))
			{
				WalkTo(TEXT("the lift"), Free, 30.0, true);
				return;
			}
		}
		AbortStep(TEXT("no standing room anywhere in front of the lift (DNIHollow::LiftPos)"));
	});
	LookAt(TEXT("the lift"), []() { return DNIHollow::LiftPos + FVector(0.0, 0.0, 110.0); }, 2.0);
	Wait(0.3);
	Once(TEXT("what the lift says"), [this]()
	{
		const ADNIProduceLift* Lift = Cast<ADNIProduceLift>(FindByClass(TEXT("DNIProduceLift"), DNIHollow::LiftPos));
		const FString Hint = Lift ? Lift->GetInteractHint(Body.Get(), nullptr).ToString() : FString(TEXT("no lift"));
		Report.Check(TEXT("lift_is_village_trade"), Hint.StartsWith(TEXT("Village Trade")), TEXT("hint: ") + Hint);
	});
	PressKey(EKeys::E);
	Wait(1.0);
	Shot(TEXT("village_trade"));
	PressKeyInMenu(EKeys::Escape);
	Wait(0.5);
	Once(TEXT("tutorial asks for the Mirror from B"), [this]()
	{
		const FName Step = TutorialStep(World.Get());
		Report.Value(TEXT("tutorial_step"), Step.ToString());
		Report.Check(TEXT("tutorial_at_build_mirror"), Step == FName(TEXT("t09_buy")) || Step == FName(TEXT("t10_place")), TEXT("tutorial step ") + Step.ToString());
	});
}

void FDNIPlaytestRunner::B2StepPlaceMirror()
{
	const FVector Spot = DNIHollow::CellCentre(UDNITutorial::GetSunspotCell(), 0.f);
	const TSharedRef<int32> Before = MakeShared<int32>(0);
	Once(TEXT("count"), [this, Before]() { *Before = Money(); Report.Value(TEXT("money_before_mirror"), static_cast<double>(*Before)); });
	TakeBuildable(DNIItems::Mirror);
	WalkTo(TEXT("beside the Sunspot"), FVector2D(Spot) + FVector2D(0.0, -240.0), 20.0, true);
	LookAt(TEXT("the Sunspot cell"), [Spot]() { return Spot; }, 0.6);
	Do(TEXT("the ghost fits"), 5.0, [this]()
	{
		const UDNIPlacementComponent* Placement = Body->FindComponentByClass<UDNIPlacementComponent>();
		return Placement && Placement->IsGhostValid();
	});
	Shot(TEXT("mirror_ghost"));
	PressKey(EKeys::LeftMouseButton);
	Wait(1.0);
	Once(TEXT("is it there and lit"), [this, Spot]()
	{
		ADNIMirror* Mirror = B2Mirror();
		Report.Check(TEXT("mirror_stands_in_the_sunspot"), Mirror && FVector::Dist2D(Mirror->GetActorLocation(), Spot) < 80.0,
			Mirror ? Mirror->GetActorLocation().ToCompactString() : FString(TEXT("no mirror in the world")));
		if (!Mirror)
		{
			AbortStep(TEXT("nothing to aim"));
			return;
		}
	});
	// Placing ends the build choice; Esc then would open the pause menu and freeze the world (seen 23:4x). Leave build mode only if still in it.
	Once(TEXT("leave build mode"), [this]()
	{
		const UDNIPlacementComponent* Placement = Body->FindComponentByClass<UDNIPlacementComponent>();
		if (Placement && Placement->IsPlacing())
		{
			PressKey(EKeys::Escape);
		}
	});
	Wait(2.0);	// let the solver see the new mirror
	Once(TEXT("how much light"), [this, Before]()
	{
		ADNIMirror* Mirror = B2Mirror();
		FVector In;
		float Power = 0.f;
		if (Mirror)
		{
			Optics()->GetIncoming(Mirror, nullptr, In, Power);
			Report.Value(TEXT("auto_aim_direction"), Mirror->GetBeamDirection(0));
		}
		Report.Check(TEXT("beam_hits_the_glass"), Power > 0.5f, FString::Printf(TEXT("%.2f of the beam"), Power));
		const FDNIItemDef* Def = DNIItems::Find(DNIItems::Mirror);
		Report.Check(TEXT("mirror_paid_on_placement"), Def && Money() == *Before - Def->Price, FString::Printf(TEXT("%d before, %d after, price %d"), *Before, Money(), Def ? Def->Price : -1));
		Report.Check(TEXT("not_paused"), !UGameplayStatics::IsGamePaused(World.Get()), TEXT("the game is running after placing"));
	});
	Shot(TEXT("mirror_placed"));
	Once(TEXT("tutorial moves on"), [this]()
	{
		const FName Step = TutorialStep(World.Get());
		Report.Value(TEXT("tutorial_step"), Step.ToString());
		Report.Check(TEXT("tutorial_past_t10_place"), Step != FName(TEXT("t10_place")), TEXT("tutorial step now ") + Step.ToString() + TEXT(" (expected t11_aim or later)"));
	});
}

void FDNIPlaytestRunner::B2StepAim()
{
	LookAt(TEXT("the Mirror"), [this]() { return B2Mirror() ? B2Mirror()->GetPivotLocation() : DNIHollow::SunspotCentre; }, 1.0);
	Wait(0.3);
	PressKey(EKeys::E);
	Do(TEXT("E enters aim mode"), 3.0, [this]() { return PC->IsAdjusting(); });
	Wait(1.0);
	Shot(TEXT("aim_mode_view"));
	Do(TEXT("aim at the middle bed"), 40.0, [this]()
	{
		const ADNIMirror* Mirror = B2Mirror();
		const ADNICropPlant* Target = B2Plant(1);
		if (!Mirror || !Target)
		{
			return true;
		}
		const FRotator Need = (Target->GetActorLocation() + FVector(0.0, 0.0, 20.0) - Mirror->GetPivotLocation()).Rotation();
		const FRotator Have = Mirror->GetBeamDirection(0).Rotation();
		const double Yaw = FMath::FindDeltaAngleDegrees(Have.Yaw, Need.Yaw);
		const double Pitch = FMath::FindDeltaAngleDegrees(Have.Pitch, Need.Pitch);
		// Right mouse for precision once close, as a player would.
		const bool bFine = FMath::Abs(Yaw) < 3.0 && FMath::Abs(Pitch) < 3.0;
		SetKey(EKeys::RightMouseButton, bFine);
		MoveMouse(CountsFor(Yaw, LookDegPerCount.X * (bFine ? 0.15 : 1.0), 0.3, 30.0), CountsFor(Pitch, LookDegPerCount.Y * (bFine ? 0.15 : 1.0), 0.3, 30.0));
		const bool bClose = FMath::Abs(Yaw) < 0.4 && FMath::Abs(Pitch) < 0.4;
		SettledFor = bClose ? SettledFor + Delta : 0.0;
		return SettledFor > 0.5;
	});
	Once(TEXT("let go of precision"), [this]() { SetKey(EKeys::RightMouseButton, false); });
	Once(TEXT("light on the bed"), [this]()
	{
		const float Light = B2Plant(1) ? B2Plant(1)->GetReceivedIntensity() : 0.f;
		Report.Check(TEXT("mirror_lights_the_bed"), Light > 0.1f, FString::Printf(TEXT("middle plant gets %.2f"), Light));
	});
	Shot(TEXT("aimed_at_the_bed"));
	PressKey(EKeys::E);
	Do(TEXT("E confirms and flies back"), 3.0, [this]() { return !PC->IsAdjusting(); });
	Once(TEXT("milestone"), [this]()
	{
		Report.Check(TEXT("first_aim_noted"), Farm() && Farm()->Has(DNIMilestones::FirstAim), TEXT("milestone FirstAim"));
		Report.Value(TEXT("t_mirror_aimed"), Now);
		const FName Step = TutorialStep(World.Get());
		Report.Check(TEXT("tutorial_reaches_auto"), Step == FName(TEXT("t12_auto")) || Step.IsNone(), TEXT("tutorial step ") + Step.ToString());
	});
	// The farm now grows on its own: nothing held, the lit plant still grows.
	const TSharedRef<float> Before = MakeShared<float>(0.f);
	Hold(DNIItems::TomatoSeed);
	Once(TEXT("note growth"), [this, Before]() { *Before = B2Plant(1) ? B2Plant(1)->GetGrowth() : 0.f; });
	Wait(10.0);
	Once(TEXT("grew by itself"), [this, Before]()
	{
		// A grown tomato keeps its growth at 1.00 and grows new fruit instead (seen 23:5x): then a positive rate from the Mirror's light is the proof.
		const ADNICropPlant* P = B2Plant(1);
		const float After = P ? P->GetGrowth() : 0.f;
		const float Rate = P ? P->GetGrowthRate() : 0.f;
		Report.Check(TEXT("grows_with_nobody_holding_anything"), After > *Before || (P && P->HasRipeFruit()) || (After >= 0.999f && Rate > 0.f),
			FString::Printf(TEXT("growth %.2f -> %.2f in 10 s, rate %.4f, light %.2f, fruit %d (%d ripe)"), *Before, After, Rate,
				P ? P->GetReceivedIntensity() : 0.f, P ? P->GetFruitCount() : 0, P ? P->GetRipeFruitCount() : 0));
	});
	Shot(TEXT("farm_grows_on_its_own"));
}

// ---------------------------------------------------------------- Beta 3: automation, the user's route to "paid"

void FDNIPlaytestRunner::B2TakeFromMenu(FName Item, const FString& Tab)
{
	Once(TEXT("get a ") + Item.ToString() + TEXT(" from the Build menu"), [this, Item, Tab]()
	{
		const UDNIPlacementComponent* Placement = Body->FindComponentByClass<UDNIPlacementComponent>();
		if (Placement && Placement->IsPlacing() && Placement->GetChosen() == Item)
		{
			return;
		}
		const FDNIItemDef* Def = DNIItems::Find(Item);
		if (!Def)
		{
			AbortStep(FString::Printf(TEXT("there is no item %s"), *Item.ToString()));
			return;
		}
		if (!FindText(Tab))
		{
			PressKey(EKeys::B);	// B toggles: only press it when the menu is not already up
			Wait(0.6);
		}
		Click(Tab);
		Wait(0.3);
		Click(Def->Name.ToString());
		Do(TEXT("the build menu puts it in hand"), 4.0, [this, Item]()
		{
			const UDNIPlacementComponent* P = Body->FindComponentByClass<UDNIPlacementComponent>();
			return P && P->GetChosen() == Item;
		});
	});
}

void FDNIPlaytestRunner::B2BuildAt(FName Item, const FString& Tab, const TArray<FIntPoint>& Cells, int32 Rot, const FString& Key)
{
	const TSharedRef<int32> Try = MakeShared<int32>(0);
	const TSharedRef<TFunction<void()>> Attempt = MakeShared<TFunction<void()>>();
	*Attempt = [this, Item, Tab, Cells, Rot, Key, Try, Attempt]()
	{
		if (!Cells.IsValidIndex(*Try))
		{
			AbortStep(FString::Printf(TEXT("none of %d cells would take the %s"), Cells.Num(), *Item.ToString()));
			return;
		}
		const FIntPoint Cell = Cells[*Try];
		const FVector Floor = B2Floor(Cell);
		B2TakeFromMenu(Item, Tab);
		Once(TEXT("stand near the cell"), [this, Floor]()
		{
			static const FVector2D Offsets[] = { { 0.0, -320.0 }, { -320.0, 0.0 }, { 320.0, 0.0 }, { 0.0, 320.0 }, { -260.0, -260.0 }, { 260.0, -260.0 }, { -260.0, 260.0 }, { 260.0, 260.0 } };
			for (const FVector2D& Offset : Offsets)
			{
				FVector2D Free;
				if (NearestFree(FVector2D(Floor) + Offset, 60.0, Free))
				{
					WalkTo(TEXT("near the cell"), Free, 30.0, false);	// close enough is fine: the ghost check below decides
					return;
				}
			}
			AbortStep(TEXT("nowhere to stand near the cell"));
		});
		LookAt(TEXT("the cell"), [Floor]() { return Floor; }, 0.6);
		Wait(0.5);
		Once(TEXT("turn the ghost"), [this, Rot]()
		{
			const UDNIPlacementComponent* Placement = Body->FindComponentByClass<UDNIPlacementComponent>();
			const int32 Have = Placement ? Placement->GetPlacement().Rot : 0;
			const int32 Presses = Rot < 0 ? 0 : ((Rot - Have) % 4 + 4) % 4;
			for (int32 i = 0; i < Presses; ++i)
			{
				PressKey(EKeys::R);
				Wait(0.2);
			}
		});
		Wait(0.3);
		Once(TEXT("does it fit"), [this, Item, Cell, Key, Try, Attempt]()
		{
			const UDNIPlacementComponent* Placement = Body->FindComponentByClass<UDNIPlacementComponent>();
			if (!Placement || !Placement->IsGhostValid())
			{
				Report.Note(FString::Printf(TEXT("%s will not go on (%d,%d): %s"), *Item.ToString(), Cell.X, Cell.Y, Placement ? *Placement->GetNote().ToString() : TEXT("no placement")));
				++*Try;
				(*Attempt)();
				return;
			}
			const FIntVector Anchor = Placement->GetPlacement().Anchor;
			Shot(TEXT("ghost_") + Key);
			PressKey(EKeys::LeftMouseButton);
			Wait(0.8);
			Once(TEXT("placed"), [this, Item, Anchor, Key]()
			{
				const UDNIGridSubsystem* Grid = UDNIGridSubsystem::Get(World.Get());
				const bool bThere = Grid && Grid->GetAt(Anchor) != nullptr;
				Report.Check(TEXT("placed_") + Key, bThere, FString::Printf(TEXT("%s at anchor (%d,%d)"), *Item.ToString(), Anchor.X, Anchor.Y));
				B2Built.Add(Key, FIntPoint(Anchor.X, Anchor.Y));
				Report.Value(TEXT("t_placed_") + Key, Now);
				const UDNIPlacementComponent* P = Body->FindComponentByClass<UDNIPlacementComponent>();
				if (P && P->IsPlacing())
				{
					PressKey(EKeys::Escape);
				}
			});
		});
	};
	Once(TEXT("build ") + Key, [Attempt]() { (*Attempt)(); });
}

void FDNIPlaytestRunner::B2DragBelt(const FIntPoint& A, const FIntPoint& B)
{
	const FVector From = B2Floor(A);
	const FVector To = B2Floor(B);
	B2TakeFromMenu(DNIItems::Conveyor, TEXT("Belts"));
	Once(TEXT("stand where both ends show"), [this, From, To]()
	{
		const FVector2D Mid = (FVector2D(From) + FVector2D(To)) * 0.5;
		const FVector2D Along = (FVector2D(To) - FVector2D(From)).GetSafeNormal();
		const FVector2D Side(-Along.Y, Along.X);
		for (const double Away : { 320.0, -320.0, 450.0, -450.0 })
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
	LookAt(TEXT("the last belt cell"), [To]() { return To; }, 0.5);
	Wait(0.4);
	Shot(TEXT("belt_drag"));
	Once(TEXT("let go"), [this]() { SetKey(EKeys::LeftMouseButton, false); });
	Wait(0.8);
	Once(TEXT("count the belts"), [this, A, B]()
	{
		const UDNIGridSubsystem* Grid = UDNIGridSubsystem::Get(World.Get());
		int32 Laid = 0, Wanted = 0;
		const FIntPoint Step(FMath::Sign(B.X - A.X), FMath::Sign(B.Y - A.Y));
		for (FIntPoint C = A;; C += Step)
		{
			++Wanted;
			// VALLEY: a ramp climbs, so the cell may be filled one level up.
			Laid += Grid && (Grid->GetAt(FIntVector(C.X, C.Y, 0)) || (bValley && (Grid->GetAt(FIntVector(C.X, C.Y, 1)) || Grid->GetAt(FIntVector(C.X, C.Y, 2))))) ? 1 : 0;
			if (C == B || Wanted > 40)
			{
				break;
			}
		}
		Report.Check(FString::Printf(TEXT("belt_%d_%d_to_%d_%d"), A.X, A.Y, B.X, B.Y), Laid == Wanted, FString::Printf(TEXT("%d of %d cells have a belt"), Laid, Wanted));
		const UDNIPlacementComponent* P = Body->FindComponentByClass<UDNIPlacementComponent>();
		if (P && P->IsPlacing())
		{
			PressKey(EKeys::Escape);
		}
	});
}

void FDNIPlaytestRunner::B2StepFastForward()
{
	Once(TEXT("fast-forward"), [this]()
	{
		// Honest note: a person earns these over about ten minutes of orders. The run skips that so it can prove the machines.
		B2AutoStart = Now;
		PC->ConsoleCommand(TEXT("dni.Story Rep 24"), true);
		PC->ConsoleCommand(TEXT("dni.Story Money 400"), true);
		Report.Note(TEXT("FAST-FORWARD: console gave 24 reputation (level 3: generator, harvester, pylon) and 400 coins. Not earned by play in this run."));
	});
	Wait(0.6);
	Once(TEXT("level"), [this]()
	{
		const UDNIStorySubsystem* Story = UDNIStorySubsystem::Get(World.Get());
		Report.Check(TEXT("fast_forward_rep3"), Story && Story->GetReputationLevel() >= 3, FString::Printf(TEXT("level %d, money %d"), Story ? Story->GetReputationLevel() : 0, Money()));
	});
}

void FDNIPlaytestRunner::B2StepSplitter()
{
	// Upstream of the Mirror, in the Perfect Mirror's beam: half passes on to the Mirror (and the beds), half can be turned.
	const FIntPoint M = UDNITutorial::GetSunspotCell();
	B2BuildAt(DNIItems::Splitter, TEXT("Light"), { FIntPoint(M.X - 1, M.Y), FIntPoint(M.X - 2, M.Y), FIntPoint(M.X - 1, M.Y + 1), FIntPoint(M.X - 1, M.Y - 1) }, -1, TEXT("splitter"));
	Wait(2.0);
	Once(TEXT("light through the splitter"), [this]()
	{
		const ADNIBeamSplitter* Splitter = Cast<ADNIBeamSplitter>(FindByClass(TEXT("DNIBeamSplitter"), DNIHollow::SunspotCentre));
		FVector In;
		float Power = 0.f;
		if (Splitter)
		{
			Optics()->GetIncoming(Splitter, nullptr, In, Power);
		}
		Report.Check(TEXT("splitter_catches_the_beam"), Power > 0.4f, FString::Printf(TEXT("%.2f of the beam on the splitter"), Power));
		float MirrorPower = 0.f;
		if (ADNIMirror* Mirror = B2Mirror())
		{
			Optics()->GetIncoming(Mirror, nullptr, In, MirrorPower);
		}
		const ADNICropPlant* P = B2Plant(1);
		Report.Check(TEXT("beds_still_lit_after_the_split"), P && P->GetLightPercent() >= 99.f,
			FString::Printf(TEXT("Mirror gets %.2f; middle plant %.3f = %.0f%%"), MirrorPower, P ? P->GetReceivedIntensity() : 0.f, P ? P->GetLightPercent() : 0.f));
	});
	Shot(TEXT("splitter_placed"));
}

void FDNIPlaytestRunner::B2StepGenerator()
{
	// Against the +Y wall beside the splitter, so its turned beam only has to go sideways and a little down.
	const FIntPoint M = UDNITutorial::GetSunspotCell();
	B2BuildAt(DNIItems::SolarGenerator, TEXT("Power"), { FIntPoint(M.X - 1, M.Y + 1), FIntPoint(M.X, M.Y + 1), FIntPoint(M.X - 2, M.Y + 1), FIntPoint(M.X + 1, M.Y + 1),
		FIntPoint(M.X - 1, M.Y + 2), FIntPoint(M.X + 2, M.Y + 1), FIntPoint(M.X - 1, M.Y - 2), FIntPoint(M.X, M.Y - 2) }, 0, TEXT("generator"));
	Shot(TEXT("generator_placed"));
}

void FDNIPlaytestRunner::B2StepAimSplitter()
{
	const auto Splitter = [this]() { return Cast<ADNIBeamSplitter>(FindByClass(TEXT("DNIBeamSplitter"), DNIHollow::SunspotCentre)); };
	const auto Generator = [this]() { return Cast<ADNISolarGenerator>(FindByClass(TEXT("DNISolarGenerator"), DNIHollow::SunspotCentre)); };
	Once(TEXT("both there"), [this, Splitter, Generator]()
	{
		if (!Splitter() || !Generator())
		{
			AbortStep(TEXT("need a splitter and a generator"));
		}
	});
	Once(TEXT("stand by the splitter"), [this, Splitter]()
	{
		const FVector At = Splitter() ? Splitter()->GetActorLocation() : DNIHollow::SunspotCentre;
		for (const FVector2D& Offset : { FVector2D(0.0, -260.0), FVector2D(260.0, -200.0), FVector2D(-200.0, -260.0) })
		{
			FVector2D Free;
			if (NearestFree(FVector2D(At) + Offset, 60.0, Free))
			{
				WalkTo(TEXT("the splitter"), Free, 30.0, true);
				return;
			}
		}
	});
	LookAt(TEXT("the splitter"), [Splitter]() { return Splitter() ? Splitter()->GetHeadLocation(ADNIBeamSplitter::PassHead) : DNIHollow::SunspotCentre; }, 1.0);
	Wait(0.3);
	PressKey(EKeys::E);
	Do(TEXT("E enters aim mode"), 3.0, [this]() { return PC->IsAdjusting(); });
	Wait(1.0);
	Shot(TEXT("splitter_aim_view"));
	const TSharedRef<double> Best = MakeShared<double>(180.0);
	const TSharedRef<double> Began = MakeShared<double>(-1.0);
	Do(TEXT("turn the split-off beam towards the generator's panel"), 40.0, [this, Splitter, Generator, Best, Began]()
	{
		if (*Began < 0.0)
		{
			*Began = Now;
		}
		if (Now - *Began > 12.0)
		{
			SetKey(EKeys::RightMouseButton, false);
			return true;	// close enough by hand: Q below snaps it onto the panel, as a person would
		}
		const ADNIBeamSplitter* S = Splitter();
		const ADNISolarGenerator* G = Generator();
		if (!S || !G)
		{
			return true;
		}
		const FVector From = S->GetHeadLocation(ADNIBeamSplitter::TurnHead);
		const FRotator Need = (G->GetPanelAt() - From).Rotation();
		const FRotator Have = S->GetBeamDirection(ADNIBeamSplitter::TurnHead).Rotation();
		const double Yaw = FMath::FindDeltaAngleDegrees(Have.Yaw, Need.Yaw);
		const double Pitch = FMath::FindDeltaAngleDegrees(Have.Pitch, Need.Pitch);
		*Best = FMath::Min(*Best, FMath::Abs(Yaw) + FMath::Abs(Pitch));
		const bool bFine = FMath::Abs(Yaw) < 3.0 && FMath::Abs(Pitch) < 3.0;
		SetKey(EKeys::RightMouseButton, bFine);
		MoveMouse(CountsFor(Yaw, LookDegPerCount.X * (bFine ? 0.15 : 1.0), 0.3, 30.0), CountsFor(Pitch, LookDegPerCount.Y * (bFine ? 0.15 : 1.0), 0.3, 30.0));
		// The turned beam is held square to the incoming light, so it may never point exactly at the panel: stop once the panel is lit.
		const bool bLit = G->GetLight() > 0.15f;
		SettledFor = (bLit || (FMath::Abs(Yaw) < 0.5 && FMath::Abs(Pitch) < 0.5)) ? SettledFor + Delta : 0.0;
		return SettledFor > 1.0;
	});
	Once(TEXT("let go of precision"), [this, Best]() { SetKey(EKeys::RightMouseButton, false); Report.Value(TEXT("splitter_aim_best_error_deg"), *Best); });
	Once(TEXT("Q snaps onto the panel if it is not lit yet"), [this, Generator]()
	{
		const ADNISolarGenerator* G = Generator();
		Report.Value(TEXT("generator_light_by_hand"), G ? G->GetLight() : 0.0);
		if (G && G->GetLight() < 0.15f)
		{
			PressKey(EKeys::Q);
			Report.Note(TEXT("pressed Q (snap) in aim mode to put the turned beam on the panel"));
		}
	});
	Wait(2.0);
	Shot(TEXT("splitter_aimed_at_generator"));
	PressKey(EKeys::E);
	Do(TEXT("E confirms and flies back"), 3.0, [this]() { return !PC->IsAdjusting(); });
	Wait(3.0);
	Once(TEXT("power"), [this, Generator]()
	{
		const ADNISolarGenerator* G = Generator();
		Report.Check(TEXT("generator_makes_power"), G && G->GetWatts() > 1.f, FString::Printf(TEXT("light %.2f, %.1f W"), G ? G->GetLight() : 0.f, G ? G->GetWatts() : 0.f));
		Report.Value(TEXT("t_generator_powered"), Now);
		const ADNICropPlant* P = B2Plant(1);
		Report.Check(TEXT("beds_still_lit_after_aiming_the_split"), P && P->GetLightPercent() >= 99.f, FString::Printf(TEXT("middle plant %.0f%%"), P ? P->GetLightPercent() : 0.f));
	});
}

void FDNIPlaytestRunner::B2StepHarvester()
{
	// Beside the middle bed, facing +X: its 8 neighbours hold all three tutorial beds, and its output cell is free floor.
	const FIntPoint Mid = B2Cells.IsValidIndex(1) ? B2Cells[1] : FIntPoint(12, 15);
	const TSharedRef<int32> RipeBefore = MakeShared<int32>(0);
	Once(TEXT("note"), [this, RipeBefore]() { *RipeBefore = Farm() ? Farm()->GetCounter(TEXT("Ripe.Tomato")) : 0; Report.Value(TEXT("ripe_tomatoes_before_harvester"), static_cast<double>(*RipeBefore)); });
	B2BuildAt(DNIItems::Harvester, TEXT("Power"), { FIntPoint(Mid.X + 1, Mid.Y), FIntPoint(Mid.X + 1, Mid.Y - 1), FIntPoint(Mid.X + 1, Mid.Y + 1) }, 0, TEXT("harvester"));
	Once(TEXT("pylon between"), [this]()
	{
		const FIntPoint* H = B2Built.Find(TEXT("harvester"));
		const FIntPoint* G = B2Built.Find(TEXT("generator"));
		if (!H || !G)
		{
			AbortStep(TEXT("no harvester or generator to link"));
			return;
		}
		// The generator links to things within 3 cells, a pylon reaches 8: so the pylon goes within 3 of the generator, towards the
		// harvester, off the belt and the harvester's output cell.
		const int32 Toward = H->Y < G->Y ? -1 : 1;
		TArray<FIntPoint> Cells;
		for (const int32 Along : { 3, 2 })
		{
			for (const int32 Side : { 1, 2, 0, -1 })
			{
				Cells.Add(FIntPoint(G->X + Side, G->Y + Toward * Along));
			}
		}
		B2BuildAt(DNIItems::PowerPylon, TEXT("Power"), Cells, -1, TEXT("pylon"));
	});
	Wait(2.0);
	Once(TEXT("linked"), [this]()
	{
		Report.Check(TEXT("first_power"), Farm() && Farm()->Has(DNIMilestones::FirstPower), TEXT("milestone FirstPower"));
	});
	Shot(TEXT("harvester_and_pylon"));
}

void FDNIPlaytestRunner::B2StepBelts()
{
	Once(TEXT("lay the belt"), [this]()
	{
		const FIntPoint* H = B2Built.Find(TEXT("harvester"));
		if (!H)
		{
			AbortStep(TEXT("no harvester"));
			return;
		}
		// Out of the harvester's face (+X), down to the chute's row, then +X into the chute's mouth.
		const FIntPoint Out(H->X + 1, H->Y);
		const FIntPoint End = DNIHollow::SellChuteCell;
		if (Out.Y > End.Y + 1)
		{
			B2DragBelt(Out, FIntPoint(Out.X, End.Y + 1));
		}
		B2DragBelt(FIntPoint(Out.X, End.Y), End);
	});
	Shot(TEXT("belt_to_the_chute"));
	Once(TEXT("belt done"), [this]() { Report.Value(TEXT("t_belt_laid"), Now); });
}

void FDNIPlaytestRunner::B2StepPaidByBelt()
{
	const TSharedRef<int32> Before = MakeShared<int32>(0);
	const TSharedRef<int32> SoldBefore = MakeShared<int32>(0);
	const TSharedRef<double> Start = MakeShared<double>(0.0);
	Once(TEXT("note"), [this, Before, SoldBefore, Start]()
	{
		if (!Farm() || !Farm()->Has(DNIMilestones::FirstPower) || !B2Built.Contains(TEXT("harvester")))
		{
			AbortStep(TEXT("no powered harvester, so nothing can be picked: not waiting"));
			return;
		}
		*Before = Money();
		*SoldBefore = Farm() ? Farm()->GetCounter(TEXT("SoldByBelt.Tomato")) : 0;
		*Start = Now;
	});
	// Stand back and watch, nothing in hand: the machines do it.
	Hold(DNIItems::WateringCan);
	Once(TEXT("watch from beside the chute"), [this]()
	{
		FVector2D Free;
		if (NearestFree(FVector2D(DNIHollow::CellCentre(DNIHollow::SellChuteCell, 0.f)) + FVector2D(-200.0, 250.0), 120.0, Free))
		{
			WalkTo(TEXT("beside the belt"), Free, 40.0, false);
		}
	});
	LookAt(TEXT("the belt line"), []() { return DNIHollow::CellCentre(DNIHollow::SellChuteCell, 0.f) + FVector(-400.0, 0.0, 40.0); }, 2.0);
	const TSharedRef<bool> Picked = MakeShared<bool>(false);
	Do(TEXT("harvester picks, belt carries, chute pays"), 330.0, [this, SoldBefore, Picked, Start]()
	{
		if (!*Picked && Farm() && Farm()->Has(DNIMilestones::FirstAutoHarvest))
		{
			*Picked = true;
			Report.Value(TEXT("t_first_auto_harvest"), Now);
			Report.Value(TEXT("seconds_to_first_auto_harvest"), Now - *Start);
		}
		return Farm() && Farm()->GetCounter(TEXT("SoldByBelt.Tomato")) > *SoldBefore;
	});
	Shot(TEXT("paid_by_belt"));
	Once(TEXT("paid"), [this, Before, SoldBefore, Start]()
	{
		const int32 Sold = Farm() ? Farm()->GetCounter(TEXT("SoldByBelt.Tomato")) - *SoldBefore : 0;
		Report.Check(TEXT("paid_by_the_belt"), Sold > 0 && Money() > *Before, FString::Printf(TEXT("%d sold by belt, money %d -> %d, %.0f s after the belt was laid"), Sold, *Before, Money(), Now - *Start));
		Report.Value(TEXT("t_first_belt_sale"), Now);
		Report.Value(TEXT("seconds_auto_route_total"), Now - B2AutoStart);
	});
}

#endif
