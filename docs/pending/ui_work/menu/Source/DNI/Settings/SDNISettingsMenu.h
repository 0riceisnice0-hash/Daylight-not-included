#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateTypes.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class UDNIGameUserSettings;

/**
 * Full-screen settings menu. The menu itself holds keyboard focus and tracks the selected row, so the mouse and the
 * keyboard never disagree. Size follows the engine's UI scale curve (1x at 1080p, 2x at 4K).
 */
class SDNISettingsMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SDNISettingsMenu) : _Settings(nullptr), _bFromMainMenu(false) {}
		SLATE_ARGUMENT(UDNIGameUserSettings*, Settings)
		SLATE_EVENT(FSimpleDelegate, OnResume)
		SLATE_EVENT(FSimpleDelegate, OnQuit)
		/** Saves and goes back to the main menu. The row is left out when this is not bound. */
		SLATE_EVENT(FSimpleDelegate, OnMainMenu)
		/** Opened over the main menu: "Back" instead of "Resume", and no way to quit twice. */
		SLATE_ARGUMENT(bool, bFromMainMenu)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Window changes wait briefly so stepping through a list does not switch modes at every step. */
	void FlushPendingVideoMode();

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	struct FRow
	{
		FText Label;
		TFunction<FText()> Value;
		TFunction<void(int32)> Step;
		TFunction<void()> Activate;
		TFunction<bool()> Enabled;
		/** Set on rows that are a slider, 0..1. */
		TFunction<float()> Fraction;
		TFunction<void(float)> SetFraction;
	};

	void BuildRows();
	TSharedRef<SWidget> MakeRow(int32 Index);
	TSharedRef<SWidget> MakeStepButton(int32 Index, int32 Direction);
	bool IsRowEnabled(int32 Index) const;
	void StepRow(int32 Index, int32 Direction);
	void ActivateRow(int32 Index);
	void MoveSelection(int32 Direction);

	void ApplyAndSave();
	void StepWindowMode(int32 Direction);
	void StepResolution(int32 Direction);
	void StepFrameLimit(int32 Direction);
	void QueueVideoMode();
	EActiveTimerReturnType Upkeep(double CurrentTime, float DeltaTime);

	TWeakObjectPtr<UDNIGameUserSettings> Settings;
	FSimpleDelegate OnResume;
	FSimpleDelegate OnQuit;
	FSimpleDelegate OnMainMenu;
	bool bFromMainMenu = false;
	TArray<FRow> Rows;
	TArray<FIntPoint> Resolutions;
	int32 Selected = 0;
	double VideoModeDue = 0.0;
	FKey ClosingKey;
};
