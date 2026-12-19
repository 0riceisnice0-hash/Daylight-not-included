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
#include "Factory/DNIPlacementComponent.h"
#include "Factory/DNIProduceLift.h"
#include "Kismet/GameplayStatics.h"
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
	Add(TEXT("start at the foot of the slope, the Perfect Mirror in view"), 40.0, &FDNIPlaytestRunner::B2StepStart);
	Add(TEXT("place crop beds in the green box"), 120.0, &FDNIPlaytestRunner::B2StepBeds);
	Add(TEXT("plant the seeds"), 90.0, &FDNIPlaytestRunner::B2StepPlant);
	Add(TEXT("water the beds, refill at the spring"), 120.0, &FDNIPlaytestRunner::B2StepWater);
	Add(TEXT("light the beds with the hand mirror until ripe"), 480.0, &FDNIPlaytestRunner::B2StepHandMirror);
	Add(TEXT("pick the ripe crops"), 120.0, &FDNIPlaytestRunner::B2StepHarvest);
	Add(TEXT("sell at the chute"), 90.0, &FDNIPlaytestRunner::B2StepSell);
	Add(TEXT("buy the Mirror at the lift"), 120.0, &FDNIPlaytestRunner::B2StepBuyMirror);
	Add(TEXT("place the Mirror in the Sunspot"), 90.0, &FDNIPlaytestRunner::B2StepPlaceMirror);
	Add(TEXT("aim mode: aim the Mirror at the beds"), 120.0, &FDNIPlaytestRunner::B2StepAim);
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
	return B2Cells.IsValidIndex(Index) && World.IsValid() ? ADNICropBed::FindAt(World.Get(), FIntVector(B2Cells[Index].X, B2Cells[Index].Y, 0)) : nullptr;
}

ADNICropPlant* FDNIPlaytestRunner::B2Plant(int32 Index) const
{
	const ADNICropBed* TheBed = B2Bed(Index);
	return TheBed ? TheBed->GetPlant(0) : nullptr;
}

FVector FDNIPlaytestRunner::B2CellFloor(int32 Index) const
{
	return B2Cells.IsValidIndex(Index) ? DNIHollow::CellCentre(B2Cells[Index], 0.f) : FVector::ZeroVector;
}

FVector2D FDNIPlaytestRunner::B2StandBeside(int32 Index, double Distance) const
{
	const FVector2D Cell(B2CellFloor(Index));
	const FVector2D Row = B2Cells.Num() > 1 ? FVector2D(B2Cells.Last() - B2Cells[0]).GetSafeNormal() : FVector2D(1.0, 0.0);
	FVector2D Side(-Row.Y, Row.X);
	if (FVector2D::DotProduct(Side, FVector2D(DNIHollow::PlayerStart) - Cell) < 0.0)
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
			&& (!Best || FVector::Dist2D(It->GetActorLocation(), DNIHollow::SunspotCentre) < FVector::Dist2D(Best->GetActorLocation(), DNIHollow::SunspotCentre)))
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
		PressKey(EKeys::B);
		Wait(0.6);
		Shot(TEXT("build_menu"));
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
			if (!P || !P->IsPlanted() || P->IsWet())
			{
				return;
			}
			if (Body->GetWaterFraction() < 0.1f)
			{
				WalkTo(TEXT("the spring"), FVector2D(DNIHollow::SpringPos) + FVector2D(-170.0, -60.0), 30.0, true);
				LookAt(TEXT("the spring basin"), []() { return DNIHollow::SpringPos + FVector(0.0, 0.0, 40.0); }, 2.0);
				Wait(0.3);
				PressKey(EKeys::E);
				Do(TEXT("the can fills at the spring"), 6.0, [this]() { return Body->GetWaterFraction() > 0.95f; });
			}
			WalkTo(TEXT("beside the bed"), B2StandBeside(Index, BesideBeds), 20.0, true);
			LookAt(TEXT("the soil"), [this, Index]() { return B2CellFloor(Index) + FVector(0.0, 0.0, ADNICropBed::SoilTop); }, 1.5);
			Wait(0.2);
			PressKey(EKeys::LeftMouseButton);
			Do(TEXT("the soil gets wet"), 4.0, [this, Index]() { return B2Plant(Index) && B2Plant(Index)->IsWet(); });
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
		const FVector Axis = DNIHollow::SunspotCentre - DNIHollow::SunDirection * (HandHeight / -DNIHollow::SunDirection.Z);
		const FVector2D ToBeds = (FVector2D(B2CellFloor(B2Cells.Num() / 2)) - FVector2D(Axis)).GetSafeNormal();
		const FVector2D Side(-ToBeds.Y, ToBeds.X);
		static const FVector2D Shifts[] = { { 0, 0 }, { -20, 0 }, { 20, 0 }, { 0, 20 }, { 0, -20 }, { -40, 0 }, { 40, 0 }, { 0, 40 }, { 0, -40 }, { -60, 0 } };
		// Beta 3: first try the green box the tutorial shows (UDNITutorial::GetHandSpot), as a player would.
		const FVector2D Guide = FVector2D(UDNITutorial::GetHandSpot(World.Get()));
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
			if (Caught > 0.3)
			{
				B2MirrorStand = Spot;
				Report.Value(TEXT("beam_on_hand_mirror"), Caught);
				Report.Value(TEXT("standing_places_tried"), static_cast<double>(*Try + 1));
				Report.Check(TEXT("green_box_puts_the_glass_in_the_sun"), *Try == 0, FString::Printf(TEXT("caught %.2f on try %d (1 = standing in the tutorial's green box)"), Caught, *Try + 1));
			}
			else if (++*Try < UE_ARRAY_COUNT(Shifts))
			{
				(*Attempt)();
			}
			else
			{
				AbortStep(FString::Printf(TEXT("nowhere near the Sunspot did the hand mirror catch more than %.2f of the beam"), *Best));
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
		Report.Check(TEXT("starts_at_the_foot_of_the_slope"), FVector::Dist2D(Feet(), DNIHollow::PlayerStart) < 150.0,
			FString::Printf(TEXT("%.0f cm from DNIHollow::PlayerStart"), FVector::Dist2D(Feet(), DNIHollow::PlayerStart)));
		FVector Eye;
		FRotator View;
		PC->GetPlayerViewPoint(Eye, View);
		Report.Value(TEXT("start_view"), FVector(View.Pitch, View.Yaw, 0.0));
		Report.Check(TEXT("starts_facing_up_the_slope"), FMath::Abs(FMath::FindDeltaAngleDegrees(View.Yaw, DNIHollow::PlayerStartYaw)) < 30.0 && View.Pitch > 5.0,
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
	LookAt(TEXT("the Perfect Mirror"), []() { return DNIHollow::PerfectMirror; }, 0.5);
	Wait(0.5);
	Shot(TEXT("perfect_mirror_from_the_start"));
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
		int32 Full = 0;
		for (int32 Index = 0; Index < B2Cells.Num(); ++Index)
		{
			Full += B2Plant(Index) && B2Plant(Index)->GetLightPercent() >= 99.f ? 1 : 0;
		}
		Report.Check(TEXT("one_aim_lights_all_three"), Full >= 3, FString::Printf(TEXT("%d of %d beds in full light from one aim at the middle bed"), Full, B2Cells.Num()));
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
	const TSharedRef<int32> Before = MakeShared<int32>(0);
	Once(TEXT("count"), [this, Before]() { *Before = Money(); });
	Once(TEXT("find room in front of the lift"), [this]()
	{
		// (-300, 0) had no standing room at 22:13; try round the car, nearest first, all within reach (260) of its front.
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
		// Say what the walking grid saw there (height of the ground found, free after the connected-to-player pass).
		FString Seen;
		for (const FVector2D& Offset : Offsets)
		{
			FIntPoint C;
			const FVector2D At = FVector2D(DNIHollow::LiftPos) + Offset;
			if (CellOf(At, C))
			{
				const int32 i = C.Y * GridSize.X + C.X;
				Seen += FString::Printf(TEXT(" (%.0f,%.0f): z %.0f free %d;"), At.X, At.Y, GridHeight[i], GridFree[i]);
			}
		}
		AbortStep(TEXT("no standing room anywhere in front of the lift (DNIHollow::LiftPos):") + Seen);
	});
	LookAt(TEXT("the lift"), []() { return DNIHollow::LiftPos + FVector(0.0, 0.0, 110.0); }, 2.0);
	Wait(0.3);
	PressKey(EKeys::E);
	Wait(1.0);
	Shot(TEXT("shop"));
	// The Mirror row's own Buy button (UI tags it Buy.<item>). A bare "Buy" is the first row's: tomato seeds (seen 23:0x).
	Click(TEXT("#Buy.") + DNIItems::Mirror.ToString());
	Wait(0.5);
	Once(TEXT("paid"), [this, Before]()
	{
		const FDNIItemDef* Mirror = DNIItems::Find(DNIItems::Mirror);
		const int32 Price = Mirror ? Mirror->Price : -1;
		Report.Check(TEXT("paid_the_price"), Money() == *Before - Price, FString::Printf(TEXT("%d before, %d after, price %d"), *Before, Money(), Price));
	});
	PressKeyInMenu(EKeys::Escape);
	// Stock arrives by the lift. E before the cage is back opens the shop again (seen 23:1x), so wait for "Take the delivery" first.
	Do(TEXT("the cage brings the delivery down"), 90.0, [this]()
	{
		if (Carried(DNIItems::Mirror) > 0)
		{
			return true;
		}
		const ADNIProduceLift* Lift = Cast<ADNIProduceLift>(FindByClass(TEXT("DNIProduceLift"), DNIHollow::LiftPos));
		return Lift && Lift->GetPhase() == EDNILiftPhase::Waiting && Lift->GetInteractHint(Body.Get(), nullptr).ToString() == TEXT("Take the delivery");
	});
	Once(TEXT("take it"), [this]()
	{
		if (Carried(DNIItems::Mirror) == 0)
		{
			LookAt(TEXT("the cage"), []() { return DNIHollow::LiftPos + FVector(0.0, 0.0, 110.0); }, 2.0);
			PressKey(EKeys::E);
		}
	});
	Do(TEXT("the Mirror is in the bag"), 10.0, [this]() { return Carried(DNIItems::Mirror) > 0; });
	Shot(TEXT("mirror_bought"));
	Once(TEXT("tutorial moves on"), [this]()
	{
		const FName Step = TutorialStep(World.Get());
		Report.Value(TEXT("tutorial_step"), Step.ToString());
		Report.Check(TEXT("tutorial_past_t09_buy"), Step != FName(TEXT("t09_buy")), TEXT("tutorial step now ") + Step.ToString() + TEXT(" (expected t10_place or later)"));
	});
}

void FDNIPlaytestRunner::B2StepPlaceMirror()
{
	const FVector Spot = DNIHollow::CellCentre(UDNITutorial::GetSunspotCell(), 0.f);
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
	Once(TEXT("how much light"), [this]()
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

#endif
