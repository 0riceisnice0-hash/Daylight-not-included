// Every sound in the game goes through here: PlaySfx("Place.Wood", Location). Names are listed in docs/design/AUDIO.md.
// Unknown names or sounds that are not imported yet are skipped quietly (logged once), so callers never need to check.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DNIAudioSubsystem.generated.h"

class UAudioComponent;
class USoundBase;

/** Volume sliders. Master multiplies the other three. */
UENUM(BlueprintType)
enum class EDNIAudioBus : uint8
{
	Master,
	Sfx,
	Music,
	Ambience,
};

/** One row of the name-to-sound table. Rows are built in DNIAudioSubsystem.cpp and can be tuned by Content/Audio/sfx_overrides.json. */
struct FDNISfxDef
{
	FName Name;
	TArray<FName> Assets;	// /Game/Sounds/<asset>; one is picked at random per play
	float Volume = 1.f;
	float PitchVar = 0.05f;	// +/- fraction of random pitch
	float VolVar = 0.06f;
	int32 MaxVoices = 4;	// at once, for one-shots; for loops: how many emitters are heard at once (nearest first)
	float MinInterval = 0.04f;	// seconds between two plays of this name, anywhere
	float MaxDistance = 3000.f;	// cm; farther one-shots are skipped without loading anything
	EDNIAudioBus Bus = EDNIAudioBus::Sfx;
	bool bLoop = false;
	float PitchLow = 1.f;	// loops: pitch at intensity 0 and at intensity 1
	float PitchHigh = 1.f;
	float Activity = 0.05f;	// how much a play nudges the music "busy" level
	bool bGrowsWithFactory = false;	// loops: fewer voices and a softer level while the factory is small (belt hum)
};

/** One subsystem per game world. Get it with UDNIAudioSubsystem::Get(this) or just call the static UDNIAudioSubsystem::Sfx(). */
UCLASS()
class DNI_API UDNIAudioSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDNIAudioSubsystem, STATGROUP_Tickables); }

	static UDNIAudioSubsystem* Get(const UObject* WorldContext);

	/** Null-safe one-liners for callers: UDNIAudioSubsystem::Sfx(this, "Place.Wood", GetActorLocation()). */
	static void Sfx(const UObject* WorldContext, FName Name, FVector Location, float Volume = 1.f, float Pitch = 1.f);
	static void Sfx2D(const UObject* WorldContext, FName Name, float Volume = 1.f, float Pitch = 1.f);

	// ---- One-shots -----------------------------------------------------------------------------------------------
	/** Plays the named sound in the world. Random variant, small random pitch; skipped if too many are already playing. Returns true if played. */
	UFUNCTION(BlueprintCallable, Category = "DNI|Audio")
	bool PlaySfx(FName Name, FVector Location, float Volume = 1.f, float Pitch = 1.f);

	/** Same, but with no position (UI, pickups in hand, money). */
	UFUNCTION(BlueprintCallable, Category = "DNI|Audio")
	bool PlaySfx2D(FName Name, float Volume = 1.f, float Pitch = 1.f);

	// ---- Loops that belong to many things (belts, harvesters, sprinklers, generators, cat) ------------------------
	/** Say "this actor makes this loop now". Only the nearest few emitters of a loop are actually heard, so 200 belts cost 3 voices.
	 *  Call again to change Intensity (0..1: volume and pitch follow it, 0 is silent). Call from BeginPlay and when the state changes. */
	UFUNCTION(BlueprintCallable, Category = "DNI|Audio")
	void SetLoopEmitter(FName LoopName, AActor* Emitter, float Intensity = 1.f);

	/** Call from EndPlay, or when the machine stops. */
	UFUNCTION(BlueprintCallable, Category = "DNI|Audio")
	void ClearLoopEmitter(FName LoopName, AActor* Emitter);

	/** A loop with no position, for the local player: beam hum while standing in light, mirror creak in aim mode, water pour. Intensity 0..1. */
	UFUNCTION(BlueprintCallable, Category = "DNI|Audio")
	void SetLoop2D(FName LoopName, bool bOn, float Intensity = 1.f);

	// ---- Music and ambience --------------------------------------------------------------------------------------
	/** Starts a track (fades the old one out). Names: Music.Hearth, Music.Lantern. */
	UFUNCTION(BlueprintCallable, Category = "DNI|Audio")
	void PlayMusic(FName Track, float FadeSeconds = 4.f);

	UFUNCTION(BlueprintCallable, Category = "DNI|Audio")
	void StopMusic(float FadeSeconds = 3.f);

	/** Nudge the "busy" level (0 calm .. 1 busy). Music ducks a little and its second layer fades in as it rises. PlaySfx does this by itself. */
	UFUNCTION(BlueprintCallable, Category = "DNI|Audio")
	void PulseActivity(float Amount = 0.2f);

	/** Cave bed, drips, wind and resonance. Starts by itself when the world begins; call with false in menus. */
	UFUNCTION(BlueprintCallable, Category = "DNI|Audio")
	void SetAmbienceEnabled(bool bEnabled);

	/** Multiplier on all music and ambience for story moments (0 mutes, 1 normal). Fades. */
	UFUNCTION(BlueprintCallable, Category = "DNI|Audio")
	void SetDuck(float Gain01);

	/** 0 (empty cave) .. 1 (big busy factory): derived from the loop emitters (belts, harvesters, generators, sprinklers). Music and belt hum follow it. */
	UFUNCTION(BlueprintPure, Category = "DNI|Audio")
	float GetFactorySize() const { return FactorySize; }

	// ---- Settings hook (SAVEPERF / UI sliders) ---------------------------------------------------------------------
	/** 0..1, default 1 (Music 0.55, Ambience 0.8). Applies live and is remembered in GameUserSettings.ini section [DNI.Audio]. */
	UFUNCTION(BlueprintCallable, Category = "DNI|Audio")
	static void SetBusVolume(EDNIAudioBus Bus, float Volume01, bool bSave = true);

	UFUNCTION(BlueprintPure, Category = "DNI|Audio")
	static float GetBusVolume(EDNIAudioBus Bus);

	static void LoadVolumes();
	static void SaveVolumes();

	// ---- Checks ------------------------------------------------------------------------------------------------
	/** Prints per-name counts (played, skipped for too many voices, skipped for interval, missing) to the log. Console: DNI.AudioStats */
	void LogStats() const;

	/** Number of one-shots played since the world began. For tests. */
	int32 GetPlayedCount() const { return TotalPlayed; }

private:
	struct FLoopEmitter { TWeakObjectPtr<AActor> Actor; float Intensity = 1.f; };
	struct FLoopVoice { TObjectPtr<UAudioComponent> Comp = nullptr; TWeakObjectPtr<AActor> Owner; float Smooth = 0.f; };
	struct FLoopState { TArray<FLoopEmitter> Emitters; TArray<FLoopVoice> Voices; };
	struct FStats { int32 Played = 0, SkipVoices = 0, SkipInterval = 0, SkipDistance = 0, Missing = 0; };
	struct FMusicLayer { TObjectPtr<UAudioComponent> Comp = nullptr; float Gain = 0.f; };
	struct FDying { TObjectPtr<UAudioComponent> Comp = nullptr; double KillAt = 0; };

	void BuildTable();
	void ApplyOverrides();
	void Add(const TCHAR* Name, const TCHAR* Assets, float Volume = 1.f, int32 MaxVoices = 4, float MinInterval = 0.04f, float PitchVar = 0.05f);
	FDNISfxDef& Last() { return Defs.Last(); }
	const FDNISfxDef* Find(FName Name) const;
	USoundBase* LoadSound(FName Asset);
	bool Play(const FDNISfxDef& Def, bool b3D, FVector Location, float Volume, float Pitch);
	FVector ListenerLocation() const;
	float BusGain(EDNIAudioBus Bus) const;
	void TickLoops(float Dt);
	void TickMusic(float Dt);
	void TickAmbience(float Dt);
	void TickLoops2D(float Dt);
	UAudioComponent* MakeLoopComponent(const FDNISfxDef& Def, bool b3D, FVector Location);

	TArray<FDNISfxDef> Defs;
	TMap<FName, int32> DefIndex;
	UPROPERTY() TMap<FName, TObjectPtr<USoundBase>> Loaded;
	TSet<FName> MissingWarned;
	TMap<FName, TArray<double>> RecentStarts;
	TMap<FName, double> LastStart;
	TMap<FName, FStats> Stats;
	TArray<double> GlobalStarts;
	int32 TotalPlayed = 0;

	TMap<FName, FLoopState> Loops;
	struct FLoop2D { TObjectPtr<UAudioComponent> Comp = nullptr; bool bOn = false; float Intensity = 1.f; float Smooth = 0.f; };
	TMap<FName, FLoop2D> Loops2D;
	double LoopClock = 0.0;

	FName CurrentTrack;
	FMusicLayer MusicBase, MusicLayer;
	TArray<FDying> Dying;
	float MusicFade = 1.f;		// 0..1, fades a track in on start and out when stopping
	float MusicFadeTarget = 0.f;
	float MusicFadeRate = 0.25f;
	float Activity = 0.f;
	float DuckGain = 1.f, DuckTarget = 1.f;

	bool bAmbience = true;
	UPROPERTY() TObjectPtr<UAudioComponent> AmbBed;
	float AmbGain = 0.f;
	float NextDrip = 2.f, NextWind = 12.f, NextReson = 25.f;
	FRandomStream Rng;
	bool bMusicStarted = false;
	bool bFirstLightDone = false;
	bool bGrowthTrackSwitched = false;
	float FactorySize = 0.f;
	float FactoryTarget = 0.f;
	void UpdateFactorySize(float Dt);
	float WorldAge = 0.f;
};
