#include "Settings/DNIPerfRunner.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/DNILayout2.h"
#include "Core/DNILayout3.h"
#include "Core/DNITypes.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Optics/DNIMirror.h"
#include "PipelineStateCache.h"
#include "RHIGlobals.h"
#include "RenderTimer.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Settings/DNIGameUserSettings.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Save/DNISaveTest.h"

namespace
{
	struct FPerfView
	{
		const TCHAR* Name;
		FVector Eye;
		FVector LookAt;
	};

	// Changing a view makes new results incomparable with old ones: add a view instead. v1 used other views.
	const FPerfView Views[] = {
		{ TEXT("start"), FVector(-900.0, 250.0, 165.0), FVector(300.0, -300.0, 120.0) },
		{ TEXT("shaft"), FVector(-900.0, 250.0, 165.0), FVector(900.0, -700.0, 1500.0) },
		{ TEXT("bed"), FVector(700.0, -250.0, 165.0), FVector(1000.0, -250.0, 50.0) },
		{ TEXT("lookout"), FVector(1500.0, 1150.0, 485.0), FVector(5200.0, -200.0, 200.0) },
		{ TEXT("lookout_side"), FVector(1500.0, 1150.0, 485.0), FVector(4200.0, 3000.0, 900.0) },
		{ TEXT("back_at_farm"), FVector(3400.0, 300.0, 225.0), FVector(200.0, -200.0, 400.0) },
	};
	constexpr int32 DefaultViewCount = UE_ARRAY_COUNT(Views);
	// -DNIStress swaps in views of the stress farm (built in Begin) instead of the old cave's.
	TArray<FPerfView> StressViews;
	bool bStress = false;
	const FPerfView& ViewAt(int32 Index) { return bStress ? StressViews[Index] : Views[Index]; }
	int32 ViewCountNow() { return bStress ? StressViews.Num() : DefaultViewCount; }
	constexpr int32 PresetCount = 4;

	constexpr double StartDelay = 3.0;
	constexpr double WarmUpPerView = 2.0;
	constexpr double SettleTime = 1.0;
	constexpr double MaxPipelineWait = 60.0;
	constexpr double WorldTimeout = 120.0;

	int32 ReadInt(const TCHAR* Name)
	{
		const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
		return Variable ? Variable->GetInt() : -1;
	}
}

FDNIPerfRunner::FDNIPerfRunner(UGameInstance& InGame)
	: Game(&InGame)
{
	FParse::Value(FCommandLine::Get(), TEXT("DNIPerfSeconds="), MeasureSeconds);
	MeasureSeconds = FMath::Clamp(MeasureSeconds, 2.f, 120.f);
	FString Order;
	if (FParse::Value(FCommandLine::Get(), TEXT("DNIPerfPresets="), Order, false))
	{
		TArray<FString> Parts;
		Order.ParseIntoArray(Parts, TEXT(","));
		PresetOrder.Reset();
		for (const FString& Part : Parts)
		{
			PresetOrder.Add(FMath::Clamp(FCString::Atoi(*Part), 0, PresetCount - 1));
		}
		if (PresetOrder.IsEmpty())
		{
			PresetOrder = { 0, 1, 2, 3 };
		}
	}
	Preset = PresetOrder[0];
	PhaseStart = LastTick = FPlatformTime::Seconds();
	Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FDNIPerfRunner::Tick));
}

FDNIPerfRunner::~FDNIPerfRunner()
{
	FTSTicker::RemoveTicker(Ticker);
	Restore();
}

void FDNIPerfRunner::EnterPhase(EPhase Next)
{
	Phase = Next;
	PhaseStart = FPlatformTime::Seconds();
}

bool FDNIPerfRunner::Begin()
{
	const UWorld* World = Game.IsValid() ? Game->GetWorld() : nullptr;
	APlayerController* Controller = Game.IsValid() ? Game->GetFirstLocalPlayerController() : nullptr;
	if (!World || !World->HasBegunPlay() || !Controller || !Controller->GetPawn() || !Controller->PlayerCameraManager)
	{
		return false;
	}
	Player = Controller;
	OldViewTarget = Controller->GetViewTarget();

	FActorSpawnParameters Spawn;
	Spawn.ObjectFlags |= RF_Transient;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACameraActor* NewCamera = Game->GetWorld()->SpawnActor<ACameraActor>(Spawn);
	if (!NewCamera)
	{
		return false;
	}
	NewCamera->GetCameraComponent()->SetFieldOfView(Controller->PlayerCameraManager->GetFOVAngle());
	// Camera actors letterbox by default, which would shrink the rendered area.
	NewCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
	Camera = NewCamera;
	Controller->SetViewTarget(NewCamera);

	bStress = FParse::Param(FCommandLine::Get(), TEXT("DNIStress"));
	if (bStress)
	{
		// The Hollow floor A is x -6000..1200, y -3100..1500: the farm is about 7000 x 4300 from this corner.
		// -DNIStressMode=full (default), realistic (first 20 minutes: 10 beds, 3 mirrors, 20 belts, 1 harvester) or empty
		FString Mode = TEXT("full");
		FParse::Value(FCommandLine::Get(), TEXT("DNIStressMode="), Mode);
		// The small farm stands near the ramp foot, where a first farm would be.
		const FVector Corner = (Mode == TEXT("realistic") || Mode == TEXT("empty")) ? FVector(-600.0, 100.0, 0.0) : FVector(-5900.0, -3000.0, 0.0);
		DNISaveTest::FStressCounts Made;
		if (Mode == TEXT("realistic"))
		{
			DNISaveTest::FStressSpec Spec;
			Spec.BeltLines = 1; Spec.BeltRun = 20; Spec.Beds = 10; Spec.Harvesters = 1; Spec.Optics = 3;
			Made = DNISaveTest::SpawnFarm(*Game->GetWorld(), Corner, Spec);
		}
		else if (Mode != TEXT("empty"))
		{
			Made = DNISaveTest::SpawnStressFarm(*Game->GetWorld(), Corner, 1.f);
		}
		StressMode = Mode;
		for (AActor* Actor : Made.Made)
		{
			StressActors.Add(Actor);
		}
		StressSummary = FString::Printf(TEXT("%d belts (%d items), %d beds, %d harvesters, %d optics, %d other"), Made.Belts, Made.BeltItems, Made.Beds, Made.Harvesters, Made.Optics, Made.Other);
		UE_LOG(LogDNI, Display, TEXT("[Perf] stress farm: %s"), *StressSummary);
		StressViews.Reset();
		if (Mode == TEXT("full") || (Mode != TEXT("realistic") && Mode != TEXT("empty")))
		{
			StressViews.Add({ TEXT("stress_overview"), Corner + FVector(6800.0, -300.0, 650.0), Made.BedCentre });
			StressViews.Add({ TEXT("stress_belts"), Corner + FVector(300.0, -250.0, 170.0), Made.BeltCentre });
			StressViews.Add({ TEXT("stress_harvesters"), Made.HarvestCentre + FVector(-2200.0, -900.0, 260.0), Made.HarvestCentre });
			// Ablation: the overview again with one more kind of thing switched off (no tick, hidden) each time, so the drop in
			// game and render time names what each costs. Cumulative: plants and beds, then belts, harvesters, optics.
			const FVector Eye = Corner + FVector(6800.0, -300.0, 650.0);
			StressViews.Add({ TEXT("ablate_no_beds_plants"), Eye, Made.BedCentre });
			StressViews.Add({ TEXT("ablate_plus_no_belts"), Eye, Made.BedCentre });
			StressViews.Add({ TEXT("ablate_plus_no_harvesters"), Eye, Made.BedCentre });
			StressViews.Add({ TEXT("ablate_plus_no_optics"), Eye, Made.BedCentre });
		}
		else
		{
			// What a player sees in the first twenty minutes: the start spot looking up the slope, the farm floor from the ramp foot, and a wide hall view.
			const FVector StartEye = DNIHollow::PlayerStart + FVector(0.0, 0.0, 165.0);
			const FRotator StartLook(DNIHollow::PlayerStartPitch, DNIHollow::PlayerStartYaw, 0.0);
			StressViews.Add({ TEXT("hollow_start"), StartEye, StartEye + StartLook.Vector() * 1000.0 });
			StressViews.Add({ TEXT("hollow_farm_floor"), FVector(1100.0, 1200.0, 200.0), Corner + FVector(750.0, 500.0, 50.0) });
			StressViews.Add({ TEXT("hollow_wide"), FVector(1000.0, -2600.0, 320.0), FVector(-3000.0, 300.0, 250.0) });
		}
	}

	// A mounted mirror in the shaft, shining on the bed: what a farm looks like most of the time. Gone when the run ends.
	const FVector Down = DNICavern::SunDirection();
	FVector Foot = DNICavern::LightPool - Down * (150.0 / -Down.Z);
	Foot.Z = DNICavern::LightPool.Z;
	if (!bStress)
	{
		Mount = Game->GetWorld()->SpawnActor<ADNIMirror>(Foot, FRotator::ZeroRotator, Spawn);
	}
	bMountPlaced = Mount.IsValid();

	OldLevels = Settings->GetLevels();
	PickedQuality = UDNIGameUserSettings::QualityName(Settings->GetQuality());
	PickedScale = Settings->GetResolutionScale();
	bOldVSync = Settings->IsVSyncEnabled();
	OldFrameLimit = Settings->GetFrameRateLimit();
	bSettingsTouched = true;
	Settings->SetVSyncEnabled(false);
	Settings->SetFrameRateLimit(0.f);
	return true;
}

void FDNIPerfRunner::StartPreset()
{
	// Applied but never saved: the player's own choice comes back in Restore.
	Settings->SetQuality(static_cast<EDNIQuality>(Preset));
	Settings->ApplyNonResolutionSettings();
	PresetSamples.Reset();
	ViewResults.Reset();
	bWarmUpTimedOut = false;
	bLostFocus = false;
	WarmUpStart = FPlatformTime::Seconds();
	ShowView(0);
	EnterPhase(EPhase::WarmUp);
}

namespace
{
	/** Which group a stress actor belongs to: 0 beds and plants, 1 belts, 2 harvesters, 3 optics, -1 other. */
	int32 StressGroup(const AActor* Actor)
	{
		const FString Name = Actor->GetClass()->GetName();
		if (Name.Contains(TEXT("CropBed")) || Name.Contains(TEXT("CropPlant"))) return 0;
		if (Name.Contains(TEXT("Conveyor"))) return 1;
		if (Name.Contains(TEXT("Harvester"))) return 2;
		if (Name.Contains(TEXT("Mirror")) || Name.Contains(TEXT("BeamSplitter")) || Name.Contains(TEXT("Diffuser")) || Name.Contains(TEXT("Prism")) || Name.Contains(TEXT("Lens"))) return 3;
		return -1;
	}
}

void FDNIPerfRunner::ShowView(int32 Index)
{
	View = Index;
	if (bStress && Game.IsValid() && Game->GetWorld())
	{
		// Views 0..2 have everything on; ablation view 3+k switches groups 0..k off. Plants are separate actors the farm did not list.
		const int32 Off = Index - 3;
		for (TActorIterator<AActor> It(Game->GetWorld()); It; ++It)
		{
			const int32 Group = StressGroup(*It);
			if (Group < 0 || It->IsA<APawn>())
			{
				continue;
			}
			const bool bOn = Group > Off;
			It->SetActorTickEnabled(bOn);
			It->SetActorHiddenInGame(!bOn);
		}
	}
	const FPerfView& Target = ViewAt(Index);
	if (Mount.IsValid())
	{
		Mount->AimBeam(0, DNICavern::BedCentre + FVector(0.0, 0.0, 60.0) - Mount->GetPivotLocation());
	}
	Camera->SetActorLocationAndRotation(Target.Eye, (Target.LookAt - Target.Eye).Rotation());
}

bool FDNIPerfRunner::Tick(float)
{
	const double Now = FPlatformTime::Seconds();
	const float FrameMs = static_cast<float>((Now - LastTick) * 1000.0);
	LastTick = Now;
	const double InPhase = Now - PhaseStart;

	if (Phase == EPhase::Done)
	{
		return false;
	}
	if (Phase == EPhase::WaitForWorld)
	{
		Settings = UDNIGameUserSettings::Get();
		if (!Settings.IsValid())
		{
			Finish(TEXT("UDNIGameUserSettings is not the active settings class"));
		}
		else if (InPhase > StartDelay && Begin())
		{
			StartPreset();
		}
		else if (InPhase > WorldTimeout)
		{
			Finish(TEXT("No playable world after two minutes"));
		}
		return Phase != EPhase::Done;
	}
	if (!Camera.IsValid() || !Player.IsValid() || !Settings.IsValid())
	{
		Finish(TEXT("The level or player went away during the run"));
		return false;
	}

	if (Phase == EPhase::WarmUp)
	{
		if (InPhase < WarmUpPerView)
		{
			return true;
		}
		if (View + 1 < ViewCountNow())
		{
			ShowView(View + 1);
			EnterPhase(EPhase::WarmUp);
			return true;
		}
		const bool bCompiling = PipelineStateCache::NumActivePrecacheRequests() > 0;
		bWarmUpTimedOut = bCompiling && Now - WarmUpStart > MaxPipelineWait;
		if (!bCompiling || bWarmUpTimedOut)
		{
			ShowView(0);
			EnterPhase(EPhase::Settle);
		}
	}
	else if (Phase == EPhase::Settle)
	{
		if (InPhase >= SettleTime)
		{
			ViewSamples.Reset();
			EnterPhase(EPhase::Measure);
		}
	}
	else if (Phase == EPhase::Measure)
	{
		FSample& Sample = ViewSamples.AddDefaulted_GetRef();
		Sample.Frame = FrameMs;
		Sample.Game = FPlatformTime::ToMilliseconds(GGameThreadTime);
		Sample.Render = FPlatformTime::ToMilliseconds(GRenderThreadTime);
		Sample.RHI = FPlatformTime::ToMilliseconds(GRHIThreadTime);
		Sample.GPU = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
		bLostFocus |= !FApp::HasFocus();
		if (FrameMs > 50.f && ++Hitches <= 200)
		{
			UE_LOG(LogDNI, Display, TEXT("[Perf] hitch %.0f ms: %s, %s, %.2f s into the view; game %.1f render %.1f rhi %.1f gpu %.1f ms"), FrameMs,
				*UDNIGameUserSettings::QualityName(static_cast<EDNIQuality>(Preset)), ViewAt(View).Name, InPhase, Sample.Game, Sample.Render, Sample.RHI, Sample.GPU);
		}

		if (InPhase >= MeasureSeconds)
		{
			FinishView();
		}
	}
	return Phase != EPhase::Done;
}

void FDNIPerfRunner::FinishView()
{
	const TSharedRef<FJsonObject> Result = Summarise(ViewSamples);
	Result->SetStringField(TEXT("view"), ViewAt(View).Name);
	ViewResults.Add(MakeShared<FJsonValueObject>(Result));
	PresetSamples.Append(ViewSamples);

	if (View + 1 < ViewCountNow())
	{
		ShowView(View + 1);
		EnterPhase(EPhase::Settle);
		return;
	}
	FinishPreset();
	if (++Round < PresetOrder.Num())
	{
		Preset = PresetOrder[Round];
		StartPreset();
	}
	else
	{
		Finish(nullptr);
	}
}

void FDNIPerfRunner::FinishPreset()
{
	FVector2D Output = FVector2D::ZeroVector;
	if (const UGameViewportClient* Viewport = Game->GetGameViewportClient())
	{
		Viewport->GetViewportSize(Output);
	}
	const float Scale = Settings->GetResolutionScale();

	const TSharedRef<FJsonObject> Result = Summarise(PresetSamples);
	Result->SetStringField(TEXT("preset"), UDNIGameUserSettings::QualityName(static_cast<EDNIQuality>(Preset)));
	Result->SetStringField(TEXT("output_resolution"), FString::Printf(TEXT("%dx%d"), FMath::RoundToInt32(Output.X), FMath::RoundToInt32(Output.Y)));
	Result->SetNumberField(TEXT("resolution_scale_percent"), Scale);
	Result->SetStringField(TEXT("internal_resolution"), FString::Printf(TEXT("%dx%d"),
		FMath::RoundToInt32(Output.X * Scale / 100.f), FMath::RoundToInt32(Output.Y * Scale / 100.f)));
	Result->SetBoolField(TEXT("window_lost_focus"), bLostFocus);
	Result->SetBoolField(TEXT("pipelines_still_compiling"), bWarmUpTimedOut);

	// Read back, to prove the preset took effect and nothing in DefaultEngine.ini overrides it.
	const TSharedRef<FJsonObject> Check = MakeShared<FJsonObject>();
	for (const TCHAR* Name : { TEXT("r.Lumen.DiffuseIndirect.Allow"), TEXT("r.Lumen.Reflections.Allow"), TEXT("r.VolumetricFog"),
		TEXT("r.Shadow.Virtual.Enable"), TEXT("r.ShadowQuality"), TEXT("r.AntiAliasingMethod"), TEXT("r.VSync"),
		TEXT("dni.Beam.Shaft"), TEXT("dni.Beam.ShaftSteps"), TEXT("dni.Beam.Shadows"), TEXT("dni.Beam.Motes") })
	{
		Check->SetNumberField(Name, ReadInt(Name));
	}
	Result->SetObjectField(TEXT("cvars"), Check);
	Result->SetArrayField(TEXT("views"), ViewResults);
	PresetResults.Add(MakeShared<FJsonValueObject>(Result));
}

TSharedRef<FJsonObject> FDNIPerfRunner::Summarise(TConstArrayView<FSample> Samples)
{
	const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetNumberField(TEXT("frames"), Samples.Num());
	if (Samples.IsEmpty())
	{
		return Result;
	}

	const auto Average = [&Samples](float FSample::* Field)
	{
		double Sum = 0.0;
		for (const FSample& Sample : Samples)
		{
			Sum += Sample.*Field;
		}
		return Sum / Samples.Num();
	};

	const double FrameMs = Average(&FSample::Frame);
	TArray<float> Slowest;
	Slowest.Reserve(Samples.Num());
	for (const FSample& Sample : Samples)
	{
		Slowest.Add(Sample.Frame);
	}
	Slowest.Sort(TGreater<float>());
	const int32 WorstCount = FMath::Max(1, FMath::CeilToInt32(Samples.Num() * 0.01f));
	double WorstMs = 0.0;
	for (int32 Index = 0; Index < WorstCount; ++Index)
	{
		WorstMs += Slowest[Index];
	}
	WorstMs /= WorstCount;

	Result->SetNumberField(TEXT("avg_fps"), 1000.0 / FMath::Max(FrameMs, UE_DOUBLE_SMALL_NUMBER));
	Result->SetNumberField(TEXT("low_1pct_fps"), 1000.0 / FMath::Max(WorstMs, UE_DOUBLE_SMALL_NUMBER));
	Result->SetNumberField(TEXT("frame_ms"), FrameMs);
	Result->SetNumberField(TEXT("worst_frame_ms"), Slowest[0]);
	Result->SetNumberField(TEXT("game_thread_ms"), Average(&FSample::Game));
	Result->SetNumberField(TEXT("render_thread_ms"), Average(&FSample::Render));
	Result->SetNumberField(TEXT("rhi_thread_ms"), Average(&FSample::RHI));

	const double GpuMs = Average(&FSample::GPU);
	if (GpuMs > 0.0)
	{
		Result->SetNumberField(TEXT("gpu_ms"), GpuMs);
	}
	else
	{
		// No timer from this RHI. Zero would read as a measurement.
		Result->SetField(TEXT("gpu_ms"), MakeShared<FJsonValueNull>());
	}
	return Result;
}

void FDNIPerfRunner::Restore()
{
	for (const TWeakObjectPtr<AActor>& Actor : StressActors)
	{
		if (Actor.IsValid())
		{
			Actor->Destroy();
		}
	}
	StressActors.Reset();
	if (bSettingsTouched && Settings.IsValid())
	{
		bSettingsTouched = false;
		Settings->SetLevels(OldLevels);
		Settings->SetVSyncEnabled(bOldVSync);
		Settings->SetFrameRateLimit(OldFrameLimit);
		Settings->ApplyNonResolutionSettings();
	}
	if (Player.IsValid() && OldViewTarget.IsValid())
	{
		Player->SetViewTarget(OldViewTarget.Get());
		OldViewTarget.Reset();
	}
	if (Camera.IsValid())
	{
		Camera->Destroy();
	}
	if (Mount.IsValid())
	{
		Mount->Destroy();
	}
}

void FDNIPerfRunner::Finish(const TCHAR* Problem)
{
	EnterPhase(EPhase::Done);

	const TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
	Report->SetBoolField(TEXT("complete"), Problem == nullptr);
	if (Problem)
	{
		Report->SetStringField(TEXT("error"), Problem);
	}
	Report->SetStringField(TEXT("time"), FDateTime::Now().ToIso8601());
	Report->SetStringField(TEXT("engine"), FEngineVersion::Current().ToString());
	Report->SetStringField(TEXT("build"), LexToString(FApp::GetBuildConfiguration()));
	Report->SetStringField(TEXT("gpu"), GRHIAdapterName);
	Report->SetStringField(TEXT("gpu_driver"), GRHIAdapterUserDriverVersion);
	Report->SetStringField(TEXT("rhi"), GDynamicRHI ? GDynamicRHI->GetName() : TEXT("none"));
	Report->SetStringField(TEXT("cpu"), FPlatformMisc::GetCPUBrand().TrimStartAndEnd());
	Report->SetNumberField(TEXT("ram_gb"), FPlatformMemory::GetConstants().TotalPhysicalGB);
	Report->SetNumberField(TEXT("seconds_per_view"), MeasureSeconds);
	Report->SetStringField(TEXT("quality_in_use_before_the_run"), PickedQuality);
	Report->SetNumberField(TEXT("resolution_scale_before_the_run"), PickedScale);
	Report->SetBoolField(TEXT("mounted_mirror_lit"), bMountPlaced);
	Report->SetStringField(TEXT("stress_farm"), StressSummary);
	Report->SetStringField(TEXT("stress_mode"), StressMode);
	Report->SetArrayField(TEXT("presets"), PresetResults);

	FString Text;
	FJsonSerializer::Serialize(Report, TJsonWriterFactory<>::Create(&Text));
	const FString File = FPaths::ProjectSavedDir() / TEXT("Perf") / FString::Printf(TEXT("Perf_%s.json"), *FDateTime::Now().ToString());
	if (FFileHelper::SaveStringToFile(Text, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogDNI, Display, TEXT("Performance run %s: %s"), Problem ? Problem : TEXT("complete"), *FPaths::ConvertRelativePathToFull(File));
	}
	else
	{
		UE_LOG(LogDNI, Error, TEXT("Could not write %s"), *File);
	}

	// Before exit, because the engine saves user settings on its way out.
	Restore();
	FPlatformMisc::RequestExit(false, TEXT("DNIPerf"));
}
