#pragma once

#include "Containers/Ticker.h"
#include "CoreMinimal.h"
#include "Scalability.h"

class ACameraActor;
class APlayerController;
class FJsonObject;
class FJsonValue;
class UDNIGameUserSettings;
class UGameInstance;

/**
 * -DNIPerf: shows a fixed set of views at every preset, times them, writes Saved/Perf/Perf_<time>.json and quits.
 * Looks through its own camera; never moves the player, the mirror or the crops. See docs/PERFORMANCE.md.
 */
class FDNIPerfRunner
{
public:
	explicit FDNIPerfRunner(UGameInstance& InGame);
	~FDNIPerfRunner();

private:
	enum class EPhase : uint8 { WaitForWorld, WarmUp, Settle, Measure, Done };

	struct FSample
	{
		float Frame = 0.f;
		float Game = 0.f;
		float Render = 0.f;
		float RHI = 0.f;
		float GPU = 0.f;
	};

	bool Tick(float DeltaTime);
	bool Begin();
	void StartPreset();
	void ShowView(int32 Index);
	void EnterPhase(EPhase Next);
	void FinishView();
	void FinishPreset();
	void Finish(const TCHAR* Problem);
	void Restore();
	static TSharedRef<FJsonObject> Summarise(TConstArrayView<FSample> Samples);

	TWeakObjectPtr<UGameInstance> Game;
	TWeakObjectPtr<APlayerController> Player;
	TWeakObjectPtr<ACameraActor> Camera;
	TWeakObjectPtr<class ADNIMirror> Mount;
	bool bMountPlaced = false;
	TArray<TWeakObjectPtr<AActor>> StressActors;
	FString StressSummary;
	FString StressMode;
	FString PickedQuality;
	float PickedScale = 0.f;
	TWeakObjectPtr<AActor> OldViewTarget;
	TWeakObjectPtr<UDNIGameUserSettings> Settings;
	FTSTicker::FDelegateHandle Ticker;

	EPhase Phase = EPhase::WaitForWorld;
	int32 Preset = 0;
	/** Quality levels to measure, in order; -DNIPerfPresets=2,2 measures High twice. */
	TArray<int32> PresetOrder = { 0, 1, 2, 3 };
	int32 Round = 0;
	int32 Hitches = 0;
	int32 View = 0;
	double PhaseStart = 0.0;
	double LastTick = 0.0;
	double WarmUpStart = 0.0;
	float MeasureSeconds = 6.f;
	bool bWarmUpTimedOut = false;
	bool bLostFocus = false;

	TArray<FSample> ViewSamples;
	TArray<FSample> PresetSamples;
	TArray<TSharedPtr<FJsonValue>> ViewResults;
	TArray<TSharedPtr<FJsonValue>> PresetResults;

	bool bSettingsTouched = false;
	Scalability::FQualityLevels OldLevels;
	bool bOldVSync = false;
	float OldFrameLimit = 0.f;
};
