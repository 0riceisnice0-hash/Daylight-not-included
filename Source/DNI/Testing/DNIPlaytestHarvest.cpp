// How a clumsy first harvest goes, with real keys and mouse: -DNIPlaytest -DNIHarvest=1 (a slow learner) or =2 (measurements).
#include "Testing/DNIPlaytestRunner.h"

#if !UE_BUILD_SHIPPING

#include "Core/DNIGame.h"
#include "Crops/DNICropBed.h"
#include "Crops/DNICropPlant.h"
#include "Player/DNICharacter.h"
#include "Player/DNIPlayerController.h"

namespace
{
	/** A point beside the plant as the player sees it. */
	FVector Beside(const FVector& Centre, const FVector& Eye, double Side, double Up)
	{
		const FVector Right = FVector::CrossProduct(FVector::UpVector, (Centre - Eye).GetSafeNormal2D());
		return Centre + Right * Side + FVector(0.0, 0.0, Up);
	}
}

void FDNIPlaytestRunner::DeclareHarvestSteps(int32 Which, TFunctionRef<void(const TCHAR*, double, void (FDNIPlaytestRunner::*)())> Add)
{
	Add(TEXT("main menu, new game"), 60.0, &FDNIPlaytestRunner::StepNewGame);
	Add(TEXT("plant three seeds"), 90.0, &FDNIPlaytestRunner::StepPlant);
	if (Which == 1)
	{
		Add(TEXT("a slow learner's first harvest"), 420.0, &FDNIPlaytestRunner::StepLearner);
		Add(TEXT("sell it"), 120.0, &FDNIPlaytestRunner::StepLearnerSells);
		return;
	}
	Add(TEXT("dry, watered, turned away: what the game says"), 180.0, &FDNIPlaytestRunner::StepNotes);
	Add(TEXT("how much a sloppy aim gives"), 180.0, &FDNIPlaytestRunner::StepSloppyAim);
	Add(TEXT("still wet after five minutes"), 420.0, &FDNIPlaytestRunner::StepStaysWet);
}

void FDNIPlaytestRunner::ClickWater(int32 Spot, double Press)
{
	const TSharedRef<float> Was = MakeShared<float>(0.f);
	Hold(DNIItems::WateringCan);
	WalkTo(TEXT("the bed"), FVector2D(Bed->GetActorLocation()) + FVector2D(-110.0, Plant(Spot)->GetActorLocation().Y - Bed->GetActorLocation().Y), 18.0, true);
	LookAt(TEXT("the plant"), [this, Spot]() { return Plant(Spot)->GetActorLocation(); }, 2.0);
	Once(TEXT("press"), [this, Spot, Was]() { *Was = Plant(Spot)->GetMoisture(); SetKey(EKeys::LeftMouseButton, true); });
	Wait(Press);
	Once(TEXT("let go"), [this]() { SetKey(EKeys::LeftMouseButton, false); });
	Wait(2.0);
	Once(TEXT("how wet"), [this, Spot, Press, Was]()
	{
		Report.Check(FString::Printf(TEXT("press_of_%.1f_s_soaks_spot_%d"), Press, Spot), Plant(Spot)->GetMoisture() >= 0.9f,
			FString::Printf(TEXT("soil %.2f -> %.2f two seconds later, can %.2f"), *Was, Plant(Spot)->GetMoisture(), Body->GetWaterFraction()));
	});
}

void FDNIPlaytestRunner::StepLearner()
{
	LearnerStart = Now;      // the seeds are in; the run up to here is in step 2's time
	for (const int32 Spot : { 1, 2, 3 })
	{
		ClickWater(Spot, 0.1);
	}
	StandInShaft();
	const TSharedRef<int32> Rounds = MakeShared<int32>(0);
	const TSharedRef<bool> Dried = MakeShared<bool>(false);
	const TSharedRef<double> First = MakeShared<double>(-1.0);
	const TSharedRef<TFunction<void()>> Round = MakeShared<TFunction<void()>>();
	*Round = [this, Round, Rounds, Dried, First]()
	{
		int32 Target = INDEX_NONE;
		for (const int32 Spot : Planted())
		{
			*Dried |= !Plant(Spot)->IsWet();
			Target = Target == INDEX_NONE && !Plant(Spot)->IsRipe() ? Spot : Target;
		}
		if (Target == INDEX_NONE || ++*Rounds > 12)
		{
			return;
		}
		// Ten seconds with the patch wandering 20 to 30 cm off, then ten seconds of looking around.
		Do(TEXT("light it carelessly"), 15.0, [this, Target, First]()
		{
			FVector Eye;
			FRotator View;
			PC->GetPlayerViewPoint(Eye, View);
			const double Off = (FMath::Fmod(Now, 6.0) < 3.0 ? 1.0 : -1.0) * (25.0 + 5.0 * FMath::Sin(Now * 2.0));
			SteerView((Beside(PlantCentre(Target), Eye, Off, 0.0) - Eye).Rotation(), 0.5, 90.0);
			if (*First < 0.0 && Plant(Target)->IsRipe()) { *First = Now; }
			return Plant(Target)->IsRipe() || Now - ActiveStart > 10.0;
		});
		LookTo(TEXT("around"), FRotator(5.0, 120.0, 0.0), 3.0);
		Wait(9.0);
		Once(TEXT("note it"), [this]() { Report.Note(FString::Printf(TEXT("%.0f s: "), Now - LearnerStart) + Growth()); });
		Once(TEXT("again"), [Round]() { (*Round)(); });
	};
	Once(TEXT("start lighting"), [Round]() { (*Round)(); });
	Once(TEXT("how long it took"), [this, Rounds, Dried, First]()
	{
		const bool bAll = !Planted().ContainsByPredicate([this](int32 Spot) { return !Plant(Spot)->IsRipe(); });
		Report.Check(TEXT("first_ripe_within_90_s"), *First > 0.0 && *First - LearnerStart <= 90.0, FString::Printf(TEXT("%.0f s after planting"), *First - LearnerStart));
		Report.Check(TEXT("all_three_ripe"), bAll, FString::Printf(TEXT("%.0f s after planting, %d turns of light; "), Now - LearnerStart, *Rounds) + Growth());
		Report.Check(TEXT("none_went_dry"), !*Dried, Growth());
	});
	Shot(TEXT("learner_ripe"));
}

void FDNIPlaytestRunner::StepLearnerSells()
{
	PickAll();
	Once(TEXT("count"), [this]() { Report.Value(TEXT("tomatoes"), static_cast<double>(Carried(DNIItems::Tomato))); });
	OpenLift();
	Click(TEXT("#SellAll.Tomato"));
	Wait(0.5);
	Once(TEXT("sixty coins"), [this]()
	{
		Report.Check(TEXT("sixty_coins"), Money() >= 60, FString::Printf(TEXT("%d coins %.0f s after planting"), Money(), Now - LearnerStart));
	});
	PressKeyInMenu(EKeys::Escape);
}

void FDNIPlaytestRunner::StepNotes()
{
	const auto Says = [this](const TCHAR* Check, const TCHAR* Text, bool bWanted)
	{
		Once(TEXT("read the screen"), [this, Check, Text, bWanted]()
		{
			Report.Check(Check, FindText(Text).IsValid() == bWanted, FString::Printf(TEXT("\"%s\" is%s on the screen; "), Text, FindText(Text) ? TEXT("") : TEXT(" not")) + Growth());
		});
	};
	StandInShaft();
	LookAt(TEXT("a dry seedling"), [this]() { return PlantCentre(2); }, 0.5);
	Wait(1.5);
	Shot(TEXT("light_on_dry_plant"));
	Says(TEXT("dry_plant_says_needs_water"), TEXT("Needs water"), true);
	ClickWater(1, 0.1);
	ClickWater(2, 0.5);
	ClickWater(3, 0.1);
	Once(TEXT("note the time"), [this]() { LearnerStart = Now; });
	StandInShaft();
	LookTo(TEXT("past the bed"), FRotator(0.0, 45.0, 0.0), 2.0);
	Wait(1.0);
	// From the side on purpose: the pictures must show the plant before, half a second after and one second after the light arrives.
	Shot(TEXT("before_light"));
	Do(TEXT("swing the light onto it"), 6.0, [this]()
	{
		FVector Eye;
		FRotator View;
		PC->GetPlayerViewPoint(Eye, View);
		SteerView((PlantCentre(2) - Eye).Rotation(), 0.5, 200.0);
		return Plant(2)->IsBeingFed();
	});
	const auto KeepOn = [this](double Seconds)
	{
		Do(TEXT("keep it there"), Seconds + 5.0, [this, Seconds]()
		{
			FVector Eye;
			FRotator View;
			PC->GetPlayerViewPoint(Eye, View);
			SteerView((PlantCentre(2) - Eye).Rotation(), 0.5, 200.0);
			return Now - ActiveStart >= Seconds;
		});
	};
	KeepOn(0.5);
	Shot(TEXT("half_a_second_of_light"));
	KeepOn(0.5);
	Shot(TEXT("one_second_of_light"));
	Says(TEXT("wet_plant_says_growing"), TEXT("Growing"), true);
	LookTo(TEXT("away"), FRotator(0.0, 45.0, 0.0), 2.0);
	Wait(1.5);
	Says(TEXT("note_goes_with_the_light"), TEXT("Growing"), false);
}

void FDNIPlaytestRunner::StepSloppyAim()
{
	struct FTry { const TCHAR* Name; double Side, Up, Stand; };
	static const FTry Tries[] = {
		{ TEXT("centred"), 0, 0, 0 }, { TEXT("20 cm aside"), 20, 0, 0 }, { TEXT("30 cm aside"), 30, 0, 0 }, { TEXT("40 cm aside"), 40, 0, 0 },
		{ TEXT("30 cm too high"), 0, 30, 0 }, { TEXT("centred, standing 35 cm off the shaft"), 0, 0, 35 },
	};
	StandInShaft();
	for (const FTry& Try : Tries)
	{
		if (Try.Stand > 0.0)
		{
			Once(TEXT("step aside"), [this, Try]()
			{
				const FVector2D ToBed = (FVector2D(Bed->GetActorLocation()) - MirrorStand).GetSafeNormal();
				WalkTo(TEXT("the edge of the light"), MirrorStand + FVector2D(-ToBed.Y, ToBed.X) * Try.Stand, 5.0, true);
			});
		}
		LookAt(Try.Name, [this, Try]()
		{
			FVector Eye;
			FRotator View;
			PC->GetPlayerViewPoint(Eye, View);
			return Beside(PlantCentre(3), Eye, Try.Side, Try.Up);
		}, 0.3);
		Wait(0.4);
		Once(TEXT("read it"), [this, Try]()
		{
			const ADNICropPlant* P = Plant(3);
			Report.Note(FString::Printf(TEXT("%s: light %.3f, rate %.2f, growth %.2f, on the hand mirror %.2f, neighbour's light %.3f"), Try.Name, P->GetReceivedIntensity(), P->GetGrowthRate(), P->GetGrowth(),
				Body->GetHandMirrorLight(), Plant(2)->GetReceivedIntensity()));
			Report.Check(FString(Try.Name).Replace(TEXT(" "), TEXT("_")), P->GetGrowthRate() >= (Try.Side >= 40.0 ? 0.5f : 0.95f), FString::Printf(TEXT("rate %.2f"), P->GetGrowthRate()));
		});
	}
}

void FDNIPlaytestRunner::StepStaysWet()
{
	WalkTo(TEXT("the start"), FVector2D(-900.0, 250.0), 30.0, true);
	LookAt(TEXT("the bed from far off"), [this]() { return Bed->GetActorLocation() + FVector(0.0, 0.0, 60.0); }, 1.0);
	Shot(TEXT("markers_from_19_m"));
	Do(TEXT("wait for five minutes since the click"), 330.0, [this]() { return Now - LearnerStart >= 300.0; });
	Once(TEXT("is it wet"), [this]() { Report.Check(TEXT("wet_after_five_minutes"), Plant(1)->IsWet() && Plant(3)->IsWet(), Growth()); });
}

#endif
