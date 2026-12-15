// Starts the scripted playthrough when the game is launched with -DNIPlaytest. Does not exist in Shipping builds. See docs/PLAYTEST.md.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DNIPlaytestSubsystem.generated.h"

class FDNIPlaytestRunner;
class FDNIShotRunner;

UCLASS()
class UDNIPlaytestSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	TSharedPtr<FDNIPlaytestRunner> Runner;
	TSharedPtr<FDNIShotRunner> ShotRunner;
};
