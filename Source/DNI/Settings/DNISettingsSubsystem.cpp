#include "Settings/DNISettingsSubsystem.h"

#include "Core/DNITypes.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Save/DNISaveSubsystem.h"
#include "Settings/DNIGameUserSettings.h"
#include "Settings/DNIPerfRunner.h"
#include "Settings/SDNISettingsMenu.h"

namespace
{
	constexpr int32 MenuZOrder = 100;
}

void UDNISettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	WorldCleanupHandle = FWorldDelegates::OnWorldCleanup.AddUObject(this, &UDNISettingsSubsystem::OnWorldCleanup);

	if (UDNIGameUserSettings* Settings = UDNIGameUserSettings::Get())
	{
		Settings->ApplyFirstRunDefaultsIfNeeded();
	}
	else
	{
		UE_LOG(LogDNI, Error, TEXT("DefaultEngine.ini needs [/Script/Engine.Engine] GameUserSettingsClassName=/Script/DNI.DNIGameUserSettings; settings will not work"));
	}

	if (!GIsEditor && FParse::Param(FCommandLine::Get(), TEXT("DNIPerf")))
	{
		PerfRunner = MakeShared<FDNIPerfRunner>(*GetGameInstance());
	}
}

void UDNISettingsSubsystem::Deinitialize()
{
	CloseMenu();
	PerfRunner.Reset();
	FWorldDelegates::OnWorldCleanup.Remove(WorldCleanupHandle);
	Super::Deinitialize();
}

void UDNISettingsSubsystem::ToggleMenu(APlayerController* PlayerController)
{
	if (IsMenuOpen())
	{
		CloseMenu();
	}
	else
	{
		OpenMenu(PlayerController);
	}
}

void UDNISettingsSubsystem::OpenMenu(APlayerController* PlayerController)
{
	UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
	UDNIGameUserSettings* Settings = UDNIGameUserSettings::Get();
	if (!PlayerController || !PlayerController->IsLocalController() || !Viewport || !Settings)
	{
		return;
	}

	Menu = SNew(SDNISettingsMenu)
		.Settings(Settings)
		.OnResume(FSimpleDelegate::CreateUObject(this, &UDNISettingsSubsystem::CloseMenu))
		.OnMainMenu(FSimpleDelegate::CreateWeakLambda(this, [this]
		{
			CloseMenu();
			if (UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(this))
			{
				Save->ReturnToMenu();
			}
		}))
		.OnQuit(FSimpleDelegate::CreateUObject(this, &UDNISettingsSubsystem::QuitGame));
	Viewport->AddViewportWidgetContent(Menu.ToSharedRef(), MenuZOrder);

	MenuPlayer = PlayerController;
	bCursorWasVisible = PlayerController->ShouldShowMouseCursor();
	// Someone else may already have paused; only undo our own pause.
	bPausedByMenu = !PlayerController->IsPaused() && PlayerController->SetPause(true);

	// UI-only: the viewport drops its mouse capture and flushes held keys, so nothing stays pressed behind the menu.
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Menu);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockInFullscreen);
	PlayerController->SetInputMode(Mode);
	PlayerController->SetShowMouseCursor(true);
}

void UDNISettingsSubsystem::CloseMenu()
{
	if (!Menu)
	{
		return;
	}
	// The menu may be the caller; keep it alive until this returns.
	const TSharedRef<SDNISettingsMenu> Closing = Menu.ToSharedRef();
	Menu.Reset();
	Closing->FlushPendingVideoMode();

	if (UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient())
	{
		Viewport->RemoveViewportWidgetContent(Closing);
	}
	if (APlayerController* PlayerController = MenuPlayer.Get())
	{
		if (bPausedByMenu)
		{
			PlayerController->SetPause(false);
		}
		PlayerController->SetShowMouseCursor(bCursorWasVisible);
		PlayerController->SetInputMode(FInputModeGameOnly());
	}
	MenuPlayer.Reset();
	bPausedByMenu = false;
}

void UDNISettingsSubsystem::QuitGame()
{
	APlayerController* PlayerController = MenuPlayer.Get();
	CloseMenu();
	UKismetSystemLibrary::QuitGame(this, PlayerController, EQuitPreference::Quit, false);
}

void UDNISettingsSubsystem::OnWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources)
{
	if (Menu && MenuPlayer.IsValid() && MenuPlayer->GetWorld() == World)
	{
		CloseMenu();
	}
}
