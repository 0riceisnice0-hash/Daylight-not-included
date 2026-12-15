#pragma once

#include "GameFramework/Actor.h"
#include "Story/DNIAppearance.h"
#include "DNIMenuStage.generated.h"

class ADNIFarmer;
class UCameraComponent;
class USpotLightComponent;

/** The cameras behind the main menu and the customisation screen, and the farmer who poses for the second. Spawned by the HUD, gone once play starts. */
UCLASS(NotPlaceable)
class ADNIMenuStage : public AActor
{
	GENERATED_BODY()

public:
	ADNIMenuStage();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void ShowCavern(APlayerController* Player);
	void ShowFarmer(APlayerController* Player);
	ADNIFarmer* GetFarmer() const { return Farmer; }
	/** Degrees, from dragging on the customisation screen. */
	void TurnFarmer(float Degrees);

private:
	void Frame();

	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<USpotLightComponent> Key;
	UPROPERTY() TObjectPtr<USpotLightComponent> Rim;
	UPROPERTY() TObjectPtr<ADNIFarmer> Farmer;
	bool bOnFarmer = false;
	float Clock = 0.f;
	float Turn = 0.f;
};
