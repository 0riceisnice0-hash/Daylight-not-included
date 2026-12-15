#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DNISettingsSubsystem.generated.h"

class APlayerController;
class FDNIPerfRunner;
class SDNISettingsMenu;

/** Opens the settings menu, applies first-run defaults and hosts the -DNIPerf measurement. */
UCLASS()
class DNI_API UDNISettingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Opens the menu for this player, or closes it. Pauses while open. Does not touch what the player is holding. */
	UFUNCTION(BlueprintCallable, Category = "DNI|Settings")
	void ToggleMenu(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "DNI|Settings")
	void CloseMenu();

	UFUNCTION(BlueprintPure, Category = "DNI|Settings")
	bool IsMenuOpen() const { return Menu.IsValid(); }

private:
	void OpenMenu(APlayerController* PlayerController);
	void QuitGame();
	void OnWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);

	TSharedPtr<SDNISettingsMenu> Menu;
	TWeakObjectPtr<APlayerController> MenuPlayer;
	TSharedPtr<FDNIPerfRunner> PerfRunner;
	FDelegateHandle WorldCleanupHandle;
	bool bPausedByMenu = false;
	bool bCursorWasVisible = false;
};
