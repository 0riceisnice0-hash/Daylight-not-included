#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "DNIGameUserSettings.generated.h"

/** Values match the levels in Config/DefaultScalability.ini. */
UENUM(BlueprintType)
enum class EDNIQuality : uint8
{
	Low = 0,
	Medium = 1,
	High = 2,
	Epic = 3
};

/** The four volume buses. AUDIO maps each to a sound class; Master is also applied to the whole audio device here. */
UENUM(BlueprintType)
enum class EDNIVolume : uint8 { Master = 0, Music = 1, Sfx = 2, Ambience = 3 };

DECLARE_MULTICAST_DELEGATE(FDNIOnSettingsChanged);

/** Needs [/Script/Engine.Engine] GameUserSettingsClassName=/Script/DNI.DNIGameUserSettings in DefaultEngine.ini. */
UCLASS(config = GameUserSettings, configdonotcheckdefaults)
class DNI_API UDNIGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	static constexpr float MinMouseSensitivity = 0.1f;
	static constexpr float MaxMouseSensitivity = 3.f;
	static constexpr float MinResolutionScale = 50.f;
	static constexpr float MaxResolutionScale = 100.f;

	/** Null only if DefaultEngine.ini does not name this class. */
	static UDNIGameUserSettings* Get();

	/** Multiplier for look and mirror aim, 1 = default. Safe to call every frame; returns 1 if settings are missing. */
	static float GetMouseSensitivity();
	void SetMouseSensitivity(float NewValue);

	/** Slider value 0..1 for a bus (default 0.8 master, 0.6 music, 1 sfx, 0.8 ambience). Safe every frame; 1 if settings are missing. */
	static float GetVolume(EDNIVolume Bus);
	float GetVolumeValue(EDNIVolume Bus) const;
	void SetVolume(EDNIVolume Bus, float Value);
	/** What the bus really plays at: bus x master (master itself for Master). Use this for sound classes and SetVolumeMultiplier. */
	static float GetEffectiveVolume(EDNIVolume Bus);

	static constexpr float MinAimPrecision = 0.05f;
	static constexpr float MaxAimPrecision = 0.5f;
	/** Factor on mouse sensitivity while the right mouse button is held in aim mode (and in any fine-aim mode). Default 0.15. */
	static float GetAimPrecisionFactor();
	void SetAimPrecisionFactor(float NewValue);

	static constexpr float MinFieldOfView = 70.f;
	static constexpr float MaxFieldOfView = 110.f;
	/** Horizontal field of view in degrees, default 90. PLAYER's camera reads this every frame. */
	static float GetFieldOfView();
	void SetFieldOfView(float Degrees);

	/** Fires after any of the above (and quality, glare) changes, so listeners can re-read instead of polling. */
	FDNIOnSettingsChanged OnChanged;

	/** How hard the sun dazzles, 0 to 100. Handed to dni.SunGlare. */
	float GetSunGlare() const { return FMath::Clamp(SunGlare, 0.f, 100.f); }
	void SetSunGlare(float NewValue);
	/** Does nothing while the console variable does not exist. */
	void ApplySunGlare() const;

	EDNIQuality GetQuality() const;

	/** Selects a preset and the resolution scale that suits it at the current output size. Call ApplySettings to use it. */
	void SetQuality(EDNIQuality NewQuality);

	float GetResolutionScale() const;
	void SetResolutionScale(float Percent);

	/** Runs the engine benchmark once per install and picks Low, Medium or High; Medium if the result is unusable. */
	void ApplyFirstRunDefaultsIfNeeded();

	/** Percentage of OutputHeight that gives the preset's intended internal resolution. */
	static float RecommendedResolutionScale(EDNIQuality Quality, int32 OutputHeight);
	static EDNIQuality QualityFromBenchmark(float CPUResult, float GPUResult);
	static FString QualityName(EDNIQuality Quality);

	const Scalability::FQualityLevels& GetLevels() const { return ScalabilityQuality; }
	void SetLevels(const Scalability::FQualityLevels& Levels) { ScalabilityQuality = Levels; }

	virtual void ApplyNonResolutionSettings() override;
	virtual void SetToDefaults() override;

private:
	void ApplyAntiAliasingMethod() const;
	int32 GetOutputHeight() const;

	UPROPERTY(config)
	float MouseSensitivity = 1.f;

	UPROPERTY(config)
	float SunGlare = 70.f;

	UPROPERTY(config) float MasterVolume = 0.8f;
	UPROPERTY(config) float MusicVolume = 0.6f;
	UPROPERTY(config) float SfxVolume = 1.f;
	UPROPERTY(config) float AmbienceVolume = 0.8f;
	UPROPERTY(config) float AimPrecision = 0.15f;
	UPROPERTY(config) float FieldOfView = 90.f;

	void ApplyMasterVolume() const;

	UPROPERTY(config)
	bool bHardwareChecked = false;
};
