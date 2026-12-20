#include "Testing/DNIPlaytestRunner.h"

#if !UE_BUILD_SHIPPING

#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DNIGame.h"
#include "Core/DNILayout2.h"
#include "Core/DNILayout3.h"
#include "Core/DNITypes.h"
#include "Crops/DNICropBed.h"
#include "Crops/DNICropPlant.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIPlacementComponent.h"
#include "Factory/DNIProduceLift.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProperties.h"
#include "HAL/PlatformTime.h"
#include "InputKeyEventArgs.h"
#include "Layout/Children.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Optics/DNIMirror.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Player/DNICharacter.h"
#include "Player/DNIPlayerController.h"
#include "Save/DNISaveSubsystem.h"
#include "Settings/DNIGameUserSettings.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

namespace DNIPlaytest
{
	constexpr uint8 ExitFailed = 2;
	constexpr int32 TestSlot = 0;

	constexpr double CellSize = 20.0;
	// The old cave's walking area; -DNIBeta2 switches to the Hollow's (DNILayout3) in the constructor.
	FVector2D GridMin(-1700.0, -1900.0);
	FVector2D GridMax(4500.0, 1900.0);
	double GridTop = 700.0;                      // above the lookout, below the roof
	constexpr double StepOver = 38.0;
	constexpr double GridBodyRadius = 32.0;      // the capsule plus a little
	constexpr double BedReach = 110.0;            // how far from the bed's middle to stand
	constexpr double EyeToMirror = 130.0;        // height at which the shaft has to cross the hand mirror
	const FVector2D HandMirrorSpot(319.0, -401.0);   // puts the glass, not the body, in the shaft when facing the bed

	// Words on role 4's buttons
	const FString NewGameText(TEXT("New game"));
	const FString CustomiseDone(TEXT("Start farming"));        // UI renamed it from "Sign the deed"
	const FString ContinueText(TEXT("Continue"));
	const FString SellAllText(TEXT("#SellAll.Tomato"));      // # = widget tag
	const FString BuyMountText(TEXT("#Buy.MirrorMount"));
	const FString ResumeText(TEXT("Resume"));
	// The pause menu has no "quit to desktop" any more: leave by "Quit to menu", then the main menu's "Quit".
	const FString LeaveText(TEXT("Quit to menu"));
	const FString QuitText(TEXT("Quit"));

	/** Keyboard and mouse are device 0 on Windows. Asking the device mapper would need the ApplicationCore module. */
	static FInputDeviceId DefaultDevice()
	{
		return FInputDeviceId::CreateFromInternalId(0);
	}

	/** Where the middle of the shaft is at this height above the light pool. */
	static FVector ShaftAt(double Height)
	{
		const FVector Down = DNICavern::SunDirection();
		return DNICavern::LightPool - Down * (Height / -Down.Z);
	}
}

using namespace DNIPlaytest;

// ---------------------------------------------------------------- lifetime

FDNIPlaytestRunner::FDNIPlaytestRunner(UGameInstance& InGame)
	: Game(&InGame)
	, OutputDir(FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), FParse::Param(FCommandLine::Get(), TEXT("DNIAfterClose")) ? TEXT("PlaytestClose") : TEXT("Playtest"))))
	, Report(OutputDir)
	, StartWall(FPlatformTime::Seconds())
{
	// Only what an earlier run of this harness wrote.
	IFileManager& Files = IFileManager::Get();
	Files.Delete(*FPaths::Combine(OutputDir, TEXT("report.json")), false, true, true);
	Files.DeleteDirectory(*FPaths::Combine(OutputDir, TEXT("shots")), false, true);
	Files.MakeDirectory(*FPaths::Combine(OutputDir, TEXT("shots")), true);
	FParse::Value(FCommandLine::Get(), TEXT("DNIPlaytestTimeout="), WallLimit);

	bAfterClose = FParse::Param(FCommandLine::Get(), TEXT("DNIAfterClose"));
	bLineTest = FParse::Param(FCommandLine::Get(), TEXT("DNILineTest"));
	bBeta2 = FParse::Param(FCommandLine::Get(), TEXT("DNIBeta2"));
	// VALLEY (FARM): the valley route rides on the Beta 2 machinery (no bed before the game, build menu, B2 helpers).
	bValley = FParse::Param(FCommandLine::Get(), TEXT("DNIValleyRun"));
	bBeta2 |= bValley;
	B2MirrorNear = DNIHollow::SunspotCentre;
	if (bBeta2)
	{
		GridMin = FVector2D(DNIHollow::HallMin) - FVector2D(100.0, 100.0);
		GridMax = FVector2D(DNIHollow::HallMax) + FVector2D(100.0, 100.0);
		GridTop = DNIHollow::RoofZ - 100.0;
	}
	DeclareSteps();
	Report.RunValue(TEXT("engine"), FEngineVersion::Current().ToString());
	Report.RunValue(TEXT("build"), LexToString(FApp::GetBuildConfiguration()));
	Report.RunValue(TEXT("cooked"), FPlatformProperties::RequiresCookedData() ? TEXT("yes") : TEXT("no"));
	Report.Save(false);

	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FDNIPlaytestRunner::Tick));
	UE_LOG(LogDNI, Display, TEXT("[Playtest] started, writing to %s"), *OutputDir);
}

FDNIPlaytestRunner::~FDNIPlaytestRunner()
{
	FTSTicker::RemoveTicker(TickHandle);
}

void FDNIPlaytestRunner::OnGameClosing()
{
	if (!bFinished && bQuitting)
	{
		bFinished = true;
		Report.Check(TEXT("the_game_quits"), true, TEXT("closed by the button"));
		Report.End(Now);
		Report.Save(true);
		return;
	}
	if (!bFinished)
	{
		Report.RunFail(TEXT("the game closed before the playthrough finished"));
		Finish();
	}
}

bool FDNIPlaytestRunner::Tick(float DeltaTime)
{
	if (bFinished)
	{
		return false;
	}
	if (FPlatformTime::Seconds() - StartWall > WallLimit)
	{
		Report.RunFail(FString::Printf(TEXT("the whole run took longer than %.0f s of real time"), WallLimit));
		Finish();
		return false;
	}
	Now += DeltaTime;
	Delta = DeltaTime;

	World = Game.IsValid() ? Game->GetWorld() : nullptr;
	if (!World.IsValid() || !World->HasBegunPlay())
	{
		return true;
	}
	// A hand on the real mouse would spoil the run, and the run must not take the mouse. Set every tick because
	// changing input mode clears it.
	if (UGameViewportClient* Viewport = World->GetGameViewport())
	{
		Viewport->SetIgnoreInput(true);
	}
	const bool bScene = FindScene();
	if (!bReady)
	{
		if (ReadySince < 0.0)
		{
			ReadySince = Now;
		}
		if (Now - ReadySince < 6.0)
		{
			return true;
		}
		bReady = true;
		if (const UDNIGameUserSettings* Settings = UDNIGameUserSettings::Get())
		{
			Report.RunValue(TEXT("quality"), UDNIGameUserSettings::QualityName(Settings->GetQuality()));
			Report.RunValue(TEXT("resolution_scale"), FString::SanitizeFloat(Settings->GetResolutionScale()));
		}
	}
	if (bScene && Saves() && Saves()->IsPlaying())
	{
		KeepKeysDown();
		Watch();
		if (bLineTest && !bFinished)
		{
			WatchPanel();
		}
	}
	if (!bFinished)
	{
		TickStep();
	}
	return !bFinished;
}

bool FDNIPlaytestRunner::FindScene()
{
	PC = Cast<ADNIPlayerController>(Game->GetFirstLocalPlayerController(World.Get()));
	Body = PC.IsValid() ? Cast<ADNICharacter>(PC->GetPawn()) : nullptr;
	if (!Bed.IsValid())
	{
		TActorIterator<ADNICropBed> It(World.Get());
		Bed = It ? *It : nullptr;
	}
	if (!Lift.IsValid())
	{
		Lift = ADNIProduceLift::Get(World.Get());
	}
	// The Hollow starts with no bed: the player builds the first ones.
	return PC.IsValid() && Body.IsValid() && (Bed.IsValid() || bBeta2) && Optics();
}

void FDNIPlaytestRunner::SetWalkArea(const FVector2D& Min, const FVector2D& Max, double Top, double Bottom)
{
	// VALLEY: the walking map covers the yard, not a cave hall (and a valley is too big to map at 20 cm).
	GridMin = Min;
	GridMax = Max;
	GridTop = Top;
	GridBottom = Bottom;
}

UDNIOpticsSubsystem* FDNIPlaytestRunner::Optics() const
{
	return World.IsValid() ? World->GetSubsystem<UDNIOpticsSubsystem>() : nullptr;
}

UDNIFarmState* FDNIPlaytestRunner::Farm() const
{
	return World.IsValid() ? World->GetSubsystem<UDNIFarmState>() : nullptr;
}

UDNISaveSubsystem* FDNIPlaytestRunner::Saves() const
{
	return Game.IsValid() ? Game->GetSubsystem<UDNISaveSubsystem>() : nullptr;
}

UDNIInventoryComponent* FDNIPlaytestRunner::Bag() const
{
	return Body.IsValid() ? Body->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
}

int32 FDNIPlaytestRunner::Money() const
{
	return Farm() ? Farm()->GetMoney() : -1;
}

int32 FDNIPlaytestRunner::Carried(FName Item) const
{
	return Bag() ? Bag()->CountOf(Item) : 0;
}

void FDNIPlaytestRunner::Finish()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	ReleaseAllKeys();
	if (Report.HasCurrent())
	{
		Report.Fail(TEXT("the run ended during this step"));
		Report.End(Now);
	}
	if (FallCount > 0)
	{
		Report.RunFail(FString::Printf(TEXT("%d falls; places are in run_notes"), FallCount));
	}
	Report.RunValue(TEXT("stuck_spots"), FString::FromInt(StuckCount));
	Report.RunValue(TEXT("falls"), FString::FromInt(FallCount));
	Report.RunValue(TEXT("camera_clip_frames"), FString::FromInt(ClipFrames));
	Report.RunValue(TEXT("frames_watched"), FString::FromInt(WatchedFrames));
	Report.RunValue(TEXT("keys_lost_and_pressed_again"), FString::FromInt(KeysRepressed));
	for (const FString& Spot : TroubleSpots)
	{
		Report.RunNote(Spot);
	}

	const bool bSaved = Report.Save(true);
	const bool bPassed = bSaved && Report.AllPassed();
	UE_LOG(LogDNI, Display, TEXT("[Playtest] finished: %s"), bPassed ? TEXT("PASSED") : TEXT("FAILED"));
	if (!bAfterClose && !bLineTest && !FCString::Stristr(FCommandLine::Get(), TEXT("DNIHarvest=")) && Saves() && Saves()->IsPlaying() && Body.IsValid() && World.IsValid() && !World->bIsTearingDown)
	{
		CloseWindow();
		return;
	}
	if (bPassed)
	{
		FPlatformMisc::RequestExitWithStatus(false, 0, TEXT("DNIPlaytest"));
	}
	else
	{
		// Forced: on Windows a polite exit returns the engine's start-up code, which would turn this failure into a 0.
		FPlatformMisc::RequestExitWithStatus(true, ExitFailed, TEXT("DNIPlaytest"));
	}
}

void FDNIPlaytestRunner::NoteForNextStart() const
{
	TArray<FString> Lines = Describe();
	Lines.Insert(Feet().ToString(), 0);
	FFileHelper::SaveStringArrayToFile(Lines, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Playtest"), TEXT("closing.txt")));
}

void FDNIPlaytestRunner::CloseWindow()
{
	NoteForNextStart();
	UE_LOG(LogDNI, Display, TEXT("[Playtest] closing the window"));
	const UGameViewportClient* Viewport = World->GetGameViewport();
	const TSharedPtr<SWindow> Window = Viewport ? Viewport->GetWindow() : nullptr;
	if (Window && Window->GetNativeWindow())
	{
		FSlateApplication::Get().OnWindowClose(Window->GetNativeWindow().ToSharedRef());
	}
	else
	{
		UE_LOG(LogDNI, Error, TEXT("[Playtest] there is no window to close"));
		FPlatformMisc::RequestExitWithStatus(true, ExitFailed, TEXT("DNIPlaytest"));
	}
}

// ---------------------------------------------------------------- step machine

void FDNIPlaytestRunner::TickStep()
{
	constexpr double WallFactor = 3.0;
	if (StepIndex == INDEX_NONE || !Report.HasCurrent())
	{
		++StepIndex;
		if (!Steps.IsValidIndex(StepIndex))
		{
			Finish();
			return;
		}
		StepStart = Now;
		StepWallStart = FPlatformTime::Seconds();
		Queue.Reset();
		Active.Reset();
		InsertAt = 0;
		bAbort = false;
		Report.Begin(Steps[StepIndex].Number, Now);
		Steps[StepIndex].Build();
	}

	const FStep& Step = Steps[StepIndex];
	if (Now - StepStart > Step.Timeout || FPlatformTime::Seconds() - StepWallStart > Step.Timeout * WallFactor + 60.0)
	{
		AbortStep(FString::Printf(TEXT("step timed out during: %s"), Active.IsSet() ? *Active->Name : TEXT("nothing")));
	}

	// Several instant actions may run in one frame; the bound only guards against a mistake here.
	for (int32 Guard = 0; Guard < 64 && !bAbort; ++Guard)
	{
		if (!Active.IsSet())
		{
			if (Queue.IsEmpty())
			{
				break;
			}
			Active = MoveTemp(Queue[0]);
			Queue.RemoveAt(0);
			ActiveStart = Now;
			ActiveWallStart = FPlatformTime::Seconds();
			SettledFor = 0.0;
		}
		InsertAt = 0;
		if (Active->Poll())
		{
			Active.Reset();
			continue;
		}
		if (!bAbort && (Now - ActiveStart > Active->Timeout || FPlatformTime::Seconds() - ActiveWallStart > Active->Timeout * WallFactor + 30.0))
		{
			AbortStep(FString::Printf(TEXT("timed out after %.1f s: %s"), Now - ActiveStart, *Active->Name));
		}
		break;
	}

	if (bAbort || (!Active.IsSet() && Queue.IsEmpty()))
	{
		ReleaseAllKeys();
		Queue.Reset();
		Active.Reset();
		bAbort = false;
		Report.End(Now);
	}
}

void FDNIPlaytestRunner::AbortStep(const FString& Reason)
{
	Report.Fail(Reason);
	bAbort = true;
}

void FDNIPlaytestRunner::Do(const FString& Name, double Timeout, TFunction<bool()> Poll)
{
	FAction Action;
	Action.Name = Name;
	Action.Timeout = Timeout;
	Action.Poll = MoveTemp(Poll);
	Queue.Insert(MoveTemp(Action), InsertAt++);
}

void FDNIPlaytestRunner::Once(const FString& Name, TFunction<void()> Work)
{
	Do(Name, 5.0, [Job = MoveTemp(Work)]()
	{
		Job();
		return true;
	});
}

void FDNIPlaytestRunner::Wait(double Seconds)
{
	Do(TEXT("wait"), Seconds + 5.0, [this, Seconds]() { return Now - ActiveStart >= Seconds; });
}

// ---------------------------------------------------------------- keys and mouse

void FDNIPlaytestRunner::SendKey(const FKey& Key, EInputEvent Event) const
{
	if (PC.IsValid())
	{
		PC->InputKey(FInputKeyEventArgs(nullptr, DefaultDevice(), Key, Event, Event == IE_Released ? 0.f : 1.f, false, FPlatformTime::Cycles64()));
	}
}

void FDNIPlaytestRunner::SetKey(const FKey& Key, bool bDown)
{
	if (bDown && !KeysDown.Contains(Key))
	{
		KeysDown.Add(Key, Now);
		SendKey(Key, IE_Pressed);
	}
	else if (!bDown && KeysDown.Contains(Key))
	{
		KeysDown.Remove(Key);
		SendKey(Key, IE_Released);
	}
}

void FDNIPlaytestRunner::ReleaseAllKeys()
{
	for (const TPair<FKey, double>& Pair : KeysDown)
	{
		SendKey(Pair.Key, IE_Released);
	}
	KeysDown.Reset();
}

void FDNIPlaytestRunner::KeepKeysDown()
{
	// The window losing focus flushes held keys; a person would press again.
	for (TPair<FKey, double>& Pair : KeysDown)
	{
		if (Now - Pair.Value > 0.25 && !PC->IsInputKeyDown(Pair.Key))
		{
			SendKey(Pair.Key, IE_Pressed);
			Pair.Value = Now;
			++KeysRepressed;
		}
	}
}

void FDNIPlaytestRunner::MoveMouse(int32 CountsX, int32 CountsY) const
{
	if (!PC.IsValid() || (CountsX == 0 && CountsY == 0))
	{
		return;
	}
	const uint64 Stamp = FPlatformTime::Cycles64();
	const float FrameTime = static_cast<float>(FMath::Max(Delta, 0.001));
	// Both axes and a 125 Hz mouse's worth of samples, the way FSceneViewport reports a moved mouse.
	const int32 Samples = FMath::Clamp(FMath::RoundToInt32(FrameTime * 125.f), 1, 30);
	PC->InputKey(FInputKeyEventArgs(nullptr, DefaultDevice(), EKeys::MouseX, static_cast<float>(CountsX), FrameTime, Samples, Stamp));
	PC->InputKey(FInputKeyEventArgs(nullptr, DefaultDevice(), EKeys::MouseY, static_cast<float>(CountsY), FrameTime, Samples, Stamp));
}

int32 FDNIPlaytestRunner::CountsFor(double ErrorDeg, double DegPerCount, double SettleTime, double MaxDegPerSec) const
{
	if (FMath::Abs(DegPerCount) < 1.e-5 || Delta <= 0.0)
	{
		return 0;
	}
	const double Limit = MaxDegPerSec * Delta;
	const double Turn = FMath::Clamp(ErrorDeg * (1.0 - FMath::Exp(-Delta / SettleTime)), -Limit, Limit);
	const int32 Counts = FMath::RoundToInt32(Turn / DegPerCount);
	if (Counts == 0 && FMath::Abs(ErrorDeg) > 0.6 * FMath::Abs(DegPerCount))
	{
		return ErrorDeg / DegPerCount > 0.0 ? 1 : -1;
	}
	return Counts;
}

void FDNIPlaytestRunner::Pulse(int32 CountsX, int32 CountsY, int32 Frames)
{
	const TSharedRef<int32> Left = MakeShared<int32>(Frames);
	Do(TEXT("move the mouse"), 10.0, [this, Left, CountsX, CountsY]()
	{
		if (*Left <= 0)
		{
			return true;
		}
		--*Left;
		MoveMouse(CountsX, CountsY);
		return false;
	});
}

void FDNIPlaytestRunner::PressKey(const FKey& Key)
{
	Once(TEXT("press ") + Key.ToString(), [this, Key]() { SetKey(Key, true); });
	Wait(0.1);
	Once(TEXT("let go of ") + Key.ToString(), [this, Key]() { SetKey(Key, false); });
	Wait(0.1);
}

void FDNIPlaytestRunner::PressKeyInMenu(const FKey& Key)
{
	// A screen that has the keyboard gets its keys from Slate, not from the player controller.
	Once(TEXT("press ") + Key.ToString(), [Key]()
	{
		const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Event);
		FSlateApplication::Get().ProcessKeyUpEvent(Event);
	});
	Wait(0.3);
}

// ---------------------------------------------------------------- looking and walking

bool FDNIPlaytestRunner::SteerView(const FRotator& Want, double ToleranceDeg, double MaxDegPerSec)
{
	const FRotator View = PC->GetControlRotation();
	const double Yaw = FMath::FindDeltaAngleDegrees(View.Yaw, Want.Yaw);
	const double Pitch = FMath::FindDeltaAngleDegrees(View.Pitch, Want.Pitch);
	MoveMouse(CountsFor(Yaw, LookDegPerCount.X, 0.06, MaxDegPerSec), CountsFor(Pitch, LookDegPerCount.Y, 0.06, MaxDegPerSec));
	const bool bClose = FMath::Abs(Yaw) <= ToleranceDeg && FMath::Abs(Pitch) <= ToleranceDeg;
	SettledFor = bClose ? SettledFor + Delta : 0.0;
	return bClose && SettledFor > 0.12;
}

void FDNIPlaytestRunner::LookAt(const FString& What, TFunction<FVector()> Point, double ToleranceDeg)
{
	Do(TEXT("look at ") + What, 12.0, [this, Where = MoveTemp(Point), ToleranceDeg]()
	{
		FVector Eye;
		FRotator View;
		PC->GetPlayerViewPoint(Eye, View);
		return SteerView((Where() - Eye).Rotation(), ToleranceDeg, 160.0);
	});
}

void FDNIPlaytestRunner::LookTo(const FString& What, const FRotator& View, double ToleranceDeg)
{
	Do(TEXT("look ") + What, 12.0, [this, View, ToleranceDeg]() { return SteerView(View, ToleranceDeg, 160.0); });
}

void FDNIPlaytestRunner::WalkTo(const FString& What, const FVector2D& Target, double Radius, bool bRequired, bool bSweepView)
{
	struct FWalk
	{
		bool bStarted = false;
		FVector2D Goal = FVector2D::ZeroVector;
		double StuckClock = 0.0;
		FVector2D StuckFrom = FVector2D::ZeroVector;
		int32 Stucks = 0;
		double BackUntil = -1.0;
		bool bReplan = false;
	};
	const TSharedRef<FWalk> Walk = MakeShared<FWalk>();

	Do(TEXT("walk to ") + What, 60.0, [this, Walk, What, Target, Radius, bRequired, bSweepView]() -> bool
	{
		// True when the walk is simply skipped, false when the step has been aborted.
		const auto GiveUp = [&](const FString& Why)
		{
			SetKey(EKeys::W, false);
			SetKey(EKeys::S, false);
			const FString Text = FString::Printf(TEXT("could not walk to %s: %s"), *What, *Why);
			if (bRequired)
			{
				AbortStep(Text);
			}
			else
			{
				Report.Note(Text);
			}
			return !bRequired;
		};

		const FVector2D Here = At2D();
		if (!Walk->bStarted)
		{
			Walk->bStarted = true;
			BuildGrid();
			if (!NearestFree(Target, 80.0, Walk->Goal))
			{
				return GiveUp(FString::Printf(TEXT("no standing room within 80 cm of (%.0f, %.0f)"), Target.X, Target.Y));
			}
			if (FVector2D::Distance(Walk->Goal, Target) > 1.0)
			{
				Report.Note(FString::Printf(TEXT("%s: (%.0f, %.0f) is occupied, using (%.0f, %.0f)"), *What, Target.X, Target.Y, Walk->Goal.X, Walk->Goal.Y));
			}
			Walk->StuckFrom = Here;
			Walk->bReplan = true;
		}
		if (Now < Walk->BackUntil)
		{
			SetKey(EKeys::W, false);
			SetKey(EKeys::S, true);
			return false;
		}
		SetKey(EKeys::S, false);
		if (Walk->bReplan)
		{
			Walk->bReplan = false;
			Path = FGridPath();
			if (!FindPath(Here, Walk->Goal, 0.0, Path.Points))
			{
				return GiveUp(TEXT("no way through"));
			}
		}

		const double Speed = Body->GetVelocity().Size2D();
		const double GoalDistance = FVector2D::Distance(Here, Walk->Goal);
		if (GoalDistance <= Radius)
		{
			SetKey(EKeys::W, false);
			return Speed < 5.0;
		}

		while (Path.Next < Path.Points.Num() - 1
			&& (FVector2D::Distance(Here, Path.Points[Path.Next]) < 22.0 || StraightIsClear(Here, Path.Points[Path.Next + 1])))
		{
			++Path.Next;
		}
		const bool bLastLeg = Path.Next >= Path.Points.Num() - 1;
		const FVector2D Way = Path.Points[Path.Next] - Here;
		const double WantYaw = FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X));
		const double Pitch = bSweepView ? 24.0 * FMath::Sin(Now * 1.4) : -4.0;

		// Turning while sliding over the last few centimetres would only spin.
		const bool bHoldCourse = bLastLeg && GoalDistance < 14.0 && Speed > 30.0;
		const double YawError = FMath::Abs(FMath::FindDeltaAngleDegrees(PC->GetControlRotation().Yaw, WantYaw));
		if (!bHoldCourse)
		{
			SteerView(FRotator(Pitch, WantYaw, 0.0), 0.5, 220.0);
		}

		// How far the body slides after W is let go, from its own braking numbers.
		const UCharacterMovementComponent* Move = Body->GetCharacterMovement();
		const double Brake = FMath::Max<double>(Move->BrakingDecelerationWalking, 1.0);
		const double Drag = Move->GroundFriction * Move->BrakingFrictionFactor;
		const double Slide = Drag > 0.01
			? Speed / Drag - Brake / (Drag * Drag) * FMath::Loge(1.0 + Drag * Speed / Brake)
			: Speed * Speed / (2.0 * Brake);

		const bool bForward = YawError < 30.0 && !bHoldCourse && (!bLastLeg || GoalDistance > Slide + 0.4 * Radius);
		SetKey(EKeys::W, bForward);

		if (!bForward || GoalDistance < Radius + 25.0)
		{
			Walk->StuckClock = 0.0;
			Walk->StuckFrom = Here;
			return false;
		}
		Walk->StuckClock += Delta;
		if (Walk->StuckClock < 1.0)
		{
			return false;
		}
		const bool bStuck = FVector2D::Distance(Here, Walk->StuckFrom) < 20.0;
		Walk->StuckClock = 0.0;
		Walk->StuckFrom = Here;
		if (bStuck)
		{
			NoteStuck(What);
			if (++Walk->Stucks > 4)
			{
				return GiveUp(TEXT("stuck five times"));
			}
			FIntPoint Ahead;
			if (CellOf(Here + Way.GetSafeNormal() * 36.0, Ahead))
			{
				GridFree[Ahead.Y * GridSize.X + Ahead.X] = 0;
			}
			Walk->BackUntil = Now + 0.5;
			Walk->bReplan = true;
		}
		return false;
	});
}

void FDNIPlaytestRunner::CalibrateLook()
{
	constexpr int32 Frames = 10;
	constexpr int32 CountsX = 20;
	constexpr int32 CountsY = 10;
	const TSharedRef<FRotator> Before = MakeShared<FRotator>(FRotator::ZeroRotator);

	Once(TEXT("note the view"), [this, Before]() { *Before = PC->GetControlRotation(); });
	Pulse(CountsX, 0, Frames);
	Wait(0.2);
	Once(TEXT("measure turning"), [this, Before]()
	{
		const double Turned = FMath::FindDeltaAngleDegrees(Before->Yaw, PC->GetControlRotation().Yaw);
		Report.Check(TEXT("mouse_right_turns_right"), Turned > 0.5, FString::Printf(TEXT("%d counts turned the view %.2f deg"), CountsX * Frames, Turned));
		if (FMath::Abs(Turned) > 0.5)
		{
			LookDegPerCount.X = Turned / (CountsX * Frames);
		}
		*Before = PC->GetControlRotation();
	});
	Pulse(0, CountsY, Frames);
	Wait(0.2);
	Once(TEXT("measure looking up"), [this, Before]()
	{
		const double Raised = FMath::FindDeltaAngleDegrees(Before->Pitch, PC->GetControlRotation().Pitch);
		Report.Check(TEXT("mouse_up_looks_up"), Raised > 0.25, FString::Printf(TEXT("%d counts raised the view %.2f deg"), CountsY * Frames, Raised));
		if (FMath::Abs(Raised) > 0.25)
		{
			LookDegPerCount.Y = Raised / (CountsY * Frames);
		}
		Report.Value(TEXT("look_degrees_per_count_x"), LookDegPerCount.X);
		Report.Value(TEXT("look_degrees_per_count_y"), LookDegPerCount.Y);
	});
}

FString FDNIPlaytestRunner::ScreenshotPath(const FString& Name)
{
	return FPaths::Combine(OutputDir, TEXT("shots"), FString::Printf(TEXT("%02d_%s.png"), ++ShotNumber, *Name));
}

void FDNIPlaytestRunner::Shot(const FString& Name)
{
	struct FShot
	{
		FString File;
		double AskedAt = 0.0;
	};
	const TSharedRef<FShot> Picture = MakeShared<FShot>();
	Do(TEXT("screenshot ") + Name, 60.0, [this, Picture, Name]()
	{
		if (Picture->File.IsEmpty())
		{
			if (FScreenshotRequest::IsScreenshotRequested())
			{
				return false;
			}
			Picture->File = ScreenshotPath(Name);
			Picture->AskedAt = FPlatformTime::Seconds();
			FScreenshotRequest::RequestScreenshot(Picture->File, true, false);
			return false;
		}
		if (IFileManager::Get().FileSize(*Picture->File) > 0)
		{
			Report.Screenshot(TEXT("shots/") + FPaths::GetCleanFilename(Picture->File));
			return true;
		}
		// A missing picture is a failure, but not a reason to skip the rest of the step.
		if (FPlatformTime::Seconds() - Picture->AskedAt > 15.0)
		{
			Report.Fail(TEXT("no screenshot file appeared: ") + Picture->File);
			return true;
		}
		return false;
	});
}

FVector FDNIPlaytestRunner::Feet() const
{
	return Body->GetActorLocation() - FVector(0.0, 0.0, Body->GetSimpleCollisionHalfHeight());
}

FVector2D FDNIPlaytestRunner::At2D() const
{
	return FVector2D(Body->GetActorLocation());
}

bool FDNIPlaytestRunner::Probe(const FVector& From, const FVector& To, ECollisionChannel Channel, FHitResult& Hit, const AActor* AlsoIgnore) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIPlaytest), /*bTraceComplex*/ true);
	Params.AddIgnoredActor(Body.Get());
	if (AlsoIgnore)
	{
		Params.AddIgnoredActor(AlsoIgnore);
	}
	return World->LineTraceSingleByChannel(Hit, From, To, Channel, Params);
}

FString FDNIPlaytestRunner::Describe(const AActor* Actor, const UPrimitiveComponent* Component)
{
	const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Component);
	const FString MeshName = Mesh && Mesh->GetStaticMesh() ? Mesh->GetStaticMesh()->GetName() : GetNameSafe(Component);
	return FString::Printf(TEXT("%s (%s)"), *MeshName, *GetNameSafe(Actor));
}

// ---------------------------------------------------------------- buttons on screen

TSharedPtr<SWidget> FDNIPlaytestRunner::FindText(const FString& Text) const
{
	TFunction<TSharedPtr<SWidget>(const TSharedRef<SWidget>&)> Search = [&](const TSharedRef<SWidget>& Widget) -> TSharedPtr<SWidget>
	{
		if (!Widget->GetVisibility().IsVisible())
		{
			return nullptr;
		}
		const bool bMatch = Text.StartsWith(TEXT("#"))
			? Widget->GetTag() == FName(*Text.RightChop(1))
			: Widget->GetType() == TEXT("STextBlock") && StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString() == Text;
		if (bMatch && Widget->GetCachedGeometry().GetAbsoluteSize().X > 1.0)
		{
			return Widget;
		}
		FChildren* Children = Widget->GetChildren();
		for (int32 i = 0; Children && i < Children->Num(); ++i)
		{
			if (const TSharedPtr<SWidget> Found = Search(Children->GetChildAt(i)))
			{
				return Found;
			}
		}
		return nullptr;
	};
	for (const TSharedRef<SWindow>& Window : FSlateApplication::Get().GetInteractiveTopLevelWindows())
	{
		if (const TSharedPtr<SWidget> Found = Search(Window))
		{
			return Found;
		}
	}
	return nullptr;
}

void FDNIPlaytestRunner::Click(const FString& Text, double Timeout)
{
	const TSharedRef<int32> Stage = MakeShared<int32>(0);
	const TSharedRef<FVector2D> At = MakeShared<FVector2D>(FVector2D::ZeroVector);
	Do(FString::Printf(TEXT("click \"%s\""), *Text), Timeout, [this, Text, Stage, At]()
	{
		FSlateApplication& Slate = FSlateApplication::Get();
		const auto Event = [&At](bool bDown, const FKey& Key)
		{
			TSet<FKey> Down;
			if (bDown)
			{
				Down.Add(EKeys::LeftMouseButton);
			}
			return FPointerEvent(0, *At, *At, Down, Key, 0.f, FModifierKeysState());
		};
		switch ((*Stage)++)
		{
		case 0:
			if (const TSharedPtr<SWidget> Widget = FindText(Text))
			{
				*At = FVector2D(Widget->GetCachedGeometry().GetAbsolutePositionAtCoordinates(FVector2D(0.5, 0.5)));
				Slate.ProcessMouseMoveEvent(Event(false, FKey()));
			}
			else
			{
				*Stage = 0;
			}
			return false;
		case 1:
			Slate.ProcessMouseButtonDownEvent(nullptr, Event(true, EKeys::LeftMouseButton));
			return false;
		default:
			Slate.ProcessMouseButtonUpEvent(Event(false, EKeys::LeftMouseButton));
			return true;
		}
	});
	Wait(0.6);
}

// ---------------------------------------------------------------- reading the world

ADNICropPlant* FDNIPlaytestRunner::Plant(int32 Spot) const
{
	return Bed.IsValid() ? Bed->GetPlant(Spot) : nullptr;
}

TArray<int32> FDNIPlaytestRunner::Planted() const
{
	TArray<int32> Out;
	for (int32 Spot = 0; Spot < ADNICropBed::SpotCount; ++Spot)
	{
		if (const ADNICropPlant* Here = Plant(Spot); Here && Here->IsPlanted())
		{
			Out.Add(Spot);
		}
	}
	return Out;
}

TArray<float> FDNIPlaytestRunner::GrowthNow() const
{
	TArray<float> Out;
	for (int32 Spot = 0; Spot < ADNICropBed::SpotCount; ++Spot)
	{
		Out.Add(Plant(Spot) ? Plant(Spot)->GetGrowth() : -1.f);
	}
	return Out;
}

FString FDNIPlaytestRunner::Growth() const
{
	TArray<FString> Parts;
	for (const int32 Spot : Planted())
	{
		const ADNICropPlant* P = Plant(Spot);
		Parts.Add(FString::Printf(TEXT("spot %d: growth %.3f light %.3f water %.2f ripe %d"), Spot, P->GetGrowth(), P->GetReceivedIntensity(), P->GetMoisture(), P->GetRipeFruitCount()));
	}
	return Parts.IsEmpty() ? TEXT("nothing planted") : FString::Join(Parts, TEXT("; "));
}

FVector FDNIPlaytestRunner::PlantCentre(int32 Spot) const
{
	return Plant(Spot) ? Plant(Spot)->GetReceptorBounds().GetCenter() : DNICavern::BedCentre + FVector(0.0, 0.0, 60.0);
}

TArray<FString> FDNIPlaytestRunner::Describe() const
{
	TArray<FString> Out;
	Out.Add(FString::Printf(TEXT("money %d"), Money()));
	if (const UDNIInventoryComponent* Items = Bag())
	{
		for (int32 i = 0; i < UDNIInventoryComponent::TotalSlots; ++i)
		{
			if (!Items->GetSlot(i).IsEmpty())
			{
				Out.Add(FString::Printf(TEXT("slot %d: %d %s"), i, Items->GetSlot(i).Count, *Items->GetSlot(i).Item.ToString()));
			}
		}
	}
	for (const FName Milestone : { DNIMilestones::FirstHarvest, DNIMilestones::FirstSale, DNIMilestones::MountPlaced, DNIMilestones::LinePowered, DNIMilestones::LedgeOpened })
	{
		Out.Add(FString::Printf(TEXT("%s %s"), *Milestone.ToString(), Farm() && Farm()->Has(Milestone) ? TEXT("yes") : TEXT("no")));
	}
	Out.Add(FString::Printf(TEXT("can %.2f"), Body.IsValid() ? Body->GetWaterFraction() : -1.f));
	for (int32 Spot = 0; Spot < ADNICropBed::SpotCount; ++Spot)
	{
		if (const ADNICropPlant* P = Plant(Spot))
		{
			Out.Add(FString::Printf(TEXT("spot %d: %s"), Spot, P->IsPlanted() ? TEXT("planted") : TEXT("empty")));
		}
	}
	TArray<FString> Built;
	for (TActorIterator<AActor> It(World.Get()); It; ++It)
	{
		if (const IDNISaveable* Saveable = Cast<IDNISaveable>(*It); Saveable && Saveable->GetSaveId().IsNone() && !It->HasAnyFlags(RF_Transient))
		{
			FString Line = FString::Printf(TEXT("%s at %s yaw %.0f"), *It->GetClass()->GetName(), *It->GetActorLocation().ToCompactString(), It->GetActorRotation().Yaw);
			if (const ADNIMirror* Mirror = Cast<ADNIMirror>(*It))
			{
				Line += FString::Printf(TEXT(" aim %.1f %.1f"), Mirror->GetAim().X, Mirror->GetAim().Y);
			}
			Built.Add(Line);
		}
	}
	Built.Sort();
	Out.Append(Built);
	return Out;
}

// ---------------------------------------------------------------- things a player does

void FDNIPlaytestRunner::Hold(FName Item)
{
	Once(TEXT("take out the ") + Item.ToString(), [this, Item]()
	{
		static const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
		static_assert(UE_ARRAY_COUNT(Numbers) >= UDNIInventoryComponent::HotbarSlots, "a number key for every hotbar slot");
		for (int32 i = 0; Bag() && i < UDNIInventoryComponent::HotbarSlots; ++i)
		{
			if (!Bag()->GetSlot(i).IsEmpty() && Bag()->GetSlot(i).Item == Item)
			{
				PressKey(Numbers[i]);
				Do(FString::Printf(TEXT("the number key puts the %s in hand"), *Item.ToString()), 3.0, [this, Item]() { return Bag() && Bag()->GetHeld().Item == Item; });
				return;
			}
		}
		AbortStep(FString::Printf(TEXT("no %s on the hotbar"), *Item.ToString()));
	});
}

void FDNIPlaytestRunner::StandInShaft()
{
	Hold(DNIItems::HandMirror);
	const TSharedRef<int32> Try = MakeShared<int32>(0);
	const TSharedRef<double> Best = MakeShared<double>(0.0);
	const TSharedRef<TFunction<void()>> Attempt = MakeShared<TFunction<void()>>();
	*Attempt = [this, Try, Best, Attempt]()
	{
		const FVector2D ToBed = (FVector2D(DNICavern::BedCentre) - FVector2D(ShaftAt(EyeToMirror))).GetSafeNormal();
		const FVector2D Side(-ToBed.Y, ToBed.X);
		static const FVector2D Shifts[] = { { 0, 0 }, { -25, 0 }, { 25, 0 }, { 0, 25 }, { 0, -25 }, { -50, 0 }, { 50, 0 }, { 0, 50 }, { 0, -50 } };
		const FVector2D Base = MirrorStand.IsZero() ? HandMirrorSpot : MirrorStand;
		const FVector2D Spot = Base + ToBed * Shifts[*Try].X + Side * Shifts[*Try].Y;
		WalkTo(TEXT("the light"), Spot, 10.0, true);
		LookAt(TEXT("the bed"), [this]() { return PlantCentre(Planted().IsEmpty() ? 2 : Planted()[0]); }, 1.5);
		Wait(0.6);
		Once(TEXT("is there light on the glass"), [this, Try, Best, Attempt, Spot]()
		{
			const double Caught = Body->GetHandMirrorLight();
			*Best = FMath::Max(*Best, Caught);
			if (Caught > 0.3)
			{
				MirrorStand = Spot;
				Report.Value(TEXT("shaft_on_hand_mirror"), Caught);
				Report.Value(TEXT("standing_places_tried"), static_cast<double>(*Try + 1));
			}
			else if (++*Try < UE_ARRAY_COUNT(Shifts))
			{
				(*Attempt)();
			}
			else
			{
				AbortStep(FString::Printf(TEXT("nowhere near the shaft did the hand mirror catch more than %.2f of it"), *Best));
			}
		});
	};
	Once(TEXT("find the light"), [Attempt]() { (*Attempt)(); });
}

void FDNIPlaytestRunner::Refill()
{
	Hold(DNIItems::WateringCan);
	const FVector2D Pool(DNICavern::DripPool);
	const FVector2D Stand = Pool + (FVector2D(0.0, 0.0) - Pool).GetSafeNormal() * 190.0;
	WalkTo(TEXT("the drip pool"), Stand, 30.0, true);
	LookAt(TEXT("the water"), []() { return DNICavern::DripPool + FVector(0.0, -60.0, 10.0); }, 2.0);
	Wait(0.3);
	PressKey(EKeys::E);
	Do(TEXT("the can fills"), 8.0, [this]() { return Body->GetWaterFraction() > 0.95f; });
}

void FDNIPlaytestRunner::WaterAll(double Enough)
{
	const TSharedRef<TFunction<void()>> Next = MakeShared<TFunction<void()>>();
	const TSharedRef<int32> Refills = MakeShared<int32>(0);
	*Next = [this, Next, Refills, Enough]()
	{
		const int32* Dry = nullptr;
		const TArray<int32> Spots = Planted();
		for (const int32& Spot : Spots)
		{
			if (Plant(Spot)->GetMoisture() < Enough && !Dry)
			{
				Dry = &Spot;
			}
		}
		if (!Dry)
		{
			return;
		}
		if (Body->GetWaterFraction() < 0.03f)
		{
			if (++*Refills > 3)
			{
				AbortStep(TEXT("three full cans were not enough; ") + Growth());
				return;
			}
			Refill();
			Once(TEXT("go on watering"), [Next]() { (*Next)(); });
			return;
		}
		const int32 Spot = *Dry;
		Hold(DNIItems::WateringCan);
		WalkTo(TEXT("the bed"), FVector2D(Bed->GetActorLocation()) + FVector2D(-BedReach, Plant(Spot)->GetActorLocation().Y - Bed->GetActorLocation().Y), 18.0, true);
		LookAt(TEXT("the soil"), [this, Spot]() { return Plant(Spot)->GetActorLocation(); }, 2.0);
		const TSharedRef<FVector4> Was = MakeShared<FVector4>(Plant(Spot)->GetMoisture(), Body->GetWaterFraction(), 0.0, 0.0);
		Once(TEXT("pour"), [this, Spot, Was]()
		{
			*Was = FVector4(Plant(Spot)->GetMoisture(), Body->GetWaterFraction(), Now, 0.0);
			SetKey(EKeys::LeftMouseButton, true);
		});
		// Well past enough, or the first plant has dried below it again by the time the last one is done.
		const double Full = FMath::Max(Enough + 0.05, 0.95);
		Do(FString::Printf(TEXT("water spot %d"), Spot), 15.0, [this, Spot, Full]()
		{
			return Plant(Spot)->GetMoisture() >= Full || Body->GetWaterFraction() < 0.03f;
		});
		Once(TEXT("how it went"), [this, Spot, Was]()
		{
			FVector Eye;
			FRotator View;
			PC->GetPlayerViewPoint(Eye, View);
			FHitResult Hit;
			FCollisionQueryParams Params;
			Params.AddIgnoredActor(Body.Get());
			for (TActorIterator<ADNICropPlant> It(World.Get()); It; ++It)
			{
				Params.AddIgnoredActor(*It);
			}
			World->LineTraceSingleByChannel(Hit, Eye, Eye + View.Vector() * 400.0, ECC_Visibility, Params);
			Report.Note(FString::Printf(TEXT("poured on spot %d for %.1f s: soil %.2f -> %.2f, can %.2f -> %.2f, water lands on %s, %s from the plant's foot, player at %s"), Spot, Now - Was->Z,
				Was->X, Plant(Spot)->GetMoisture(), Was->Y, Body->GetWaterFraction(), *Describe(Hit.GetActor(), Hit.GetComponent()),
				*(Hit.ImpactPoint - Plant(Spot)->GetActorLocation()).ToCompactString(), *Feet().ToCompactString()));
		});
		Once(TEXT("stop pouring"), [this, Next]() { SetKey(EKeys::LeftMouseButton, false); Wait(0.3); Once(TEXT("next spot"), [Next]() { (*Next)(); }); });
	};
	Once(TEXT("water what is dry"), [Next]() { (*Next)(); });
}

void FDNIPlaytestRunner::GrowAll(double Timeout)
{
	const TSharedRef<TFunction<void()>> Round = MakeShared<TFunction<void()>>();
	const double Until = Now + Timeout;
	*Round = [this, Round, Until]()
	{
		StandInShaft();
		Do(TEXT("hold the light on the plants"), 420.0, [this, Until]()
		{
			int32 Target = INDEX_NONE;
			bool bThirsty = false;
			for (const int32 Spot : Planted())
			{
				if (!Plant(Spot)->IsRipe())
				{
					bThirsty |= !Plant(Spot)->IsWet();
					if (Target == INDEX_NONE || Plant(Spot)->GetGrowth() > Plant(Target)->GetGrowth())
					{
						Target = Spot;      // finish the one that is furthest along
					}
				}
			}
			if (Target == INDEX_NONE || bThirsty || Now > Until)
			{
				return true;
			}
			FVector Eye;
			FRotator View;
			PC->GetPlayerViewPoint(Eye, View);
			SteerView((PlantCentre(Target) - Eye).Rotation(), 0.5, 120.0);
			return false;
		});
		Once(TEXT("are they ripe"), [this, Round, Until]()
		{
			const bool bDone = !Planted().ContainsByPredicate([this](int32 Spot) { return !Plant(Spot)->IsRipe(); });
			if (bDone || Now > Until)
			{
				return;
			}
			WaterAll(0.3);
			Once(TEXT("back to the light"), [Round]() { (*Round)(); });
		});
	};
	Once(TEXT("grow"), [Round]() { (*Round)(); });
}

void FDNIPlaytestRunner::PickAll()
{
	const TSharedRef<TFunction<void()>> Next = MakeShared<TFunction<void()>>();
	const TSharedRef<int32> Presses = MakeShared<int32>(0);
	*Next = [this, Next, Presses]()
	{
		int32 Ripe = INDEX_NONE;
		for (const int32 Spot : Planted())
		{
			Ripe = Ripe == INDEX_NONE && Plant(Spot)->GetRipeFruitCount() > 0 ? Spot : Ripe;
		}
		if (Ripe == INDEX_NONE || ++*Presses > 40)
		{
			return;
		}
		WalkTo(TEXT("the ripe plant"), FVector2D(Bed->GetActorLocation()) + FVector2D(-BedReach, Plant(Ripe)->GetActorLocation().Y - Bed->GetActorLocation().Y), 18.0, true);
		const TSharedRef<int32> Before = MakeShared<int32>(0);
		Once(TEXT("choose a tomato"), [this, Ripe, Before]()
		{
			*Before = Carried(DNIItems::Tomato);
			for (int32 i = 0; i < Plant(Ripe)->GetFruitCount(); ++i)
			{
				if (Plant(Ripe)->CanPickFruit(i))
				{
					LookAt(TEXT("a tomato"), [this, Ripe, i]() { return Plant(Ripe)->GetFruitLocation(i); }, 2.0);
					break;
				}
			}
		});
		PressKey(EKeys::E);
		Do(TEXT("the tomato lands in the bag"), 3.0, [this, Before]() { return Carried(DNIItems::Tomato) > *Before; });
		Once(TEXT("next tomato"), [Next]() { (*Next)(); });
	};
	Once(TEXT("pick what is ripe"), [Next]() { (*Next)(); });
}

void FDNIPlaytestRunner::OpenLift()
{
	WalkTo(TEXT("the lift"), FVector2D(DNICavern::Lift) + FVector2D(0.0, 200.0), 25.0, true);
	LookAt(TEXT("the bell"), [this]() { return Lift->GetNotePoint(); }, 1.5);
	Wait(0.3);
	Shot(TEXT("at_the_lift"));
	PressKey(EKeys::E);
	Wait(0.8);
}

void FDNIPlaytestRunner::NoteFarm(const FString& Prefix)
{
	Once(TEXT("note the farm"), [this, Prefix]()
	{
		Report.Value(Prefix + TEXT("_plants"), Growth());
		Report.Value(Prefix + TEXT("_money"), static_cast<double>(Money()));
		Report.Value(Prefix + TEXT("_tomatoes"), static_cast<double>(Carried(DNIItems::Tomato)));
	});
}

// ---------------------------------------------------------------- walking map

bool FDNIPlaytestRunner::CellOf(const FVector2D& P, FIntPoint& Out) const
{
	Out = FIntPoint(FMath::FloorToInt32((P.X - GridMin.X) / CellSize), FMath::FloorToInt32((P.Y - GridMin.Y) / CellSize));
	return Out.X >= 0 && Out.Y >= 0 && Out.X < GridSize.X && Out.Y < GridSize.Y;
}

FVector2D FDNIPlaytestRunner::CellCentre(const FIntPoint& C) const
{
	return GridMin + FVector2D((C.X + 0.5) * CellSize, (C.Y + 0.5) * CellSize);
}

void FDNIPlaytestRunner::BuildGrid()
{
	GridSize = FIntPoint(FMath::CeilToInt32((GridMax.X - GridMin.X) / CellSize), FMath::CeilToInt32((GridMax.Y - GridMin.Y) / CellSize));
	const int32 Cells = GridSize.X * GridSize.Y;
	GridFree.Init(0, Cells);
	GridHeight.Init(0.f, Cells);
	GridClearance.Init(0.f, Cells);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIPlaytestGrid), false);
	Params.AddIgnoredActor(Body.Get());
	const double HalfHeight = FMath::Max(Body->GetSimpleCollisionHalfHeight() - 0.5 * StepOver, GridBodyRadius);
	const FCollisionShape Standing = FCollisionShape::MakeCapsule(static_cast<float>(GridBodyRadius), static_cast<float>(HalfHeight));
	for (int32 i = 0; i < Cells; ++i)
	{
		const FVector2D At = CellCentre(FIntPoint(i % GridSize.X, i / GridSize.X));
		FHitResult Ground;
		bool bGround = World->LineTraceSingleByChannel(Ground, FVector(At.X, At.Y, GridTop), FVector(At.X, At.Y, GridBottom), ECC_Pawn, Params)
			&& !Ground.bStartPenetrating && Ground.ImpactNormal.Z > 0.65;
		if (bGround && bBeta2 && !bValley && Ground.ImpactPoint.Z > 1500.0)	// (FLOW) the farm floor is z 0; PlayerStart is now up the slope
		{
			// A deck far above a lower floor (the Hollow's lift yard at the surface, 22 m over the farm by the lift):
			// the player walks the floor underneath. Step down through the deck (at most 10 m thick) and look for that floor.
			for (double Z = Ground.ImpactPoint.Z - 30.0; Z > 150.0; Z -= 50.0)	// down to just above the farm floor (yard and hills can be thick)
			{
				FHitResult Floor;
				if (!World->LineTraceSingleByChannel(Floor, FVector(At.X, At.Y, Z), FVector(At.X, At.Y, -120.0), ECC_Pawn, Params))
				{
					break;	// nothing below: the deck is the ground
				}
				if (Floor.bStartPenetrating)
				{
					continue;	// still inside the deck
				}
				if (Floor.ImpactNormal.Z > 0.65 && Floor.Distance > 250.0 && FMath::Abs(Floor.ImpactPoint.Z) < 300.0)	// the farm floor's level
				{
					Ground = Floor;	// a floor with standing headroom under the deck
				}
				break;
			}
		}
		if (bGround)
		{
			GridHeight[i] = static_cast<float>(Ground.ImpactPoint.Z);
			// Raised by a step's height: what the player can step over is not in the way.
			const FVector Centre(At.X, At.Y, Ground.ImpactPoint.Z + StepOver + HalfHeight);
			GridFree[i] = World->OverlapBlockingTestByChannel(Centre, FQuat::Identity, ECC_Pawn, Standing, Params) ? 0 : 1;
		}
	}

	// Keep only ground connected to the player.
	TArray<uint8> Reached;
	Reached.Init(0, Cells);
	TArray<int32> Edge;
	FVector2D StartAt;
	FIntPoint StartCell;
	if (NearestFree(At2D(), 80.0, StartAt) && CellOf(StartAt, StartCell))
	{
		Edge.Add(StartCell.Y * GridSize.X + StartCell.X);
		Reached[Edge[0]] = 1;
	}
	const FIntPoint Neighbours[] = { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) };
	while (Edge.Num() > 0)
	{
		const int32 Cell = Edge.Pop();
		for (const FIntPoint& Offset : Neighbours)
		{
			const FIntPoint N(Cell % GridSize.X + Offset.X, Cell / GridSize.X + Offset.Y);
			const int32 Index = N.Y * GridSize.X + N.X;
			if (N.X >= 0 && N.Y >= 0 && N.X < GridSize.X && N.Y < GridSize.Y && !Reached[Index] && CanStep(Cell, Index))
			{
				Reached[Index] = 1;
				Edge.Add(Index);
			}
		}
	}
	GridFree = MoveTemp(Reached);

	// Distance to the nearest closed cell, in two sweeps.
	for (int32 i = 0; i < Cells; ++i)
	{
		GridClearance[i] = GridFree[i] ? 1.e6f : 0.f;
	}
	const auto Relax = [this](int32 X, int32 Y, int32 Dx, int32 Dy)
	{
		const FIntPoint N(X + Dx, Y + Dy);
		if (N.X >= 0 && N.Y >= 0 && N.X < GridSize.X && N.Y < GridSize.Y)
		{
			float& Here = GridClearance[Y * GridSize.X + X];
			Here = FMath::Min(Here, GridClearance[N.Y * GridSize.X + N.X] + static_cast<float>(CellSize * (Dx && Dy ? 1.414 : 1.0)));
		}
	};
	for (int32 Y = 0; Y < GridSize.Y; ++Y)
	{
		for (int32 X = 0; X < GridSize.X; ++X)
		{
			Relax(X, Y, -1, 0); Relax(X, Y, 0, -1); Relax(X, Y, -1, -1); Relax(X, Y, 1, -1);
		}
	}
	int32 FreeCells = 0;
	for (int32 Y = GridSize.Y - 1; Y >= 0; --Y)
	{
		for (int32 X = GridSize.X - 1; X >= 0; --X)
		{
			Relax(X, Y, 1, 0); Relax(X, Y, 0, 1); Relax(X, Y, 1, 1); Relax(X, Y, -1, 1);
			FreeCells += GridFree[Y * GridSize.X + X];
		}
	}
	for (float& Clearance : GridClearance)
	{
		Clearance += static_cast<float>(GridBodyRadius - 0.5 * CellSize);
	}
	Report.RunValue(TEXT("walkable_square_metres"), FString::Printf(TEXT("%.1f"), FreeCells * CellSize * CellSize / 10000.0));
}

bool FDNIPlaytestRunner::CanStep(int32 From, int32 To) const
{
	return GridFree[To] && FMath::Abs(GridHeight[From] - GridHeight[To]) <= StepOver;
}

bool FDNIPlaytestRunner::StraightIsClear(const FVector2D& From, const FVector2D& To) const
{
	const int32 Samples = FMath::Max(1, FMath::CeilToInt32(FVector2D::Distance(From, To) / (0.4 * CellSize)));
	int32 Last = INDEX_NONE;
	for (int32 i = 0; i <= Samples; ++i)
	{
		FIntPoint C;
		if (!CellOf(FMath::Lerp(From, To, static_cast<double>(i) / Samples), C))
		{
			return false;
		}
		const int32 Index = C.Y * GridSize.X + C.X;
		if (i > 0 && (!GridFree[Index] || (Last != INDEX_NONE && !CanStep(Last, Index))))
		{
			return false;
		}
		Last = GridFree[Index] ? Index : INDEX_NONE;
	}
	return true;
}

bool FDNIPlaytestRunner::NearestFree(const FVector2D& Wanted, double MaxShift, FVector2D& Out) const
{
	FIntPoint C;
	if (CellOf(Wanted, C) && GridFree[C.Y * GridSize.X + C.X])
	{
		Out = Wanted;
		return true;
	}
	double Best = MaxShift;
	bool bFound = false;
	for (int32 i = 0; i < GridFree.Num(); ++i)
	{
		const FVector2D At = CellCentre(FIntPoint(i % GridSize.X, i / GridSize.X));
		const double Distance = FVector2D::Distance(At, Wanted);
		if (GridFree[i] && Distance <= Best)
		{
			Best = Distance;
			Out = At;
			bFound = true;
		}
	}
	return bFound;
}

bool FDNIPlaytestRunner::FindPath(const FVector2D& From, const FVector2D& To, double MinClearance, TArray<FVector2D>& Out) const
{
	Out.Reset();
	FVector2D Start, End;
	FIntPoint StartCell, EndCell;
	if (!NearestFree(From, 80.0, Start) || !NearestFree(To, 80.0, End) || !CellOf(Start, StartCell) || !CellOf(End, EndCell))
	{
		return false;
	}
	const int32 StartIndex = StartCell.Y * GridSize.X + StartCell.X;
	const int32 EndIndex = EndCell.Y * GridSize.X + EndCell.X;

	using FOpen = TPair<double, int32>;
	const auto Nearer = [](const FOpen& A, const FOpen& B) { return A.Key < B.Key; };
	TArray<double> Cost;
	TArray<int32> Previous;
	Cost.Init(UE_BIG_NUMBER, GridFree.Num());
	Previous.Init(INDEX_NONE, GridFree.Num());
	TArray<FOpen> Open;
	Cost[StartIndex] = 0.0;
	Open.HeapPush(FOpen(0.0, StartIndex), Nearer);

	while (Open.Num() > 0)
	{
		FOpen Top;
		Open.HeapPop(Top, Nearer);
		if (Top.Value == EndIndex)
		{
			break;
		}
		if (Top.Key > Cost[Top.Value])
		{
			continue;
		}
		const FIntPoint C(Top.Value % GridSize.X, Top.Value / GridSize.X);
		for (int32 Dy = -1; Dy <= 1; ++Dy)
		{
			for (int32 Dx = -1; Dx <= 1; ++Dx)
			{
				const FIntPoint N(C.X + Dx, C.Y + Dy);
				if ((Dx == 0 && Dy == 0) || N.X < 0 || N.Y < 0 || N.X >= GridSize.X || N.Y >= GridSize.Y)
				{
					continue;
				}
				const int32 Index = N.Y * GridSize.X + N.X;
				const bool bEnds = Index == EndIndex || Index == StartIndex;
				if (!CanStep(Top.Value, Index) || (!bEnds && GridClearance[Index] < MinClearance))
				{
					continue;
				}
				// No squeezing diagonally past a corner.
				if (Dx != 0 && Dy != 0 && (!GridFree[C.Y * GridSize.X + N.X] || !GridFree[N.Y * GridSize.X + C.X]))
				{
					continue;
				}
				const double Crowding = GridClearance[Index] < 55.f ? 2.0 : 1.0;
				const double Through = Top.Key + FMath::Sqrt(static_cast<double>(Dx * Dx + Dy * Dy)) * Crowding;
				if (Through < Cost[Index])
				{
					Cost[Index] = Through;
					Previous[Index] = Top.Value;
					Open.HeapPush(FOpen(Through, Index), Nearer);
				}
			}
		}
	}
	if (EndIndex != StartIndex && Previous[EndIndex] == INDEX_NONE)
	{
		return false;
	}
	for (int32 Index = EndIndex; Index != INDEX_NONE && Index != StartIndex; Index = Previous[Index])
	{
		Out.Insert(CellCentre(FIntPoint(Index % GridSize.X, Index / GridSize.X)), 0);
	}
	Out.Add(End);
	return true;
}

// ---------------------------------------------------------------- watching for trouble

void FDNIPlaytestRunner::NoteStuck(const FString& Where)
{
	++StuckCount;
	const FVector At = Feet();
	const FString Text = FString::Printf(TEXT("stuck at (%.0f, %.0f, %.0f) on the way to %s"), At.X, At.Y, At.Z, *Where);
	TroubleSpots.Add(Text);
	Report.Note(Text);
}

void FDNIPlaytestRunner::Watch()
{
	++WatchedFrames;
	const FVector At = Feet();
	const double FallingBefore = FallingFor;
	FallingFor = Body->GetCharacterMovement()->IsFalling() ? FallingFor + Delta : 0.0;
	if (FallingBefore <= 0.8 && FallingFor > 0.8)
	{
		++FallCount;
		TroubleSpots.Add(FString::Printf(TEXT("in the air for over 0.8 s at (%.0f, %.0f, %.0f)"), At.X, At.Y, At.Z));
	}
	if (FallingFor > 15.0)
	{
		Report.RunFail(FString::Printf(TEXT("the player fell for 15 s and was not brought back, last at (%.0f, %.0f, %.0f)"), At.X, At.Y, At.Z));
		Finish();
		return;
	}

	// Clipping: is anything solid between the body and the eye, or between the eye and the corners of the near plane?
	const APlayerCameraManager* Camera = PC->PlayerCameraManager;
	const UGameViewportClient* Viewport = World->GetGameViewport();
	if (!Camera || !Viewport || PC->GetViewTarget() != Body.Get())
	{
		return;
	}
	const FVector Eye = Camera->GetCameraLocation();
	const FRotationMatrix Axes(Camera->GetCameraRotation());
	const double NearPlane = Camera->GetCameraCacheView().GetFinalPerspectiveNearClipPlane();
	FVector2D Size(16.0, 9.0);
	Viewport->GetViewportSize(Size);
	const double HalfWidth = NearPlane * FMath::Tan(FMath::DegreesToRadians(0.5 * Camera->GetFOVAngle()));
	const double HalfHeight = Size.X > 0.0 ? HalfWidth * Size.Y / Size.X : HalfWidth;

	FHitResult Hit;
	bool bClip = Probe(Body->GetActorLocation(), Eye, ECC_Camera, Hit);
	for (int32 i = 0; i < 4 && !bClip; ++i)
	{
		const FVector Corner = Eye + Axes.GetUnitAxis(EAxis::X) * NearPlane
			+ Axes.GetUnitAxis(EAxis::Y) * ((i & 1) ? HalfWidth : -HalfWidth)
			+ Axes.GetUnitAxis(EAxis::Z) * ((i & 2) ? HalfHeight : -HalfHeight);
		bClip = Probe(Eye, Corner, ECC_Camera, Hit);
	}
	if (bClip)
	{
		++ClipFrames;
		if (FVector::Dist(Eye, LastClipSpot) > 40.0 && TroubleSpots.Num() < 100)
		{
			LastClipSpot = Eye;
			TroubleSpots.Add(FString::Printf(TEXT("camera clips %s at (%.0f, %.0f, %.0f)"), *Describe(Hit.GetActor(), Hit.GetComponent()), Eye.X, Eye.Y, Eye.Z));
		}
	}
}

// ---------------------------------------------------------------- the steps

void FDNIPlaytestRunner::DeclareSteps()
{
	const auto Add = [this](const TCHAR* Name, double Timeout, void (FDNIPlaytestRunner::*Build)())
	{
		FStep& Step = Steps.AddDefaulted_GetRef();
		Step.Number = Steps.Num();
		Step.Name = Name;
		Step.Timeout = Timeout;
		Step.Build = [this, Build]() { (this->*Build)(); };
		Report.Declare(Step.Number, Step.Name);
	};
	if (bAfterClose)
	{
		Add(TEXT("continue after the window was closed"), 90.0, &FDNIPlaytestRunner::StepAfterClose);
		if (!FParse::Param(FCommandLine::Get(), TEXT("DNILastStart")))
		{
			Add(TEXT("quit to the desktop from the pause menu"), 60.0, &FDNIPlaytestRunner::StepQuit);
		}
		return;
	}
	int32 Harvest = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("DNIHarvest="), Harvest))
	{
		DeclareHarvestSteps(Harvest, Add);
		return;
	}
	if (bLineTest)
	{
		DeclareLineSteps(Add);
		return;
	}
	if (bValley)
	{
		DeclareValleySteps(Add);
		return;
	}
	if (bBeta2)
	{
		DeclareBeta2Steps(Add);
		return;
	}
	Add(TEXT("main menu, new game"), 60.0, &FDNIPlaytestRunner::StepNewGame);
	Add(TEXT("plant three seeds"), 90.0, &FDNIPlaytestRunner::StepPlant);
	Add(TEXT("light without water grows nothing"), 90.0, &FDNIPlaytestRunner::StepLightOnly);
	Add(TEXT("water without light grows nothing"), 120.0, &FDNIPlaytestRunner::StepWaterOnly);
	Add(TEXT("hand mirror and water ripen the plants"), 420.0, &FDNIPlaytestRunner::StepGrow);
	Add(TEXT("pick every tomato"), 180.0, &FDNIPlaytestRunner::StepHarvest);
	Add(TEXT("sell at the lift"), 90.0, &FDNIPlaytestRunner::StepSell);
	Add(TEXT("buy the mounted mirror"), 90.0, &FDNIPlaytestRunner::StepBuyMount);
	Add(TEXT("place and aim the mounted mirror"), 120.0, &FDNIPlaytestRunner::StepPlaceMount);
	Add(TEXT("pick the mounted mirror up and use it elsewhere"), 240.0, &FDNIPlaytestRunner::StepMoveMount);
	Add(TEXT("crops grow while nobody holds anything"), 150.0, &FDNIPlaytestRunner::StepUnattended);
	Add(TEXT("save, leave, continue"), 120.0, &FDNIPlaytestRunner::StepSaveAndReload);
	Add(TEXT("the shop sells only what is released"), 60.0, &FDNIPlaytestRunner::StepShopList);
	Add(TEXT("read the letters without a pause"), 90.0, &FDNIPlaytestRunner::StepLetters);
	Add(TEXT("walk the farm, fill the can"), 300.0, &FDNIPlaytestRunner::StepRoam);
}

void FDNIPlaytestRunner::StepNewGame()
{
	Once(TEXT("look at the menu"), [this]()
	{
		Report.Check(TEXT("nothing_started_yet"), Saves() && !Saves()->IsPlaying(), TEXT("no farm is loaded before the player chooses"));
		// Empty the test slots, so New game is a first game.
		for (int32 Slot = 0; Saves() && Slot < UDNISaveSubsystem::SlotCount; ++Slot)
		{
			Saves()->DeleteSlot(Slot);
		}
	});
	Shot(TEXT("main_menu"));
	Click(NewGameText);
	Wait(2.0);
	Shot(TEXT("customise"));
	Once(TEXT("get past the mirror, if it is shown"), [this]()
	{
		if (!Saves()->IsPlaying() && !Saves()->IsStarting())
		{
			Click(CustomiseDone);
		}
	});
	Do(TEXT("the game starts"), 20.0, [this]() { return Saves()->IsPlaying() && PC.IsValid() && Body.IsValid(); });
	Wait(1.5);
	Once(TEXT("look at the start"), [this]()
	{
		const FVector At = Feet();
		Report.Value(TEXT("feet"), At);
		Report.Check(TEXT("standing"), Body->GetCharacterMovement()->IsMovingOnGround(), TEXT("the movement component is walking on ground"));
		if (!bBeta2)	// the Hollow's start is checked in its own step 2
		{
			const double FromStart = FVector::Dist2D(At, DNICavern::PlayerStart);
			Report.Check(TEXT("at_player_start"), FromStart < 60.0, FString::Printf(TEXT("%.0f cm from the contract's start"), FromStart));
		}
		// Beta 2 starts with 45 coins (Beta 3) (DNIStorySubsystem StartCoins); Beta 1 with none.
		// VALLEY: no starting coins (the starter beds are already down).
		Report.Check(TEXT("starting_kit"), Carried(DNIItems::HandMirror) == 1 && Carried(DNIItems::WateringCan) == 1 && Carried(DNIItems::TomatoSeed) == 3 && Money() == (bValley ? 0 : bBeta2 ? 45 : 0),
			FString::Printf(TEXT("mirror %d, can %d, seeds %d, money %d"), Carried(DNIItems::HandMirror), Carried(DNIItems::WateringCan), Carried(DNIItems::TomatoSeed), Money()));
		Report.Check(TEXT("can_is_full"), Body->GetWaterFraction() > 0.99f, FString::Printf(TEXT("%.2f"), Body->GetWaterFraction()));
	});
	CalibrateLook();
	Shot(TEXT("first_view"));
}

void FDNIPlaytestRunner::StepPlant()
{
	Hold(DNIItems::TomatoSeed);
	for (const int32 Spot : { 1, 2, 3 })
	{
		Once(TEXT("plant a seed"), [this, Spot]()
		{
			WalkTo(TEXT("the bed"), FVector2D(Bed->GetActorLocation()) + FVector2D(-BedReach, Plant(Spot)->GetActorLocation().Y - Bed->GetActorLocation().Y), 12.0, true);
			LookAt(TEXT("the planting spot"), [this, Spot]() { return Plant(Spot)->GetActorLocation(); }, 1.0);
			Wait(0.3);
			PressKey(EKeys::LeftMouseButton);
			Do(FString::Printf(TEXT("a seed goes into spot %d"), Spot), 3.0, [this, Spot]() { return Plant(Spot)->IsPlanted(); });
		});
	}
	Once(TEXT("count seeds"), [this]()
	{
		Report.Check(TEXT("seeds_used"), Carried(DNIItems::TomatoSeed) == 0 && Planted().Num() == 3, FString::Printf(TEXT("%d planted, %d seeds left"), Planted().Num(), Carried(DNIItems::TomatoSeed)));
	});
	Shot(TEXT("planted"));
}

void FDNIPlaytestRunner::StepLightOnly()
{
	const TSharedRef<TArray<float>> Before = MakeShared<TArray<float>>();
	StandInShaft();
	LookAt(TEXT("a seedling"), [this]() { return PlantCentre(2); }, 0.5);
	Wait(0.7);
	Once(TEXT("note growth"), [this, Before]()
	{
		*Before = GrowthNow();
		Report.Check(TEXT("light_reaches_plant"), Plant(2)->GetReceivedIntensity() > 0.05f, Growth());
		Report.Check(TEXT("soil_is_dry"), !Plant(2)->IsWet(), Growth());
	});
	Shot(TEXT("light_but_dry"));
	Wait(5.0);
	Once(TEXT("nothing grew"), [this, Before]()
	{
		Report.Check(TEXT("dry_plants_do_not_grow"), GrowthNow() == *Before, TEXT("after 5 s of light: ") + Growth());
	});
}

void FDNIPlaytestRunner::StepWaterOnly()
{
	const TSharedRef<TArray<float>> Before = MakeShared<TArray<float>>();
	WaterAll(0.8);
	Once(TEXT("note growth"), [this, Before]()
	{
		*Before = GrowthNow();
		Report.Check(TEXT("soil_is_wet"), Plant(1)->IsWet() && Plant(2)->IsWet() && Plant(3)->IsWet(), Growth());
		Report.Value(TEXT("water_left"), static_cast<double>(Body->GetWaterFraction()));
	});
	Shot(TEXT("watered_no_light"));
	Wait(5.0);
	Once(TEXT("nothing grew"), [this, Before]()
	{
		Report.Check(TEXT("unlit_plants_do_not_grow"), GrowthNow() == *Before, TEXT("after 5 s of water: ") + Growth());
	});
}

void FDNIPlaytestRunner::StepGrow()
{
	const TSharedRef<double> Started = MakeShared<double>(0.0);
	StandInShaft();
	Once(TEXT("note the start"), [this, Started]() { *Started = Now; });
	LookAt(TEXT("a seedling"), [this]() { return PlantCentre(2); }, 0.5);
	Wait(8.0);
	Once(TEXT("is it growing"), [this]()
	{
		Report.Check(TEXT("light_and_water_grow"), Plant(2)->GetGrowth() > 0.05f, TEXT("after 8 s: ") + Growth());
	});
	Shot(TEXT("growing"));
	GrowAll(380.0);
	Once(TEXT("ripe"), [this, Started]()
	{
		Report.Value(TEXT("seconds_for_all_three"), Now - *Started);
		const bool bAll = !Planted().ContainsByPredicate([this](int32 Spot) { return Plant(Spot)->GetRipeFruitCount() < 1; });
		Report.Check(TEXT("all_three_ripe"), bAll, Growth());
	});
	Shot(TEXT("ripe"));
}

void FDNIPlaytestRunner::StepHarvest()
{
	PickAll();
	Once(TEXT("count tomatoes"), [this]()
	{
		Report.Check(TEXT("fifteen_tomatoes"), Carried(DNIItems::Tomato) >= 15, FString::Printf(TEXT("%d tomatoes"), Carried(DNIItems::Tomato)));
		Report.Check(TEXT("first_harvest_noted"), Farm()->Has(DNIMilestones::FirstHarvest), TEXT("milestone FirstHarvest"));
	});
	Shot(TEXT("harvested"));
	Hold(DNIItems::Tomato);
	Wait(1.0);
	Shot(TEXT("tomato_in_hand"));
}

void FDNIPlaytestRunner::StepSell()
{
	const TSharedRef<int32> Had = MakeShared<int32>(0);
	Once(TEXT("count"), [this, Had]() { *Had = Carried(DNIItems::Tomato); });
	OpenLift();
	Shot(TEXT("shop"));
	Click(SellAllText);
	Wait(1.0);
	Once(TEXT("count the money"), [this, Had]()
	{
		const int32 Price = DNIItems::Find(DNIItems::Tomato)->SellPrice;
		// The first village order in story.json: ten tomatoes, 15 on top.
		const int32 Bonus = *Had >= 10 ? 15 : 0;
		Report.Check(TEXT("paid_for_every_tomato"), *Had > 0 && Carried(DNIItems::Tomato) == 0 && Money() == *Had * Price + Bonus,
			FString::Printf(TEXT("%d tomatoes became %d money, %d left"), *Had, Money(), Carried(DNIItems::Tomato)));
	});
	Shot(TEXT("sold"));
}

void FDNIPlaytestRunner::StepBuyMount()
{
	const TSharedRef<int32> Before = MakeShared<int32>(0);
	Once(TEXT("is the shop still open"), [this, Before]()
	{
		*Before = Money();
		if (!FindText(BuyMountText))
		{
			OpenLift();
		}
	});
	Click(BuyMountText);
	Once(TEXT("paid"), [this, Before]()
	{
		const int32 Price = DNIItems::Find(DNIItems::MirrorMount)->Price;
		Report.Check(TEXT("paid_the_price"), Money() == *Before - Price, FString::Printf(TEXT("%d before, %d after, price %d"), *Before, Money(), Price));
	});
	PressKeyInMenu(EKeys::Escape);
	Wait(0.5);
	Do(TEXT("the lift brings it"), 40.0, [this]() { return Lift->GetPhase() == EDNILiftPhase::Waiting || Carried(DNIItems::MirrorMount) > 0; });
	Shot(TEXT("delivery"));
	Once(TEXT("take it out"), [this]()
	{
		if (Carried(DNIItems::MirrorMount) == 0)
		{
			LookAt(TEXT("the cage"), []() { return DNICavern::Lift + FVector(0.0, 0.0, 60.0); }, 1.5);
			Wait(0.3);
			PressKey(EKeys::E);
		}
	});
	Do(TEXT("the mounted mirror is in the bag"), 5.0, [this]() { return Carried(DNIItems::MirrorMount) == 1; });
}

void FDNIPlaytestRunner::StepPlaceMount()
{
	const TSharedRef<TWeakObjectPtr<ADNIMirror>> Mount = MakeShared<TWeakObjectPtr<ADNIMirror>>();
	const FVector Foot = FVector(ShaftAt(150.0).X, ShaftAt(150.0).Y, 0.0);
	Hold(DNIItems::MirrorMount);
	// From the side away from the bed, so the player is neither in the shaft nor in the beam.
	WalkTo(TEXT("beside the light"), FVector2D(Foot) + FVector2D(-190.0, 120.0), 15.0, true);
	LookAt(TEXT("where the mirror should go"), [Foot]() { return Foot; }, 0.6);
	Do(TEXT("the ghost says it fits"), 5.0, [this]()
	{
		const UDNIPlacementComponent* Placement = Body->FindComponentByClass<UDNIPlacementComponent>();
		return Placement && Placement->IsGhostValid();
	});
	Shot(TEXT("mount_ghost"));
	PressKey(EKeys::LeftMouseButton);
	Wait(1.5);
	Once(TEXT("is it there"), [this, Mount]()
	{
		for (TActorIterator<ADNIMirror> It(World.Get()); It; ++It)
		{
			if (!It->HasAnyFlags(RF_Transient))
			{
				*Mount = *It;
			}
		}
		Report.Check(TEXT("mount_stands"), Mount->IsValid() && Carried(DNIItems::MirrorMount) == 0, Mount->IsValid() ? (*Mount)->GetActorLocation().ToCompactString() : FString(TEXT("no mirror in the world")));
		Report.Check(TEXT("milestone_mount_placed"), Farm()->Has(DNIMilestones::MountPlaced), TEXT("milestone MountPlaced"));
		if (!Mount->IsValid())
		{
			AbortStep(TEXT("nothing to aim"));
			return;
		}
		FVector In;
		float Power = 0.f;
		Optics()->GetIncoming(Mount->Get(), nullptr, In, Power);
		Report.Check(TEXT("shaft_hits_the_glass"), Power > 0.7f, FString::Printf(TEXT("%.2f of the shaft"), Power));
	});
	LookAt(TEXT("the mirror"), [Mount]() { return Mount->IsValid() ? (*Mount)->GetPivotLocation() : FVector::ZeroVector; }, 1.5);
	Wait(0.3);
	PressKey(EKeys::E);
	Do(TEXT("E takes hold of it"), 2.0, [this]() { return PC->IsAdjusting(); });
	Wait(0.6);
	Do(TEXT("aim it at the middle plant"), 30.0, [this, Mount]()
	{
		const FVector Want = PlantCentre(2) - (*Mount)->GetPivotLocation();
		const FRotator Have = (*Mount)->GetBeamDirection(0).Rotation();
		const FRotator Need = Want.Rotation();
		const double Yaw = FMath::FindDeltaAngleDegrees(Have.Yaw, Need.Yaw);
		const double Pitch = FMath::FindDeltaAngleDegrees(Have.Pitch, Need.Pitch);
		MoveMouse(CountsFor(Yaw, LookDegPerCount.X, 0.25, 40.0), CountsFor(Pitch, LookDegPerCount.Y, 0.25, 40.0));
		const bool bClose = FMath::Abs(Yaw) < 0.6 && FMath::Abs(Pitch) < 0.6;
		SettledFor = bClose ? SettledFor + Delta : 0.0;
		return SettledFor > 0.5;
	});
	Once(TEXT("light on the plant"), [this]()
	{
		Report.Check(TEXT("mount_lights_the_plant"), Plant(2)->GetReceivedIntensity() > 0.1f, Growth());
	});
	Shot(TEXT("aiming_the_mount"));
	PressKey(EKeys::E);
	Do(TEXT("E lets go"), 2.0, [this]() { return !PC->IsAdjusting(); });
}

void FDNIPlaytestRunner::StepMoveMount()
{
	const auto TheMount = [this]() -> ADNIMirror*
	{
		for (TActorIterator<ADNIMirror> It(World.Get()); It; ++It)
		{
			if (!It->HasAnyFlags(RF_Transient))
			{
				return *It;
			}
		}
		return nullptr;
	};
	const TSharedRef<int32> MoneyBefore = MakeShared<int32>(0);
	const TSharedRef<FVector> FirstSpot = MakeShared<FVector>(FVector::ZeroVector);
	const auto PickUp = [this, TheMount, MoneyBefore](const TCHAR* Check)
	{
		LookAt(TEXT("the mounted mirror"), [TheMount]() { return TheMount() ? TheMount()->GetPivotLocation() : FVector::ZeroVector; }, 1.5);
		Wait(0.3);
		Once(TEXT("count the money"), [this, MoneyBefore]() { *MoneyBefore = Money(); });
		PressKey(EKeys::F);
		Wait(1.0);
		Once(TEXT("is it back in the bag"), [this, TheMount, MoneyBefore, Check]()
		{
			Report.Check(Check, !TheMount() && Carried(DNIItems::MirrorMount) == 1 && Money() == *MoneyBefore,
				FString::Printf(TEXT("%s, %d in the bag, money %d -> %d"), TheMount() ? TEXT("still standing") : TEXT("gone from the floor"), Carried(DNIItems::MirrorMount), *MoneyBefore, Money()));
		});
	};

	Once(TEXT("where it stands"), [this, TheMount, FirstSpot]()
	{
		if (!TheMount())
		{
			AbortStep(TEXT("there is no mounted mirror to pick up"));
			return;
		}
		*FirstSpot = TheMount()->GetActorLocation();
	});
	PickUp(TEXT("picked_up_free"));

	// Anywhere else will do to prove it can be put down; this is open floor towards the start.
	const FVector Elsewhere(-350.0, 150.0, 0.0);
	Hold(DNIItems::MirrorMount);
	WalkTo(TEXT("beside the new place"), FVector2D(Elsewhere) + FVector2D(-190.0, 120.0), 15.0, true);
	LookAt(TEXT("the new place"), [Elsewhere]() { return Elsewhere; }, 0.6);
	Do(TEXT("the ghost says it fits there"), 5.0, [this]()
	{
		const UDNIPlacementComponent* Placement = Body->FindComponentByClass<UDNIPlacementComponent>();
		return Placement && Placement->IsGhostValid();
	});
	PressKey(EKeys::LeftMouseButton);
	Wait(1.5);
	Once(TEXT("does it stand there"), [this, TheMount, FirstSpot]()
	{
		const bool bThere = TheMount() && FVector::Dist2D(TheMount()->GetActorLocation(), *FirstSpot) > 300.0;
		Report.Check(TEXT("placed_elsewhere"), bThere && Carried(DNIItems::MirrorMount) == 0,
			TheMount() ? FString::Printf(TEXT("%.0f cm from the first place"), FVector::Dist2D(TheMount()->GetActorLocation(), *FirstSpot)) : FString(TEXT("not placed")));
	});
	Shot(TEXT("mount_moved"));
	PickUp(TEXT("picked_up_again"));

	// Back into the sun: placed, taken hold of, aimed and lighting the plant, all as the first time.
	StepPlaceMount();
}

void FDNIPlaytestRunner::StepUnattended()
{
	const TSharedRef<int32> Before = MakeShared<int32>(0);
	const auto RipeNow = [this]()
	{
		int32 Sum = 0;
		for (const int32 Spot : Planted())
		{
			Sum += Plant(Spot)->GetRipeFruitCount();
		}
		return Sum;
	};
	WaterAll(0.9);
	Once(TEXT("note the fruit"), [Before, RipeNow]() { *Before = RipeNow(); });
	WalkTo(TEXT("the lookout ramp"), FVector2D(600.0, 900.0), 40.0, false, true);
	LookAt(TEXT("the farm"), [this]() { return Bed->GetActorLocation() + FVector(0.0, 0.0, 60.0); }, 1.0);
	Shot(TEXT("walked_away"));
	Do(TEXT("fruit grows back by itself"), 60.0, [Before, RipeNow]() { return RipeNow() > *Before; });
	Once(TEXT("count"), [this, Before, RipeNow]()
	{
		Report.Check(TEXT("grows_unattended"), RipeNow() > *Before, Growth());
		Report.Check(TEXT("nobody_near"), FVector::Dist2D(Feet(), Bed->GetActorLocation()) > 300.0, TEXT("player ") + Feet().ToCompactString());
	});
	Shot(TEXT("grown_unattended"));
}

void FDNIPlaytestRunner::StepShopList()
{
	OpenLift();
	Shot(TEXT("shop_after_the_mount"));
	Once(TEXT("read the shelf"), [this]()
	{
		// Every buy button there is, scrolled out of sight or greyed out included, and every item name written anywhere.
		TSet<FName> Offered;
		TSet<FString> Written;
		TFunction<void(const TSharedRef<SWidget>&)> Read = [&](const TSharedRef<SWidget>& Widget)
		{
			if (!Widget->GetVisibility().IsVisible())
			{
				return;
			}
			FString Tag = Widget->GetTag().ToString();
			if (Tag.RemoveFromStart(TEXT("Buy.")))
			{
				Offered.Add(FName(*Tag));
			}
			if (Widget->GetType() == TEXT("STextBlock"))
			{
				Written.Add(StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString());
			}
			FChildren* Children = Widget->GetChildren();
			for (int32 i = 0; Children && i < Children->Num(); ++i)
			{
				Read(Children->GetChildAt(i));
			}
		};
		for (const TSharedRef<SWindow>& Window : FSlateApplication::Get().GetInteractiveTopLevelWindows())
		{
			Read(Window);
		}
		TArray<FString> Wrong;
		for (const FDNIItemDef& Def : DNIItems::All())
		{
			const bool bExpected = DNIItems::IsReleased(Def.Id) && Def.Price > 0;
			const bool bShown = Offered.Contains(Def.Id) || (!bExpected && !DNIItems::IsReleased(Def.Id) && Written.Contains(Def.Name.ToString()));
			if (bExpected != bShown)
			{
				Wrong.Add(Def.Id.ToString() + (bShown ? TEXT(" is shown") : TEXT(" is missing")));
			}
		}
		Report.Check(TEXT("milestone_still_there"), Farm()->Has(DNIMilestones::MountPlaced), TEXT("the mount was placed, so anything it unlocks would show"));
		Report.Check(TEXT("shop_list"), Wrong.IsEmpty(), FString::Printf(TEXT("%d on sale; %s"), Offered.Num(), Wrong.IsEmpty() ? TEXT("as released") : *FString::Join(Wrong, TEXT(", "))));
	});
	PressKeyInMenu(EKeys::Escape);
	Wait(0.5);
}

void FDNIPlaytestRunner::StepLetters()
{
	// A failed engine check froze the game for seconds here once, the first time a letter was laid out.
	const TSharedRef<double> Longest = MakeShared<double>(0.0);
	const TSharedRef<double> Last = MakeShared<double>(0.0);
	WalkTo(TEXT("the notice board"), FVector2D(-780.0, -720.0), 25.0, true);
	LookAt(TEXT("the papers"), []() { return FVector(-780.0, -930.0, 130.0); }, 1.5);
	Wait(0.3);
	PressKey(EKeys::E);
	Wait(1.0);
	Shot(TEXT("letters"));
	for (int32 Round = 0; Round < 3; ++Round)
	{
		for (const TCHAR* Letter : { TEXT("From the top of the lift"), TEXT("SOLD: Garden plot, lower ground") })
		{
			Click(Letter);
			Do(TEXT("watch for a pause"), 5.0, [Longest, Last, Until = MakeShared<double>(0.0)]()
			{
				const double Wall = FPlatformTime::Seconds();
				if (*Until == 0.0)
				{
					*Until = Wall + 0.5;
				}
				else
				{
					*Longest = FMath::Max(*Longest, Wall - *Last);
				}
				*Last = Wall;
				return Wall > *Until;
			});
		}
	}
	Once(TEXT("was there one"), [this, Longest]()
	{
		Report.Check(TEXT("no_pause_in_the_letters"), *Longest < 0.5, FString::Printf(TEXT("longest frame %.0f ms"), *Longest * 1000.0));
	});
	PressKeyInMenu(EKeys::Escape);
	Wait(0.5);
}

void FDNIPlaytestRunner::StepSaveAndReload()
{
	const TSharedRef<TArray<float>> Grown = MakeShared<TArray<float>>();
	Do(TEXT("stand still"), 3.0, [this]() { return Body->GetVelocity().Size() < 1.0; });
	PressKey(EKeys::Escape);
	Do(TEXT("Esc opens the pause menu"), 5.0, [this]() { return FindText(ResumeText).IsValid(); });
	Shot(TEXT("paused"));
	Click(ResumeText);
	Do(TEXT("Resume closes it"), 5.0, [this]() { return !FindText(ResumeText).IsValid() && !PC->IsPaused(); });
	Once(TEXT("take a step"), [this]() { PausedAt = Feet(); SetKey(EKeys::W, true); });
	Wait(0.5);
	Once(TEXT("did it move"), [this]()
	{
		SetKey(EKeys::W, false);
		Report.Check(TEXT("walks_after_resume"), FVector::Dist2D(Feet(), PausedAt) > 20.0, FString::Printf(TEXT("%.0f cm in half a second"), FVector::Dist2D(Feet(), PausedAt)));
	});
	Do(TEXT("stand still again"), 3.0, [this]() { return Body->GetVelocity().Size() < 1.0; });
	PressKey(EKeys::Escape);
	Do(TEXT("Esc opens it again"), 5.0, [this]() { return FindText(LeaveText).IsValid(); });
	Once(TEXT("remember the farm"), [this, Grown]()
	{
		// The game is paused, so nothing changes between here and the save.
		SavedState = Describe();
		SavedFeet = Feet();
		*Grown = GrowthNow();
		Report.Note(FString::Join(SavedState, TEXT(" | ")));
	});
	Click(LeaveText);
	Wait(3.0);
	Do(TEXT("the menu is back"), 60.0, [this]() { return !Saves()->IsPlaying() && World.IsValid() && World->HasBegunPlay() && FindText(ContinueText); });
	Wait(1.0);
	Shot(TEXT("menu_with_continue"));
	Click(ContinueText);
	Do(TEXT("the farm loads"), 60.0, [this]() { return Saves()->IsPlaying() && Body.IsValid() && (Bed.IsValid() || bBeta2); });
	Wait(0.5);
	Once(TEXT("compare"), [this, Grown]()
	{
		const TArray<float> After = GrowthNow();
		bool bSame = After.Num() == Grown->Num();
		for (int32 i = 0; bSame && i < After.Num(); ++i)
		{
			bSame = After[i] >= (*Grown)[i] - 0.001f && After[i] <= (*Grown)[i] + 0.15f;
		}
		Report.Check(TEXT("growth_kept"), bSame, Growth());
		const TArray<FString> Loaded = Describe();
		TArray<FString> Lost, Extra;
		for (const FString& Line : SavedState)
		{
			if (!Loaded.Contains(Line))
			{
				Lost.Add(Line);
			}
		}
		for (const FString& Line : Loaded)
		{
			if (!SavedState.Contains(Line))
			{
				Extra.Add(Line);
			}
		}
		Report.Check(TEXT("everything_came_back"), Lost.IsEmpty() && Extra.IsEmpty(),
			FString::Printf(TEXT("%d lines compared; before only: [%s]; after only: [%s]"), SavedState.Num(), *FString::Join(Lost, TEXT(" | ")), *FString::Join(Extra, TEXT(" | "))));
		Report.Check(TEXT("same_place"), FVector::Dist(Feet(), SavedFeet) < 15.0, FString::Printf(TEXT("%.0f cm apart"), FVector::Dist(Feet(), SavedFeet)));
		Report.Value(TEXT("plants_after_reload"), Growth());
	});
	Shot(TEXT("reloaded"));
}

void FDNIPlaytestRunner::StepAfterClose()
{
	const TSharedRef<TArray<FString>> Before = MakeShared<TArray<FString>>();
	Once(TEXT("what was there"), [this, Before]()
	{
		if (!FFileHelper::LoadFileToStringArray(*Before, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Playtest"), TEXT("closing.txt"))) || Before->Num() < 3)
		{
			AbortStep(TEXT("the run before this one did not get as far as closing its window"));
			return;
		}
		// tools/playtest.sh puts a real damaged pair in slot 1: the newer file, 1568 s played, has no bag; the older, 1560 s, is whole.
		if (FPaths::FileExists(FPaths::Combine(Saves()->GetFolder(), TEXT("Farm2.dni"))))
		{
			const FDNISaveSlotInfo Info = Saves()->GetSlotInfo(1);
			Report.Check(TEXT("whole_older_save_beats_damaged_newer"), Info.bUsed && !Info.bUnreadable && FMath::Abs(Info.PlaySeconds - 1560.f) < 3.f, FString::Printf(TEXT("%.0f s played"), Info.PlaySeconds));
		}
	});
	Click(ContinueText);
	Do(TEXT("the farm loads"), 60.0, [this]() { return Saves()->IsPlaying() && Body.IsValid() && (Bed.IsValid() || bBeta2); });
	Wait(0.5);
	Once(TEXT("compare"), [this, Before]()
	{
		FVector Was = FVector::ZeroVector;
		Was.InitFromString((*Before)[0]);
		const TArray<FString> Loaded = Describe();
		TArray<FString> Lost, Extra;
		for (int32 i = 1; i < Before->Num(); ++i)
		{
			if (!(*Before)[i].IsEmpty() && !Loaded.Contains((*Before)[i]))
			{
				Lost.Add((*Before)[i]);
			}
		}
		for (const FString& Line : Loaded)
		{
			if (!Before->Contains(Line))
			{
				Extra.Add(Line);
			}
		}
		Report.Check(TEXT("everything_came_back"), Lost.IsEmpty() && Extra.IsEmpty(),
			FString::Printf(TEXT("%d lines; before only: [%s]; after only: [%s]"), Before->Num() - 1, *FString::Join(Lost, TEXT(" | ")), *FString::Join(Extra, TEXT(" | "))));
		Report.Check(TEXT("same_place"), FVector::Dist(Feet(), Was) < 15.0, FString::Printf(TEXT("%.0f cm apart"), FVector::Dist(Feet(), Was)));
	});
	Shot(TEXT("after_the_window_was_closed"));
}

void FDNIPlaytestRunner::StepQuit()
{
	// Somewhere else, so that an old save would show.
	WalkTo(TEXT("the start"), FVector2D(-900.0, 250.0), 30.0, true);
	Do(TEXT("stand still"), 3.0, [this]() { return Body->GetVelocity().Size() < 1.0; });
	PressKey(EKeys::Escape);
	Do(TEXT("Esc opens the pause menu"), 5.0, [this]() { return FindText(LeaveText).IsValid(); });
	Once(TEXT("note what is there"), [this]() { NoteForNextStart(); });
	Click(LeaveText);
	Do(TEXT("the main menu shows Quit"), 20.0, [this]() { return FindText(QuitText).IsValid(); });
	Once(TEXT("quitting"), [this]() { bQuitting = true; });
	Click(QuitText);
	Wait(15.0);
	Once(TEXT("still here"), [this]() { bQuitting = false; AbortStep(TEXT("the button did not close the game")); });
}

void FDNIPlaytestRunner::StepRoam()
{
	struct FStop { const TCHAR* Name; FVector2D At; bool bRequired; };
	static const FStop Stops[] = {
		{ TEXT("the drip pool"), FVector2D(-230.0, 860.0), true },
		{ TEXT("the back right corner"), FVector2D(-1150.0, 1100.0), false },
		{ TEXT("the start"), FVector2D(-900.0, 250.0), true },
		{ TEXT("the back left corner"), FVector2D(-1150.0, -1100.0), false },
		{ TEXT("the lift"), FVector2D(-500.0, -690.0), true },
		{ TEXT("the left wall"), FVector2D(500.0, -1200.0), false },
		{ TEXT("behind the bed"), FVector2D(1180.0, -250.0), true },
		{ TEXT("the bridge gap"), FVector2D(1850.0, 300.0), true },
		{ TEXT("the foot of the ramp"), FVector2D(500.0, 1150.0), false },
		{ TEXT("the lookout"), FVector2D(1500.0, 1150.0), true },
		{ TEXT("the start again"), FVector2D(-900.0, 250.0), true },
	};
	const int32 StuckBefore = StuckCount, FallsBefore = FallCount, ClipsBefore = ClipFrames;
	Refill();      // from the lift, the can part empty: the pool must be easy to reach and must fill it
	Shot(TEXT("at_the_pool"));
	for (const FStop& Stop : Stops)
	{
		WalkTo(Stop.Name, Stop.At, 30.0, Stop.bRequired, true);
		if (Stop.At.X > 1400.0)
		{
			Shot(FString(Stop.Name).Replace(TEXT(" "), TEXT("_")));
		}
	}
	Once(TEXT("add up the trouble"), [this, StuckBefore, FallsBefore, ClipsBefore]()
	{
		Report.Check(TEXT("never_stuck"), StuckCount == StuckBefore, FString::Printf(TEXT("%d stuck spots here, %d in the whole run"), StuckCount - StuckBefore, StuckCount));
		Report.Check(TEXT("never_fell"), FallCount == FallsBefore, FString::Printf(TEXT("%d falls here, %d in the whole run"), FallCount - FallsBefore, FallCount));
		Report.Check(TEXT("camera_never_clips"), ClipFrames == ClipsBefore, FString::Printf(TEXT("%d frames here, %d in the whole run; places are in run_notes"), ClipFrames - ClipsBefore, ClipFrames));
	});
}

#endif
