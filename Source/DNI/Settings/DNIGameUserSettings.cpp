#include "Settings/DNIGameUserSettings.h"

#include "Core/DNITypes.h"
#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"

UDNIGameUserSettings* UDNIGameUserSettings::Get()
{
	return GEngine ? Cast<UDNIGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

float UDNIGameUserSettings::GetMouseSensitivity()
{
	const UDNIGameUserSettings* Settings = Get();
	return Settings ? FMath::Clamp(Settings->MouseSensitivity, MinMouseSensitivity, MaxMouseSensitivity) : 1.f;
}

void UDNIGameUserSettings::SetMouseSensitivity(float NewValue)
{
	MouseSensitivity = FMath::Clamp(NewValue, MinMouseSensitivity, MaxMouseSensitivity);
	OnChanged.Broadcast();
}

void UDNIGameUserSettings::SetSunGlare(float NewValue)
{
	SunGlare = FMath::Clamp(NewValue, 0.f, 100.f);
	ApplySunGlare();
	OnChanged.Broadcast();
}

float UDNIGameUserSettings::GetVolumeValue(EDNIVolume Bus) const
{
	switch (Bus)
	{
	case EDNIVolume::Master: return FMath::Clamp(MasterVolume, 0.f, 1.f);
	case EDNIVolume::Music: return FMath::Clamp(MusicVolume, 0.f, 1.f);
	case EDNIVolume::Sfx: return FMath::Clamp(SfxVolume, 0.f, 1.f);
	default: return FMath::Clamp(AmbienceVolume, 0.f, 1.f);
	}
}

float UDNIGameUserSettings::GetVolume(EDNIVolume Bus)
{
	const UDNIGameUserSettings* Settings = Get();
	return Settings ? Settings->GetVolumeValue(Bus) : 1.f;
}

float UDNIGameUserSettings::GetEffectiveVolume(EDNIVolume Bus)
{
	return Bus == EDNIVolume::Master ? GetVolume(Bus) : GetVolume(Bus) * GetVolume(EDNIVolume::Master);
}

void UDNIGameUserSettings::SetVolume(EDNIVolume Bus, float Value)
{
	Value = FMath::Clamp(Value, 0.f, 1.f);
	switch (Bus)
	{
	case EDNIVolume::Master: MasterVolume = Value; break;
	case EDNIVolume::Music: MusicVolume = Value; break;
	case EDNIVolume::Sfx: SfxVolume = Value; break;
	default: AmbienceVolume = Value; break;
	}
	ApplyMasterVolume();
	OnChanged.Broadcast();
}

void UDNIGameUserSettings::ApplyMasterVolume() const
{
	// AUDIO's buses ride on top of this: Master scales the whole device, so a missing sound class can never bypass the slider.
	if (GEngine)
	{
		if (FAudioDeviceHandle Device = GEngine->GetMainAudioDevice())
		{
			Device->SetTransientPrimaryVolume(FMath::Clamp(MasterVolume, 0.f, 1.f));
		}
	}
}

float UDNIGameUserSettings::GetAimPrecisionFactor()
{
	const UDNIGameUserSettings* Settings = Get();
	return Settings ? FMath::Clamp(Settings->AimPrecision, MinAimPrecision, MaxAimPrecision) : 0.15f;
}

void UDNIGameUserSettings::SetAimPrecisionFactor(float NewValue)
{
	AimPrecision = FMath::Clamp(NewValue, MinAimPrecision, MaxAimPrecision);
	OnChanged.Broadcast();
}

float UDNIGameUserSettings::GetFieldOfView()
{
	const UDNIGameUserSettings* Settings = Get();
	return Settings ? FMath::Clamp(Settings->FieldOfView, MinFieldOfView, MaxFieldOfView) : 90.f;
}

void UDNIGameUserSettings::SetFieldOfView(float Degrees)
{
	FieldOfView = FMath::Clamp(Degrees, MinFieldOfView, MaxFieldOfView);
	OnChanged.Broadcast();
}

void UDNIGameUserSettings::ApplySunGlare() const
{
	if (IConsoleVariable* Glare = IConsoleManager::Get().FindConsoleVariable(TEXT("dni.SunGlare")))
	{
		Glare->Set(GetSunGlare(), ECVF_SetByGameSetting);
	}
}

EDNIQuality UDNIGameUserSettings::GetQuality() const
{
	// Hand-edited groups can differ; report the lowest. Cinematic counts as Epic.
	return static_cast<EDNIQuality>(FMath::Clamp(ScalabilityQuality.GetMinQualityLevel(), 0, 3));
}

void UDNIGameUserSettings::SetQuality(EDNIQuality NewQuality)
{
	SetOverallScalabilityLevel(static_cast<int32>(NewQuality));
	SetResolutionScale(RecommendedResolutionScale(NewQuality, GetOutputHeight()));
}

float UDNIGameUserSettings::GetResolutionScale() const
{
	// 0 means "engine default", which only happens before anything has been chosen.
	return ScalabilityQuality.ResolutionQuality > 0.f ? ScalabilityQuality.ResolutionQuality : MaxResolutionScale;
}

void UDNIGameUserSettings::SetResolutionScale(float Percent)
{
	SetResolutionScaleValueEx(FMath::Clamp(Percent, MinResolutionScale, MaxResolutionScale));
}

int32 UDNIGameUserSettings::GetOutputHeight() const
{
	const int32 Desktop = GetDesktopResolution().Y;
	const int32 Chosen = GetFullscreenMode() == EWindowMode::WindowedFullscreen ? Desktop : GetScreenResolution().Y;
	return Chosen > 0 ? Chosen : Desktop;
}

float UDNIGameUserSettings::RecommendedResolutionScale(EDNIQuality Quality, int32 OutputHeight)
{
	if (OutputHeight <= 0)
	{
		return MaxResolutionScale;
	}
	constexpr float InternalHeight[] = { 720.f, 1080.f, 1440.f, 1800.f };
	const float Percent = 100.f * InternalHeight[static_cast<int32>(Quality)] / OutputHeight;
	return FMath::Clamp(FMath::RoundToFloat(Percent), MinResolutionScale, MaxResolutionScale);
}

EDNIQuality UDNIGameUserSettings::QualityFromBenchmark(float CPUResult, float GPUResult)
{
	if (!FMath::IsFinite(CPUResult) || !FMath::IsFinite(GPUResult) || CPUResult <= 0.f || GPUResult <= 0.f)
	{
		return EDNIQuality::Medium;
	}
	// The engine's own thresholds (BaseScalability.ini). Epic is never chosen for the player.
	if (GPUResult >= 115.f && CPUResult >= 42.f)
	{
		return EDNIQuality::High;
	}
	return GPUResult >= 42.f && CPUResult >= 18.f ? EDNIQuality::Medium : EDNIQuality::Low;
}

FString UDNIGameUserSettings::QualityName(EDNIQuality Quality)
{
	switch (Quality)
	{
	case EDNIQuality::Low: return TEXT("Low");
	case EDNIQuality::Medium: return TEXT("Medium");
	case EDNIQuality::High: return TEXT("High");
	default: return TEXT("Epic");
	}
}

void UDNIGameUserSettings::ApplyFirstRunDefaultsIfNeeded()
{
	if (bHardwareChecked || GIsEditor || !FApp::CanEverRender())
	{
		return;
	}
	RunHardwareBenchmark();
	const float CPUResult = ScalabilityQuality.CPUBenchmarkResults;
	const float GPUResult = ScalabilityQuality.GPUBenchmarkResults;
	const EDNIQuality Chosen = QualityFromBenchmark(CPUResult, GPUResult);
	SetQuality(Chosen);
	bHardwareChecked = true;
	UE_LOG(LogDNI, Display, TEXT("First run: CPU index %.1f, GPU index %.1f, using %s at %.0f%%"),
		CPUResult, GPUResult, *QualityName(Chosen), GetResolutionScale());

	// This runs before GEngine counts as initialised, when ApplyNonResolutionSettings skips the quality levels.
	Scalability::SetQualityLevels(ScalabilityQuality);
	ApplyAntiAliasingMethod();
	SaveSettings();
}

void UDNIGameUserSettings::ApplyNonResolutionSettings()
{
	Super::ApplyNonResolutionSettings();
	ApplyAntiAliasingMethod();
	ApplySunGlare();
	ApplyMasterVolume();
	OnChanged.Broadcast();
}

void UDNIGameUserSettings::ApplyAntiAliasingMethod() const
{
	if (GIsEditor)
	{
		return;
	}
	// The engine refuses this CVar in Scalability.ini, so Low's cheaper upscaler is chosen here. 2 = TAA, 4 = TSR.
	if (IConsoleVariable* Method = IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod")))
	{
		Method->Set(ScalabilityQuality.AntiAliasingQuality <= 0 ? 2 : 4, ECVF_SetByGameSetting);
	}
}

void UDNIGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	MouseSensitivity = 1.f;
	SunGlare = 70.f;
	MasterVolume = 0.8f;
	MusicVolume = 0.6f;
	SfxVolume = 1.f;
	AmbienceVolume = 0.8f;
	AimPrecision = 0.15f;
	FieldOfView = 90.f;
	bHardwareChecked = false;
}
