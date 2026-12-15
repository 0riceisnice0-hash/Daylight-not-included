// The belt line, built and run by key input: -DNIPlaytest -DNILineTest. Follows Art/factory/LINE_TEST.md (role 3).
// Unlike the normal playthrough it puts parts in the bag first, because the shop does not sell them yet; everything after that is keys.
#include "Testing/DNIPlaytestRunner.h"

// Retired 15 Dec (INTEGRATOR): BUILDER replaces the Beta 1 factory (foundation, solar panel, hopper, footbridge go).
// The Beta 2 belt steps live in the Beta 2 playthrough. Set to 1 only against the old factory.
#define DNI_OLD_LINE_TEST 0

#if !UE_BUILD_SHIPPING && DNI_OLD_LINE_TEST

#include "Core/DNIGame.h"
#include "Core/DNILayout2.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIConveyor.h"
#include "Factory/DNICrate.h"
#include "Factory/DNIFoundation.h"
#include "Factory/DNIHopper.h"
#include "Factory/DNIPlacementComponent.h"
#include "Factory/DNIProduceLift.h"
#include "Factory/DNISolarPanel.h"
#include "Optics/DNIMirror.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Player/DNICharacter.h"
#include "Player/DNIPlayerController.h"

namespace DNILineTest
{
	const FVector2D BuildStand(-100.0, -620.0);
	const FVector2D MirrorFoot(363.0, -358.0);
	const FVector2D PanelAt(-150.0, -950.0);
	const FVector2D HopperAt(150.0, -950.0);
	const FVector2D CrateAt(-350.0, -850.0);

	struct FPart { const TCHAR* Item; FVector2D At; double Yaw; };      // Yaw below zero: any will do
	const FPart Parts[] = {
		{ TEXT("Foundation"), FVector2D(-300, -900), -1 }, { TEXT("Foundation"), FVector2D(-100, -900), -1 }, { TEXT("Foundation"), FVector2D(100, -900), -1 },
		{ TEXT("Hopper"), FVector2D(150, -950), 180 }, { TEXT("Conveyor"), FVector2D(50, -950), 180 }, { TEXT("Conveyor"), FVector2D(-50, -950), 90 },
		{ TEXT("SolarPanel"), FVector2D(-150, -950), 45 }, { TEXT("Conveyor"), FVector2D(-50, -850), 180 }, { TEXT("Conveyor"), FVector2D(-150, -850), 180 },
		{ TEXT("Conveyor"), FVector2D(-250, -850), 180 }, { TEXT("Crate"), FVector2D(-350, -850), -1 },
	};

	template <typename T>
	static T* Standing(UWorld* World, const FVector2D& At, double Within = 30.0)
	{
		for (TActorIterator<T> It(World); It; ++It)
		{
			if (!It->IsGhost() && FVector2D::Distance(FVector2D(It->GetActorLocation()), At) < Within)
			{
				return *It;
			}
		}
		return nullptr;
	}

	static int32 CountStanding(UWorld* World)
	{
		int32 Sum = 0;
		for (TActorIterator<ADNIBuildable> It(World); It; ++It)
		{
			// The level's own lift, and whatever else was there before, has a save id.
			const IDNISaveable* Saveable = Cast<IDNISaveable>(*It);
			Sum += !It->IsGhost() && Saveable && Saveable->GetSaveId().IsNone() ? 1 : 0;
		}
		return Sum;
	}

	/** Everything on the line at one moment. */
	struct FLine
	{
		int32 InHopper = 0, OnBelts = 0, InCrate = 0, Moving = 0, BeltCount = 0;
		double Slowest = 1.e9, Fastest = 0.0, Nearest = 1.e9;
		TArray<double> Left;

		explicit FLine(UWorld* World)
		{
			for (TActorIterator<ADNIHopper> It(World); It; ++It) { InHopper += It->IsGhost() ? 0 : It->GetCount(); }
			for (TActorIterator<ADNICrate> It(World); It; ++It) { InCrate += It->IsGhost() ? 0 : It->GetCount(); }
			TArray<ADNIConveyor*> Belts;
			for (TActorIterator<ADNIConveyor> It(World); It; ++It) { if (!It->IsGhost()) { Belts.Add(*It); } }
			Belts.Sort([](const ADNIConveyor& A, const ADNIConveyor& B)
			{
				const FVector P = A.GetActorLocation(), Q = B.GetActorLocation();
				return P.X != Q.X ? P.X < Q.X : P.Y < Q.Y;
			});
			for (const ADNIConveyor* Belt : Belts)
			{
				++BeltCount;
				OnBelts += Belt->GetItems().Num();
				Slowest = FMath::Min<double>(Slowest, Belt->GetSpeed());
				Fastest = FMath::Max<double>(Fastest, Belt->GetSpeed());
				Moving += Belt->GetSpeed() > 0.01f ? 1 : 0;
				for (int32 i = 0; i < Belt->GetItems().Num(); ++i)
				{
					Left.Add(Belt->GetItems()[i].Left);
					if (i > 0) { Nearest = FMath::Min(Nearest, Belt->GetItems()[i].Left - Belt->GetItems()[i - 1].Left); }
				}
			}
		}
		int32 Sum() const { return InHopper + OnBelts + InCrate; }
		FString Text() const
		{
			return FString::Printf(TEXT("hopper %d, belts %d, crate %d; %d belts at %.1f..%.1f cm/s; least gap %.2f"), InHopper, OnBelts, InCrate, BeltCount,
				BeltCount ? Slowest : 0.0, Fastest, Nearest > 1.e8 ? -1.0 : Nearest);
		}
		FString Places() const
		{
			FString Out;
			for (const double At : Left) { Out += FString::Printf(TEXT("%.3f "), At); }
			return Out;
		}
	};
}

using namespace DNILineTest;

void FDNIPlaytestRunner::DeclareLineSteps(TFunctionRef<void(const TCHAR*, double, void (FDNIPlaytestRunner::*)())> Add)
{
	Add(TEXT("main menu, new game"), 60.0, &FDNIPlaytestRunner::StepNewGame);
	Add(TEXT("line: mirror in the sun"), 90.0, &FDNIPlaytestRunner::StepLineMirror);
	Add(TEXT("line: build it"), 240.0, &FDNIPlaytestRunner::StepLineBuild);
	Add(TEXT("line: undo and pick up"), 90.0, &FDNIPlaytestRunner::StepLineUndo);
	Add(TEXT("line: no light, no movement"), 120.0, &FDNIPlaytestRunner::StepLineDark);
	Add(TEXT("line: light on, ride to the crate"), 120.0, &FDNIPlaytestRunner::StepLineRide);
	Add(TEXT("line: light blocked, then back"), 180.0, &FDNIPlaytestRunner::StepLineBlocked);
	Add(TEXT("line: save and reload with a loaded belt"), 240.0, &FDNIPlaytestRunner::StepLineReload);
	Add(TEXT("line: lift instead of crate"), 180.0, &FDNIPlaytestRunner::StepLineLift);
	Add(TEXT("line: loaded pick-up, full refund"), 300.0, &FDNIPlaytestRunner::StepLineRefund);
}

ADNIMirror* FDNIPlaytestRunner::LineMirror() const
{
	for (TActorIterator<ADNIMirror> It(World.Get()); It; ++It)
	{
		if (!It->HasAnyFlags(RF_Transient))
		{
			return *It;
		}
	}
	return nullptr;
}

void FDNIPlaytestRunner::PlacePart(FName Item, const FVector2D& At, double Yaw)
{
	const TSharedRef<int32> Had = MakeShared<int32>(0);
	Hold(Item);
	Once(TEXT("aim at the place"), [this, Item, At, Yaw, Had]()
	{
		*Had = Carried(Item);
		const ADNIFoundation* Deck = Standing<ADNIFoundation>(World.Get(), FVector2D(-300.0, -900.0));
		const double Z = Item == DNIItems::Foundation || !Deck ? 0.0 : Deck->GetComponentsBoundingBox(true).Max.Z;
		LookAt(TEXT("the place"), [At, Z]() { return FVector(At.X, At.Y, Z); }, 0.5);
		Wait(0.4);
		for (int32 Turn = 0; Yaw >= 0.0 && Turn < 8; ++Turn)
		{
			Once(TEXT("turn it if need be"), [this, Yaw]()
			{
				const UDNIPlacementComponent* Placement = Body->FindComponentByClass<UDNIPlacementComponent>();
				if (FMath::Abs(FMath::FindDeltaAngleDegrees(Placement->GetPlacement().Transform.Rotator().Yaw, Yaw)) > 2.0)
				{
					PressKey(EKeys::R);
				}
			});
		}
	});
	Wait(0.2);
	Once(TEXT("read the ghost"), [this, Item, At, Yaw]()
	{
		const UDNIPlacementComponent* Placement = Body->FindComponentByClass<UDNIPlacementComponent>();
		const FVector Where = Placement->GetPlacement().Transform.GetLocation();
		const double Turned = Placement->GetPlacement().Transform.Rotator().Yaw;
		const bool bRight = Placement->IsGhostValid() && FVector2D::Distance(FVector2D(Where), At) < 2.0 && (Yaw < 0.0 || FMath::Abs(FMath::FindDeltaAngleDegrees(Turned, Yaw)) < 2.0);
		const FString Text = FString::Printf(TEXT("%s wanted at (%.0f, %.0f) yaw %.0f: ghost %s at (%.1f, %.1f, %.1f) yaw %.1f, note \"%s\""), *Item.ToString(), At.X, At.Y, Yaw,
			Placement->IsGhostValid() ? TEXT("valid") : Placement->IsGhostVisible() ? TEXT("blocked") : TEXT("not shown"), Where.X, Where.Y, Where.Z, Turned, *Placement->GetNote().ToString());
		Report.Note(Text);
		if (!bRight)
		{
			AbortStep(Text);
		}
	});
	PressKey(EKeys::LeftMouseButton);
	Wait(0.4);
	Once(TEXT("did it leave the bag"), [this, Item, Had]()
	{
		if (Carried(Item) != *Had - 1)
		{
			AbortStep(FString::Printf(TEXT("%s: %d in the bag before, %d after one press"), *Item.ToString(), *Had, Carried(Item)));
		}
	});
}

void FDNIPlaytestRunner::ExpectBlocked(const TCHAR* Check, FName Item, const FVector2D& At, const FString& Words)
{
	Hold(Item);
	Once(TEXT("aim where it must not fit"), [this, At]()
	{
		const ADNIFoundation* Deck = Standing<ADNIFoundation>(World.Get(), FVector2D(-300.0, -900.0));
		const double Z = At.Y > -800.0 || !Deck ? 0.0 : Deck->GetComponentsBoundingBox(true).Max.Z + 20.0;
		LookAt(TEXT("the taken place"), [At, Z]() { return FVector(At.X, At.Y, Z); }, 0.5);
	});
	Wait(0.4);
	Shot(Check);
	Once(TEXT("is it refused"), [this, Check, Words]()
	{
		const UDNIPlacementComponent* Placement = Body->FindComponentByClass<UDNIPlacementComponent>();
		const FString Note = Placement->GetNote().ToString();
		Report.Check(Check, !Placement->IsGhostValid() && (Words.IsEmpty() || Note.Contains(Words)), FString::Printf(TEXT("ghost %s, note \"%s\""), Placement->IsGhostValid() ? TEXT("valid") : TEXT("refused"), *Note));
	});
}

void FDNIPlaytestRunner::AimMirrorAt(const FString& What, TFunction<FVector()> Point)
{
	WalkTo(TEXT("the mirror"), MirrorFoot + FVector2D(-190.0, 120.0), 25.0, true);
	Hold(DNIItems::HandMirror);
	LookAt(TEXT("the mounted mirror"), [this]() { return LineMirror() ? LineMirror()->GetPivotLocation() : FVector::ZeroVector; }, 1.5);
	Wait(0.3);
	PressKey(EKeys::E);
	Do(TEXT("E takes hold of it"), 2.0, [this]() { return PC->IsAdjusting(); });
	Wait(0.4);
	Do(TEXT("aim it at ") + What, 30.0, [this, Where = MoveTemp(Point)]()
	{
		const FRotator Have = LineMirror()->GetBeamDirection(0).Rotation();
		const FRotator Need = (Where() - LineMirror()->GetPivotLocation()).Rotation();
		const double Yaw = FMath::FindDeltaAngleDegrees(Have.Yaw, Need.Yaw);
		const double Pitch = FMath::FindDeltaAngleDegrees(Have.Pitch, Need.Pitch);
		MoveMouse(CountsFor(Yaw, LookDegPerCount.X, 0.2, 60.0), CountsFor(Pitch, LookDegPerCount.Y, 0.2, 60.0));
		SettledFor = FMath::Abs(Yaw) < 0.6 && FMath::Abs(Pitch) < 0.6 ? SettledFor + Delta : 0.0;
		return SettledFor > 0.3;
	});
	PressKey(EKeys::E);
	Do(TEXT("E lets go"), 2.0, [this]() { return !PC->IsAdjusting(); });
}

void FDNIPlaytestRunner::AimAtPanel()
{
	AimMirrorAt(TEXT("the panel"), [this]()
	{
		const ADNIFoundation* Deck = Standing<ADNIFoundation>(World.Get(), FVector2D(-300.0, -900.0));
		return FVector(PanelAt.X, PanelAt.Y, (Deck ? Deck->GetComponentsBoundingBox(true).Max.Z : 0.0) + 116.0);
	});
}

void FDNIPlaytestRunner::AimAway()
{
	AimMirrorAt(TEXT("the bed, away from the panel"), []() { return DNICavern::BedCentre + FVector(0.0, 0.0, 60.0); });
}

void FDNIPlaytestRunner::UseMachine(const TCHAR* What, const FVector2D& At, const FKey& Key)
{
	WalkTo(What, FVector2D(At.X, -730.0), 25.0, true);
	LookAt(What, [this, At]()
	{
		AActor* Best = nullptr;
		for (TActorIterator<ADNIBuildable> It(World.Get()); It; ++It)
		{
			if (!It->IsGhost() && !It->IsA<ADNIFoundation>() && FVector2D::Distance(FVector2D(It->GetActorLocation()), At) < 30.0)
			{
				Best = *It;
			}
		}
		return Best ? Best->GetComponentsBoundingBox(true).GetCenter() : FVector(At.X, At.Y, 40.0);
	}, 0.8);
	Wait(0.3);
	PressKey(Key);
	Wait(0.3);
}

void FDNIPlaytestRunner::StepLineMirror()
{
	Once(TEXT("put the parts in the bag"), [this]()
	{
		Report.Note(TEXT("the test put 1 mounted mirror, 3 foundations, 7 belts, hopper, crate, panel and 10 tomatoes in the bag; nothing was bought"));
		Bag()->Add(DNIItems::MirrorMount, 1);
	});
	Hold(DNIItems::MirrorMount);
	WalkTo(TEXT("beside the light"), MirrorFoot + FVector2D(-190.0, 120.0), 15.0, true);
	LookAt(TEXT("where the mirror goes"), []() { return FVector(MirrorFoot.X, MirrorFoot.Y, 0.0); }, 0.6);
	Wait(0.4);
	Shot(TEXT("mirror_ghost_valid"));
	PressKey(EKeys::LeftMouseButton);
	Wait(1.5);
	Once(TEXT("is it in the sun"), [this]()
	{
		if (!LineMirror())
		{
			AbortStep(TEXT("the mirror was not placed"));
			return;
		}
		FVector In;
		float Power = 0.f;
		Optics()->GetIncoming(LineMirror(), nullptr, In, Power);
		Report.Check(TEXT("sun_on_the_mirror"), Power > 0.7f, FString::Printf(TEXT("%.2f of the shaft at %s"), Power, *LineMirror()->GetActorLocation().ToCompactString()));
		for (const TPair<FName, int32>& Part : TArray<TPair<FName, int32>>{ { DNIItems::Foundation, 3 }, { DNIItems::Conveyor, 7 }, { DNIItems::Hopper, 1 }, { DNIItems::Crate, 1 }, { DNIItems::SolarPanel, 1 }, { DNIItems::Tomato, 10 } })
		{
			Report.Check(FString::Printf(TEXT("bag_has_%s"), *Part.Key.ToString()), Bag()->Add(Part.Key, Part.Value) == Part.Value && Carried(Part.Key) == Part.Value, FString::FromInt(Part.Value));
		}
	});
}

void FDNIPlaytestRunner::StepLineBuild()
{
	WalkTo(TEXT("the building place"), BuildStand, 12.0, true);
	for (const FPart& Part : Parts)
	{
		PlacePart(Part.Item, Part.At, Part.Yaw);
	}
	Once(TEXT("count it"), [this]()
	{
		Report.Check(TEXT("eleven_stand"), CountStanding(World.Get()) == UE_ARRAY_COUNT(Parts), FString::Printf(TEXT("%d stand"), CountStanding(World.Get())));
		Report.Check(TEXT("two_belts_left"), Carried(DNIItems::Conveyor) == 2, FString::FromInt(Carried(DNIItems::Conveyor)));
		TArray<FString> Heights;
		double Low = 1.e9, High = -1.e9;
		for (TActorIterator<ADNIFoundation> It(World.Get()); It; ++It)
		{
			if (!It->IsGhost())
			{
				Low = FMath::Min(Low, It->GetActorLocation().Z);
				High = FMath::Max(High, It->GetActorLocation().Z);
			}
		}
		Report.Check(TEXT("decks_level"), High - Low < 0.1, FString::Printf(TEXT("%.2f to %.2f"), Low, High));
	});
	Shot(TEXT("line_built"));
	ExpectBlocked(TEXT("belt_on_bare_ground_refused"), DNIItems::Conveyor, FVector2D(-100.0, -700.0), TEXT("foundation"));
	ExpectBlocked(TEXT("belt_on_a_belt_refused"), DNIItems::Conveyor, FVector2D(50.0, -950.0), FString());
}

void FDNIPlaytestRunner::StepLineUndo()
{
	const auto Gone = [this](const TCHAR* Check)
	{
		Once(TEXT("is it gone"), [this, Check]()
		{
			Report.Check(Check, !Standing<ADNIConveyor>(World.Get(), FVector2D(150.0, -850.0)) && Carried(DNIItems::Conveyor) == 2 && Money() == 0 && CountStanding(World.Get()) == UE_ARRAY_COUNT(Parts),
				FString::Printf(TEXT("%d stand, %d belts in the bag, money %d"), CountStanding(World.Get()), Carried(DNIItems::Conveyor), Money()));
		});
	};
	WalkTo(TEXT("the building place"), BuildStand, 12.0, true);
	PlacePart(DNIItems::Conveyor, FVector2D(150.0, -850.0), 180.0);
	PressKey(EKeys::Z);
	Wait(0.5);
	Gone(TEXT("undo_takes_back_one"));
	PlacePart(DNIItems::Conveyor, FVector2D(150.0, -850.0), 180.0);
	Hold(DNIItems::HandMirror);
	UseMachine(TEXT("the extra belt"), FVector2D(150.0, -850.0), EKeys::F);
	Gone(TEXT("f_takes_back_one"));
	LookAt(TEXT("a deck in use"), [this]()
	{
		const ADNIFoundation* Deck = Standing<ADNIFoundation>(World.Get(), FVector2D(100.0, -900.0));
		const FBox Box = Deck ? Deck->GetComponentsBoundingBox(true) : FBox(FVector(0.0, -1000.0, 0.0), FVector(200.0, -800.0, 20.0));
		return FVector(100.0, -835.0, Box.Max.Z);
	}, 0.8);
	Wait(0.3);
	Shot(TEXT("deck_in_use"));
	PressKey(EKeys::F);
	Wait(0.4);
	Gone(TEXT("deck_in_use_stays"));
}

void FDNIPlaytestRunner::StepLineDark()
{
	AimAway();
	UseMachine(TEXT("the hopper"), HopperAt, EKeys::E);
	Once(TEXT("ten in the hopper"), [this]()
	{
		const FLine Line(World.Get());
		Report.Check(TEXT("hopper_takes_ten"), Line.InHopper == 10 && Carried(DNIItems::Tomato) == 0, Line.Text() + FString::Printf(TEXT("; bag %d"), Carried(DNIItems::Tomato)));
	});
	Wait(5.0);
	Once(TEXT("nothing moved"), [this]()
	{
		const FLine Line(World.Get());
		const ADNISolarPanel* Panel = Standing<ADNISolarPanel>(World.Get(), PanelAt);
		Report.Check(TEXT("still_without_light"), Line.InHopper == 10 && Line.OnBelts == 0 && Line.Moving == 0 && Panel && Panel->BeltsRun == 0,
			Line.Text() + FString::Printf(TEXT("; panel light %.3f, runs %d"), Panel ? Panel->GetLight() : -1.f, Panel ? Panel->BeltsRun : -1));
	});
	Shot(TEXT("panel_unlit"));
}

void FDNIPlaytestRunner::WatchLine(double Seconds, int32 Total, TFunction<bool()> Until, TSharedRef<FLineWatch> Out)
{
	Once(TEXT("start the clock"), [this, Out]() { *Out = FLineWatch(); });
	Do(TEXT("watch the line"), Seconds, [this, Total, Out, Until = MoveTemp(Until)]()
	{
		const FLine Line(World.Get());
		const ADNISolarPanel* Panel = Standing<ADNISolarPanel>(World.Get(), PanelAt);
		const double Lit = Panel ? Panel->GetLight() : 0.0;
		++Out->Frames;
		Out->WorstSum = FMath::Abs(Line.Sum() - Total) > FMath::Abs(Out->WorstSum - Total) || Out->Frames == 1 ? Line.Sum() : Out->WorstSum;
		Out->LeastGap = FMath::Min(Out->LeastGap, Line.Nearest);
		Out->MostLight = FMath::Max(Out->MostLight, Lit);
		Out->MostRun = FMath::Max(Out->MostRun, Panel ? Panel->BeltsRun : 0);
		if (Out->LightAt < 0.0 && Lit >= 0.3) { Out->LightAt = Now; }
		if (Out->LightAt >= 0.0 && Lit < 0.1 && Out->DarkAt < 0.0) { Out->DarkAt = Now; }
		if (Out->FullSpeedAt < 0.0 && Line.BeltCount > 0 && Line.Slowest > 44.5) { Out->FullSpeedAt = Now; }
		if (Out->DarkAt >= 0.0 && Out->StillAt < 0.0 && Line.Moving == 0) { Out->StillAt = Now; }
		if (Out->FirstAt < 0.0 && Line.InCrate >= 1) { Out->FirstAt = Now; }
		if (Out->LastAt < 0.0 && Line.InCrate >= Total) { Out->LastAt = Now; }
		return Until();
	});
}

void FDNIPlaytestRunner::StepLineRide()
{
	// The light arrives while the mirror is still being turned, so the watching has to run alongside: the clock starts at the first
	// frame after E lets go. The time between is in the note, and the crate times are judged from the panel's own light.
	const TSharedRef<FLineWatch> Seen = MakeShared<FLineWatch>();
	LineLitAt = -1.0;
	AimAtPanel();
	WatchLine(45.0, 10, [this]() { return FLine(World.Get()).InCrate >= 10; }, Seen);
	Once(TEXT("add it up"), [this, Seen]()
	{
		const double From = LineLitAt >= 0.0 ? LineLitAt : Seen->LightAt;
		Report.Check(TEXT("panel_light"), Seen->MostLight >= 0.6, FString::Printf(TEXT("%.3f (expected about 0.75)"), Seen->MostLight));
		Report.Check(TEXT("five_belts_run"), Seen->MostRun == 5, FString::FromInt(Seen->MostRun));
		Report.Check(TEXT("first_in_the_crate"), FMath::Abs(Seen->FirstAt - From - 10.7) <= 1.5, FString::Printf(TEXT("%.1f s after the light (expected 10.7)"), Seen->FirstAt - From));
		Report.Check(TEXT("tenth_in_the_crate"), FMath::Abs(Seen->LastAt - From - 20.3) <= 1.5, FString::Printf(TEXT("%.1f s after the light (expected 20.3)"), Seen->LastAt - From));
		Report.Check(TEXT("none_lost_or_made"), Seen->WorstSum == 10, FString::Printf(TEXT("worst sum %d in %d frames"), Seen->WorstSum, Seen->Frames));
		Report.Check(TEXT("never_closer_than_21"), Seen->LeastGap >= 20.99, FString::Printf(TEXT("%.3f cm"), Seen->LeastGap));
		Report.Check(TEXT("milestones"), Farm()->Has(DNIMilestones::LinePowered) && Farm()->Has(DNIMilestones::FirstAutoDelivery), TEXT("LinePowered and FirstAutoDelivery"));
	});
}

void FDNIPlaytestRunner::EmptyCrateAndRefill()
{
	UseMachine(TEXT("the crate"), CrateAt, EKeys::E);
	Once(TEXT("ten back in the bag"), [this]()
	{
		if (Carried(DNIItems::Tomato) != 10)
		{
			AbortStep(FString::Printf(TEXT("%d tomatoes in the bag after emptying the crate"), Carried(DNIItems::Tomato)));
		}
	});
	UseMachine(TEXT("the hopper"), HopperAt, EKeys::E);
}

void FDNIPlaytestRunner::StopLoaded()
{
	EmptyCrateAndRefill();
	AimAway();      // the walk to the mirror takes a few seconds, so several are on the belts by then
	Do(TEXT("the line comes to rest"), 5.0, [this]() { return FLine(World.Get()).Moving == 0; });
	Wait(0.3);
}

void FDNIPlaytestRunner::StepLineBlocked()
{
	const TSharedRef<FString> Places = MakeShared<FString>();
	const TSharedRef<FLineWatch> Seen = MakeShared<FLineWatch>();
	StopLoaded();
	Once(TEXT("how it stopped"), [this, Places]()
	{
		const FLine Line(World.Get());
		*Places = Line.Places();
		Report.Check(TEXT("stopped_loaded"), Line.Sum() == 10 && Line.OnBelts > 0, Line.Text());
		Report.Value(TEXT("left_when_stopped"), *Places);
		Report.Value(TEXT("seconds_to_stop"), LineStillAt - LineDarkAt);
		Report.Check(TEXT("stops_in_time"), LineStillAt > LineDarkAt && LineStillAt - LineDarkAt <= 1.6, FString::Printf(TEXT("%.2f s (expected 1.1)"), LineStillAt - LineDarkAt));
	});
	WalkTo(TEXT("a view of the belt"), FVector2D(-50.0, -740.0), 20.0, true);
	LookAt(TEXT("the stopped belt"), []() { return FVector(-50.0, -900.0, 60.0); }, 1.0);
	Shot(TEXT("line_stopped"));
	Wait(5.0);
	Once(TEXT("did anything creep"), [this, Places]() { Report.Check(TEXT("nothing_creeps"), FLine(World.Get()).Places() == *Places, FLine(World.Get()).Places()); });
	AimAtPanel();
	WatchLine(40.0, 10, [this]() { return FLine(World.Get()).InCrate >= 10; }, Seen);
	Once(TEXT("all arrived"), [this, Seen]()
	{
		Report.Check(TEXT("all_arrive_after_the_light"), Seen->LastAt > 0.0 && Seen->WorstSum == 10, FString::Printf(TEXT("%.1f s after the light, worst sum %d"), Seen->LastAt - LineLitAt, Seen->WorstSum));
	});
}

void FDNIPlaytestRunner::StepLineReload()
{
	const TSharedRef<FString> Places = MakeShared<FString>();
	const TSharedRef<FString> Counts = MakeShared<FString>();
	StopLoaded();
	Once(TEXT("note the line"), [this, Places, Counts]()
	{
		*Places = FLine(World.Get()).Places();
		*Counts = FLine(World.Get()).Text();
	});
	StepSaveAndReload();
	Once(TEXT("compare the line"), [this, Places, Counts]()
	{
		const FLine Line(World.Get());
		Report.Check(TEXT("same_counts"), Line.Text() == *Counts, *Counts + TEXT(" -> ") + Line.Text());
		Report.Check(TEXT("same_places"), Line.Places() == *Places, *Places + TEXT(" -> ") + Line.Places());
	});
	const TSharedRef<FLineWatch> Seen = MakeShared<FLineWatch>();
	AimAtPanel();
	WatchLine(40.0, 10, [this]() { return FLine(World.Get()).InCrate >= 10; }, Seen);

	// Again with the light left on.
	EmptyCrateAndRefill();
	Wait(4.0);
	StepSaveAndReload();
	Once(TEXT("compare the sum"), [this]() { Report.Check(TEXT("none_lost_while_running"), FLine(World.Get()).Sum() == 10, FLine(World.Get()).Text()); });
	WatchLine(40.0, 10, [this]() { return FLine(World.Get()).InCrate >= 10; }, Seen);
	Once(TEXT("all arrived"), [this, Seen]() { Report.Check(TEXT("all_arrive_after_reload"), Seen->LastAt > 0.0 && Seen->WorstSum == 10, FString::Printf(TEXT("worst sum %d"), Seen->WorstSum)); });
}

void FDNIPlaytestRunner::StepLineLift()
{
	const TSharedRef<FIntVector> Before = MakeShared<FIntVector>(0, 0, 0);
	UseMachine(TEXT("the crate"), CrateAt, EKeys::E);
	Hold(DNIItems::HandMirror);
	UseMachine(TEXT("the crate"), CrateAt, EKeys::F);
	Once(TEXT("crate in the bag"), [this]()
	{
		Report.Check(TEXT("crate_back"), Carried(DNIItems::Crate) == 1 && Carried(DNIItems::Tomato) == 10, FString::Printf(TEXT("%d crate, %d tomatoes"), Carried(DNIItems::Crate), Carried(DNIItems::Tomato)));
	});
	WalkTo(TEXT("the building place"), BuildStand, 12.0, true);
	PlacePart(DNIItems::Conveyor, CrateAt, 180.0);
	Once(TEXT("note the money"), [this, Before]() { *Before = FIntVector(Money(), Farm()->GetCounter(TEXT("Sold.Tomato")), Farm()->GetCounter(TEXT("SoldByBelt.Tomato"))); });
	UseMachine(TEXT("the hopper"), HopperAt, EKeys::E);
	const TSharedRef<double> Tipped = MakeShared<double>(0.0);
	const TSharedRef<double> First = MakeShared<double>(-1.0);
	Once(TEXT("start the clock"), [this, Tipped]() { *Tipped = Now; });
	Do(TEXT("ten are sold"), 45.0, [this, Before, First]()
	{
		const int32 Sold = Farm()->GetCounter(TEXT("Sold.Tomato")) - Before->Y;
		if (Sold > 0 && *First < 0.0) { *First = Now; }
		return Sold >= 10;
	});
	Wait(0.5);
	Once(TEXT("count the money"), [this, Before, Tipped, First]()
	{
		const FLine Line(World.Get());
		const int32 Earned = Money() - Before->X;
		Report.Value(TEXT("first_sale_after_tipping"), *First - *Tipped);
		Report.Value(TEXT("tenth_sale_after_tipping"), Now - 0.5 - *Tipped);
		Report.Check(TEXT("paid"), Earned == 50 || Earned == 65, FString::Printf(TEXT("%d earned (50, or 65 with the first village order)"), Earned));
		Report.Check(TEXT("counted"), Farm()->GetCounter(TEXT("Sold.Tomato")) == Before->Y + 10 && Farm()->GetCounter(TEXT("SoldByBelt.Tomato")) == Before->Z + 10, TEXT("Sold.Tomato and SoldByBelt.Tomato both by 10"));
		Report.Check(TEXT("none_left"), Line.Sum() == 0 && Carried(DNIItems::Tomato) == 0, Line.Text());
	});
	Shot(TEXT("belt_into_the_lift"));
}

void FDNIPlaytestRunner::StepLineRefund()
{
	const TSharedRef<int32> Riding = MakeShared<int32>(0);
	const TSharedRef<FVector2D> Loaded = MakeShared<FVector2D>(FVector2D::ZeroVector);
	Once(TEXT("ten more tomatoes"), [this]() { Bag()->Add(DNIItems::Tomato, 10); Report.Note(TEXT("the test put 10 more tomatoes in the bag")); });
	UseMachine(TEXT("the hopper"), HopperAt, EKeys::E);
	Once(TEXT("stop it now"), [this]() { AimAway(); });
	Do(TEXT("the line comes to rest"), 5.0, [this]() { return FLine(World.Get()).Moving == 0; });
	Once(TEXT("find a loaded belt"), [this, Riding, Loaded]()
	{
		for (TActorIterator<ADNIConveyor> It(World.Get()); It; ++It)
		{
			if (!It->IsGhost() && It->GetItems().Num() > 0 && It->GetActorLocation().Y > -900.0)
			{
				*Riding = It->GetItems().Num();
				*Loaded = FVector2D(It->GetActorLocation());
			}
		}
		if (*Riding == 0)
		{
			AbortStep(TEXT("nothing was on the front belts: ") + FLine(World.Get()).Text());
			return;
		}
		const TSharedRef<FIntPoint> Had = MakeShared<FIntPoint>(Carried(DNIItems::Conveyor), Carried(DNIItems::Tomato));
		UseMachine(TEXT("the loaded belt"), *Loaded, EKeys::F);
		Once(TEXT("belt and load in the bag"), [this, Riding, Had]()
		{
			Report.Check(TEXT("loaded_belt_comes_back_whole"), Carried(DNIItems::Conveyor) == Had->X + 1 && Carried(DNIItems::Tomato) == Had->Y + *Riding,
				FString::Printf(TEXT("belts %d -> %d, tomatoes %d -> %d, %d were riding"), Had->X, Carried(DNIItems::Conveyor), Had->Y, Carried(DNIItems::Tomato), *Riding));
		});
		WalkTo(TEXT("the building place"), BuildStand, 12.0, true);
		PlacePart(DNIItems::Conveyor, *Loaded, 180.0);
	});
	// Everything off again: front row, back row, decks last.
	Hold(DNIItems::HandMirror);
	for (const FVector2D& At : { FVector2D(-350, -850), FVector2D(-250, -850), FVector2D(-150, -850), FVector2D(-50, -850), FVector2D(-50, -950), FVector2D(50, -950), FVector2D(-150, -950), FVector2D(150, -950) })
	{
		UseMachine(TEXT("a part"), At, EKeys::F);
	}
	for (const FVector2D& At : { FVector2D(-300, -900), FVector2D(-100, -900), FVector2D(100, -900) })
	{
		WalkTo(TEXT("a deck"), FVector2D(At.X, -700.0), 25.0, true);
		LookAt(TEXT("a deck"), [At]() { return FVector(At.X, -830.0, 10.0); }, 0.8);
		Wait(0.3);
		PressKey(EKeys::F);
		Wait(0.3);
	}
	Once(TEXT("count the bag"), [this]()
	{
		Report.Check(TEXT("all_parts_back"), CountStanding(World.Get()) == 0 && Carried(DNIItems::Foundation) == 3 && Carried(DNIItems::Conveyor) == 7 && Carried(DNIItems::Hopper) == 1
			&& Carried(DNIItems::Crate) == 1 && Carried(DNIItems::SolarPanel) == 1,
			FString::Printf(TEXT("%d still stand; foundations %d, belts %d, hopper %d, crate %d, panel %d, tomatoes %d"), CountStanding(World.Get()), Carried(DNIItems::Foundation), Carried(DNIItems::Conveyor),
				Carried(DNIItems::Hopper), Carried(DNIItems::Crate), Carried(DNIItems::SolarPanel), Carried(DNIItems::Tomato)));
	});
}

/** Runs every frame, so that light and stop times are known even while the mirror is being turned. */
void FDNIPlaytestRunner::WatchPanel()
{
	const ADNISolarPanel* Panel = Standing<ADNISolarPanel>(World.Get(), PanelAt);
	if (!Panel)
	{
		return;
	}
	const bool bLit = Panel->GetLight() >= (bLineLit ? 0.10f : 0.30f);
	if (bLit != bLineLit)
	{
		bLineLit = bLit;
		(bLit ? LineLitAt : LineDarkAt) = Now;
		LineStillAt = -1.0;
	}
	if (!bLineLit && LineStillAt < 0.0 && FLine(World.Get()).Moving == 0)
	{
		LineStillAt = Now;
	}
}

#endif

#if !UE_BUILD_SHIPPING && !DNI_OLD_LINE_TEST
void FDNIPlaytestRunner::DeclareLineSteps(TFunctionRef<void(const TCHAR*, double, void (FDNIPlaytestRunner::*)())> Add)
{
	Report.Fail(TEXT("-DNILineTest is retired with the Beta 1 factory"));
}

void FDNIPlaytestRunner::WatchPanel()
{
}
#endif
