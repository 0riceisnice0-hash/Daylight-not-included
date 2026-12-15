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

	UPROPERTY(config)
	bool bHardwareChecked = false;
};
