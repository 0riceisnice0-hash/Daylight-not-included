#include "Audio/DNIAudioSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Camera/PlayerCameraManager.h"
#include "Dom/JsonObject.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundBase.h"
#include "Player/DNIArt.h"

DEFINE_LOG_CATEGORY_STATIC(LogDNIAudio, Log, All);

static int32 GAudioLog = 1;
static FAutoConsoleVariableRef CVarAudioLog(TEXT("dni.AudioLog"), GAudioLog, TEXT("1 logs every PlaySfx call (played or skipped) to the log, 0 only counts them."));

static FAutoConsoleCommandWithWorld CmdAudioStats(TEXT("DNI.AudioStats"), TEXT("Print per-name audio counts."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World) { if (UDNIAudioSubsystem* A = UDNIAudioSubsystem::Get(World)) { A->LogStats(); } }));

namespace
{
	const TCHAR* Section = TEXT("DNI.Audio");
	float Volumes[4] = { 1.f, 1.f, 0.55f, 0.8f };
	bool bVolumesLoaded = false;
	const TCHAR* BusKeys[4] = { TEXT("Master"), TEXT("Sfx"), TEXT("Music"), TEXT("Ambience") };
	constexpr int32 GlobalVoiceCap = 14;	// one-shots started within 100 ms, over all names
}

// ---------------------------------------------------------------------------------------------------------------------
// Volumes (static, shared by every world, remembered between runs)

void UDNIAudioSubsystem::LoadVolumes()
{
	bVolumesLoaded = true;
	if (!GConfig) { return; }
	for (int32 i = 0; i < 4; ++i)
	{
		float V = Volumes[i];
		if (GConfig->GetFloat(Section, BusKeys[i], V, GGameUserSettingsIni)) { Volumes[i] = FMath::Clamp(V, 0.f, 1.f); }
	}
}

void UDNIAudioSubsystem::SaveVolumes()
{
	if (!GConfig) { return; }
	for (int32 i = 0; i < 4; ++i) { GConfig->SetFloat(Section, BusKeys[i], Volumes[i], GGameUserSettingsIni); }
	GConfig->Flush(false, GGameUserSettingsIni);
}

void UDNIAudioSubsystem::SetBusVolume(EDNIAudioBus Bus, float Volume01, bool bSave)
{
	if (!bVolumesLoaded) { LoadVolumes(); }
	Volumes[static_cast<int32>(Bus)] = FMath::Clamp(Volume01, 0.f, 1.f);
	if (bSave) { SaveVolumes(); }
}

float UDNIAudioSubsystem::GetBusVolume(EDNIAudioBus Bus)
{
	if (!bVolumesLoaded) { LoadVolumes(); }
	return Volumes[static_cast<int32>(Bus)];
}

float UDNIAudioSubsystem::BusGain(EDNIAudioBus Bus) const
{
	return GetBusVolume(EDNIAudioBus::Master) * (Bus == EDNIAudioBus::Master ? 1.f : GetBusVolume(Bus));
}

// ---------------------------------------------------------------------------------------------------------------------
// Table. Asset names are the wav files in Art/audio/sfx and Art/factory/sounds, imported to /Game/Sounds.

void UDNIAudioSubsystem::Add(const TCHAR* Name, const TCHAR* Assets, float Volume, int32 MaxVoices, float MinInterval, float PitchVar)
{
	FDNISfxDef D;
	D.Name = Name;
	TArray<FString> Parts;
	FString(Assets).ParseIntoArray(Parts, TEXT(","));
	for (const FString& P : Parts) { D.Assets.Add(FName(*P.TrimStartAndEnd())); }
	D.Volume = Volume; D.MaxVoices = MaxVoices; D.MinInterval = MinInterval; D.PitchVar = PitchVar;
	DefIndex.Add(D.Name, Defs.Num());
	Defs.Add(MoveTemp(D));
}

void UDNIAudioSubsystem::BuildTable()
{
	// Placing and picking up, per material. Place sounds are "settle", pick-ups rise a little.
	for (const TCHAR* M : { TEXT("Wood"), TEXT("Stone"), TEXT("Metal"), TEXT("Soil"), TEXT("Belt"), TEXT("Glass"), TEXT("Machine") })
	{
		Add(*FString::Printf(TEXT("Place.%s"), M), *FString::Printf(TEXT("S_Place_%s_1,S_Place_%s_2,S_Place_%s_3"), M, M, M), 0.9f, 3, 0.05f, 0.04f);
		Add(*FString::Printf(TEXT("PickUp.%s"), M), *FString::Printf(TEXT("S_Pick_%s_1,S_Pick_%s_2"), M, M), 0.8f, 3, 0.05f, 0.05f);
	}
	Add(TEXT("Build.Tick"), TEXT("S_Build_Tick_1,S_Build_Tick_2,S_Build_Tick_3"), 0.55f, 2, 0.05f, 0.08f); Last().Activity = 0.01f;
	Add(TEXT("Build.Deny"), TEXT("S_Fac_No"), 0.7f, 1, 0.15f);
	Add(TEXT("Build.Rotate"), TEXT("S_Fac_Turn"), 0.6f, 2, 0.06f);
	Add(TEXT("Build.Undo"), TEXT("S_Build_Undo"), 0.7f, 1, 0.1f);

	// Belts, selling, orders, goals
	Add(TEXT("Belt.Loop"), TEXT("S_Belt_Hum"), 0.5f, 3); Last().bLoop = true; Last().Activity = 0.f; Last().bGrowsWithFactory = true;
	Add(TEXT("Belt.ItemDrop"), TEXT("S_Belt_Drop_1,S_Belt_Drop_2,S_Belt_Drop_3"), 0.7f, 3, 0.08f, 0.1f);
	Add(TEXT("Sell.Coin"), TEXT("S_Coin_1,S_Coin_2,S_Coin_3"), 0.9f, 4, 0.06f, 0.07f); Last().Activity = 0.08f;
	Add(TEXT("Order.Register"), TEXT("S_Order_Register"), 1.f, 2, 0.2f, 0.02f);
	Add(TEXT("Order.Done"), TEXT("S_Order_Done"), 0.9f, 2, 0.3f, 0.01f);
	Add(TEXT("Goal.Step"), TEXT("S_Goal_Step"), 0.7f, 2, 0.2f, 0.02f);
	Add(TEXT("Goal.Complete"), TEXT("S_Goal_Complete"), 1.f, 1, 0.5f, 0.f); Last().Activity = 0.3f;

	// Machines
	Add(TEXT("Harvester.Whirr"), TEXT("S_Harv_Whirr"), 0.6f, 3); Last().bLoop = true; Last().PitchLow = 0.9f; Last().PitchHigh = 1.1f;
	Add(TEXT("Harvester.Servo"), TEXT("S_Harv_Servo_1,S_Harv_Servo_2"), 0.6f, 2, 0.1f);
	Add(TEXT("Harvester.Grab"), TEXT("S_Harv_Grab_1,S_Harv_Grab_2"), 0.85f, 3, 0.1f);
	Add(TEXT("Harvester.Drop"), TEXT("S_Harv_Drop_1,S_Harv_Drop_2"), 0.7f, 3, 0.1f);
	Add(TEXT("Generator.Hum"), TEXT("S_Gen_Hum"), 0.55f, 2); Last().bLoop = true; Last().PitchLow = 0.8f; Last().PitchHigh = 1.3f; Last().Activity = 0.f;
	Add(TEXT("Generator.PowerUp"), TEXT("S_Fac_PowerUp"), 0.7f, 2, 0.2f);
	Add(TEXT("Generator.PowerDown"), TEXT("S_Fac_PowerDown"), 0.7f, 2, 0.2f);
	Add(TEXT("Power.Link"), TEXT("S_Power_Link_1,S_Power_Link_2"), 0.7f, 2, 0.08f);
	Add(TEXT("Battery.Full"), TEXT("S_Battery_Full"), 0.7f, 1, 0.5f, 0.f);
	Add(TEXT("Sprinkler.Spray"), TEXT("S_Sprinkler_Spray"), 0.55f, 3); Last().bLoop = true; Last().PitchLow = 0.95f; Last().PitchHigh = 1.05f;
	Add(TEXT("MirrorMotor.Turn"), TEXT("S_MirrorMotor_Turn"), 0.5f, 2); Last().bLoop = true; Last().PitchLow = 0.9f; Last().PitchHigh = 1.15f; Last().Activity = 0.f;
	Add(TEXT("Lift.Loop"), TEXT("S_Fac_LiftLoop"), 0.6f, 1); Last().bLoop = true;
	Add(TEXT("Lift.Arrive"), TEXT("S_Fac_Clank"), 0.8f, 1, 0.3f);

	// Mirrors and light
	Add(TEXT("Mirror.Grab"), TEXT("S_Mirror_Grab"), 0.8f, 2, 0.1f);
	Add(TEXT("Mirror.Set"), TEXT("S_Mirror_Set"), 0.8f, 2, 0.1f);
	Add(TEXT("Mirror.Creak"), TEXT("S_Mirror_Creak"), 0.6f, 1); Last().bLoop = true; Last().PitchLow = 0.85f; Last().PitchHigh = 1.2f; Last().Activity = 0.f;
	Add(TEXT("Beam.Hum"), TEXT("S_Beam_Hum"), 0.5f, 1); Last().bLoop = true; Last().Activity = 0.f;

	// Plants and water. The first four are the ones the user liked: untouched.
	Add(TEXT("Plant.Seed"), TEXT("S_Plant_Seed"), 0.9f, 3, 0.08f);
	Add(TEXT("Plant.Wake"), TEXT("S_Plant_Wake"), 0.8f, 3, 0.1f);
	Add(TEXT("Plant.FirstLight"), TEXT("S_Plant_FirstLight"), 0.9f, 1, 5.f, 0.f); Last().Activity = 0.f;	// follows the very first Plant.Wake of a world
	Add(TEXT("Plant.Grow"), TEXT("S_Plant_Grow"), 0.8f, 3, 0.1f);
	Add(TEXT("Plant.Ripe"), TEXT("S_Plant_Ripe"), 0.9f, 3, 0.1f);
	Add(TEXT("Plant.Pick"), TEXT("S_Plant_Pick"), 1.f, 4, 0.05f, 0.04f);
	Add(TEXT("Water.Pour"), TEXT("S_Water_Pour"), 0.6f, 1); Last().bLoop = true; Last().Activity = 0.f;
	Add(TEXT("Water.Fill"), TEXT("S_Water_Fill"), 0.9f, 1, 0.3f);

	// UI
	Add(TEXT("UI.Click"), TEXT("S_UI_Click_1,S_UI_Click_2"), 0.6f, 3, 0.03f, 0.03f); Last().MaxDistance = 1e9f; Last().Activity = 0.f;
	Add(TEXT("UI.Hover"), TEXT("S_UI_Hover"), 0.35f, 2, 0.04f, 0.05f); Last().Activity = 0.f;
	Add(TEXT("UI.Open"), TEXT("S_UI_Open"), 0.6f, 1, 0.1f); Last().Activity = 0.f;
	Add(TEXT("UI.Close"), TEXT("S_UI_Close"), 0.6f, 1, 0.1f); Last().Activity = 0.f;
	Add(TEXT("UI.Buy"), TEXT("S_UI_Buy"), 0.85f, 1, 0.1f);
	Add(TEXT("UI.Error"), TEXT("S_UI_Error"), 0.6f, 1, 0.15f); Last().Activity = 0.f;
	Add(TEXT("UI.Notify"), TEXT("S_UI_Notify"), 0.6f, 2, 0.2f, 0.02f);

	// Cat, steps
	Add(TEXT("Bed.Rest"), TEXT("S_Bed_Rest"), 0.7f, 1, 1.f, 0.02f); Last().Activity = 0.f;
	Add(TEXT("Cat.Purr"), TEXT("S_Cat_Purr"), 0.5f, 1); Last().bLoop = true; Last().Activity = 0.f;
	Add(TEXT("Cat.Meow"), TEXT("S_Cat_Meow_1,S_Cat_Meow_2,S_Cat_Meow_3"), 0.7f, 1, 1.f, 0.08f);
	for (const TCHAR* M : { TEXT("Stone"), TEXT("Wood"), TEXT("Grass"), TEXT("Soil") })
	{
		Add(*FString::Printf(TEXT("Step.%s"), M), *FString::Printf(TEXT("S_Step_%s_1,S_Step_%s_2,S_Step_%s_3,S_Step_%s_4"), M, M, M, M), 0.5f, 2, 0.12f, 0.08f);
		Last().MaxDistance = 1e9f; Last().Activity = 0.f;
	}
	Add(TEXT("Player.Land"), TEXT("S_Land_1,S_Land_2"), 0.6f, 1, 0.15f); Last().Activity = 0.f;
	Add(TEXT("Player.Jump"), TEXT("S_Jump"), 0.4f, 1, 0.2f); Last().Activity = 0.f;

	// Ambience one-shots (played by the subsystem itself)
	Add(TEXT("Amb.Drip"), TEXT("S_Amb_Drip_1,S_Amb_Drip_2,S_Amb_Drip_3,S_Amb_Drip_4"), 0.55f, 4, 0.3f, 0.2f); Last().Bus = EDNIAudioBus::Ambience; Last().Activity = 0.f;
	Add(TEXT("Amb.Wind"), TEXT("S_Amb_Wind_1,S_Amb_Wind_2"), 0.5f, 1, 5.f, 0.04f); Last().Bus = EDNIAudioBus::Ambience; Last().Activity = 0.f; Last().MaxDistance = 1e9f;
	Add(TEXT("Amb.Resonance"), TEXT("S_Amb_Reson_1,S_Amb_Reson_2"), 0.5f, 1, 5.f, 0.03f); Last().Bus = EDNIAudioBus::Ambience; Last().Activity = 0.f; Last().MaxDistance = 1e9f;
	Add(TEXT("Amb.Bed"), TEXT("S_Amb_Bed"), 0.55f, 1); Last().bLoop = true; Last().Bus = EDNIAudioBus::Ambience; Last().Activity = 0.f;

	// Music: Assets[0] is the base stem, Assets[1] the layer that fades in as things get busy. Same length, so they stay in step.
	Add(TEXT("Music.Hearth"), TEXT("M_Hearth_Base,M_Hearth_Layer"), 1.f, 1); Last().bLoop = true; Last().Bus = EDNIAudioBus::Music;
	Add(TEXT("Music.Lantern"), TEXT("M_Lantern_Base,M_Lantern_Layer"), 1.f, 1); Last().bLoop = true; Last().Bus = EDNIAudioBus::Music;

	// Aliases: other agents' spellings land on the same rows.
	const auto Alias = [this](const TCHAR* From, const TCHAR* To)
	{
		if (const int32* I = DefIndex.Find(FName(To))) { DefIndex.Add(FName(From), *I); }
	};
	Alias(TEXT("Machine_PowerOn"), TEXT("Generator.PowerUp"));
	Alias(TEXT("Machine_PowerOff"), TEXT("Generator.PowerDown"));
	Alias(TEXT("Pylon_Link"), TEXT("Power.Link"));
	Alias(TEXT("Harvester_Servo"), TEXT("Harvester.Servo"));
	Alias(TEXT("Harvester_Grab"), TEXT("Harvester.Grab"));
	Alias(TEXT("Harvester_Drop"), TEXT("Harvester.Drop"));
	Alias(TEXT("Sprinkler_Spray"), TEXT("Sprinkler.Spray"));
	Alias(TEXT("Battery_Full"), TEXT("Battery.Full"));
	Alias(TEXT("Generator_Hum"), TEXT("Generator.Hum"));
	Alias(TEXT("Harvester_Whirr"), TEXT("Harvester.Whirr"));
	Alias(TEXT("Belt_Loop"), TEXT("Belt.Loop"));
	Alias(TEXT("Planter_Plant"), TEXT("Plant.Seed"));
	Alias(TEXT("Planter_Load"), TEXT("Harvester.Drop"));
	Alias(TEXT("UI_Click"), TEXT("UI.Click"));
	Alias(TEXT("Coin"), TEXT("Sell.Coin"));
	Alias(TEXT("Place"), TEXT("Place.Machine"));
	Alias(TEXT("PickUp"), TEXT("PickUp.Machine"));
}

void UDNIAudioSubsystem::ApplyOverrides()
{
	// Content/Audio/sfx_overrides.json: { "Place.Wood": { "Volume": 0.8, "PitchVar": 0.03, "MaxVoices": 2, "MinInterval": 0.05, "Assets": ["S_Place_Wood_1"] }, ... }
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Audio/sfx_overrides.json")))) { return; }
	TSharedPtr<FJsonObject> Root;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid()) { return; }
	for (const auto& Pair : Root->Values)
	{
		const int32* I = DefIndex.Find(FName(*Pair.Key));
		const TSharedPtr<FJsonObject>* Obj = nullptr;
		if (!I || !Pair.Value->TryGetObject(Obj)) { continue; }
		FDNISfxDef& D = Defs[*I];
		double V;
		if ((*Obj)->TryGetNumberField(TEXT("Volume"), V)) { D.Volume = V; }
		if ((*Obj)->TryGetNumberField(TEXT("PitchVar"), V)) { D.PitchVar = V; }
		if ((*Obj)->TryGetNumberField(TEXT("MaxVoices"), V)) { D.MaxVoices = static_cast<int32>(V); }
		if ((*Obj)->TryGetNumberField(TEXT("MinInterval"), V)) { D.MinInterval = V; }
		if ((*Obj)->TryGetNumberField(TEXT("MaxDistance"), V)) { D.MaxDistance = V; }
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if ((*Obj)->TryGetArrayField(TEXT("Assets"), Arr))
		{
			D.Assets.Reset();
			for (const auto& A : *Arr) { D.Assets.Add(FName(*A->AsString())); }
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------

bool UDNIAudioSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && !IsRunningDedicatedServer();
}

void UDNIAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadVolumes();
	BuildTable();
	ApplyOverrides();
	Rng.Initialize(FPlatformTime::Cycles());
	UE_LOG(LogDNIAudio, Log, TEXT("Audio ready: %d names. Volumes master %.2f sfx %.2f music %.2f ambience %.2f"), DefIndex.Num(),
		GetBusVolume(EDNIAudioBus::Master), GetBusVolume(EDNIAudioBus::Sfx), GetBusVolume(EDNIAudioBus::Music), GetBusVolume(EDNIAudioBus::Ambience));
}

void UDNIAudioSubsystem::Deinitialize()
{
	LogStats();
	Super::Deinitialize();
}

UDNIAudioSubsystem* UDNIAudioSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UDNIAudioSubsystem>() : nullptr;
}

void UDNIAudioSubsystem::Sfx(const UObject* WorldContext, FName Name, FVector Location, float Volume, float Pitch)
{
	if (UDNIAudioSubsystem* A = Get(WorldContext)) { A->PlaySfx(Name, Location, Volume, Pitch); }
}

void UDNIAudioSubsystem::Sfx2D(const UObject* WorldContext, FName Name, float Volume, float Pitch)
{
	if (UDNIAudioSubsystem* A = Get(WorldContext)) { A->PlaySfx2D(Name, Volume, Pitch); }
}

const FDNISfxDef* UDNIAudioSubsystem::Find(FName Name) const
{
	const int32* I = DefIndex.Find(Name);
	return I ? &Defs[*I] : nullptr;
}

USoundBase* UDNIAudioSubsystem::LoadSound(FName Asset)
{
	if (const TObjectPtr<USoundBase>* Found = Loaded.Find(Asset)) { return *Found; }
	USoundBase* S = DNIArt::Sound(*Asset.ToString());
	if (S) { Loaded.Add(Asset, S); }
	else if (!MissingWarned.Contains(Asset))
	{
		MissingWarned.Add(Asset);
		UE_LOG(LogDNIAudio, Warning, TEXT("Sound asset /Game/Sounds/%s is not imported yet; skipping."), *Asset.ToString());
	}
	return S;
}

FVector UDNIAudioSubsystem::ListenerLocation() const
{
	if (const UWorld* W = GetWorld())
	{
		if (const APlayerController* PC = W->GetFirstPlayerController())
		{
			if (PC->PlayerCameraManager) { return PC->PlayerCameraManager->GetCameraLocation(); }
			if (const APawn* P = PC->GetPawn()) { return P->GetActorLocation(); }
		}
	}
	return FVector::ZeroVector;
}

// ---------------------------------------------------------------------------------------------------------------------
// One-shots

bool UDNIAudioSubsystem::Play(const FDNISfxDef& Def, bool b3D, FVector Location, float Volume, float Pitch)
{
	FStats& S = Stats.FindOrAdd(Def.Name);
	const double Now = FPlatformTime::Seconds();
	const auto Report = [&](const TCHAR* What) { if (GAudioLog) { UE_LOG(LogDNIAudio, Log, TEXT("PlaySfx %s %s%s"), *Def.Name.ToString(), What, b3D ? *FString::Printf(TEXT(" at %.0f,%.0f,%.0f"), Location.X, Location.Y, Location.Z) : TEXT(" 2D")); } };

	if (b3D && FVector::DistSquared(Location, ListenerLocation()) > FMath::Square(Def.MaxDistance)) { ++S.SkipDistance; Report(TEXT("skipped(far)")); return false; }
	if (double* Last = LastStart.Find(Def.Name)) { if (Now - *Last < Def.MinInterval) { ++S.SkipInterval; Report(TEXT("skipped(interval)")); return false; } }

	TArray<double>& Starts = RecentStarts.FindOrAdd(Def.Name);
	Starts.RemoveAll([Now](double T) { return Now - T > 1.2; });	// a voice rarely outlives this; longer sounds just get slightly more overlap
	if (Starts.Num() >= Def.MaxVoices) { ++S.SkipVoices; Report(TEXT("skipped(voices)")); return false; }
	GlobalStarts.RemoveAll([Now](double T) { return Now - T > 0.1; });
	if (GlobalStarts.Num() >= GlobalVoiceCap) { ++S.SkipVoices; Report(TEXT("skipped(global)")); return false; }

	if (Def.Assets.Num() == 0) { return false; }
	USoundBase* Sound = LoadSound(Def.Assets[Rng.RandRange(0, Def.Assets.Num() - 1)]);
	if (!Sound) { ++S.Missing; Report(TEXT("missing")); return false; }

	const float Vol = Volume * Def.Volume * (1.f + Rng.FRandRange(-Def.VolVar, Def.VolVar)) * BusGain(Def.Bus);
	const float Pit = Pitch * (1.f + Rng.FRandRange(-Def.PitchVar, Def.PitchVar));
	if (b3D) { UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, Vol, Pit); }
	else { UGameplayStatics::PlaySound2D(this, Sound, Vol, Pit); }

	Starts.Add(Now); GlobalStarts.Add(Now); LastStart.Add(Def.Name, Now);
	++S.Played; ++TotalPlayed;
	if (Def.Activity > 0.f) { PulseActivity(Def.Activity); }
	Report(TEXT("played"));
	if (!bFirstLightDone && Def.Name == TEXT("Plant.Wake"))
	{
		bFirstLightDone = true;	// the first time light reaches a crop in this world: a little chime after the usual perk-up sound
		FTimerHandle H;
		const FVector At = Location; const bool b = b3D;
		GetWorld()->GetTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this, At, b]()
		{
			if (const FDNISfxDef* D = Find(TEXT("Plant.FirstLight"))) { Play(*D, b, At, 1.f, 1.f); }
		}), 0.35f, false);
	}
	return true;
}

bool UDNIAudioSubsystem::PlaySfx(FName Name, FVector Location, float Volume, float Pitch)
{
	const FDNISfxDef* D = Find(Name);
	if (!D)
	{
		if (!MissingWarned.Contains(Name)) { MissingWarned.Add(Name); UE_LOG(LogDNIAudio, Warning, TEXT("PlaySfx: unknown name '%s' (see docs/design/AUDIO.md)"), *Name.ToString()); }
		return false;
	}
	return Play(*D, true, Location, Volume, Pitch);
}

bool UDNIAudioSubsystem::PlaySfx2D(FName Name, float Volume, float Pitch)
{
	const FDNISfxDef* D = Find(Name);
	if (!D)
	{
		if (!MissingWarned.Contains(Name)) { MissingWarned.Add(Name); UE_LOG(LogDNIAudio, Warning, TEXT("PlaySfx2D: unknown name '%s' (see docs/design/AUDIO.md)"), *Name.ToString()); }
		return false;
	}
	return Play(*D, false, FVector::ZeroVector, Volume, Pitch);
}

void UDNIAudioSubsystem::LogStats() const
{
	for (const auto& P : Stats)
	{
		UE_LOG(LogDNIAudio, Log, TEXT("AudioStats %-22s played %d, skipped: voices %d interval %d far %d, missing %d"), *P.Key.ToString(), P.Value.Played, P.Value.SkipVoices, P.Value.SkipInterval, P.Value.SkipDistance, P.Value.Missing);
	}
	UE_LOG(LogDNIAudio, Log, TEXT("AudioStats total one-shots played: %d"), TotalPlayed);
}

// ---------------------------------------------------------------------------------------------------------------------
// Loops

UAudioComponent* UDNIAudioSubsystem::MakeLoopComponent(const FDNISfxDef& Def, bool b3D, FVector Location)
{
	if (Def.Assets.Num() == 0) { return nullptr; }
	USoundBase* Sound = LoadSound(Def.Assets[0]);
	if (!Sound) { return nullptr; }
	UAudioComponent* C = b3D ? UGameplayStatics::SpawnSoundAtLocation(this, Sound, Location, FRotator::ZeroRotator, 0.f, 1.f, 0.f, nullptr, nullptr, false)
	                         : UGameplayStatics::SpawnSound2D(this, Sound, 0.f, 1.f, 0.f, nullptr, false, false);
	if (C) { C->bAutoDestroy = false; }
	return C;
}

void UDNIAudioSubsystem::SetLoopEmitter(FName LoopName, AActor* Emitter, float Intensity)
{
	if (!Emitter || !Find(LoopName)) { return; }
	FLoopState& L = Loops.FindOrAdd(LoopName);
	for (FLoopEmitter& E : L.Emitters)
	{
		if (E.Actor.Get() == Emitter) { E.Intensity = Intensity; return; }
	}
	L.Emitters.Add({ Emitter, Intensity });
	if (GAudioLog) { UE_LOG(LogDNIAudio, Log, TEXT("Loop %s emitter added: %s (%d)"), *LoopName.ToString(), *Emitter->GetName(), L.Emitters.Num()); }
}

void UDNIAudioSubsystem::ClearLoopEmitter(FName LoopName, AActor* Emitter)
{
	if (FLoopState* L = Loops.Find(LoopName)) { L->Emitters.RemoveAll([Emitter](const FLoopEmitter& E) { return E.Actor.Get() == Emitter; }); }
}

void UDNIAudioSubsystem::TickLoops(float Dt)
{
	LoopClock += Dt;
	const FVector Ear = ListenerLocation();
	for (auto& Pair : Loops)
	{
		const FDNISfxDef* Def = Find(Pair.Key);
		FLoopState& L = Pair.Value;
		if (!Def) { continue; }
		L.Emitters.RemoveAll([](const FLoopEmitter& E) { return !E.Actor.IsValid(); });

		// Nearest MaxVoices audible emitters win. A voice keeps its emitter while that emitter stays in the winning set (no hopping).
		struct FCand { AActor* A; float D2; float I; };
		TArray<FCand> Cands;
		const float Max2 = FMath::Square(Def->MaxDistance);
		for (const FLoopEmitter& E : L.Emitters)
		{
			if (E.Intensity <= 0.01f) { continue; }
			const float D2 = FVector::DistSquared(E.Actor->GetActorLocation(), Ear);
			if (D2 < Max2) { Cands.Add({ E.Actor.Get(), D2, E.Intensity }); }
		}
		Cands.Sort([](const FCand& A, const FCand& B) { return A.D2 < B.D2; });
		const int32 Allowed = Def->bGrowsWithFactory ? FMath::Clamp(1 + (FactorySize > 0.25f) + (FactorySize > 0.55f), 1, Def->MaxVoices) : Def->MaxVoices;
		if (Cands.Num() > Allowed) { Cands.SetNum(Allowed); }

		while (L.Voices.Num() < Def->MaxVoices) { L.Voices.AddDefaulted(); }
		// 1. keep voices whose owner is still winning
		TArray<bool> Taken; Taken.Init(false, Cands.Num());
		for (FLoopVoice& V : L.Voices)
		{
			int32 Keep = INDEX_NONE;
			for (int32 i = 0; i < Cands.Num(); ++i) { if (Cands[i].A == V.Owner.Get() && !Taken[i]) { Keep = i; break; } }
			if (Keep != INDEX_NONE) { Taken[Keep] = true; } else { V.Owner = nullptr; }
		}
		// 2. give free voices to unserved winners
		for (int32 i = 0; i < Cands.Num(); ++i)
		{
			if (Taken[i]) { continue; }
			for (FLoopVoice& V : L.Voices)
			{
				if (V.Owner.IsValid() || V.Smooth > 0.02f) { continue; }	// wait for a fading voice to finish before reuse
				V.Owner = Cands[i].A; Taken[i] = true;
				if (!V.Comp) { V.Comp = MakeLoopComponent(*Def, true, Cands[i].A->GetActorLocation()); }
				if (V.Comp)
				{
					V.Comp->SetWorldLocation(Cands[i].A->GetActorLocation());
					V.Comp->SetPitchMultiplier(1.f + Rng.FRandRange(-0.03f, 0.03f));	// two belts side by side do not phase
					V.Comp->SetVolumeMultiplier(0.f);
					V.Comp->Play(Rng.FRand() * 2.f);
				}
				break;
			}
		}
		// 3. ease volumes
		for (FLoopVoice& V : L.Voices)
		{
			if (!V.Comp) { continue; }
			float Target = 0.f, Inten = 0.f;
			if (AActor* O = V.Owner.Get())
			{
				for (const FCand& C : Cands) { if (C.A == O) { Inten = C.I; } }
				Target = FMath::Clamp(Inten, 0.f, 1.f);
				V.Comp->SetWorldLocation(O->GetActorLocation());
				const float Pitch = FMath::Lerp(Def->PitchLow, Def->PitchHigh, FMath::Clamp(Inten, 0.f, 1.f));
				V.Comp->SetPitchMultiplier(Pitch * (0.97f + 0.06f * FMath::Frac(reinterpret_cast<UPTRINT>(V.Comp.Get()) * 0.0001f)));
			}
			V.Smooth = FMath::FInterpConstantTo(V.Smooth, Target, Dt, 3.5f);
			const float Grow = Def->bGrowsWithFactory ? FMath::Lerp(0.7f, 1.f, FactorySize) : 1.f;
			V.Comp->SetVolumeMultiplier(V.Smooth * Def->Volume * Grow * BusGain(Def->Bus));
			if (V.Smooth <= 0.001f && Target <= 0.f && V.Comp->IsPlaying()) { V.Comp->Stop(); }
		}
	}
}

void UDNIAudioSubsystem::SetLoop2D(FName LoopName, bool bOn, float Intensity)
{
	const FDNISfxDef* Def = Find(LoopName);
	if (!Def) { return; }
	FLoop2D& L = Loops2D.FindOrAdd(LoopName);
	if (bOn && !L.bOn && GAudioLog) { UE_LOG(LogDNIAudio, Log, TEXT("Loop2D %s on"), *LoopName.ToString()); }
	L.bOn = bOn; L.Intensity = Intensity;
}

void UDNIAudioSubsystem::TickLoops2D(float Dt)
{
	for (auto& Pair : Loops2D)
	{
		const FDNISfxDef* Def = Find(Pair.Key);
		FLoop2D& L = Pair.Value;
		if (!Def) { continue; }
		const float Target = L.bOn ? FMath::Clamp(L.Intensity, 0.f, 1.f) : 0.f;
		if (Target > 0.f && !L.Comp) { L.Comp = MakeLoopComponent(*Def, false, FVector::ZeroVector); if (L.Comp) { L.Comp->SetVolumeMultiplier(0.f); L.Comp->Play(); } }
		if (!L.Comp) { continue; }
		if (Target > 0.f && !L.Comp->IsPlaying()) { L.Comp->Play(); }
		L.Smooth = FMath::FInterpConstantTo(L.Smooth, Target, Dt, 3.f);
		L.Comp->SetVolumeMultiplier(L.Smooth * Def->Volume * BusGain(Def->Bus));
		L.Comp->SetPitchMultiplier(FMath::Lerp(Def->PitchLow, Def->PitchHigh, FMath::Clamp(L.Intensity, 0.f, 1.f)));
		if (L.Smooth <= 0.001f && Target <= 0.f && L.Comp->IsPlaying()) { L.Comp->Stop(); }
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Music

void UDNIAudioSubsystem::PlayMusic(FName Track, float FadeSeconds)
{
	if (Track == CurrentTrack && MusicFadeTarget > 0.f) { return; }
	const FDNISfxDef* Def = Find(Track);
	if (!Def || Def->Bus != EDNIAudioBus::Music || Def->Assets.Num() == 0) { return; }
	USoundBase* Base = LoadSound(Def->Assets[0]);
	if (!Base) { return; }
	const double Now = FPlatformTime::Seconds();
	for (FMusicLayer* M : { &MusicBase, &MusicLayer })
	{
		if (M->Comp) { M->Comp->FadeOut(FadeSeconds, 0.f); Dying.Add({ M->Comp, Now + FadeSeconds + 0.5 }); M->Comp = nullptr; }
	}
	USoundBase* Layer = Def->Assets.Num() > 1 ? LoadSound(Def->Assets[1]) : nullptr;
	MusicBase.Comp = UGameplayStatics::SpawnSound2D(this, Base, 0.f, 1.f, 0.f, nullptr, false, false);
	if (Layer) { MusicLayer.Comp = UGameplayStatics::SpawnSound2D(this, Layer, 0.f, 1.f, 0.f, nullptr, false, false); }
	MusicBase.Gain = MusicLayer.Gain = 0.f;
	MusicFade = 0.f; MusicFadeTarget = 1.f; MusicFadeRate = 1.f / FMath::Max(FadeSeconds, 0.1f);
	CurrentTrack = Track;
	UE_LOG(LogDNIAudio, Log, TEXT("Music %s"), *Track.ToString());
}

void UDNIAudioSubsystem::StopMusic(float FadeSeconds)
{
	MusicFadeTarget = 0.f; MusicFadeRate = 1.f / FMath::Max(FadeSeconds, 0.1f); CurrentTrack = NAME_None;
}

void UDNIAudioSubsystem::PulseActivity(float Amount) { Activity = FMath::Clamp(Activity + Amount, 0.f, 1.f); }
void UDNIAudioSubsystem::SetDuck(float Gain01) { DuckTarget = FMath::Clamp(Gain01, 0.f, 1.f); }

void UDNIAudioSubsystem::UpdateFactorySize(float Dt)
{
	// Counts working emitters. About 60 belts, a few harvesters and generators make a "full" factory.
	const auto Count = [this](const TCHAR* N) { int32 K = 0; if (const FLoopState* L = Loops.Find(FName(N))) { for (const FLoopEmitter& E : L->Emitters) { K += (E.Actor.IsValid() && E.Intensity > 0.01f); } } return K; };
	FactoryTarget = FMath::Clamp(Count(TEXT("Belt.Loop")) / 60.f + Count(TEXT("Harvester.Whirr")) * 0.12f + Count(TEXT("Generator.Hum")) * 0.10f + Count(TEXT("Sprinkler.Spray")) * 0.04f, 0.f, 1.f);
	FactorySize = FMath::FInterpTo(FactorySize, FactoryTarget, Dt, 0.15f);	// takes several seconds to follow, so the music never lurches
	if (!bGrowthTrackSwitched && FactorySize > 0.6f && CurrentTrack == TEXT("Music.Hearth")) { bGrowthTrackSwitched = true; PlayMusic(TEXT("Music.Lantern"), 8.f); }
}

void UDNIAudioSubsystem::TickMusic(float Dt)
{
	Activity = FMath::Max(0.f, Activity - Dt * 0.05f);	// calm again after about 20 s of nothing
	DuckGain = FMath::FInterpTo(DuckGain, DuckTarget, Dt, 1.5f);
	MusicFade = FMath::FInterpConstantTo(MusicFade, MusicFadeTarget, Dt, MusicFadeRate);
	const float Busy = FMath::SmoothStep(0.15f, 0.8f, Activity);
	const float Ducked = FMath::Lerp(1.f, 0.62f, Busy);	// busier: whole music sits back
	const float Def = (Find(CurrentTrack) ? Find(CurrentTrack)->Volume : 1.f);
	const float Intro = FMath::Lerp(0.5f, 1.f, FMath::SmoothStep(30.f, 120.f, WorldAge));	// the first minute is quieter and eases in
	const float Level = MusicFade * Ducked * DuckGain * Def * Intro * BusGain(EDNIAudioBus::Music);
	if (MusicBase.Comp)
	{
		MusicBase.Gain = FMath::FInterpTo(MusicBase.Gain, Level, Dt, 4.f);
		MusicBase.Comp->SetVolumeMultiplier(MusicBase.Gain);
		if (!MusicBase.Comp->IsPlaying()) { MusicBase.Comp->Play(); if (MusicLayer.Comp) { MusicLayer.Comp->Play(); } }
		if (MusicFade <= 0.f && MusicFadeTarget <= 0.f) { MusicBase.Comp->Stop(); if (MusicLayer.Comp) { MusicLayer.Comp->Stop(); } }
	}
	if (MusicLayer.Comp)
	{
		MusicLayer.Gain = FMath::FInterpTo(MusicLayer.Gain, Level * FMath::Max(Busy, FactorySize * 0.75f) * 1.25f, Dt, 1.2f);	// the layer swells in slowly and leaves slowly
		MusicLayer.Comp->SetVolumeMultiplier(MusicLayer.Gain);
	}
	const double Now = FPlatformTime::Seconds();
	for (int32 i = Dying.Num() - 1; i >= 0; --i)
	{
		if (Now >= Dying[i].KillAt) { if (Dying[i].Comp) { Dying[i].Comp->DestroyComponent(); } Dying.RemoveAtSwap(i); }
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Ambience

void UDNIAudioSubsystem::SetAmbienceEnabled(bool bEnabled) { bAmbience = bEnabled; }

void UDNIAudioSubsystem::TickAmbience(float Dt)
{
	const FDNISfxDef* Bed = Find(TEXT("Amb.Bed"));
	if (bAmbience && Bed && !AmbBed) { AmbBed = MakeLoopComponent(*Bed, false, FVector::ZeroVector); if (AmbBed) { AmbBed->SetVolumeMultiplier(0.f); AmbBed->Play(); } }
	AmbGain = FMath::FInterpConstantTo(AmbGain, bAmbience ? 1.f : 0.f, Dt, 0.3f);
	if (AmbBed && Bed) { AmbBed->SetVolumeMultiplier(AmbGain * Bed->Volume * DuckGain * FMath::Lerp(0.6f, 1.f, FMath::SmoothStep(20.f, 90.f, WorldAge)) * BusGain(EDNIAudioBus::Ambience)); }
	if (!bAmbience) { return; }

	const FVector Ear = ListenerLocation();
	NextDrip -= Dt; NextWind -= Dt; NextReson -= Dt;
	if (NextDrip <= 0.f)
	{
		NextDrip = Rng.FRandRange(1.5f, 6.5f);
		const float Ang = Rng.FRandRange(0.f, 2.f * PI), R = Rng.FRandRange(500.f, 2200.f);
		PlaySfx(TEXT("Amb.Drip"), Ear + FVector(FMath::Cos(Ang) * R, FMath::Sin(Ang) * R, -Rng.FRandRange(80.f, 220.f)), 1.f, 1.f);
	}
	if (NextWind <= 0.f && WorldAge > 40.f) { NextWind = Rng.FRandRange(14.f, 34.f); PlaySfx2D(TEXT("Amb.Wind"), Rng.FRandRange(0.6f, 1.f)); }
	if (NextReson <= 0.f) { NextReson = Rng.FRandRange(28.f, 60.f); PlaySfx2D(TEXT("Amb.Resonance"), Rng.FRandRange(0.6f, 1.f)); }
}

void UDNIAudioSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	WorldAge += DeltaTime;
	if (!bMusicStarted && WorldAge > 8.f) { bMusicStarted = true; if (CurrentTrack.IsNone()) { PlayMusic(TEXT("Music.Hearth"), 12.f); } }
	UpdateFactorySize(DeltaTime);
	TickLoops(DeltaTime);
	TickLoops2D(DeltaTime);
	TickMusic(DeltaTime);
	TickAmbience(DeltaTime);
}
