#include "Player/DNIHUD.h"

#include "CanvasItem.h"
#include "Core/DNIGame.h"
#include "Audio/DNIAudioSubsystem.h"
#include "Core/DNITypes.h"
#include "Crops/DNICropPlant.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIProduceLift.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GlobalRenderResources.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Player/DNICharacter.h"
#include "Player/DNIPlayerController.h"
#include "Save/DNISaveSubsystem.h"
#include "Settings/DNIGameUserSettings.h"
#include "Settings/DNISettingsSubsystem.h"
#include "Settings/SDNISettingsMenu.h"
#include "Story/DNIFarmer.h"
#include "Story/DNIMenuStage.h"
#include "Story/DNIStorySubsystem.h"
#include "Story/DNIUIStyle.h"
#include "Story/SDNIHudLayer.h"
#include "Story/SDNIScreens.h"

#define LOCTEXT_NAMESPACE "DNIHUD"

namespace
{
	constexpr int32 LayerZ = 1;
	constexpr int32 ScreenZ = 20;
	constexpr int32 SettingsZ = 60;

	void DrawDot(UCanvas& Canvas, float Size, const FLinearColor& Colour)
	{
		const FVector2D Min(FMath::RoundToFloat(Canvas.ClipX * 0.5f - Size * 0.5f), FMath::RoundToFloat(Canvas.ClipY * 0.5f - Size * 0.5f));
		FCanvasTileItem Tile(Min, GWhiteTexture, FVector2D(Size, Size), Colour);
		Tile.BlendMode = SE_BLEND_Translucent;
		Canvas.DrawItem(Tile);
	}

	// For screenshots: DNI.Screen menu|customise|bag|shop|board|note|settings|none
	FAutoConsoleCommandWithWorldAndArgs ScreenCommand(TEXT("DNI.Screen"), TEXT("Open a screen by name: menu, customise, bag, shop, board, settings, none"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			ADNIHUD* HUD = ADNIHUD::Get(World);
			if (!HUD || Args.Num() == 0)
			{
				return;
			}
			const FString& Name = Args[0];
			const bool bPlayScreen = Name == TEXT("journal") || Name == TEXT("photo") || Name == TEXT("smoke") || Name == TEXT("build") || Name == TEXT("upgrades") || Name == TEXT("pause") || Name == TEXT("controls") || Name == TEXT("bag") || Name == TEXT("shop") || Name == TEXT("board") || Name == TEXT("note") || Name == TEXT("none");
			if (bPlayScreen && HUD->IsInMainMenu())
			{
				HUD->BeginPlaying();	// these belong to play, so leave the menu first
			}
			if (Name == TEXT("menu")) { HUD->OpenMainMenu(); }
			else if (Name == TEXT("customise")) { HUD->OpenCustomise(INDEX_NONE); }
			else if (Name == TEXT("bag")) { HUD->CloseScreen(); HUD->ToggleBag(); }
			else if (Name == TEXT("shop")) { HUD->OpenShop(ADNIProduceLift::Get(World)); }
			else if (Name == TEXT("board")) { HUD->OpenBoard(); }
			else if (Name == TEXT("smoke")) { HUD->SmokeScreens(); }
			else if (Name == TEXT("journal")) { HUD->CloseScreen(); HUD->OpenJournal(); }
			else if (Name == TEXT("photo")) { HUD->TogglePhotoMode(); }
			else if (Name == TEXT("upgrades")) { HUD->OpenUpgrades(); }
			else if (Name == TEXT("build")) { HUD->CloseScreen(); HUD->OpenBuildMenu(); }
			else if (Name == TEXT("pause")) { HUD->CloseScreen(); HUD->OpenPause(); }
			else if (Name == TEXT("controls")) { HUD->CloseScreen(); HUD->OpenControls(); }
			else if (Name == TEXT("note") && Args.Num() > 1) { HUD->OpenNote(FName(*Args[1])); }
			else if (Name == TEXT("settings") && HUD->IsInMainMenu()) { HUD->OpenSettings(); }
			else if (Name == TEXT("settings"))
			{
				HUD->CloseScreen();
				UGameInstance* Game = World->GetGameInstance();
				UDNISettingsSubsystem* Pause = Game ? Game->GetSubsystem<UDNISettingsSubsystem>() : nullptr;
				if (Pause && !Pause->IsMenuOpen())
				{
					Pause->ToggleMenu(World->GetFirstPlayerController());
				}
			}
			else
			{
				HUD->CloseScreen();
				if (HUD->IsSettingsOpen()) { HUD->CloseSettingsPublic(); }
				else if (UGameInstance* Game = World->GetGameInstance())
				{
					UDNISettingsSubsystem* Pause = Game->GetSubsystem<UDNISettingsSubsystem>();
					if (Pause && Pause->IsMenuOpen()) { Pause->ToggleMenu(World->GetFirstPlayerController()); }
				}
			}
		}));

	// For screenshots of the dressing room: DNI.Look Hat 2 (option by its name in EDNILook, choice from 0), or DNI.Look Turn 90.
	// Only the farmer changes; the panel keeps showing what was picked by hand.
	FAutoConsoleCommandWithWorldAndArgs LookCommand(TEXT("DNI.Look"), TEXT("Dress the farmer on the customise screen: DNI.Look <Build|Skin|Face|Hair|HairColour|Whiskers|Hat|Shirt|Overalls|Boots> <n>, or DNI.Look Turn <degrees>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			ADNIHUD* HUD = ADNIHUD::Get(World);
			static FDNIAppearance Look;
			static bool bStarted = false;
			if (!HUD || Args.Num() < 2)
			{
				return;
			}
			if (Args[0] == TEXT("Turn"))
			{
				HUD->TurnPreview(FCString::Atof(*Args[1]));
				return;
			}
			const TCHAR* const Names[] = { TEXT("Build"), TEXT("Skin"), TEXT("Face"), TEXT("Hair"), TEXT("HairColour"), TEXT("Whiskers"), TEXT("Hat"), TEXT("Shirt"), TEXT("Overalls"), TEXT("Boots") };
			static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(EDNILook::Count));
			for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Names)); ++Index)
			{
				if (Args[0] == Names[Index])
				{
					if (!bStarted)
					{
						const UDNIStorySubsystem* Story = UDNIStorySubsystem::Get(World);
						Look = Story ? Story->GetAppearance() : FDNIAppearance();
						bStarted = true;
					}
					Look.Set(static_cast<EDNILook>(Index), FCString::Atoi(*Args[1]));
					HUD->PreviewLook(Look, static_cast<EDNILook>(Index), true);
				}
			}
		}));
}

ADNIHUD* ADNIHUD::Get(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	return PC ? Cast<ADNIHUD>(PC->GetHUD()) : nullptr;
}

void ADNIHUD::BeginPlay()
{
	Super::BeginPlay();
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Viewport)
	{
		return;
	}
	// The settings load before every module has registered its console variables.
	if (const UDNIGameUserSettings* Settings = UDNIGameUserSettings::Get())
	{
		Settings->ApplySunGlare();
	}
	Layer = SNew(SDNIHudLayer).HUD(this);
	{
		// CRAFT (V5): the engine's "showhud" also hides this layer, for clean pictures (style gate). Same visibility as before otherwise.
		const EVisibility Was = Layer->GetVisibility();
		Layer->SetVisibility(TAttribute<EVisibility>::CreateWeakLambda(this, [this, Was]() { return bShowHUD ? Was : EVisibility::Collapsed; }));
	}
	Viewport->AddViewportWidgetContent(Layer.ToSharedRef(), LayerZ);

	if (UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(this))
	{
		StartedHandle = Save->OnGameStarted.AddUObject(this, &ADNIHUD::BeginPlaying);
		SavedHandle = Save->OnGameSaved.AddWeakLambda(this, [this](bool bWorked, bool bAutosave)
		{
			if (!bWorked)
			{
				Notify(LOCTEXT("SaveFailed", "The farm could not be saved. Is the disk full?"));
			}
			else
			{
				// A quiet one for autosaves, so players know their work is safe.
				Notify(bAutosave ? LOCTEXT("SavedAuto", "Saved") : LOCTEXT("Saved", "Farm saved"));
			}
		});
	}
	if (UDNIStorySubsystem* Story = UDNIStorySubsystem::Get(this))
	{
		NoteHandle = Story->OnNoteArrived.AddWeakLambda(this, [this](const FDNIStoryNote& Note)
		{
			const FDNIStoryPerson* Who = FDNIStoryData::Get().FindPerson(Note.From);
			// Beta 3: the notice board is parked; letters live in the journal.
			Notify(FText::Format(LOCTEXT("NoteCame", "A letter from {0}. Press J to read it."), Who ? Who->Name : FText::GetEmpty()), TEXT("Note"));
		});
		OrderHandle = Story->OnOrderDone.AddWeakLambda(this, [this](const FDNIStoryOrder& Order)
		{
			const FDNIStoryPerson* Who = FDNIStoryData::Get().FindPerson(Order.From);
			NotifyBig(LOCTEXT("OrderDoneBig", "Order done!"), FText::Format(LOCTEXT("OrderDoneSub", "+{0} coins   {1}"), Order.Money, Who ? Who->Name : FText::GetEmpty()), Order.Item);
		});
		Story->OnAchievement.AddWeakLambda(this, [this](const FDNIStoryAchievement& Done)
		{
			NotifyBig(Done.Title, Done.Text, TEXT("Coin"));
		});
		Story->OnReputationLevel.AddWeakLambda(this, [this](int32, const FText& Title, const FText& Unlocks)
		{
			NotifyBig(FText::Format(LOCTEXT("RepLevel", "The village likes you more: {0}"), Title), Unlocks, TEXT("Note"));
		});
	}

	const TCHAR* CommandLine = FCommandLine::Get();
	const bool bStraightIn = GetWorld()->URL.HasOption(TEXT("Play")) || FParse::Param(CommandLine, TEXT("DNIPlay"))
		|| FParse::Param(CommandLine, TEXT("DNIPerf"));
	if (bStraightIn)
	{
		BeginPlaying();
	}
	else
	{
		bInMainMenu = true;
		// The controller finishes its own BeginPlay and takes the pawn's view first.
		GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]
		{
			if (bInMainMenu && Screen == EDNIScreen::None)
			{
				OpenMainMenu();
			}
		}));
	}
}

void ADNIHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(this))
	{
		Save->OnGameStarted.Remove(StartedHandle);
		Save->OnGameSaved.Remove(SavedHandle);
	}
	if (UDNIStorySubsystem* Story = UDNIStorySubsystem::Get(this))
	{
		Story->OnNoteArrived.Remove(NoteHandle);
		Story->OnOrderDone.Remove(OrderHandle);
	}
	if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		for (const TSharedPtr<SWidget>& Widget : { TSharedPtr<SWidget>(Layer), ScreenWidget, TSharedPtr<SWidget>(SettingsWidget) })
		{
			if (Widget)
			{
				Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
			}
		}
	}
	Layer.Reset();
	ScreenWidget.Reset();
	SettingsWidget.Reset();
	Super::EndPlay(Reason);
}

bool ADNIHUD::ShowsPlayLayer() const
{
	const UGameInstance* Game = GetGameInstance();
	const UDNISettingsSubsystem* Settings = Game ? Game->GetSubsystem<UDNISettingsSubsystem>() : nullptr;
	return bPlaying && !bInMainMenu && !bPhotoMode && Screen == EDNIScreen::None && !(Settings && Settings->IsMenuOpen());
}

// ---------------------------------------------------------------- screens

void ADNIHUD::Show(EDNIScreen NewScreen, TSharedRef<SWidget> Widget)
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	APlayerController* PC = GetOwningPlayerController();
	if (!Viewport || !PC)
	{
		return;
	}
	// The old screen may be the caller; keep it until this returns.
	const TSharedPtr<SWidget> Old = ScreenWidget;
	if (Old)
	{
		Viewport->RemoveViewportWidgetContent(Old.ToSharedRef());
	}
	Screen = NewScreen;
	ScreenWidget = Widget;
	UDNIAudioSubsystem::Sfx2D(this, TEXT("UI.Open"));
	Viewport->AddViewportWidgetContent(Widget, ScreenZ);

	// The viewport drops its mouse capture and flushes held keys, so nobody walks on behind the screen.
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Widget);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockInFullscreen);
	PC->SetInputMode(Mode);
	PC->SetShowMouseCursor(true);
}

void ADNIHUD::CloseScreen()
{
	if (bInMainMenu || Screen == EDNIScreen::None)
	{
		return;
	}
	HideScreen();
	UDNIAudioSubsystem::Sfx2D(this, TEXT("UI.Close"));
	if (APlayerController* PC = GetOwningPlayerController())
	{
		PC->SetShowMouseCursor(false);
		PC->SetInputMode(FInputModeGameOnly());
	}
}

void ADNIHUD::HideScreen()
{
	const TSharedPtr<SWidget> Old = MoveTemp(ScreenWidget);
	ScreenWidget.Reset();
	Screen = EDNIScreen::None;
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (Old && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(Old.ToSharedRef());
	}
}

void ADNIHUD::ToggleBag()
{
	if (bInMainMenu)
	{
		return;
	}
	if (Screen == EDNIScreen::Bag)
	{
		CloseScreen();
		return;
	}
	Show(EDNIScreen::Bag, SNew(SDNIBag).HUD(this));
}

void ADNIHUD::OpenShop(AActor* Lift)
{
	ADNIProduceLift* Machine = Cast<ADNIProduceLift>(Lift);
	if (!bInMainMenu && Machine)
	{
		Show(EDNIScreen::Shop, SNew(SDNIShop).HUD(this).Lift(Machine));
	}
}

void ADNIHUD::OpenBoard() { OpenNote(NAME_None); }

int32 ADNIHUD::SmokeScreens()
{
	struct FCase { const TCHAR* Name; EDNIScreen Expect; TFunction<void()> Open; };
	ADNIProduceLift* Lift = ADNIProduceLift::Get(this);
	TArray<FCase> Cases;
	Cases.Add({ TEXT("bag"), EDNIScreen::Bag, [this] { ToggleBag(); } });
	Cases.Add({ TEXT("build"), EDNIScreen::BuildMenu, [this] { OpenBuildMenu(); } });
	Cases.Add({ TEXT("upgrades"), EDNIScreen::Upgrades, [this] { OpenUpgrades(); } });
	Cases.Add({ TEXT("journal"), EDNIScreen::Journal, [this] { OpenJournal(); } });
	Cases.Add({ TEXT("pause"), EDNIScreen::Pause, [this] { OpenPause(); } });
	Cases.Add({ TEXT("controls"), EDNIScreen::Controls, [this] { OpenControls(); } });
	Cases.Add({ TEXT("board"), EDNIScreen::Board, [this] { OpenBoard(); } });
	if (Lift)
	{
		Cases.Add({ TEXT("shop"), EDNIScreen::Shop, [this, Lift] { OpenShop(Lift); } });
	}
	int32 Failures = 0;
	for (const FCase& Case : Cases)
	{
		CloseScreen();
		Case.Open();
		bool bOk = Screen == Case.Expect && ScreenWidget.IsValid();
		FVector2D Size = FVector2D::ZeroVector;
		if (bOk)
		{
			ScreenWidget->SlatePrepass(1.f);
			Size = FVector2D(ScreenWidget->GetDesiredSize());
			bOk = Size.X > 100.0 && Size.Y > 100.0;
		}
		UE_LOG(LogTemp, Display, TEXT("UI smoke: %s %s (desired %.0f x %.0f)"), Case.Name, bOk ? TEXT("OK") : TEXT("FAIL"), Size.X, Size.Y);
		Failures += bOk ? 0 : 1;
	}
	CloseScreen();
	UE_LOG(LogTemp, Display, TEXT("UI smoke: %d screens, %d failed"), Cases.Num(), Failures);
	return Failures;
}

void ADNIHUD::OpenBuildMenu()
{
	if (bInMainMenu)
	{
		return;
	}
	if (Screen == EDNIScreen::BuildMenu)
	{
		CloseScreen();
		return;
	}
	if (Screen == EDNIScreen::None)
	{
		Show(EDNIScreen::BuildMenu, SNew(SDNIBuildMenu).HUD(this));
	}
}

void ADNIHUD::OpenPause()
{
	if (bInMainMenu || Screen != EDNIScreen::None)
	{
		return;
	}
	Show(EDNIScreen::Pause, SNew(SDNIPause).HUD(this));
}

void ADNIHUD::OpenUpgrades()
{
	if (!bInMainMenu)
	{
		Show(EDNIScreen::Upgrades, SNew(SDNIUpgrades).HUD(this));
	}
}

void ADNIHUD::OpenJournal()
{
	if (bInMainMenu)
	{
		return;
	}
	if (Screen == EDNIScreen::Journal)
	{
		CloseScreen();
	}
	else if (Screen == EDNIScreen::None)
	{
		Show(EDNIScreen::Journal, SNew(SDNIJournal).HUD(this));
	}
}

void ADNIHUD::TogglePhotoMode()
{
	if (bInMainMenu || Screen != EDNIScreen::None)
	{
		return;
	}
	bPhotoMode = !bPhotoMode;
	if (bPhotoMode)
	{
		Notify(LOCTEXT("PhotoOn", "Photo mode: HUD hidden. F12 to come back."));
	}
}

void ADNIHUD::OpenControls()
{
	if (bInMainMenu && Screen == EDNIScreen::None)
	{
		return;
	}
	const bool bFromMenu = bInMainMenu;
	Show(EDNIScreen::Controls, SNew(SDNIControls).HUD(this).OnBack(FSimpleDelegate::CreateWeakLambda(this, [this, bFromMenu]
	{
		if (bFromMenu) { OpenMainMenu(); } else { HideScreen(); OpenPause(); }
	})));
}

void ADNIHUD::OpenNote(FName Note)
{
	if (!bInMainMenu)
	{
		Show(Note.IsNone() ? EDNIScreen::Board : EDNIScreen::Note, SNew(SDNILetters).HUD(this).Note(Note));
	}
}

// ---------------------------------------------------------------- menu

ADNIMenuStage* ADNIHUD::GetStage()
{
	if (!Stage)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		Stage = GetWorld()->SpawnActor<ADNIMenuStage>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}
	return Stage;
}

void ADNIHUD::OpenMainMenu()
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC || !GetStage())
	{
		return;
	}
	bInMainMenu = true;
	Stage->ShowCavern(PC);
	Show(EDNIScreen::MainMenu, SNew(SDNIMainMenu).HUD(this));
}

void ADNIHUD::OpenCustomise(int32 Slot)
{
	APlayerController* PC = GetOwningPlayerController();
	const UDNIStorySubsystem* Story = UDNIStorySubsystem::Get(this);
	if (!PC || !Story || !GetStage())
	{
		return;
	}
	if (!DNIPuppet::HasFarmer())
	{
		// Nobody to dress yet.
		BeginFarm(Slot);
		return;
	}
	bInMainMenu = true;
	Stage->ShowFarmer(PC);
	Show(EDNIScreen::Customise, SNew(SDNICustomise)
		.HUD(this)
		.Look(Story->GetAppearance())
		.OnBack(FSimpleDelegate::CreateUObject(this, &ADNIHUD::OpenMainMenu))
		.OnDone(FSimpleDelegate::CreateUObject(this, &ADNIHUD::StartNewGame, Slot)));
}

void ADNIHUD::PreviewLook(const FDNIAppearance& Look, EDNILook Changed, bool bReact)
{
	if (Stage && Stage->GetFarmer())
	{
		Stage->GetFarmer()->SetAppearance(Look);
		if (bReact)
		{
			Stage->GetFarmer()->React(Changed);
		}
	}
}

void ADNIHUD::TurnPreview(float Degrees)
{
	if (Stage)
	{
		Stage->TurnFarmer(Degrees);
	}
}

void ADNIHUD::StartNewGame(int32 Slot)
{
	if (Screen != EDNIScreen::Customise || !ScreenWidget)
	{
		return;
	}
	if (UDNIStorySubsystem* Story = UDNIStorySubsystem::Get(this))
	{
		Story->SetAppearance(StaticCastSharedPtr<SDNICustomise>(ScreenWidget)->GetLook());
	}
	BeginFarm(Slot);
}

void ADNIHUD::BeginFarm(int32 Slot)
{
	UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(this);
	if (!Save || !Save->NewGame(Slot))
	{
		// No slot means a screenshot run; play anyway, unsaved.
		BeginPlaying();
	}
}

void ADNIHUD::ContinueGame()
{
	const UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(this);
	LoadFarm(Save ? Save->GetLatestSlot() : INDEX_NONE);
}

void ADNIHUD::LoadFarm(int32 Slot)
{
	UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(this);
	if (!Save || !Save->LoadGame(Slot))
	{
		// The list is rebuilt, so a file that went bad shows as such.
		OpenMainMenu();
	}
}

void ADNIHUD::BeginPlaying()
{
	if (bPlaying && !bInMainMenu)
	{
		return;
	}
	const bool bFirst = !bPlaying;
	bPlaying = true;
	bInMainMenu = false;
	HideScreen();
	APlayerController* PC = GetOwningPlayerController();
	if (PC)
	{
		if (PC->GetPawn())
		{
			PC->SetViewTarget(PC->GetPawn());
		}
		PC->SetShowMouseCursor(false);
		PC->SetInputMode(FInputModeGameOnly());
	}
	if (Stage)
	{
		Stage->Destroy();
		Stage = nullptr;
	}
	if (!bFirst)
	{
		return;
	}
	if (UDNIStorySubsystem* Story = UDNIStorySubsystem::Get(this))
	{
		Story->SetRunning(true);
	}
	if (ADNIProduceLift* Lift = ADNIProduceLift::Get(this))
	{
		Lift->OnCharity.AddWeakLambda(this, [this]
		{
			const FText* Line = FDNIStoryData::Get().Lines.Find(TEXT("charity"));
			Notify(Line ? *Line : FText::GetEmpty(), DNIItems::TomatoSeed);
		});
		Lift->OnArrived.AddWeakLambda(this, [this] { Notify(LOCTEXT("Arrived", "Your goods are in the lift"), TEXT("Lift")); });
	}
}

void ADNIHUD::OpenSettings()
{
	// Behind the main menu there is no game to pause, so the panel is shown here rather than by the settings subsystem.
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	UDNIGameUserSettings* Settings = UDNIGameUserSettings::Get();
	if (!bInMainMenu || SettingsWidget || !Viewport || !Settings)
	{
		return;
	}
	SettingsWidget = SNew(SDNISettingsMenu)
		.Settings(Settings)
		.bFromMainMenu(true)
		.OnResume(FSimpleDelegate::CreateUObject(this, &ADNIHUD::CloseSettings));
	Viewport->AddViewportWidgetContent(SettingsWidget.ToSharedRef(), SettingsZ);
	FSlateApplication::Get().SetKeyboardFocus(SettingsWidget);
}

void ADNIHUD::CloseSettings()
{
	const TSharedPtr<SDNISettingsMenu> Old = MoveTemp(SettingsWidget);
	SettingsWidget.Reset();
	if (Old)
	{
		Old->FlushPendingVideoMode();
		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(Old.ToSharedRef());
		}
	}
}

// ---------------------------------------------------------------- play

void ADNIHUD::Notify(const FText& Text, FName Icon)
{
	if (Layer && !Text.IsEmpty())
	{
		UDNIAudioSubsystem::Sfx2D(this, TEXT("UI.Notify"));
		Layer->Notify(Text, Icon);
	}
}

void ADNIHUD::NotifyBig(const FText& Title, const FText& Sub, FName Icon)
{
	if (Layer && !Title.IsEmpty())
	{
		Layer->NotifyBig(Title, Sub, Icon);
	}
}

void ADNIHUD::NotifyProgress(const FText& Text)
{
	if (Layer)
	{
		Layer->NotifyProgress(Text);
	}
}

void ADNIHUD::DrawLightMeters()
{
	APlayerController* PC = GetOwningPlayerController();
	const ADNICharacter* Body = Cast<ADNICharacter>(GetOwningPawn());
	const bool bHandMirror = Body && Body->GetHeldTool() == EDNIHeldTool::HandMirror;
	if (!Canvas || !PC || !(Aim.bActive || bHandMirror) || !ShowsPlayLayer())
	{
		AllLitSince = -1.0;
		return;
	}
	FVector Eye;
	FRotator View;
	PC->GetPlayerViewPoint(Eye, View);
	const float Scale = FMath::Max(Canvas->ClipY / 1080.f, 0.5f);
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
	const auto Line = [&](const FVector2D& A, const FVector2D& B, const FLinearColor& C, float W)
	{
		FCanvasLineItem Item(A, B);
		Item.SetColor(C);
		Item.LineThickness = W;
		Canvas->DrawItem(Item);
	};
	const auto Arc = [&](const FVector2D& Centre, float Radius, float From, float To, const FLinearColor& C, float W)
	{
		// Clockwise from twelve o'clock; From and To are 0..1 of a full turn.
		const int32 Segments = FMath::Max(2, FMath::CeilToInt((To - From) * 48.f));
		for (int32 i = 0; i < Segments; ++i)
		{
			const float A0 = 2.f * PI * FMath::Lerp(From, To, static_cast<float>(i) / Segments) - 0.5f * PI;
			const float A1 = 2.f * PI * FMath::Lerp(From, To, static_cast<float>(i + 1) / Segments) - 0.5f * PI;
			Line(Centre + Radius * FVector2D(FMath::Cos(A0), FMath::Sin(A0)), Centre + Radius * FVector2D(FMath::Cos(A1), FMath::Sin(A1)), C, W);
		}
	};
	const auto Text = [&](const FVector2D& At, const FText& Words, const FLinearColor& C, float Size, bool bCentre)
	{
		if (!Font)
		{
			return;
		}
		FCanvasTextItem Item(At, Words, Font, C);
		Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.9f));
		Item.Scale = FVector2D(Scale * Size, Scale * Size);
		Item.bCentreX = bCentre;
		Canvas->DrawItem(Item);
	};

	// The crops near what the player is working on: near the eye, in front of it.
	struct FMeter { const ADNICropPlant* Plant; double Dist; };
	TArray<FMeter> Near;
	for (TActorIterator<ADNICropPlant> It(GetWorld()); It; ++It)
	{
		if (!It->IsPlanted())
		{
			continue;
		}
		const FVector At = It->GetActorLocation();
		const double Dist = FVector::Dist(At, Eye);
		if (Dist < 1500.0 && FVector::DotProduct((At - Eye).GetSafeNormal(), View.Vector()) > 0.2)
		{
			Near.Add({ *It, Dist });
		}
	}
	Near.Sort([](const FMeter& A, const FMeter& B) { return A.Dist < B.Dist; });
	Near.SetNum(FMath::Min(Near.Num(), 8));

	const FLinearColor Full(0.45f, 1.f, 0.35f, 1.f);
	const FLinearColor Part(1.f, 0.78f, 0.30f, 1.f);
	const FLinearColor Dim(0.f, 0.f, 0.f, 0.45f);
	int32 InFull = 0;
	struct FRing { const ADNICropPlant* Plant; FVector2D Pos; float R; float Light; };
	TArray<FRing> Rings;
	for (const FMeter& M : Near)
	{
		const float Light = FMath::Clamp(M.Plant->GetLightPercent() / 100.f, 0.f, 1.f);
		InFull += Light >= 0.99f ? 1 : 0;
		FVector2D Pos;
		if (PC->ProjectWorldLocationToScreen(M.Plant->GetActorLocation() + FVector(0.0, 0.0, 110.0), Pos, false))
		{
			// Nearer rings are bigger, so a row reads as a row.
			Rings.Add({ M.Plant, Pos, Scale * FMath::Clamp(static_cast<float>(2600.0 / FMath::Max(M.Dist, 1.0)) * 9.f, 12.f, 30.f), Light });
		}
	}
	// A row of beds seen end-on puts every ring on the same spot (pictures: "FULL78%"). Lay overlapping rings out side by side, left to
	// right in screen order, each joined to its plant by a thin line.
	Rings.Sort([](const FRing& A, const FRing& B) { return A.Pos.X < B.Pos.X; });
	TArray<FVector2D> Shown;
	for (int32 i = 0; i < Rings.Num(); ++i)
	{
		FVector2D At = Rings[i].Pos;
		for (int32 j = 0; j < i; ++j)
		{
			const float Need = Rings[i].R + Rings[j].R + 26.f * Scale;
			if (FMath::Abs(At.Y - Shown[j].Y) < Need && At.X < Shown[j].X + Need)
			{
				At.X = Shown[j].X + Need;
			}
		}
		Shown.Add(At);
	}
	for (int32 i = 0; i < Rings.Num(); ++i)
	{
		const FRing& G = Rings[i];
		const FVector2D Pos = Shown[i];
		const float R = G.R;
		const bool bFull = G.Light >= 0.99f;
		if (!Pos.Equals(G.Pos, 1.f))
		{
			Line(G.Pos, Pos + (G.Pos - Pos).GetSafeNormal() * R, FLinearColor(1.f, 1.f, 1.f, 0.35f), 1.5f * Scale);
		}
		Arc(Pos, R, 0.f, 1.f, Dim, 5.f * Scale);
		if (G.Light > 0.f)
		{
			Arc(Pos, R, 0.f, G.Light, bFull ? Full : Part, 4.f * Scale);
		}
		else if (G.Plant->GetStoredSun() > 0.f)
		{
			// Out of the light but still growing on stored sun: a thin arc that runs down.
			Arc(Pos, R - 4.f * Scale, 0.f, G.Plant->GetStoredSun(), FLinearColor(1.f, 0.78f, 0.30f, 0.6f), 2.f * Scale);
		}
		const FText Label = bFull ? LOCTEXT("MeterFull", "FULL") : G.Light > 0.f ? FText::AsPercent(G.Light) : FText::GetEmpty();
		if (!Label.IsEmpty())
		{
			Text(Pos + FVector2D(0.f, R + 4.f * Scale), Label, bFull ? Full : Part, 1.5f, true);
		}
	}

	// Lines under the screen centre: how much sun the glass holds, then how many beds are in full light.
	FVector2D Under(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f + 90.f * Scale);	// readable at a glance (pictures: 1.1x was ~11 px)
	if (bHandMirror && !Aim.bActive && Near.Num() > 0)	// nothing planted in view: say nothing (it nagged on the first view)
	{
		const float Caught = Body->GetHandMirrorLight();
		const bool bCaught = Caught > 0.1f;
		Text(Under, bCaught ? FText::Format(LOCTEXT("GlassSun", "Sun on your mirror: {0}"), FText::AsPercent(FMath::Min(Caught / 0.4f, 1.f)))	// 0.40 is all the glass can catch standing in the green box (route runs): that reads 100%, not 49%
			: LOCTEXT("GlassNoSun", "No sun on your mirror: step into the light"), bCaught ? Full : Part, 2.0f, true);
		Under.Y += 40.f * Scale;
	}
	if (Near.Num() > 0)
	{
		Text(Under, FText::Format(LOCTEXT("InFull", "{0} of {1} in full light"), InFull, Near.Num()), InFull == Near.Num() ? Full : FLinearColor(1.f, 0.93f, 0.8f, 0.95f), 2.0f, true);
	}

	// The moment every bed is lit at once is the best feeling of the first minutes: mark it, but not over and over.
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bAllLit = Near.Num() >= 3 && InFull == Near.Num();
	AllLitSince = bAllLit ? (AllLitSince < 0.0 ? Now : AllLitSince) : -1.0;
	if (bAllLit && Now - AllLitSince > 0.4 && Now - LastAllLitCheer > 90.0)
	{
		LastAllLitCheer = Now;
		NotifyBig(Near.Num() == 3 ? LOCTEXT("AllThree", "All three in full light!") : FText::Format(LOCTEXT("AllN", "All {0} in full light!"), Near.Num()),
			LOCTEXT("AllLitSub", "Hold it there and watch them grow."), TEXT("Tomato"));
		UDNIAudioSubsystem::Sfx2D(this, TEXT("Goal.Complete"));
	}
}

void ADNIHUD::DrawHUD()
{
	Super::DrawHUD();
	DrawLightMeters();
	DrawPlantLabel();
	if (Canvas && Aim.bActive && ShowsPlayLayer())
	{
		// Aim reticle: a ring that tightens in precision mode, a dot in the middle, and a ring on everything the beam feeds.
		const float Scale = FMath::Max(Canvas->ClipY / 1080.f, 0.5f);
		const float Ring = (Aim.bPrecision ? 12.f : 30.f) * Scale;
		const FLinearColor Colour = Aim.bPrecision ? FLinearColor(1.f, 0.72f, 0.25f, 1.f) : FLinearColor(1.f, 0.93f, 0.80f, 0.9f);
		const FVector2D Centre(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
		const auto Line = [&](const FVector2D& A, const FVector2D& B, const FLinearColor& C, float W)
		{
			FCanvasLineItem Item(A, B);
			Item.SetColor(C);
			Item.LineThickness = W;
			Canvas->DrawItem(Item);
		};
		const int32 Segments = 40;
		for (int32 i = 0; i < Segments; ++i)
		{
			const float A0 = 2.f * PI * i / Segments, A1 = 2.f * PI * (i + 1) / Segments;
			Line(Centre + Ring * FVector2D(FMath::Cos(A0), FMath::Sin(A0)), Centre + Ring * FVector2D(FMath::Cos(A1), FMath::Sin(A1)), Colour, 2.f * Scale);
		}
		DrawDot(*Canvas, FMath::Max(3.f, 4.f * Scale), Colour);
		const float Tick = 10.f * Scale;
		for (const FVector2D& Dir : { FVector2D(1, 0), FVector2D(-1, 0), FVector2D(0, 1), FVector2D(0, -1) })
		{
			Line(Centre + Dir * (Ring + 4.f * Scale), Centre + Dir * (Ring + 4.f * Scale + Tick), Colour, 2.f * Scale);
		}
		APlayerController* PC = GetOwningPlayerController();
		// OPTICS: the farmer's mark, a diamond on screen (from the ridge it is far below one pixel), labelled.
		FVector2D MarkPos;
		if (Aim.bHasMark && PC && PC->ProjectWorldLocationToScreen(Aim.MarkWorld, MarkPos, false))
		{
			const float D = 16.f * Scale;
			const FLinearColor MarkColour = Aim.bOnTarget ? FLinearColor(0.55f, 0.9f, 0.35f, 0.95f) : FLinearColor(0.95f, 0.35f, 0.25f, 0.95f);
			const FVector2D Pts[4] = { MarkPos + FVector2D(0, -D), MarkPos + FVector2D(D, 0), MarkPos + FVector2D(0, D), MarkPos + FVector2D(-D, 0) };
			for (int32 i = 0; i < 4; ++i)
			{
				Line(Pts[i], Pts[(i + 1) % 4], MarkColour, 2.5f * Scale);
			}
			if (GEngine && GEngine->GetMediumFont())
			{
				FCanvasTextItem Text(MarkPos + FVector2D(D + 6.f * Scale, -8.f * Scale), NSLOCTEXT("DNIHUD", "Mark", "Mark"), GEngine->GetMediumFont(), MarkColour);
				Text.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.9f));
				Text.Scale = FVector2D(Scale * 1.1f, Scale * 1.1f);
				Canvas->DrawItem(Text);
			}
		}
		for (const FDNIAimFed& Fed : Aim.Fed)
		{
			FVector2D Pos;
			if (PC && PC->ProjectWorldLocationToScreen(Fed.World, Pos, false))
			{
				const float R = 22.f * Scale;
				const FLinearColor Green(0.55f, 0.9f, 0.35f, 0.95f);
				for (int32 i = 0; i < 24; ++i)
				{
					const float A0 = 2.f * PI * i / 24, A1 = 2.f * PI * (i + 1) / 24;
					Line(Pos + R * FVector2D(FMath::Cos(A0), FMath::Sin(A0)), Pos + R * FVector2D(FMath::Cos(A1), FMath::Sin(A1)), Green, 2.5f * Scale);
				}
				if (!Fed.Label.IsEmpty() && GEngine && GEngine->GetMediumFont())
				{
					FCanvasTextItem Text(Pos + FVector2D(R + 6.f * Scale, -8.f * Scale), Fed.Label, GEngine->GetMediumFont(), Green);
					Text.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.9f));
					Text.Scale = FVector2D(Scale * 1.1f, Scale * 1.1f);
					Canvas->DrawItem(Text);
				}
			}
		}
	}
	else if (Canvas && bCrosshair && ShowsPlayLayer())
	{
		// A light dot with a dark rim shows on sunlit soil and on black rock.
		const float Scale = FMath::Max(Canvas->ClipY / 1080.f, 0.5f);
		const float Size = FMath::RoundToFloat((bCrosshairHot ? 7.f : 4.f) * Scale);
		DrawDot(*Canvas, Size + 2.f * FMath::Max(1.f, FMath::RoundToFloat(Scale)), FLinearColor(0.01f, 0.01f, 0.01f, 0.55f));
		DrawDot(*Canvas, Size, FLinearColor(1.f, 0.93f, 0.80f, bCrosshairHot ? 1.f : 0.8f));
	}
}

void ADNIHUD::DrawPlantLabel()
{
	const ADNIPlayerController* PC = Cast<ADNIPlayerController>(PlayerOwner);
	const ADNICropPlant* Plant = PC ? PC->GetFocusedPlant() : nullptr;
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
	if (!Plant || !Font || !Canvas || !ShowsPlayLayer())
	{
		return;
	}
	FVector2D Pos;
	if (!PC->ProjectWorldLocationToScreen(Plant->GetActorLocation() + FVector(0.0, 0.0, 30.0), Pos, false))
	{
		return;
	}
	const float Scale = FMath::Max(Canvas->ClipY / 1080.f, 0.5f);
	// Beside the crosshair side of the plant, so the light ring above it stays clear.
	TArray<FString> Lines;
	Plant->GetStatusText().ToString().ParseIntoArrayLines(Lines);
	FVector2D At(Pos.X + 40.f * Scale, Pos.Y - 10.f * Scale * Lines.Num());
	for (const FString& L : Lines)
	{
		FCanvasTextItem Item(At, FText::FromString(L), Font, FLinearColor(1.f, 0.95f, 0.85f, 0.95f));
		Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.9f));
		Item.Scale = FVector2D(1.5f * Scale, 1.5f * Scale);
		Canvas->DrawItem(Item);
		At.Y += 24.f * Scale;
	}
}

#undef LOCTEXT_NAMESPACE
