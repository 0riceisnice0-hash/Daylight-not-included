#include "Settings/SDNISettingsMenu.h"

#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Settings/DNIGameUserSettings.h"
#include "Story/DNIUIStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "DNISettings"

namespace
{
	constexpr double VideoModeDelay = 0.6;
	constexpr float FrameLimits[] = { 30.f, 60.f, 90.f, 120.f, 144.f, 165.f, 240.f, 0.f };
}

void SDNISettingsMenu::Construct(const FArguments& InArgs)
{
	Settings = InArgs._Settings;
	OnResume = InArgs._OnResume;
	OnQuit = InArgs._OnQuit;
	OnMainMenu = InArgs._OnMainMenu;
	bFromMainMenu = InArgs._bFromMainMenu;

	const FIntPoint Desktop = Settings->GetDesktopResolution();
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
	Resolutions.RemoveAll([&](const FIntPoint& Size)
	{
		return Size.X < 1280 || Size.Y < 720 || (Desktop.X > 0 && (Size.X > Desktop.X || Size.Y > Desktop.Y));
	});
	if (Desktop.X > 0)
	{
		Resolutions.AddUnique(Desktop);
	}
	Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });

	BuildRows();

	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const bool bFirstAction = Rows[Index].Activate && Index > 0 && !Rows[Index - 1].Activate;
		List->AddSlot().AutoHeight().Padding(0.f, bFirstAction ? 18.f : 0.f, 0.f, 2.f)
		[
			MakeRow(Index)
		];
	}

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(DNIUI::White())
		.BorderBackgroundColor(FLinearColor(0.012f, 0.006f, 0.002f, 0.6f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(780.f)
			[
				SNew(SBorder)
				.BorderImage(DNIUI::Plate())
				.BorderBackgroundColor(FLinearColor(0.040f, 0.024f, 0.014f, 0.97f))
				.Padding(FMargin(46.f, 28.f, 46.f, 26.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 0.f, 0.f, 18.f)
					[
						SNew(STextBlock).Text(bFromMainMenu ? LOCTEXT("Title", "Settings") : LOCTEXT("Paused", "Paused")).Font(DNIUI::Bold(40.f)).ColorAndOpacity(DNIUI::Amber)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						List
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Text(bFromMainMenu ? LOCTEXT("KeysMenu", "Arrow keys or mouse to change.  Enter to choose.  Esc to go back.")
							: LOCTEXT("Keys", "Arrow keys or mouse to change.  Enter to choose.  Esc to resume."))
						.Font(DNIUI::Body(15.f))
						.ColorAndOpacity(DNIUI::Fade(DNIUI::Cream, 0.75f))
					]
				]
			]
		]
	];

	RegisterActiveTimer(0.1f, FWidgetActiveTimerDelegate::CreateSP(this, &SDNISettingsMenu::Upkeep));
}

void SDNISettingsMenu::BuildRows()
{
	const auto Always = [] { return true; };
	// The editor owns its own window.
	const auto OwnsWindow = [] { return !GIsEditor; };

	Rows.Add({ LOCTEXT("Quality", "Graphics quality"),
		[this] { return FText::FromString(UDNIGameUserSettings::QualityName(Settings->GetQuality())); },
		[this](int32 Direction)
		{
			const int32 Level = static_cast<int32>(Settings->GetQuality());
			const int32 Next = FMath::Clamp(Level + Direction, 0, 3);
			if (Next != Level)
			{
				Settings->SetQuality(static_cast<EDNIQuality>(Next));
				ApplyAndSave();
			}
		}, nullptr, Always });

	Rows.Add({ LOCTEXT("Scale", "Resolution scale"),
		[this] { return FText::Format(LOCTEXT("Percent", "{0}%"), FMath::RoundToInt32(Settings->GetResolutionScale())); },
		[this](int32 Direction)
		{
			// Snap to fives first: presets can land on values such as 67.
			const float Fives = Settings->GetResolutionScale() / 5.f;
			const float Next = Direction > 0 ? FMath::FloorToFloat(Fives + 0.01f) + 1.f : FMath::CeilToFloat(Fives - 0.01f) - 1.f;
			Settings->SetResolutionScale(Next * 5.f);
			ApplyAndSave();
		}, nullptr, Always });

	Rows.Add({ LOCTEXT("WindowMode", "Window mode"),
		[this]
		{
			switch (Settings->GetFullscreenMode())
			{
			case EWindowMode::Fullscreen: return LOCTEXT("Fullscreen", "Fullscreen");
			case EWindowMode::WindowedFullscreen: return LOCTEXT("Borderless", "Borderless");
			default: return LOCTEXT("Windowed", "Windowed");
			}
		},
		[this](int32 Direction) { StepWindowMode(Direction); }, nullptr, OwnsWindow });

	Rows.Add({ LOCTEXT("Resolution", "Resolution"),
		[this]
		{
			const bool bDesktop = Settings->GetFullscreenMode() == EWindowMode::WindowedFullscreen;
			const FIntPoint Size = bDesktop ? Settings->GetDesktopResolution() : Settings->GetScreenResolution();
			return FText::FromString(FString::Printf(TEXT("%d x %d"), Size.X, Size.Y));
		},
		[this](int32 Direction) { StepResolution(Direction); }, nullptr,
		// Borderless always uses the desktop size.
		[this] { return !GIsEditor && Resolutions.Num() > 0 && Settings->GetFullscreenMode() != EWindowMode::WindowedFullscreen; } });

	Rows.Add({ LOCTEXT("VSync", "Vertical sync"),
		[this] { return Settings->IsVSyncEnabled() ? LOCTEXT("On", "On") : LOCTEXT("Off", "Off"); },
		[this](int32)
		{
			Settings->SetVSyncEnabled(!Settings->IsVSyncEnabled());
			ApplyAndSave();
		}, nullptr, Always });

	Rows.Add({ LOCTEXT("FrameLimit", "Frame rate limit"),
		[this]
		{
			const int32 Limit = FMath::RoundToInt32(Settings->GetFrameRateLimit());
			return Limit > 0 ? FText::Format(LOCTEXT("Fps", "{0} fps"), Limit) : LOCTEXT("NoLimit", "No limit");
		},
		[this](int32 Direction) { StepFrameLimit(Direction); }, nullptr, Always });

	Rows.Add({ LOCTEXT("Sensitivity", "Mouse sensitivity"),
		[]
		{
			FNumberFormattingOptions OneDecimal;
			OneDecimal.SetMinimumFractionalDigits(1).SetMaximumFractionalDigits(1);
			return FText::AsNumber(UDNIGameUserSettings::GetMouseSensitivity(), &OneDecimal);
		},
		[this](int32 Direction)
		{
			Settings->SetMouseSensitivity((FMath::RoundToFloat(UDNIGameUserSettings::GetMouseSensitivity() * 10.f) + Direction) / 10.f);
			Settings->SaveSettings();
		}, nullptr, Always });

	// No row for a slider that would do nothing.
	if (IConsoleManager::Get().FindConsoleVariable(TEXT("dni.SunGlare"), false))
	{
		Rows.Add({ LOCTEXT("SunGlare", "Sun glare"),
			[this] { return FText::AsNumber(FMath::RoundToInt32(Settings->GetSunGlare())); },
			[this](int32 Direction)
			{
				// Snap to fives: dragging can stop anywhere.
				const float Fives = Settings->GetSunGlare() / 5.f;
				Settings->SetSunGlare(5.f * (Direction > 0 ? FMath::FloorToFloat(Fives + 0.01f) + 1.f : FMath::CeilToFloat(Fives - 0.01f) - 1.f));
				Settings->SaveSettings();
			}, nullptr, Always,
			[this] { return Settings->GetSunGlare() / 100.f; },
			[this](float Value) { Settings->SetSunGlare(FMath::RoundToFloat(Value * 100.f)); } });
	}

	// Volumes: steps of 5 percent, sliders for the mouse.
	const auto AddVolume = [this, Always](const FText& Name, EDNIVolume Bus)
	{
		Rows.Add({ Name,
			[this, Bus] { return FText::Format(LOCTEXT("Percent", "{0}%"), FMath::RoundToInt32(Settings->GetVolumeValue(Bus) * 100.f)); },
			[this, Bus](int32 Direction)
			{
				Settings->SetVolume(Bus, FMath::Clamp(FMath::RoundToFloat(Settings->GetVolumeValue(Bus) * 20.f) / 20.f + 0.05f * Direction, 0.f, 1.f));
				Settings->SaveSettings();
			}, nullptr, Always,
			[this, Bus] { return Settings->GetVolumeValue(Bus); },
			[this, Bus](float Value) { Settings->SetVolume(Bus, FMath::RoundToFloat(Value * 20.f) / 20.f); } });
	};
	AddVolume(LOCTEXT("VolMaster", "Master volume"), EDNIVolume::Master);
	AddVolume(LOCTEXT("VolMusic", "Music"), EDNIVolume::Music);
	AddVolume(LOCTEXT("VolSfx", "Sound effects"), EDNIVolume::Sfx);
	AddVolume(LOCTEXT("VolAmbience", "Cave ambience"), EDNIVolume::Ambience);

	// Right mouse in aim mode: how much slower the beam moves.
	Rows.Add({ LOCTEXT("AimPrecision", "Aim precision (right mouse)"),
		[] { return FText::Format(LOCTEXT("TimesSlow", "x {0}"), FText::AsNumber(FMath::RoundToFloat(UDNIGameUserSettings::GetAimPrecisionFactor() * 100.f) / 100.f)); },
		[this](int32 Direction)
		{
			Settings->SetAimPrecisionFactor(FMath::Clamp(UDNIGameUserSettings::GetAimPrecisionFactor() + 0.05f * Direction, 0.05f, 0.5f));
			Settings->SaveSettings();
		}, nullptr, Always,
		[] { return (UDNIGameUserSettings::GetAimPrecisionFactor() - 0.05f) / 0.45f; },
		[this](float Value) { Settings->SetAimPrecisionFactor(0.05f + 0.45f * Value); } });

	Rows.Add({ LOCTEXT("Fov", "Field of view"),
		[] { return FText::Format(LOCTEXT("Degrees", "{0} deg"), FMath::RoundToInt32(UDNIGameUserSettings::GetFieldOfView())); },
		[this](int32 Direction)
		{
			Settings->SetFieldOfView(FMath::Clamp(UDNIGameUserSettings::GetFieldOfView() + 5.f * Direction, 70.f, 110.f));
			Settings->SaveSettings();
		}, nullptr, Always,
		[] { return (UDNIGameUserSettings::GetFieldOfView() - 70.f) / 40.f; },
		[this](float Value) { Settings->SetFieldOfView(FMath::RoundToFloat(70.f + 40.f * Value)); } });

	Rows.Add({ bFromMainMenu ? LOCTEXT("Back", "Back") : LOCTEXT("Resume", "Resume"), nullptr, nullptr, [this] { OnResume.ExecuteIfBound(); }, Always });
	if (OnMainMenu.IsBound())
	{
		Rows.Add({ LOCTEXT("MainMenu", "Save and go to main menu"), nullptr, nullptr, [this] { OnMainMenu.ExecuteIfBound(); }, Always });
	}
	if (OnQuit.IsBound())
	{
		Rows.Add({ LOCTEXT("Quit", "Save and quit to desktop"), nullptr, nullptr, [this] { OnQuit.ExecuteIfBound(); }, Always });
	}
}

TSharedRef<SWidget> SDNISettingsMenu::MakeRow(int32 Index)
{
	const bool bAction = static_cast<bool>(Rows[Index].Activate);
	const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).WidthOverride(6.f)
			[
				SNew(SBorder)
				.BorderImage(DNIUI::White())
				.BorderBackgroundColor_Lambda([this, Index] { return FSlateColor(Selected == Index ? DNIUI::Amber : FLinearColor::Transparent); })
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(14.f, 0.f)
		[
			SNew(STextBlock)
			.Text(Rows[Index].Label)
			.Font(bAction ? DNIUI::Bold(20.f) : DNIUI::Body(20.f))
			.ColorAndOpacity(DNIUI::Cream)
		];

	if (!bAction)
	{
		Line->AddSlot().AutoWidth()[MakeStepButton(Index, -1)];
		const bool bSlider = static_cast<bool>(Rows[Index].SetFraction);
		if (bSlider)
		{
			Line->AddSlot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(150.f).Padding(FMargin(10.f, 0.f, 0.f, 0.f))
				[
					SNew(SSlider)
					.IsFocusable(false)
					.SliderBarColor(DNIUI::Fade(DNIUI::Cream, 0.35f))
					.SliderHandleColor(DNIUI::Amber)
					.Value_Lambda([this, Index] { return Settings.IsValid() ? Rows[Index].Fraction() : 0.f; })
					.OnValueChanged_Lambda([this, Index](float Value)
					{
						Selected = Index;
						if (Settings.IsValid())
						{
							Rows[Index].SetFraction(Value);
						}
					})
					// The file is written once, when the mouse lets go.
					.OnMouseCaptureEnd_Lambda([this]
					{
						if (Settings.IsValid())
						{
							Settings->SaveSettings();
						}
					})
				]
			];
		}
		Line->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(bSlider ? 60.f : 210.f)
			[
				SNew(STextBlock)
				.Text_Lambda([this, Index] { return Settings.IsValid() ? Rows[Index].Value() : FText::GetEmpty(); })
				.Font(DNIUI::Bold(20.f))
				.ColorAndOpacity(DNIUI::Cream)
				.Justification(ETextJustify::Center)
			]
		];
		Line->AddSlot().AutoWidth()[MakeStepButton(Index, 1)];
	}

	TSharedRef<SWidget> Body = Line;
	if (bAction)
	{
		Body = SNew(SButton)
			.ButtonStyle(&DNIUI::BareButton())
			.ContentPadding(0.f)
			.IsFocusable(false)
			.OnClicked_Lambda([this, Index]
			{
				ActivateRow(Index);
				return FReply::Handled();
			})
			[
				Line
			];
	}

	return SNew(SBox)
		.HeightOverride(46.f)
		.IsEnabled_Lambda([this, Index] { return IsRowEnabled(Index); })
		[
			SNew(SBorder)
			.BorderImage(DNIUI::Round())
			.BorderBackgroundColor_Lambda([this, Index] { return FSlateColor(Selected == Index ? FLinearColor(1.f, 1.f, 1.f, 0.06f) : FLinearColor::Transparent); })
			.Padding(0.f)
			.OnMouseMove_Lambda([this, Index](const FGeometry&, const FPointerEvent& Event)
			{
				// Only real movement, so a resting cursor does not fight the arrow keys.
				if (!Event.GetCursorDelta().IsZero())
				{
					Selected = Index;
				}
				return FReply::Unhandled();
			})
			[
				Body
			]
		];
}

TSharedRef<SWidget> SDNISettingsMenu::MakeStepButton(int32 Index, int32 Direction)
{
	return SNew(SBox)
		.WidthOverride(46.f)
		[
			SNew(SButton)
			.ButtonStyle(&DNIUI::SteelButton())
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.IsFocusable(false)
			.OnClicked_Lambda([this, Index, Direction]
			{
				Selected = Index;
				StepRow(Index, Direction);
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text(Direction < 0 ? INVTEXT("<") : INVTEXT(">"))
				.Font(DNIUI::Bold(20.f))
				.ColorAndOpacity(DNIUI::Cream)
			]
		];
}

bool SDNISettingsMenu::IsRowEnabled(int32 Index) const
{
	return Settings.IsValid() && Rows[Index].Enabled();
}

void SDNISettingsMenu::StepRow(int32 Index, int32 Direction)
{
	if (IsRowEnabled(Index) && Rows[Index].Step)
	{
		Rows[Index].Step(Direction);
	}
}

void SDNISettingsMenu::ActivateRow(int32 Index)
{
	if (!IsRowEnabled(Index))
	{
		return;
	}
	if (Rows[Index].Activate)
	{
		Rows[Index].Activate();
	}
	else
	{
		StepRow(Index, 1);
	}
}

void SDNISettingsMenu::MoveSelection(int32 Direction)
{
	for (int32 Tries = 0; Tries < Rows.Num(); ++Tries)
	{
		Selected = (Selected + Direction + Rows.Num()) % Rows.Num();
		if (IsRowEnabled(Selected))
		{
			return;
		}
	}
}

void SDNISettingsMenu::ApplyAndSave()
{
	Settings->ApplyNonResolutionSettings();
	Settings->SaveSettings();
}

void SDNISettingsMenu::StepWindowMode(int32 Direction)
{
	constexpr EWindowMode::Type Modes[] = { EWindowMode::Windowed, EWindowMode::WindowedFullscreen, EWindowMode::Fullscreen };
	int32 Index = 0;
	while (Index < 2 && Modes[Index] != Settings->GetFullscreenMode())
	{
		++Index;
	}
	Index = (Index + Direction + 3) % 3;
	const float Scale = Settings->GetResolutionScale();
	Settings->SetFullscreenMode(Modes[Index]);

	const FIntPoint Desktop = Settings->GetDesktopResolution();
	FIntPoint Size = Settings->GetScreenResolution();
	if (Modes[Index] == EWindowMode::Windowed)
	{
		// A window the size of the desktop would hide its own title bar.
		if (Size.X <= 0 || Size.X >= Desktop.X || Size.Y >= Desktop.Y)
		{
			Size = FIntPoint(1280, 720);
			for (const FIntPoint& Option : Resolutions)
			{
				if (Option.X < Desktop.X && Option.Y < Desktop.Y)
				{
					Size = Option;
				}
			}
		}
	}
	else if (Modes[Index] == EWindowMode::WindowedFullscreen || !Resolutions.Contains(Size))
	{
		Size = Desktop;
	}
	if (Size.X > 0 && Size.Y > 0)
	{
		Settings->SetScreenResolution(Size);
	}
	Settings->SetResolutionScale(Scale);
	QueueVideoMode();
}

void SDNISettingsMenu::StepResolution(int32 Direction)
{
	const FIntPoint Current = Settings->GetScreenResolution();
	int32 Nearest = 0;
	for (int32 Index = 1; Index < Resolutions.Num(); ++Index)
	{
		const auto Off = [&](int32 I) { return FMath::Abs(Resolutions[I].X - Current.X) + FMath::Abs(Resolutions[I].Y - Current.Y); };
		if (Off(Index) < Off(Nearest))
		{
			Nearest = Index;
		}
	}
	const FIntPoint Next = Resolutions[FMath::Clamp(Nearest + Direction, 0, Resolutions.Num() - 1)];
	if (Next != Current)
	{
		const float Scale = Settings->GetResolutionScale();
		Settings->SetScreenResolution(Next);
		Settings->SetResolutionScale(Scale);
		QueueVideoMode();
	}
}

void SDNISettingsMenu::StepFrameLimit(int32 Direction)
{
	constexpr int32 Count = UE_ARRAY_COUNT(FrameLimits);
	const float Current = Settings->GetFrameRateLimit();
	int32 Index = Count - 1;
	for (int32 Option = 0; Current > 0.f && Option < Count - 1; ++Option)
	{
		if (FrameLimits[Option] >= Current)
		{
			Index = Option;
			break;
		}
	}
	Settings->SetFrameRateLimit(FrameLimits[FMath::Clamp(Index + Direction, 0, Count - 1)]);
	ApplyAndSave();
}

void SDNISettingsMenu::QueueVideoMode()
{
	VideoModeDue = FPlatformTime::Seconds() + VideoModeDelay;
}

void SDNISettingsMenu::FlushPendingVideoMode()
{
	if (VideoModeDue > 0.0 && Settings.IsValid())
	{
		VideoModeDue = 0.0;
		Settings->ApplyResolutionSettings(false);
		Settings->ConfirmVideoMode();
		ApplyAndSave();
	}
}

EActiveTimerReturnType SDNISettingsMenu::Upkeep(double CurrentTime, float DeltaTime)
{
	if (VideoModeDue > 0.0 && FPlatformTime::Seconds() >= VideoModeDue)
	{
		FlushPendingVideoMode();
	}
	// Changing the window mode or switching away and back can take the keyboard from us.
	if (FApp::HasFocus() && !HasKeyboardFocus())
	{
		FSlateApplication::Get().SetKeyboardFocus(AsShared());
	}
	return EActiveTimerReturnType::Continue;
}

FReply SDNISettingsMenu::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (Key == EKeys::Up || Key == EKeys::W)
	{
		MoveSelection(-1);
	}
	else if (Key == EKeys::Down || Key == EKeys::S)
	{
		MoveSelection(1);
	}
	else if (Key == EKeys::Left || Key == EKeys::A)
	{
		StepRow(Selected, -1);
	}
	else if (Key == EKeys::Right || Key == EKeys::D)
	{
		StepRow(Selected, 1);
	}
	else if ((Key == EKeys::Enter || Key == EKeys::SpaceBar) && !Event.IsRepeat())
	{
		ActivateRow(Selected);
	}
	else if ((Key == EKeys::Escape || Key == EKeys::F10) && !Event.IsRepeat())
	{
		// Close on release: otherwise the key's own auto-repeat reaches the game and opens the menu again.
		ClosingKey = Key;
	}
	else if (Event.IsAltDown())
	{
		return FReply::Unhandled();
	}
	return FReply::Handled();
}

FReply SDNISettingsMenu::OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event)
{
	// The press that opened the menu is released here too; only a press that began here may close it.
	if (ClosingKey.IsValid() && Event.GetKey() == ClosingKey)
	{
		ClosingKey = FKey();
		OnResume.ExecuteIfBound();
	}
	return FReply::Handled();
}

FReply SDNISettingsMenu::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::Mouse);
}

#undef LOCTEXT_NAMESPACE
